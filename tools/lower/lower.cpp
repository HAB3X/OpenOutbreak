// lower: turns the game's code, compiled for a machine with 4-byte pointers, into code for a 64-bit system.
//
// clang first compiles the decompiled C for a PS2-like machine, so every struct, table and address in it has its PS2 size.
// This tool then rewrites that program (LLVM's intermediate form) by one rule, written out in docs/POINTERS.md:
//   - in memory, and from one function to another, a pointer is a 4-byte game address;
//   - inside a function it is a real pointer: the start of the game's memory plus the game address.
// Named data and functions get their PS2 addresses from the decompilation's symbol lists.
//
//   lower --names LIST --triple TRIPLE [--inside LIST] [--program NAME] [--announce LIST] [--given LIST]
//         [--floats plain|range|full] [--wrap-addresses] [--tables OUT] IN.bc OUT.bc

#include "llvm/ADT/MapVector.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Analysis/CFG.h"
#include "llvm/Analysis/Utils/Local.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/Bitcode/BitcodeWriter.h"
#include "llvm/IR/DebugInfo.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/MDBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Operator.h"
#include "llvm/IR/ValueHandle.h"
#include "llvm/IR/Verifier.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"
#include "llvm/Transforms/Utils/ModuleUtils.h"

using namespace llvm;

static cl::opt<std::string> InputPath(cl::Positional, cl::Required, cl::desc("IN.bc"));
static cl::opt<std::string> OutputPath(cl::Positional, cl::Required, cl::desc("OUT.bc"));
static cl::opt<std::string> NamesPath("names", cl::Required, cl::desc("name<TAB>hex address, one per line"));
static cl::opt<std::string> ObjectsPath("objects", cl::desc("where each object of the game's data begins: hex addresses, in order"));
static cl::opt<std::string> InsidePath("inside", cl::desc("functions that are linked in; a call to any other goes to "
                                                          "the stand-in. Without it, a missing function fails the link"));
static cl::list<std::string> OwnNames("own-name", cl::desc("a function that another program of the game has too, by the same name: it stays private "
                                                              "to this file, and calls from others go by its address"));
static cl::opt<std::string> SystemName("triple", cl::Required, cl::desc("the system to make code for"));
enum FloatRule { PlainFloats, RangeFloats, FullFloats };
static cl::opt<FloatRule> Floats(
    "floats", cl::init(PlainFloats), cl::desc("how decimal steps follow the PS2"),
    cl::values(clEnumValN(PlainFloats, "plain", "as the PC does"),
               clEnumValN(RangeFloats, "range", "results stay in the PS2's range; the runtime makes the processor drop tiny "
                                                "numbers (game_float_mode)"),
               clEnumValN(FullFloats, "full", "numbers read from memory are put in the PS2's range too, all in code: slow")));
static cl::opt<bool> WrapAddresses("wrap-addresses", cl::desc("wrap every address at 4 GB, as the PS2 does, also when a "
                                                              "wrong index takes it past the end"));
static cl::opt<std::string> ProgramName("program", cl::init("main"), cl::desc("which of the game's programs this file is part of"));
static cl::opt<std::string> AnnouncePath("announce", cl::desc("functions that tell the runtime when they start"));
static cl::opt<bool> WatchUnset("watch-unset", cl::desc("mark each function's locals as never set when it starts, and tell the runtime of reads"));
static cl::opt<std::string> GivenPath("given", cl::desc("functions that tell the runtime the first two things they are given when they start"));
static cl::opt<std::string> TablesPath("tables", cl::desc("write what each named table's starting values are"));

// Written out in full: LLVM does not see that a short name such as x86_64-w64-mingw32 is Windows.
static Triple target() { return Triple(Triple::normalize(SystemName)); }

[[noreturn]] static void stop(const Twine &why) {
    errs() << "lower: " << InputPath << ": " << why << "\n";
    exit(1);
}

template <class T> static std::string text(const T &value) {
    std::string s;
    raw_string_ostream out(s);
    value.print(out);
    return s;
}

static std::unique_ptr<MemoryBuffer> readFile(StringRef path) {
    auto file = MemoryBuffer::getFile(path);
    if (!file)
        stop("cannot read " + path + ": " + file.getError().message());
    return std::move(*file);
}

// A constant worked out as far as it can be before the program runs: a number, plus at most one of the module's own data
// block's address or the address of a name that no list gives.
struct Address {
    uint64_t number = 0;
    bool own = false;
    GlobalValue *unknown = nullptr;
};

class Lowering {
public:
    Lowering(Module &module, const DataLayout &hostLayout)
        : M(module), C(module.getContext()), gameLayout(module.getDataLayout()), hostLayout(hostLayout) {
        i8 = Type::getInt8Ty(C);
        i32 = Type::getInt32Ty(C);
        i64 = Type::getInt64Ty(C);
        ptr = PointerType::get(C, 0);
        windows = target().isOSWindows();
        readNames();
        readNamesOnly(InsidePath, inside);
        readNamesOnly(AnnouncePath, announced);
        readNamesOnly(GivenPath, given);
    }

    void run() {
        makeSumsPlain();
        placeOwnData();
        readObjects();
        findTableCalls();
        SmallVector<Function *> functions;
        for (Function &f : M)
            if (!f.isIntrinsic()) {
                functions.push_back(&f);
                if (!f.isDeclaration())
                    inside.insert(f.getName());
            }
        makeRuntimeNames();
        for (Function *f : functions)
            declareLowered(*f);
        // Addresses in starting values are read while the old names still exist.
        std::vector<Relocation> relocations;
        std::vector<uint8_t> bytes = ownBytes(relocations);
        if (!TablesPath.empty())
            writeTables();
        M.setDataLayout(hostLayout);
        M.setTargetTriple(target());
        for (Function *f : functions)
            if (!f->isDeclaration())
                lowerFunction(*f);
        for (Function *f : functions)
            if (!f->isDeclaration() || lowered[f].function->size())
                addWaysOut(*lowered[f].function);
        writeRegistration(functions, bytes, relocations);
        removeOldNames(functions);
    }

private:
    struct Relocation {
        uint32_t at;
        GlobalValue *unknown;   // null: the module's own data block
    };
    struct Lowered {
        Function *function;
        std::string signature;
    };

    Module &M;
    LLVMContext &C;
    DataLayout gameLayout, hostLayout;
    Type *i8, *i32, *i64;
    PointerType *ptr;
    bool windows;

    StringMap<uint32_t> names;
    StringSet<> inside, announced, given;
    MapVector<GlobalVariable *, uint32_t> ownOffsets;
    uint32_t ownSize = 0;
    DenseMap<Function *, Lowered> lowered;
    GlobalVariable *gameMemory, *gameStack, *ownBase;
    FunctionCallee codeAt, outsideCall, fromTable;

    // A call of a function out of a table that has a name, with a number that is worked out while the game runs
    struct TableCall {
        GlobalVariable *table;
        uint32_t size;                  // in bytes
        WeakTrackingVH place;           // where the function's address was read
    };
    DenseMap<CallInst *, TableCall> tableCalls;
    DenseSet<Function *> answersWithSign;        // those whose answer is a small whole number with a sign
    std::vector<uint32_t> objects;      // where each begins

    // The function being lowered
    Value *base = nullptr;
    Value *variableArguments = nullptr;

    // ---- Names ----------------------------------------------------------------------------------------------------------

    void readNames() {
        auto file = readFile(NamesPath);
        SmallVector<StringRef> lines;
        file->getBuffer().split(lines, '\n', -1, false);
        for (StringRef line : lines) {
            auto [name, hex] = line.split('\t');
            uint32_t address;
            if (hex.getAsInteger(16, address))
                stop("bad line in the names list: " + line);
            names[name] = address;
        }
    }

    static void readNamesOnly(const std::string &path, StringSet<> &into) {
        if (path.empty())
            return;
        auto file = readFile(path);
        SmallVector<StringRef> lines;
        file->getBuffer().split(lines, '\n', -1, false);
        for (StringRef line : lines)
            into.insert(line);
    }

    // A name's PS2 address: from the list, or from the name itself (D_00306659, func_1A96E0).
    std::optional<uint32_t> addressOf(StringRef name) const {
        auto found = names.find(name);
        if (found != names.end())
            return found->second;
        StringRef hex = name.rsplit('_').second;
        uint32_t address;
        if ((name.starts_with("D_") || name.starts_with("func_")) && hex.size() >= 6 && hex.size() <= 8 &&
            !hex.getAsInteger(16, address))
            return address;
        return std::nullopt;
    }

    // Data with no PS2 address (text in quotes, tables private to a file) goes into one block for each file, which the
    // runtime copies into the game's memory at the start.
    void placeOwnData() {
        for (GlobalVariable &g : M.globals()) {
            if (g.isDeclaration() || g.getName().starts_with("llvm.") || (!g.hasPrivateLinkage() && addressOf(g.getName())))
                continue;
            ownSize = alignTo(ownSize, std::max<uint64_t>(gameLayout.getPreferredAlign(&g).value(), 4));
            ownOffsets[&g] = ownSize;
            ownSize += gameLayout.getTypeAllocSize(g.getValueType());
        }
    }

    void makeRuntimeNames() {
        gameMemory = new GlobalVariable(M, ptr, true, GlobalValue::ExternalLinkage, nullptr, "game_memory");
        gameStack = new GlobalVariable(M, i32, false, GlobalValue::ExternalLinkage, nullptr, "game_stack", nullptr,
                                       GlobalValue::GeneralDynamicTLSModel);
        ownBase = new GlobalVariable(M, i32, false, GlobalValue::InternalLinkage, ConstantInt::get(i32, 0), "own_data_address");
        codeAt = M.getOrInsertFunction("game_code_at", ptr, i32);
        outsideCall = M.getOrInsertFunction("game_outside_call", Type::getVoidTy(C), i32, ptr, ptr, ptr);
        fromTable = M.getOrInsertFunction("game_from_table", i32, i32, i32, i32, i32);
    }

    // The decompiled C often says no size for a table that is kept in another file. A table ends where the next object of the game's data begins; a
    // name is not enough for that, some stand in the middle of a table. 0: nobody knows.
    uint32_t tableSize(GlobalVariable &table) const {
        auto start = addressOf(table.getName());
        if (!start)
            return gameLayout.getTypeAllocSize(table.getValueType());
        auto end = llvm::upper_bound(objects, *start);
        return end == objects.begin() || end == objects.end() ? 0 : *end - *start;
    }

    void readObjects() {
        if (ObjectsPath.empty())
            return;
        auto file = readFile(ObjectsPath);
        SmallVector<StringRef> lines;
        file->getBuffer().split(lines, '\n', -1, false);
        for (StringRef line : lines) {
            uint32_t address;
            if (line.getAsInteger(16, address) || (!objects.empty() && address <= objects.back()))
                stop("bad line in the list of objects: " + line);
            objects.push_back(address);
        }
    }

    // Where a function starts and where a loop goes round, the code looks whether the program wants it to be left. Nothing else of the game's can go on
    // for ever, and at these places nothing of ours is half done.
    void addWaysOut(Function &f) {
        // In a place of its own, so that a fault can be told from one in our code (platform/faults.c)
        if (Triple(target()).isOSBinFormatMachO())
            f.setSection("__TEXT,__game,regular,pure_instructions");
        else if (Triple(target()).isOSBinFormatELF())
            f.setSection("game_code");
        SmallVector<std::pair<const BasicBlock *, const BasicBlock *>> rounds;
        FindFunctionBackedges(f, rounds);
        SmallSetVector<Instruction *, 16> places;
        places.insert(&*f.getEntryBlock().getFirstInsertionPt());
        for (auto &[from, to] : rounds)
            places.insert(const_cast<BasicBlock *>(from)->getTerminator());
        auto *leaves = cast<GlobalVariable>(M.getOrInsertGlobal("game_leaves", i32));
        FunctionCallee leave = M.getOrInsertFunction("game_leave", Type::getVoidTy(C));
        for (Instruction *place : places) {
            IRBuilder<> b(place);
            Value *wanted = b.CreateICmpNE(b.CreateLoad(i32, leaves, true), b.getInt32(0));
            Instruction *then = SplitBlockAndInsertIfThen(wanted, place->getIterator(), false, MDBuilder(C).createBranchWeights(1, 1 << 20));
            IRBuilder<>(then).CreateCall(leave);
        }
    }

    // Has to come first: afterwards nothing shows any more which table an address was read from.
    void findTableCalls() {
        DenseMap<GlobalVariable *, uint32_t> sizes;
        for (Function &f : M)
            for (Instruction &i : instructions(f)) {
                auto *call = dyn_cast<CallInst>(&i);
                auto *read = call ? dyn_cast<LoadInst>(call->getCalledOperand()) : nullptr;
                auto *table = read ? dyn_cast<GlobalVariable>(getUnderlyingObject(read->getPointerOperand())) : nullptr;
                if (!table || isa<Constant>(read->getPointerOperand()))
                    continue;
                if (!sizes.count(table))
                    sizes[table] = tableSize(*table);
                if (sizes[table])
                    tableCalls[call] = {table, sizes[table], nullptr};
            }
        for (auto &[call, from] : tableCalls) {
            auto *read = cast<LoadInst>(call->getCalledOperand());
            from.place = IRBuilder<>(read).CreatePtrToInt(read->getPointerOperand(), i32);
        }
    }

    // clang was told that the rounding of sums is not its business (gamecode.py), or it would turn 1.0 - x, worked out in 8 bytes and cut
    // to 4, into one sum of 4 bytes that rounds. It writes each sum as a call then. From here on they are plain steps again.
    void makeSumsPlain() {
        SmallVector<ConstrainedFPIntrinsic *> sums;
        for (Function &f : M) {
            f.removeFnAttr(Attribute::StrictFP);
            for (Instruction &i : instructions(f)) {
                if (auto *call = dyn_cast<CallBase>(&i))
                    call->removeFnAttr(Attribute::StrictFP);
                if (auto *sum = dyn_cast<ConstrainedFPIntrinsic>(&i))
                    sums.push_back(sum);
            }
        }
        for (ConstrainedFPIntrinsic *sum : sums) {
            IRBuilder<> b(sum);
            Value *x = sum->getArgOperand(0), *made;
            Type *type = sum->getType();
            switch (sum->getIntrinsicID()) {
            case Intrinsic::experimental_constrained_fadd: made = b.CreateFAdd(x, sum->getArgOperand(1)); break;
            case Intrinsic::experimental_constrained_fsub: made = b.CreateFSub(x, sum->getArgOperand(1)); break;
            case Intrinsic::experimental_constrained_fmul: made = b.CreateFMul(x, sum->getArgOperand(1)); break;
            case Intrinsic::experimental_constrained_fdiv: made = b.CreateFDiv(x, sum->getArgOperand(1)); break;
            case Intrinsic::experimental_constrained_fpext: made = b.CreateFPExt(x, type); break;
            case Intrinsic::experimental_constrained_fptrunc: made = b.CreateFPTrunc(x, type); break;
            case Intrinsic::experimental_constrained_sitofp: made = b.CreateSIToFP(x, type); break;
            case Intrinsic::experimental_constrained_uitofp: made = b.CreateUIToFP(x, type); break;
            case Intrinsic::experimental_constrained_fptosi: made = b.CreateFPToSI(x, type); break;
            case Intrinsic::experimental_constrained_fptoui: made = b.CreateFPToUI(x, type); break;
            case Intrinsic::experimental_constrained_sqrt: made = b.CreateUnaryIntrinsic(Intrinsic::sqrt, x); break;
            case Intrinsic::experimental_constrained_fcmp:
            case Intrinsic::experimental_constrained_fcmps:
                made = b.CreateFCmp(cast<ConstrainedFPCmpIntrinsic>(sum)->getPredicate(), x, sum->getArgOperand(1));
                break;
            default: stop("a sum this tool does not know: " + text(*sum));
            }
            sum->replaceAllUsesWith(made);
            sum->eraseFromParent();
        }
    }

    // ---- Constants ------------------------------------------------------------------------------------------------------

    Address constantAddress(const Constant *c) {
        if (isa<ConstantPointerNull>(c) || isa<UndefValue>(c))
            return {};
        if (auto *n = dyn_cast<ConstantInt>(c))
            return {n->getValue().zextOrTrunc(64).getZExtValue()};
        if (auto *g = dyn_cast<GlobalValue>(c)) {
            auto *own = dyn_cast<GlobalVariable>(const_cast<GlobalValue *>(g));
            if (own && ownOffsets.count(own))
                return {ownOffsets[own], true};
            if (auto address = addressOf(g->getName()))
                return {*address};
            return {0, false, const_cast<GlobalValue *>(g)};
        }
        auto *e = dyn_cast<ConstantExpr>(c);
        if (!e)
            stop("a constant this tool does not know: " + text(*c));
        Address a = constantAddress(e->getOperand(0));
        switch (e->getOpcode()) {
        case Instruction::GetElementPtr: {
            APInt offset(32, 0);
            if (!cast<GEPOperator>(e)->accumulateConstantOffset(gameLayout, offset))
                stop("an offset that is not a number: " + text(*c));
            a.number = uint32_t(a.number + offset.getZExtValue());
            return a;
        }
        case Instruction::PtrToInt:
        case Instruction::PtrToAddr:
        case Instruction::IntToPtr:
        case Instruction::Trunc:
            return a;
        case Instruction::Add:
        case Instruction::Sub: {
            Address b = constantAddress(e->getOperand(1));
            if (b.own || b.unknown)
                stop("two addresses in one sum: " + text(*c));
            a.number = e->getOpcode() == Instruction::Add ? a.number + b.number : a.number - b.number;
            return a;
        }
        default:
            stop("a constant this tool does not know: " + text(*c));
        }
    }

    // The 4-byte game address, as code.
    Value *addressValue(IRBuilder<> &b, const Address &a) {
        Value *number = b.getInt32(uint32_t(a.number));
        if (a.own)
            return b.CreateAdd(b.CreateLoad(i32, ownBase), number);
        if (a.unknown)
            return b.CreateAdd(b.CreateLoad(i32, unknownAddress(a.unknown)), number);
        return number;
    }

    // A name without a known address: the program must say where it is, or the link fails and shows the name.
    GlobalVariable *unknownAddress(GlobalValue *g) {
        std::string name = ("game_address_of_" + g->getName()).str();
        if (GlobalVariable *made = M.getNamedGlobal(name))
            return made;
        return new GlobalVariable(M, i32, false, GlobalValue::ExternalLinkage, nullptr, name);
    }

    static bool holdsAddress(const Constant *c) {
        if (isa<GlobalValue>(c))
            return true;
        if (!isa<ConstantExpr>(c))
            return false;
        return any_of(c->operands(), [](const Use &u) { return holdsAddress(cast<Constant>(u)); });
    }

    // ---- Starting values ------------------------------------------------------------------------------------------------

    void constantBytes(const Constant *c, uint32_t at, std::vector<uint8_t> &out, std::vector<Relocation> &relocations) {
        Type *type = c->getType();
        uint64_t size = gameLayout.getTypeStoreSize(type);
        if (isa<ConstantAggregateZero>(c) || isa<ConstantPointerNull>(c) || isa<UndefValue>(c))
            return;
        if (auto *data = dyn_cast<ConstantDataSequential>(c)) {
            StringRef raw = data->getRawDataValues();
            std::copy(raw.bytes_begin(), raw.bytes_end(), out.begin() + at);
            return;
        }
        if (auto *s = dyn_cast<ConstantStruct>(c)) {
            const StructLayout *layout = gameLayout.getStructLayout(s->getType());
            for (unsigned i = 0; i < s->getNumOperands(); i++)
                constantBytes(s->getOperand(i), at + layout->getElementOffset(i), out, relocations);
            return;
        }
        if (auto *a = dyn_cast<ConstantArray>(c)) {
            uint64_t step = gameLayout.getTypeAllocSize(a->getType()->getElementType());
            for (unsigned i = 0; i < a->getNumOperands(); i++)
                constantBytes(a->getOperand(i), at + i * step, out, relocations);
            return;
        }
        APInt bits(size * 8, 0);
        if (auto *n = dyn_cast<ConstantInt>(c)) {
            bits = n->getValue().zextOrTrunc(size * 8);
        } else if (auto *f = dyn_cast<ConstantFP>(c)) {
            bits = f->getValueAPF().bitcastToAPInt();
        } else {
            Address a = constantAddress(c);
            bits = APInt(size * 8, a.number & maskTrailingOnes<uint64_t>(std::min<uint64_t>(size, 8) * 8));
            if (a.own || a.unknown) {
                if (size != 4)
                    stop("an address in a field that is not 4 bytes: " + text(*c));
                relocations.push_back({at, a.unknown});
            }
        }
        for (uint64_t i = 0; i < size; i++)
            out[at + i] = uint8_t(bits.extractBitsAsZExtValue(8, i * 8));
    }

    std::vector<uint8_t> ownBytes(std::vector<Relocation> &relocations) {
        std::vector<uint8_t> bytes(ownSize);
        for (auto &[g, offset] : ownOffsets)
            constantBytes(g->getInitializer(), offset, bytes, relocations);
        return bytes;
    }

    // One line for each named table: address, name, bytes. The build compares them with the disc's.
    void writeTables() {
        std::error_code error;
        raw_fd_ostream out(TablesPath, error);
        if (error)
            stop("cannot write " + TablesPath + ": " + error.message());
        for (GlobalVariable &g : M.globals()) {
            if (g.isDeclaration() || ownOffsets.count(&g) || g.getName().starts_with("llvm.") ||
                g.getInitializer()->isNullValue())
                continue;
            std::vector<uint8_t> bytes(gameLayout.getTypeAllocSize(g.getValueType()));
            std::vector<Relocation> relocations;
            constantBytes(g.getInitializer(), 0, bytes, relocations);
            out << format_hex_no_prefix(*addressOf(g.getName()), 8) << '\t' << g.getName() << '\t'
                << toHex(ArrayRef<uint8_t>(bytes)) << '\t';
            for (const Relocation &r : relocations)
                out << r.at << ',';
            out << '\n';
        }
    }

    // ---- Functions ------------------------------------------------------------------------------------------------------

    Type *loweredType(Type *t) {
        if (t->isPointerTy())
            return i32;
        if (t->isAggregateType() || t->isVectorTy())
            for (Type *part : t->subtypes())
                if (part->isPointerTy())
                    stop("a pointer inside a value of several parts: " + text(*t));
        return t;
    }

    static bool isSmall(Type *t) { return t->isIntegerTy() && t->getIntegerBitWidth() < 32; }

    // `fills`: for a function's own body. A small whole number as an answer becomes one of 4 bytes there. On the PS2 it fills its register, and
    // many files of the game read all of it (Char_IsOutOfGame answers with a u8, 15 files call it as an s32). The mark that says so counts
    // only on Apple's systems when it is on an answer; elsewhere an Intel chip leaves in the upper bytes what was there.
    FunctionType *loweredType(FunctionType *t, bool fills = false) {
        SmallVector<Type *> parameters;
        for (Type *p : t->params())
            parameters.push_back(loweredType(p));
        if (t->isVarArg())
            parameters.push_back(i32);   // where the extra arguments are
        return FunctionType::get(fills && isSmall(t->getReturnType()) ? i32 : loweredType(t->getReturnType()), parameters, false);
    }

    // The letters the runtime and the tests know a value by.
    static char kindOf(Type *t) {
        if (t->isVoidTy()) return 'v';
        if (t->isPointerTy()) return 'p';
        if (t->isFloatTy()) return 'f';
        if (t->isDoubleTy()) return 'd';
        if (t->isIntegerTy() && t->getIntegerBitWidth() <= 32) return t->getIntegerBitWidth() == 32 ? 'i' : t->getIntegerBitWidth() == 16 ? 'h' : 'b';
        if (t->isIntegerTy(64)) return 'l';
        return 'x';
    }

    // On Windows too, game code passes arguments the way Linux and the Mac do: whole and decimal numbers are counted
    // separately, as on the PS2, so callers and functions that disagree on their order still work.
    CallingConv::ID convention() const { return windows ? CallingConv::X86_64_SysV : CallingConv::C; }

    // Of all marks on arguments and answers only those of small whole numbers still hold after the types change: "the upper bits are filled".
    // Whoever hands one to a function keeps the mark, and so fills them. Whoever receives one loses it, and so fills them again its own way, as the
    // PS2's functions do (Char_Get begins with andi a0,a0,0xff). The game needs that: over 120 functions take a number as another file does
    // not hand it. A heading given with a sign to a sine that takes it without one gave a sine of 18446742974197923840.
    enum Side { TheFunction, TheCall };
    AttributeList loweredAttributes(AttributeList old, FunctionType *type, Side side) {
        auto keep = [&](AttributeSet s, Type *t) {
            AttrBuilder kept(C);
            if (t->isIntegerTy() && t->getIntegerBitWidth() < 32)
                for (Attribute::AttrKind kind : {Attribute::SExt, Attribute::ZExt})
                    if (s.hasAttribute(kind))
                        kept.addAttribute(kind);
            return AttributeSet::get(C, kept);
        };
        SmallVector<AttributeSet> parameters;
        for (unsigned i = 0; i < type->getNumParams(); i++)
            parameters.push_back(side == TheCall ? keep(old.getParamAttrs(i), type->getParamType(i)) : AttributeSet());
        return AttributeList::get(C, AttributeSet(), side == TheFunction ? keep(old.getRetAttrs(), type->getReturnType()) : AttributeSet(), parameters);
    }

    void declareLowered(Function &f) {
        FunctionType *old = f.getFunctionType();
        std::string signature(1, kindOf(old->getReturnType()));
        for (Type *p : old->params())
            signature += kindOf(p);
        if (old->isVarArg())
            signature += '.';
        // Game names never meet the system's own (its memcpy, printf, open): every one gets a prefix.
        bool own = !f.isDeclaration() && is_contained(OwnNames, f.getName());
        Function *made = Function::Create(loweredType(old, !f.isDeclaration()), own ? GlobalValue::InternalLinkage : f.getLinkage(), "g_" + f.getName(), M);
        made->setCallingConv(convention());
        made->setAttributes(loweredAttributes(f.getAttributes(), made->getFunctionType(), TheFunction));
        made->addFnAttr(Attribute::NoUnwind);
        made->addFnAttr(Attribute::NullPointerIsValid);
        if (f.hasFnAttribute(Attribute::DenormalFPEnv))   // the processor drops tiny decimals: clang must keep knowing it
            made->addFnAttr(f.getFnAttribute(Attribute::DenormalFPEnv));
        if (f.hasFnAttribute(Attribute::NoInline))
            made->addFnAttr(Attribute::NoInline);
        if (f.getAttributes().hasRetAttr(Attribute::SExt))
            answersWithSign.insert(made);
        lowered[&f] = {made, signature};
    }

    Value *toHost(IRBuilder<> &b, Value *address) {
        return b.CreateGEP(i8, base, b.CreateZExt(address, i64), "", GEPNoWrapFlags::noUnsignedWrap());
    }

    Value *toGame(IRBuilder<> &b, Value *pointer) {
        return b.CreateTrunc(b.CreateSub(b.CreatePtrToInt(pointer, i64), b.CreatePtrToInt(base, i64)), i32);
    }

    void lowerFunction(Function &old) {
        Function *f = lowered[&old].function;
        f->splice(f->end(), &old);
        f->copyMetadata(&old, 0);
        BasicBlock &entry = f->getEntryBlock();
        Instruction *firstStep = &*entry.begin();
        SmallPtrSet<Instruction *, 32> added;
        IRBuilder<> b(&entry, entry.begin());
        auto *load = b.CreateLoad(ptr, gameMemory);
        load->setMetadata(LLVMContext::MD_invariant_load, MDNode::get(C, {}));
        base = load;
        for (Argument &a : old.args()) {
            Argument *to = f->getArg(a.getArgNo());
            to->takeName(&a);
            a.replaceAllUsesWith(a.getType()->isPointerTy() ? toHost(b, to) : to);
        }
        for (Instruction &i : entry) {
            if (&i == firstStep)
                break;
            added.insert(&i);
        }
        variableArguments = old.isVarArg() ? f->getArg(old.arg_size()) : nullptr;

        // The original steps only: the ones added on the way are right already, and moving the locals deletes a few.
        SmallVector<WeakVH> work;
        for (Instruction &i : instructions(*f))
            if (!added.count(&i))
                work.push_back(&i);
        for (Value *i : work)
            lowerConstants(*cast<Instruction>(i));
        lowerLocals(*f);
        if (WatchUnset)
            for (WeakVH &i : work)
                if (auto *load = i ? dyn_cast<LoadInst>(i) : nullptr)
                    watchRead(*load, old.getName());
        for (WeakVH &i : work)
            if (i)
                lowerInstruction(*cast<Instruction>(i));
        if (announced.count(old.getName())) {
            IRBuilder<> atStart(load);
            atStart.CreateCall(M.getOrInsertFunction("game_function_started", Type::getVoidTy(C), ptr),
                               atStart.CreateGlobalString(old.getName()));
        }
        if (given.count(old.getName())) {
            IRBuilder<> atStart(load);
            Value *given[] = {atStart.getInt32(0), atStart.getInt32(0)};
            for (unsigned n = 0; n < 2 && n < f->arg_size(); n++)
                if (f->getArg(n)->getType() == i32)
                    given[n] = f->getArg(n);
                else if (n == 0)
                    stop(old.getName() + " takes no address first");
            atStart.CreateCall(M.getOrInsertFunction("game_function_given", Type::getVoidTy(C), ptr, i32, i32),
                               {atStart.CreateGlobalString(old.getName()), given[0], given[1]});
        }
        base = nullptr;
    }

    // A value that is only copied on is watched where it is read next.
    void watchRead(LoadInst &load, StringRef function) {
        if (load.hasOneUse())
            if (auto *store = dyn_cast<StoreInst>(*load.user_begin()); store && store->getValueOperand() == &load)
                return;
        IRBuilder<> b(&load);
        unsigned line = load.getDebugLoc() ? load.getDebugLoc().getLine() : 0;
        std::string where = (M.getSourceFileName() + "\t" + Twine(line) + "\t" + function).str();
        b.CreateCall(M.getOrInsertFunction("game_read", Type::getVoidTy(C), ptr, i32, ptr),
                     {load.getPointerOperand(), b.getInt32(gameLayout.getTypeStoreSize(load.getType())), b.CreateGlobalString(where)});
    }

    // Every constant address a step uses becomes code just before it.
    void lowerConstants(Instruction &i) {
        for (Use &u : i.operands()) {
            auto *c = dyn_cast<Constant>(u.get());
            if (!c || isa<UndefValue>(c))
                continue;
            if (auto *call = dyn_cast<CallBase>(&i); call && call->isCallee(&u) && isa<Function>(c))
                continue;
            bool pointer = c->getType()->isPointerTy();
            if (!pointer && !holdsAddress(c))
                continue;
            Instruction *before = &i;
            if (auto *phi = dyn_cast<PHINode>(&i))
                before = phi->getIncomingBlock(u)->getTerminator();
            IRBuilder<> b(before);
            Value *address = addressValue(b, constantAddress(c));
            Value *made = pointer ? toHost(b, address) : b.CreateZExtOrTrunc(address, c->getType());
            // A block can reach this one twice; both entries must then hold the same value.
            if (auto *phi = dyn_cast<PHINode>(&i)) {
                BasicBlock *from = phi->getIncomingBlock(u);
                for (unsigned k = 0; k < phi->getNumIncomingValues(); k++)
                    if (phi->getIncomingBlock(k) == from)
                        phi->setIncomingValue(k, made);
            } else {
                u.set(made);
            }
        }
    }

    // Locals that clang could not keep in the processor (arrays, and any whose address is taken) live on a second stack
    // inside the game's memory. They need 4-byte addresses, and a wrong index can then only harm the game's memory, as on
    // the PS2, never this program's own.
    void lowerLocals(Function &f) {
        SmallVector<AllocaInst *> locals;
        for (Instruction &i : instructions(f))
            if (auto *a = dyn_cast<AllocaInst>(&i))
                locals.push_back(a);
        uint64_t frame = 0;
        SmallVector<std::pair<AllocaInst *, uint64_t>> moved;
        for (AllocaInst *a : locals) {
            if (!a->isStaticAlloca())
                stop("a local whose size is only known when it runs, in " + f.getName());
            uint64_t size = *a->getAllocationSize(gameLayout);
            frame = alignTo(frame, std::max(a->getAlign(), Align(16)));
            moved.push_back({a, frame});
            frame += size;
        }
        if (moved.empty())
            return;
        frame = alignTo(frame, 16);
        IRBuilder<> b(cast<Instruction>(base)->getNextNode());
        Value *stack = b.CreateThreadLocalAddress(gameStack);
        Value *before = b.CreateLoad(i32, stack);
        Value *now = b.CreateSub(before, b.getInt32(frame));
        b.CreateStore(now, stack);
        if (WatchUnset)
            b.CreateCall(M.getOrInsertFunction("game_locals_unset", Type::getVoidTy(C), i32, i32), {now, b.getInt32(frame)});
        for (auto &[a, offset] : moved) {
            for (User *user : make_early_inc_range(a->users()))
                if (isa<LifetimeIntrinsic>(user))
                    cast<Instruction>(user)->eraseFromParent();
            a->replaceAllUsesWith(toHost(b, b.CreateAdd(now, b.getInt32(offset))));
        }
        for (auto &[a, offset] : moved)   // only now: the new steps were added in front of the first of them
            a->eraseFromParent();
        for (BasicBlock &block : f)
            if (auto *back = dyn_cast<ReturnInst>(block.getTerminator()))
                IRBuilder<>(back).CreateStore(before, stack);
    }

    void replace(Instruction &old, Value *made) {
        if (!old.getType()->isVoidTy())
            old.replaceAllUsesWith(made);
        old.eraseFromParent();
    }

    void wrapAddresses(Instruction &i) {
        auto wrap = [&](unsigned k) {
            IRBuilder<> b(&i);
            i.setOperand(k, toHost(b, toGame(b, i.getOperand(k))));
        };
        if (isa<LoadInst>(i))
            wrap(LoadInst::getPointerOperandIndex());
        else if (isa<StoreInst>(i))
            wrap(StoreInst::getPointerOperandIndex());
        else if (isa<MemTransferInst>(i))
            wrap(0), wrap(1);
        else if (isa<MemSetInst>(i))
            wrap(0);
    }

    void lowerInstruction(Instruction &i) {
        IRBuilder<> b(&i);
        i.setMetadata(LLVMContext::MD_tbaa, nullptr);
        i.setMetadata(LLVMContext::MD_nonnull, nullptr);
        i.setMetadata(LLVMContext::MD_align, nullptr);
        i.setMetadata(LLVMContext::MD_dereferenceable, nullptr);
        i.setMetadata(LLVMContext::MD_dereferenceable_or_null, nullptr);
        if (WrapAddresses)
            wrapAddresses(i);
        switch (i.getOpcode()) {
        case Instruction::Load: {
            auto &load = cast<LoadInst>(i);
            loweredType(load.getType());
            if (load.getType()->isPointerTy()) {
                auto *made = b.CreateAlignedLoad(i32, load.getPointerOperand(), load.getAlign(), load.isVolatile());
                replace(i, toHost(b, made));
            }
            return;
        }
        case Instruction::Store: {
            auto &store = cast<StoreInst>(i);
            loweredType(store.getValueOperand()->getType());
            if (store.getValueOperand()->getType()->isPointerTy()) {
                b.CreateAlignedStore(toGame(b, store.getValueOperand()), store.getPointerOperand(), store.getAlign(),
                                     store.isVolatile());
                i.eraseFromParent();
            }
            return;
        }
        case Instruction::GetElementPtr: {
            // Worked out with the PS2's sizes, before the 64-bit ones could change a struct's step.
            Value *offset = emitGEPOffset(&b, gameLayout, &i, true);
            replace(i, b.CreateGEP(i8, cast<GetElementPtrInst>(i).getPointerOperand(), b.CreateSExt(offset, i64)));
            return;
        }
        case Instruction::PtrToInt:
        case Instruction::PtrToAddr:
            replace(i, b.CreateZExtOrTrunc(toGame(b, i.getOperand(0)), i.getType()));
            return;
        case Instruction::IntToPtr:
            replace(i, toHost(b, b.CreateZExtOrTrunc(i.getOperand(0), i32)));
            return;
        case Instruction::Call:
            lowerCall(cast<CallInst>(i));
            return;
        case Instruction::Ret:
            if (Value *v = cast<ReturnInst>(i).getReturnValue(); v && (v->getType()->isPointerTy() || isSmall(v->getType()))) {
                b.CreateRet(v->getType()->isPointerTy() ? toGame(b, v) : b.CreateIntCast(v, i32, answersWithSign.contains(i.getFunction())));
                i.eraseFromParent();
            }
            return;
        case Instruction::FAdd:
        case Instruction::FSub:
        case Instruction::FMul:
        case Instruction::FDiv:
            if (i.getType()->isDoubleTy())
                lowerWideFloat(cast<BinaryOperator>(i));
            else if (Floats != PlainFloats && i.getType()->isFloatTy())
                lowerFloat(cast<BinaryOperator>(i));
            return;
        case Instruction::SDiv:
        case Instruction::UDiv:
        case Instruction::SRem:
        case Instruction::URem:
            if (!isa<Constant>(i.getOperand(1)))
                lowerDivision(cast<BinaryOperator>(i));
            return;
        case Instruction::FPToSI:
            // For a number of 1 or 2 bytes the PS2 makes one of 4 and keeps its lower end; clang leaves open what comes out when it does not fit.
            if (i.getType()->getIntegerBitWidth() <= 32)
                replace(i, b.CreateTrunc(toWhole(b, i.getOperand(0)), i.getType()));
            return;
        case Instruction::FPToUI:
            if (i.getType()->getIntegerBitWidth() <= 32 && i.getOperand(0)->getType()->isFloatTy())
                replace(i, b.CreateTrunc(toUnsignedWhole(b, i.getOperand(0)), i.getType()));
            return;
        case Instruction::FPTrunc:
            if (i.getType()->isFloatTy() && i.getOperand(0)->getType()->isDoubleTy())
                replace(i, toSmallDecimal(b, i.getOperand(0)));
            return;
        case Instruction::ICmp:
        case Instruction::PHI:
        case Instruction::Select:
        case Instruction::Freeze:
            return;   // real pointers all count from the same start, so these work as they are
        case Instruction::AtomicRMW:
        case Instruction::AtomicCmpXchg:
        case Instruction::Invoke:
        case Instruction::CallBr:
        case Instruction::VAArg:
            stop("a step this tool does not know: " + text(i));
        default:
            for (Value *operand : i.operands())
                if (operand->getType()->isPointerTy())
                    stop("a step this tool does not know: " + text(i));
        }
    }

    // The PS2 has no infinity, no "not a number" and no tiny (denormal) numbers: the first two are the largest number, the
    // last are 0. Dividing by 0 gives the largest number.
    Value *inPs2Range(IRBuilder<> &b, Value *v) {
        Value *bits = b.CreateBitCast(v, i32);
        Value *exponent = b.CreateAnd(bits, 0x7F800000);
        Value *sign = b.CreateAnd(bits, 0x80000000);
        Value *large = b.CreateSelect(b.CreateICmpEQ(exponent, b.getInt32(0x7F800000)), b.CreateOr(sign, 0x7F7FFFFF), bits);
        return b.CreateBitCast(b.CreateSelect(b.CreateICmpEQ(exponent, b.getInt32(0)), sign, large), b.getFloatTy());
    }

    // Dividing whole numbers by 0 does not stop a PS2: it gives -1 (1 for a number below 0) and leaves the number itself as
    // the rest. An Intel chip would stop the program. The one other odd case, the smallest number by -1, gives itself, rest 0.
    void lowerDivision(BinaryOperator &op) {
        IRBuilder<> b(&op);
        Value *n = b.CreateFreeze(op.getOperand(0)), *d = b.CreateFreeze(op.getOperand(1));
        Type *t = op.getType();
        Constant *zero = ConstantInt::get(t, 0), *one = ConstantInt::get(t, 1), *all = Constant::getAllOnesValue(t);
        bool isSigned = op.getOpcode() == Instruction::SDiv || op.getOpcode() == Instruction::SRem;
        bool isRest = op.getOpcode() == Instruction::SRem || op.getOpcode() == Instruction::URem;
        Value *byZero = b.CreateICmpEQ(d, zero), *odd = byZero;
        if (isSigned) {
            Value *smallest = ConstantInt::get(t, APInt::getSignedMinValue(t->getIntegerBitWidth()));
            odd = b.CreateOr(byZero, b.CreateAnd(b.CreateICmpEQ(n, smallest), b.CreateICmpEQ(d, all)));
        }
        Value *safe = b.CreateSelect(odd, one, d);        // by 1: right for the smallest number, never a stop
        Value *made = b.CreateBinOp(op.getOpcode(), n, safe);
        Value *atZero = isRest ? n : isSigned ? b.CreateSelect(b.CreateICmpSLT(n, zero), one, all) : all;
        replace(op, b.CreateSelect(byZero, atZero, made));
    }

    // Out of range, the PS2 gives the largest (or smallest) whole number; C leaves the case open and PCs differ.
    Value *toWhole(IRBuilder<> &b, Value *v) {
        return b.CreateIntrinsic(Intrinsic::fptosi_sat, {i32, v->getType()}, {Floats == FullFloats && v->getType()->isFloatTy() ? inPs2Range(b, v) : v});
    }

    // The original compiler's steps: from 2^31 up, take 2^31 off, convert, and set the top bit. A number below 0 keeps its
    // sign bits.
    Value *toUnsignedWhole(IRBuilder<> &b, Value *v) {
        Value *half = ConstantFP::get(b.getFloatTy(), 2147483648.0);
        Value *high = b.CreateOr(toWhole(b, b.CreateFSub(v, half)), 0x80000000);
        return b.CreateSelect(b.CreateFCmpOGE(v, half), high, toWhole(b, v));
    }

    // One step nearer to 0, where `tooFar` says so.
    Value *steppedBack(IRBuilder<> &b, Value *v, Value *tooFar) {
        Type *bits = b.getIntNTy(v->getType()->getPrimitiveSizeInBits());
        return b.CreateBitCast(b.CreateSub(b.CreateBitCast(v, bits), b.CreateZExt(tooFar, bits)), v->getType());
    }

    // The PS2 has no steps for 8-byte decimals. The original calls helpers (dpadd, dpmul, dpdiv...), and __pack_d at their end cuts off what
    // does not fit; a PC takes the nearest. What a PC's sum left out is a number of its own: when that points back towards 0,
    // the sum went one step too far.
    void lowerWideFloat(BinaryOperator &op) {
        IRBuilder<> b(&op);
        Value *x = op.getOperand(0), *y = op.getOperand(1), *left;
        if (op.getOpcode() == Instruction::FSub)
            y = b.CreateFNeg(y);
        bool isSum = op.getOpcode() == Instruction::FAdd || op.getOpcode() == Instruction::FSub;
        Value *made = isSum ? b.CreateFAdd(x, y) : b.CreateBinOp(op.getOpcode(), x, y);
        if (isSum) {
            Value *ofY = b.CreateFSub(made, x);
            left = b.CreateFAdd(b.CreateFSub(x, b.CreateFSub(made, ofY)), b.CreateFSub(y, ofY));
        } else if (op.getOpcode() == Instruction::FMul) {
            left = b.CreateIntrinsic(Intrinsic::fma, {x->getType()}, {x, y, b.CreateFNeg(made)});
        } else {
            Value *rest = b.CreateIntrinsic(Intrinsic::fma, {x->getType()}, {b.CreateFNeg(made), y, x});
            left = b.CreateSelect(b.CreateFCmpOLT(y, ConstantFP::get(y->getType(), 0)), b.CreateFNeg(rest), rest);
        }
        // A number 2^64 times smaller or more is not noticed at all in the original's sum.
        if (isSum) {
            auto exponent = [&](Value *v) { return b.CreateAnd(b.CreateLShr(b.CreateBitCast(v, i64), 52), 0x7FF); };
            Value *apart = b.CreateSub(exponent(x), exponent(y));
            Value *near = b.CreateICmpULT(b.CreateAdd(apart, b.getInt64(63)), b.getInt64(127));
            left = b.CreateSelect(near, left, ConstantFP::get(x->getType(), 0));
        }
        Value *zero = ConstantFP::get(x->getType(), 0);
        Value *tooFar = b.CreateOr(b.CreateAnd(b.CreateFCmpOGT(made, zero), b.CreateFCmpOLT(left, zero)),
                                   b.CreateAnd(b.CreateFCmpOLT(made, zero), b.CreateFCmpOGT(left, zero)));
        replace(op, steppedBack(b, made, tooFar));
    }

    // The original's helper dptofp, with __pack_f at its end, cuts off what does not fit in 4 bytes as well.
    Value *toSmallDecimal(IRBuilder<> &b, Value *v) {
        Value *nearest = b.CreateFPTrunc(v, b.getFloatTy());
        Value *back = b.CreateFPExt(nearest, v->getType());
        Value *tooFar = b.CreateFCmpOGT(b.CreateUnaryIntrinsic(Intrinsic::fabs, back), b.CreateUnaryIntrinsic(Intrinsic::fabs, v));
        return steppedBack(b, nearest, tooFar);
    }

    static bool isZero(const Value *v) {
        auto *number = dyn_cast<ConstantFP>(v);
        return number && number->isZero();
    }

    void lowerFloat(BinaryOperator &op) {
        // Adding 0 cannot leave the range, but it does turn -0 and tiny numbers into 0. clang's last step would drop the sum
        // if the range checks below followed it.
        bool sum = op.getOpcode() == Instruction::FAdd || op.getOpcode() == Instruction::FSub;
        if (Floats == RangeFloats && sum && (isZero(op.getOperand(0)) || isZero(op.getOperand(1))))
            return;
        IRBuilder<> b(&op);
        Value *x = op.getOperand(0), *y = op.getOperand(1), *made;
        if (Floats == FullFloats) {
            x = inPs2Range(b, x);
            y = inPs2Range(b, y);
            made = inPs2Range(b, b.CreateBinOp(op.getOpcode(), x, y));
        } else {
            // Written so that each line is one machine step on both kinds of processor.
            Constant *most = ConstantFP::get(b.getFloatTy(), APFloat::getLargest(APFloat::IEEEsingle()));
            Constant *least = ConstantFP::get(b.getFloatTy(), APFloat::getLargest(APFloat::IEEEsingle(), true));
            made = b.CreateBinOp(op.getOpcode(), x, y);
            made = b.CreateSelect(b.CreateFCmpOLT(made, most), made, most);
            made = b.CreateSelect(b.CreateFCmpOGT(made, least), made, least);
        }
        if (op.getOpcode() == Instruction::FDiv) {
            Value *sign = b.CreateAnd(b.CreateXor(b.CreateBitCast(x, i32), b.CreateBitCast(y, i32)), 0x80000000);
            Value *largest = b.CreateBitCast(b.CreateOr(sign, 0x7F7FFFFF), b.getFloatTy());
            made = b.CreateSelect(b.CreateFCmpOEQ(y, ConstantFP::get(b.getFloatTy(), 0)), largest, made);
        }
        replace(op, made);
    }

    // ---- Calls ----------------------------------------------------------------------------------------------------------

    // Extra arguments (printf's) go into 8-byte places in the game's memory, as the 4-byte front end reads them back.
    Value *packExtra(IRBuilder<> &b, CallInst &call, Value *&stackBefore) {
        unsigned first = call.getFunctionType()->getNumParams();
        uint64_t size = 0;
        SmallVector<uint64_t> places;
        for (unsigned k = first; k < call.arg_size(); k++) {
            uint64_t bytes = gameLayout.getTypeAllocSize(call.getArgOperand(k)->getType());
            size = alignTo(size, bytes > 8 ? 16 : 8);
            places.push_back(size);
            size += alignTo(bytes, 8);
        }
        Value *stack = b.CreateThreadLocalAddress(gameStack);
        stackBefore = b.CreateLoad(i32, stack);
        Value *block = b.CreateSub(stackBefore, b.getInt32(alignTo(size, 16)));
        b.CreateStore(block, stack);
        for (unsigned k = first; k < call.arg_size(); k++) {
            Value *v = call.getArgOperand(k);
            if (v->getType()->isPointerTy())
                v = toGame(b, v);
            if (v->getType()->isIntegerTy() && v->getType()->getIntegerBitWidth() < 64)
                v = b.CreateSExt(v, i64);
            b.CreateAlignedStore(v, toHost(b, b.CreateAdd(block, b.getInt32(places[k - first]))), Align(8));
        }
        return block;
    }

    void lowerCall(CallInst &call) {
        IRBuilder<> b(&call);
        if (call.isInlineAsm())
            stop("PS2 machine instructions (asm) in " + call.getFunction()->getName());
        Function *callee = dyn_cast<Function>(call.getCalledOperand());
        if (callee && callee->isIntrinsic()) {
            lowerIntrinsic(cast<IntrinsicInst>(call));
            return;
        }
        FunctionType *type = call.getFunctionType();
        FunctionType *madeType = loweredType(type);
        SmallVector<Value *> arguments;
        for (unsigned k = 0; k < type->getNumParams(); k++) {
            Value *v = call.getArgOperand(k);
            arguments.push_back(v->getType()->isPointerTy() ? toGame(b, v) : v);
        }
        Value *stackBefore = nullptr;
        if (type->isVarArg())
            arguments.push_back(packExtra(b, call, stackBefore));

        Value *result;
        if (callee && (InsidePath.empty() || inside.count(callee->getName()))) {
            Function *made = lowered[callee].function;
            bool filled = isSmall(madeType->getReturnType()) && made->getReturnType()->isIntegerTy(32);
            result = plainCall(b, filled ? FunctionType::get(i32, madeType->params(), false) : madeType, made, arguments, call);
            if (filled)
                result = b.CreateTrunc(result, madeType->getReturnType());
        } else if (callee) {
            Value *address = addressValue(b, constantAddress(callee));
            // It may still be here: some of the game's functions are private to one file in our C and called from another. The
            // runtime knows those by their address.
            result = callByAddress(b, madeType, address, arguments, call);
        } else {
            Value *address = toGame(b, call.getCalledOperand());
            if (auto from = tableCalls.find(&call); from != tableCalls.end()) {
                Value *start = addressValue(b, constantAddress(from->second.table));
                address = b.CreateCall(fromTable, {address, from->second.place, start, b.getInt32(from->second.size)});
            }
            result = callByAddress(b, madeType, address, arguments, call);
        }
        b.SetInsertPoint(&call);
        if (stackBefore)
            b.CreateStore(stackBefore, b.CreateThreadLocalAddress(gameStack));
        if (type->getReturnType()->isPointerTy())
            result = toHost(b, result);
        replace(call, result);
    }

    Value *plainCall(IRBuilder<> &b, FunctionType *type, Value *target, ArrayRef<Value *> arguments, CallInst &old) {
        CallInst *made = b.CreateCall(type, target, arguments);
        made->setCallingConv(convention());
        made->setAttributes(loweredAttributes(old.getAttributes(), type, TheCall));
        made->setDebugLoc(old.getDebugLoc());
        return made;
    }

    // A function kept in the game's data is a PS2 address: the runtime finds the PC code for it. When it has none, the call
    // goes to the stand-in with the address, never to a random place.
    Value *callByAddress(IRBuilder<> &b, FunctionType *type, Value *address, ArrayRef<Value *> arguments, CallInst &old) {
        Value *code = b.CreateCall(codeAt, address);
        Value *found = b.CreateICmpNE(code, ConstantPointerNull::get(ptr));
        BasicBlock *start = old.getParent();
        BasicBlock *after = start->splitBasicBlock(&old, "called");
        BasicBlock *here = BasicBlock::Create(C, "call", start->getParent(), after);
        BasicBlock *outside = BasicBlock::Create(C, "stand_in", start->getParent(), after);
        start->getTerminator()->eraseFromParent();
        IRBuilder<>(start).CreateCondBr(found, here, outside);
        IRBuilder<> onHere(here), onOutside(outside);
        Value *a = plainCall(onHere, type, code, arguments, old);
        onHere.CreateBr(after);
        Value *s = standInCall(onOutside, type, address, arguments, old);
        onOutside.CreateBr(after);
        if (type->getReturnType()->isVoidTy())
            return a;
        PHINode *phi = IRBuilder<>(after, after->begin()).CreatePHI(type->getReturnType(), 2);
        phi->addIncoming(a, here);
        phi->addIncoming(s, outside);
        return phi;
    }

    // game_outside_call(address, kinds, arguments, result): each argument and the result has a 16-byte place.
    Value *standInCall(IRBuilder<> &b, FunctionType *type, Value *address, ArrayRef<Value *> arguments, CallInst &old) {
        std::string kinds(1, kindOf(old.getType()));
        for (unsigned k = 0; k < arguments.size(); k++)
            kinds += k < old.arg_size() && k < old.getFunctionType()->getNumParams() ? kindOf(old.getArgOperand(k)->getType())
                                                                                    : '.';
        Function *f = b.GetInsertBlock()->getParent();
        IRBuilder<> top(&f->getEntryBlock(), f->getEntryBlock().begin());
        Type *i128 = Type::getInt128Ty(C);
        auto *places = top.CreateAlloca(ArrayType::get(i128, arguments.size() + 1));
        places->setAlignment(Align(16));
        auto place = [&](unsigned k) { return b.CreateConstInBoundsGEP1_64(i128, places, k); };
        for (unsigned k = 0; k <= arguments.size(); k++)
            b.CreateAlignedStore(ConstantInt::get(i128, 0), place(k), Align(16));
        for (unsigned k = 0; k < arguments.size(); k++)
            b.CreateAlignedStore(arguments[k], place(k + 1), Align(16));
        b.CreateCall(outsideCall, {address, b.CreateGlobalString(kinds), place(1), place(0)});
        if (type->getReturnType()->isVoidTy())
            return nullptr;
        return b.CreateAlignedLoad(type->getReturnType(), place(0), Align(16));
    }

    void lowerIntrinsic(IntrinsicInst &call) {
        IRBuilder<> b(&call);
        switch (call.getIntrinsicID()) {
        case Intrinsic::vastart:
            b.CreateStore(variableArguments, call.getArgOperand(0));
            call.eraseFromParent();
            return;
        case Intrinsic::vacopy:
            b.CreateStore(b.CreateLoad(i32, call.getArgOperand(1)), call.getArgOperand(0));
            call.eraseFromParent();
            return;
        case Intrinsic::vaend:
        case Intrinsic::assume:
        case Intrinsic::experimental_noalias_scope_decl:
            call.eraseFromParent();
            return;
        case Intrinsic::memcpy:
        case Intrinsic::memmove:
        case Intrinsic::memset:
        case Intrinsic::lifetime_start:
        case Intrinsic::lifetime_end:
            return;
        default:
            for (Value *v : call.args())
                if (v->getType()->isPointerTy())
                    stop("an intrinsic this tool does not know: " + text(call));
        }
    }

    // ---- What the module tells the runtime (struct GameModule in runtime/game_memory.h) ---------------------------------

    void writeRegistration(ArrayRef<Function *> functions, ArrayRef<uint8_t> bytes, ArrayRef<Relocation> relocations) {
        IRBuilder<> b(C);
        auto constantArray = [&](Type *t, ArrayRef<Constant *> parts, const Twine &name) -> Constant * {
            if (parts.empty())
                return ConstantPointerNull::get(ptr);
            auto *type = ArrayType::get(t, parts.size());
            return new GlobalVariable(M, type, true, GlobalValue::PrivateLinkage, ConstantArray::get(type, parts), name);
        };
        auto string = [&](StringRef s) -> Constant * {
            Constant *c = ConstantDataArray::getString(C, s);
            return new GlobalVariable(M, c->getType(), true, GlobalValue::PrivateLinkage, c, "name");
        };
        StructType *functionType = StructType::get(C, {ptr, ptr, ptr, i32});
        SmallVector<Constant *> functionParts, relocationParts;
        for (Function *f : functions) {
            Lowered &l = lowered[f];
            if (l.function->isDeclaration())
                continue;
            functionParts.push_back(ConstantStruct::get(functionType, {string(f->getName()), string(l.signature), l.function,
                                                                       b.getInt32(addressOf(f->getName()).value_or(0))}));
        }
        StructType *relocationType = StructType::get(C, {ptr, i32});
        for (const Relocation &r : relocations)
            relocationParts.push_back(ConstantStruct::get(
                relocationType, {r.unknown ? (Constant *)unknownAddress(r.unknown) : (Constant *)ownBase, b.getInt32(r.at)}));
        Constant *data = ConstantPointerNull::get(ptr);
        if (!bytes.empty()) {
            Constant *c = ConstantDataArray::get(C, bytes);
            data = new GlobalVariable(M, c->getType(), true, GlobalValue::PrivateLinkage, c, "own_data");
        }
        StructType *moduleType = StructType::get(C, {ptr, ptr, ptr, ptr, ptr, ptr, i32, i32, i32});
        auto *record = new GlobalVariable(
            M, moduleType, false, GlobalValue::InternalLinkage,
            ConstantStruct::get(moduleType,
                                {ConstantPointerNull::get(ptr), string(ProgramName), ownBase, data,
                                 constantArray(relocationType, relocationParts, "relocations"),
                                 constantArray(functionType, functionParts, "functions"), b.getInt32(bytes.size()),
                                 b.getInt32(relocationParts.size()), b.getInt32(functionParts.size())}),
            "module_record");
        FunctionCallee add = M.getOrInsertFunction("game_add_module", Type::getVoidTy(C), ptr);
        Function *constructor =
            Function::Create(FunctionType::get(Type::getVoidTy(C), false), GlobalValue::InternalLinkage, "add_module", M);
        IRBuilder<> body(BasicBlock::Create(C, "", constructor));
        body.CreateCall(add, record);
        body.CreateRetVoid();
        appendToGlobalCtors(M, constructor, 65535);
    }

    void removeOldNames(ArrayRef<Function *> functions) {
        SmallVector<GlobalValue *> old(functions.begin(), functions.end());
        for (GlobalVariable &g : M.globals())
            if (g.getName().starts_with("llvm.used") || g.getName().starts_with("llvm.compiler.used"))
                old.push_back(&g);
            else if (ownOffsets.count(&g) || addressOf(g.getName()) || M.getNamedGlobal(("game_address_of_" + g.getName()).str()))
                old.push_back(&g);
        for (GlobalValue *g : old)
            if (auto *v = dyn_cast<GlobalVariable>(g))
                v->setInitializer(nullptr);
        for (GlobalValue *g : old) {
            g->removeDeadConstantUsers();
            if (!g->use_empty())
                stop("still used after the change: " + g->getName() + " by " + text(**g->user_begin()));
            g->eraseFromParent();
        }
        if (NamedMDNode *flags = M.getModuleFlagsMetadata())
            flags->eraseFromParent();
        if (NamedMDNode *errnoNames = M.getNamedMetadata("llvm.errno.tbaa"))
            errnoNames->eraseFromParent();
        for (Function &f : M)
            if (lowered.empty() || f.getName().starts_with("g_")) {
                f.setDSOLocal(f.hasLocalLinkage());
                f.addFnAttr("frame-pointer", "non-leaf");       // so that a stop can say who called whom
            }
    }
};

int main(int argc, char **argv) {
    cl::ParseCommandLineOptions(argc, argv);
    LLVMContext context;
    SMDiagnostic error;
    std::unique_ptr<Module> module = parseIRFile(InputPath, error, context);
    if (!module)
        stop(error.getMessage());
    if (module->getDataLayout().getPointerSize() != 4)
        stop("was not compiled for a machine with 4-byte pointers");
    Lowering(*module, DataLayout(target().computeDataLayout())).run();
    StripDebugInfo(*module);      // its lines are in the watch by now
    if (verifyModule(*module, &errs()))
        stop("the result is not a valid program (a fault in this tool)");
    std::error_code failure;
    raw_fd_ostream out(OutputPath, failure);
    if (failure)
        stop("cannot write " + OutputPath + ": " + failure.message());
    WriteBitcodeToFile(*module, out);
}
