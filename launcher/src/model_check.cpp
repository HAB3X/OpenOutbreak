#include "model_check.h"

#include "disc_contents.h"

#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>

namespace {
// The game reads a bundle into its work memory and unpacks textures from here on (nbd_loading.c); a character has this many numbers for textures
constexpr qsizetype MostBytes = 0x180000;
constexpr int MostTextures = 8, Sections = 4;
constexpr qint64 MostShapeBytes = 0x40000;                 // room for one part's shapes (ConvertModelMeshAMO_WeightModel)
enum Kind : quint32 { PartList = 2, Mesh = 4, Strips = 5, Materials = 9, PartMaterials = 0x50000, StripMaterials = 0x60000, Corners = 0x70000, Normals = 0x80000,
                      TexturePlaces = 0xA0000, Colours = 0xB0000, Weights = 0xC0000, Settings = 0xF0000 };

quint32 number(QByteArrayView bytes, qsizetype at) { return at >= 0 && at + 4 <= bytes.size() ? qFromLittleEndian<quint32>(bytes.constData() + at) : 0; }

// A model is a tree of chunks: what it is, how many things or chunks are in it, and its size with this head
struct Chunk {
    quint32 kind = 0, count = 0;
    QByteArrayView data;
    bool isThere() const { return kind != 0; }
};
constexpr int Head = 12;

bool readChunk(QByteArrayView from, Chunk *chunk, qsizetype *size) {
    *size = number(from, 8);
    if (from.size() < Head || *size < Head || *size > from.size())
        return false;
    *chunk = {number(from, 0), number(from, 4), from.sliced(Head, *size - Head)};
    return true;
}

bool eachChild(const Chunk &parent, const std::function<bool(const Chunk &)> &isGood) {
    QByteArrayView left = parent.data;
    for (quint32 i = 0; i < parent.count; i++) {
        Chunk child;
        qsizetype size;
        if (!readChunk(left, &child, &size) || !isGood(child))
            return false;
        left = left.sliced(size);
    }
    return true;
}

Chunk childOf(const Chunk &parent, quint32 kind) {
    Chunk found;
    eachChild(parent, [&](const Chunk &child) {
        if (child.kind == kind && !found.isThere())
            found = child;
        return true;
    });
    return found;
}

// Places, directions and colours: a number that is none, or out of all bounds, has no place in a model
bool areNumbers(QByteArrayView data, quint64 count) {
    constexpr float Largest = 1e6f;
    for (quint64 i = 0; i < count; i++)
        if (const float value = qFromLittleEndian<float>(data.constData() + 4 * i); !(std::abs(value) < Largest))
            return false;
    return true;
}

bool isSoundMesh(const Chunk &mesh, quint32 materials, int bones) {
    if (!eachChild(mesh, [](const Chunk &) { return true; }))
        return false;
    const Chunk corners = childOf(mesh, Corners), strips = childOf(mesh, Strips), own = childOf(mesh, PartMaterials), ofStrips = childOf(mesh, StripMaterials);
    const quint64 count = corners.count;
    if (!corners.isThere() || !strips.isThere() || !ofStrips.isThere())
        return false;
    for (const auto &[kind, bytes] : {std::pair<quint32, int>{Corners, 12}, {Normals, 12}, {TexturePlaces, 8}, {Colours, 16}})
        if (const Chunk part = childOf(mesh, kind); part.isThere() && (part.count != count || quint64(part.data.size()) < count * bytes || !areNumbers(part.data, count * bytes / 4)))
            return false;
    if (const Chunk settings = childOf(mesh, Settings); settings.isThere() && settings.data.size() < 0x48)
        return false;
    quint64 shapes = 0, used = 0;
    const bool areStripsSound = eachChild(strips, [&](const Chunk &group) {
        qsizetype at = 0;
        for (quint32 i = 0; i < group.count; i++) {
            const qint64 length = number(group.data, at) & 0x7FFFFFFF;
            if (at + 4 + 4 * length > group.data.size())
                return false;
            for (qint64 k = 1; k <= length; k++)
                if (number(group.data, at + 4 * k) >= count)
                    return false;
            at += 4 + 4 * length;
            used += quint64(length);
        }
        shapes += group.count;
        return true;
    });
    if (!areStripsSound || !shapes || qint64(shapes * 3 + used) * 2 > MostShapeBytes || quint64(ofStrips.data.size()) < shapes * 4)
        return false;
    for (quint64 i = 0; i < shapes; i++)
        if (number(ofStrips.data, qsizetype(4 * i)) >= std::max(own.count, 1u))
            return false;
    if (own.data.size() < 4 * qsizetype(own.count))
        return false;
    for (quint32 i = 0; i < own.count; i++)
        if (number(own.data, 4 * i) >= std::max(materials, 1u))
            return false;
    if (const Chunk weights = childOf(mesh, Weights); weights.isThere()) {
        qsizetype at = 0;
        for (quint64 i = 0; i < count; i++) {
            const qint64 pulls = number(weights.data, at);
            if (at + 4 + 8 * pulls > weights.data.size())
                return false;
            for (qint64 k = 0; k < pulls; k++)
                if (number(weights.data, at + 4 + 8 * k) >= quint32(bones) || !areNumbers(weights.data.sliced(at + 8 + 8 * k, 4), 1))
                    return false;
            at += 4 + 8 * pulls;
        }
    }
    return true;
}
}

Bundle readBundle(const QByteArray &file) {
    Bundle bundle;
    bundle.isWhole = file.size() >= 16 * Sections;
    const quint32 listEnd = number(file, 4);
    for (int i = 0; i < Sections && 16u * i < listEnd && bundle.isWhole; i++) {
        const QByteArrayView mark = QByteArrayView(file).sliced(16 * i, 4);
        const qint64 start = number(file, 16 * i + 4), size = number(file, 16 * i + 8), count = number(file, 16 * i + 12);
        const bool isKnown = mark == QByteArrayView("TEX\0", 4) || mark == QByteArrayView("AMO\0", 4) || mark == QByteArrayView("AHI\0", 4);
        if (!isKnown)
            continue;
        if (start + size > file.size()) {
            bundle.isWhole = false;
        } else if (mark[0] == 'T') {
            qint64 at = start;
            for (qint64 k = 0; k < count && bundle.isWhole; k++) {
                const qint64 packed = number(file, at);
                bool hasEnd = false;
                const auto texture = at + 4 + packed <= start + size ? unpackGameFile(QByteArrayView(file).sliced(at + 4, packed), 4 << 20, &hasEnd) : std::nullopt;
                bundle.lacksEnd = bundle.lacksEnd || !hasEnd;
                bundle.isWhole = texture.has_value();
                if (texture)
                    bundle.textures << *texture;
                at += 4 + packed;
            }
        } else {
            (mark[1] == 'M' ? bundle.model : bundle.skeleton) = file.mid(start, size);
        }
    }
    return bundle;
}

QByteArray withEnds(const QByteArray &file) {
    QByteArray made = file, textures;
    for (const QByteArray &texture : readBundle(file).textures) {
        const QByteArray packed = packGameFile(texture);
        const quint32 size = qToLittleEndian(quint32(packed.size()));
        textures.append(reinterpret_cast<const char *>(&size), 4).append(packed);
    }
    made.append(QByteArray(-made.size() & 15, '\0'));
    for (int i = 0; i < Sections; i++)
        if (QByteArrayView(file).sliced(16 * i, 4) == QByteArrayView("TEX\0", 4)) {
            qToLittleEndian(quint32(made.size()), made.data() + 16 * i + 4);
            qToLittleEndian(quint32(textures.size()), made.data() + 16 * i + 8);
            return made.append(textures);
        }
    return file;
}

namespace {
struct Bone { qint32 number, parent, child, next; };

// The bones, in order. Nothing when the skeleton is damaged. One on the disc gives a wrong size of the whole, so only the bones themselves are asked.
std::optional<QList<Bone>> bonesOf(const QByteArray &skeleton) {
    constexpr quint32 MostBones = 255;
    const quint32 count = number(skeleton, 4);
    QByteArrayView left = QByteArrayView(skeleton).sliced(std::min<qsizetype>(Head, skeleton.size()));
    QList<Bone> bones;
    if (count < 2 || count > MostBones)
        return {};
    for (quint32 i = 0; i < count; i++) {
        Chunk chunk;
        qsizetype size;
        if (!readChunk(left, &chunk, &size) || (i > 0 && chunk.data.size() < 16))
            return {};
        if (i > 0)                                         // the first is a list and no bone
            bones << Bone{qint32(number(chunk.data, 0)), qint32(number(chunk.data, 4)), qint32(number(chunk.data, 8)), qint32(number(chunk.data, 12))};
        left = left.sliced(size);
    }
    for (qsizetype i = 0; i < bones.size(); i++)
        if (const Bone &bone = bones[i]; bone.number != i || bone.parent < -1 || bone.parent >= i || bone.child < -1 || bone.child >= bones.size() || bone.next < -1 || bone.next >= bones.size())
            return {};
    return bones;
}
}

bool fitsSkeleton(const QByteArray &skeleton, const QByteArray &onDisc) {
    constexpr qsizetype Everybodys = 36;                   // zombies have fewer, and no hands
    const auto own = bonesOf(skeleton), discs = bonesOf(onDisc);
    return own && discs && own->size() >= Everybodys && own->size() <= discs->size() &&
           std::equal(own->begin(), own->end(), discs->begin(), [](const Bone &a, const Bone &b) { return a.parent == b.parent; });
}

bool isSoundCharacter(const QByteArray &file) {
    const Bundle bundle = readBundle(file);
    const auto bones = bonesOf(bundle.skeleton);
    if (file.size() > MostBytes || !bundle.isWhole || bundle.lacksEnd || bundle.textures.isEmpty() || bundle.textures.size() > MostTextures || !bones)
        return false;
    for (const QByteArray &texture : bundle.textures) {
        QSet<quint64> sums;
        int count = 0;
        if (!texture.startsWith("TIM2") || !texturesIn(texture, &sums, &count) || count != 1 || sums.size() != 1)
            return false;
    }
    Chunk model;
    qsizetype size;
    if (!readChunk(bundle.model, &model, &size) || !eachChild(model, [](const Chunk &) { return true; }))
        return false;
    const Chunk parts = childOf(model, PartList);
    const quint32 materials = childOf(model, Materials).count;
    return parts.isThere() && eachChild(parts, [&](const Chunk &part) { return part.kind != Mesh || isSoundMesh(part, materials, int(bones->size())); });
}
