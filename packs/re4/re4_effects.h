// Resident Evil 4 (PS2) effects for the RE4 pack: its effect sets played as RE4's effect system plays them, from the effect data
// of your own disc (tools/guest/re4_effects.py writes it into the RE4 pack's effects folder). The rules are the decomp's: est.cpp's
// EstSet, espgen10.cpp (a set's records put out as its clock reaches them), espgen00.cpp (an emitter), esp_sub.cpp (EspSeqSet,
// cEsp::CommonMove, ColorUpdate, AnmMove, ChannelSet, EspCommonTrans), the sprite types esp00/01/0b/0e/10/4a, and esp_efm.cpp with
// obj05.cpp (an effect model's parts bursting apart). No game's code here: it reads the pack's files and steps particles; the game
// tells it where its models' parts are, the floor and the camera, and draws what it gives.
//
// Units are RE4's: millimetres, y up, a turn in radians; a matrix is row-major 3x4 (column 3 the place), as the decomp's Mtx.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace re4::effects
{
using Vec3 = std::array<float, 3>;
using Mtx = std::array<std::array<float, 4>, 3>;

Mtx Identity();
// RE4's RotMatrix (math_sub.cpp): Rz * Ry * Rx of the turn
Mtx RotMatrix(const Vec3& turn);
Mtx Concat(const Mtx& a, const Mtx& b);
Vec3 Apply(const Mtx& m, const Vec3& v);       // m v + its place
Vec3 ApplySR(const Mtx& m, const Vec3& v);     // m v, turn and scale only

// One pattern of a texture: its picture (RGBA, rows top first); a texture's also as 256 palette entries (RGBA) and 8-bit indices
struct Picture
{
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
    std::vector<std::uint8_t> palette, indices;
};

// A texture (espTexRegist): its pictures, one a pattern, and its pattern animation (cAnm)
struct Texture
{
    int anmWidth = 0, anmHeight = 0, cx = 0, cy = 0;   // cAnm Width, Height, Cx, Cy (the sprite's anchor)
    int loop = 0;                  // cAnm Loop & 3: 0 the sprite ends, 1 again from the first, 2 the last held
    std::vector<std::uint8_t> times;   // each pattern's frames (cAnm Data_num 0: one each)
    std::vector<Picture> patterns;
};

// An effect model's mesh (esp_efm's models: rigid triangles on its bones, the vertices the bone's own)
struct Model
{
    struct Bone
    {
        int parent = -1;
        Vec3 rest{};
    };
    struct Corner
    {
        Vec3 place{};
        float u = 0, v = 0;
    };
    struct Triangle
    {
        int bone = 0, texture = 0;
        std::array<Corner, 3> corners;
    };
    std::vector<Bone> bones;
    std::vector<Picture> textures;
    std::vector<Triangle> triangles;
};

// A record of an effect set (cEspSeqTbl, 0x12C bytes)
struct Record
{
    int owner = 0;                 // the effects' owner it was loaded as (Library::Load): its Tex_id names that owner's texture or model
    std::uint8_t Id = 0, Tex_id = 0, Type = 0, Parent_no = 0, Parts_no = 0;
    std::uint16_t Set_time = 0;
    std::uint32_t Tool_flg = 0;
    Vec3 Pos{}, R_pos{}, Speed{}, R_speed{}, Speed_plus{}, R_speed_plus{}, Ang{}, R_ang{}, Ang_plus{}, R_ang_plus{};
    float D_speed = 0, Size_base_x = 0, Size_base_y = 0, R_size_base = 0, Size_plus = 0, D_size_plus = 0;
    std::array<std::uint8_t, 4> Col_start{};
    std::array<float, 4> Col_d{};
    std::uint16_t Col_max_cnt = 0, Col_start_cnt = 0, Pos_start_cnt = 0, Size_start_cnt = 0, Life_max = 0, Life_time = 0;
    std::uint8_t Ptn_no = 0, Release_time = 0, Blend_type = 0, Shimmer_type = 0, MaskTex_id = 0, Del_far = 0, Del_near = 0;
    std::int8_t Anm_rate = 0;
    std::uint16_t Anm_cnt = 0;
    std::array<std::uint8_t, 4> Work8{};
    std::array<std::int32_t, 3> Work32{};
    Vec3 Vec0{}, Vec1{}, Vec2{};
    std::array<std::uint8_t, 4> WorkSp8{};
    std::uint8_t Kind = 0, Espgen_id = 0, Espgen_flg = 0;
    std::array<std::int8_t, 4> Espgen_work8{}, Espgen_work8_2{};
    std::array<std::int16_t, 4> Espgen_work16{};
    std::array<std::uint8_t, 4> Espgen_work8_3{};
};

// An effect set (cEspSeqHead)
struct Set
{
    std::uint16_t flags = 0;
    std::uint8_t parts = 0;
    Vec3 pos{}, rot{};          // its default place and turn (degrees)
    std::vector<Record> records;
};

// The effects of one or more of the pack's files: sets, textures and models by owner and id. RE4 registers every pack's textures and
// models by id alone (espTexRegist, efmRegist refuse a taken one), but never has two packs with the same ids loaded at once (em10's
// and em25's share ids 54-64, 5-7); here several are, so each keeps its own: a record's texture or model is its owner's, else
// Core's (owner 0, the textures em10's sets borrow)
class Library
{
public:
    // Loads folder/NAME.eff, .tex and .efm as the effect owner `owner` (RE4's ESP_OWNER: EFF_EM10 16, EFF_CORE 0); false and a
    // reason in `error` when they can't be read
    bool Load(const std::filesystem::path& folder, const std::string& name, int owner, std::string& error);
    // Loads a model file of re4_effects.py's models_bytes alone (its models only); false and a reason when it can't be read
    bool LoadModels(const std::filesystem::path& file, std::string& error);
    const Set* FindSet(int owner, int id) const;
    // The key of owner `owner`'s texture or model `id` (its own, else Core's); -1 when neither has one
    int TextureKey(int owner, int id) const;
    int ModelKey(int owner, int id) const;
    // By key; a model loaded alone (LoadModels) is Core's: its key its id
    const Texture* FindTexture(int key) const;
    const Model* FindModel(int key) const;

private:
    bool ReadModels(const std::vector<std::uint8_t>& efm, const std::string& name, int owner, std::string& error);
    std::map<std::pair<int, int>, Set> sets_;
    std::map<int, Texture> textures_;
    std::map<int, Model> models_;
};

// What the game knows: where an owner's parts are (RE4's model: its parts' world matrices and its turn), the floor, the camera
class Host
{
public:
    virtual ~Host() = default;
    // false when the owner is gone (cModel::isAlive); its part's world matrix
    virtual bool Part(const void* owner, int part, Mtx& world) const = 0;
    virtual int PartCount(const void* owner) const = 0;
    virtual Vec3 OwnerTurn(const void* owner) const = 0;      // cModel::ang
    // the floor's height under a place (-100000 when there's none: getFloor_attr)
    virtual float Floor(const Vec3& place) const = 0;
    virtual Vec3 CameraEye() const = 0;
    virtual Vec3 CameraUp() const = 0;
    virtual Vec3 CameraTarget() const = 0;
};

// What to draw this step. A sprite and a strip carry where they were the step before too (the halfway picture's), a model's parts
// both matrices
struct SpriteDraw
{
    int texture = 0, pattern = 0;
    Vec3 place{}, before{};        // world
    float sizeX = 0, sizeY = 0, anchorX = -0.5f, anchorY = -0.5f, turnZ = 0;
    bool flipS = false, flipT = false;
    bool facing = true;            // a billboard turned about the view's z (else `turn` is the sprite's own world turn)
    Mtx turn = {};
    // the texture's colour and alpha multiplied by it, then clamped to 1 (cEsp::ChannelSet: GX's TEV modulate, its material colour
    // over 255, x4 for Tool_flg 0x80 or 0x40 on the colour and 0x20000 on the alpha: GXSetTevColorOp/AlphaOp's scale 2, GX_CS_SCALE_4)
    std::array<float, 4> modulate{};
    int blend = 0;                 // cEspSeqTbl Blend_type (0-5: esp_sub.cpp's bl table)
};

struct StripDraw
{
    int texture = 0, pattern = 0;
    std::vector<std::array<Vec3, 4>> quads;     // world corners, each segment's (v0 v1 v3 v2 as EspStrip_draw_poly)
    std::vector<std::array<float, 4>> uvs;      // each segment's s, t, s width, t width
    bool flipS = false, flipT = false;
    std::array<float, 4> modulate{};     // as a sprite's
    int blend = 0;
};

struct ModelDraw
{
    int model = 0;
    std::vector<Mtx> bones, before;   // each bone's world matrix now and the step before
    // the model's colour (obj05's pModelInfo->color: not established how the model's draw uses it) and its fade (invisible_factor,
    // 0 to 1)
    std::array<std::uint8_t, 3> colour{};
    float fade = 1.0f;
    int blend = 0;
};

struct Frame
{
    std::vector<SpriteDraw> sprites;
    std::vector<StripDraw> strips;
    std::vector<ModelDraw> models;
    // camera shake asked for this step (esp4a: QuakeExec's axis mask and power)
    struct Quake
    {
        int axes = 0;
        float power = 0;
    };
    std::vector<Quake> quakes;
};

struct Particle;
struct Emitter;
struct Sequence;
struct Burst;

class Player
{
public:
    explicit Player(const Library& library);
    ~Player();

    // EstSet: the owner's set `id` started on `model` (a game model, or null), at its part `part` (-1 the set's own), at `place`
    // (null the set's own) turned `turn` (radians; null the set's own); false when there's no such set
    bool Spawn(int owner, int id, const void* model, int part, const Vec3* place, const Vec3* turn);
    // One step of everything (RE4's EspMove, EspgenMove, the effect models' move), then what to draw
    void Step(const Host& host);
    const Frame& Drawn() const { return frame_; }
    // Everything stopped (a new room)
    void Clear();
    // Records whose type isn't played here yet, met since the start (id -> count): logged by the caller
    const std::map<int, int>& Unplayed() const { return unplayed_; }

private:
    friend struct Sequence;
    friend struct Emitter;
    bool Put(const Record& record, const void* model, const Mtx& matrix, std::uint32_t& seed, bool spread, float angle, const Vec3* offset,
             const Host& host, Particle** made);
    bool PutModel(const Record& record, const void* model, const Mtx& matrix, std::uint32_t& seed, const Host& host);
    void PutGenerator(const Set& set, std::size_t index, const void* model, int part, const Mtx& matrix, const Vec3& offset, const Vec3& turn,
                      bool passOffset);
    void Draw(const Host& host);

    const Library& library_;
    std::vector<std::unique_ptr<Sequence>> sequences_;
    std::vector<std::unique_ptr<Emitter>> emitters_;
    std::vector<std::unique_ptr<Particle>> particles_;
    std::vector<std::unique_ptr<Burst>> bursts_;
    std::vector<std::unique_ptr<Sequence>> newSequences_;
    std::map<int, int> unplayed_;
    Frame frame_;
    std::uint32_t rnd_ = 0x1234567;
    int Rnd();      // RE4's Rnd(): a byte
};
}
