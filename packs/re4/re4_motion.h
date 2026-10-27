// Resident Evil 4 (PS2) motions, for the RE4 pack's actors: an FCV's key-framed curves and the pose they give a skeleton,
// the legs and arms bent by RE4's IK. The format and the rules are tools/guest/re4_motion.py's (its docstring has the evidence); this
// is the same reading, checked against it by tests/re4_motion_test.cpp. No game's code here: it reads bytes and makes
// matrices.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace re4
{
// A bone of a model's skeleton (re4_bin.read's): its parent (-1 none) and its rest offset from it (millimetres)
struct Bone
{
    int parent = -1;
    std::array<float, 3> rest{};
};

// A row-major 4x4 matrix: m[row][column], the place in column 3
using Mat4 = std::array<std::array<float, 4>, 4>;

// One axis's keys: between two keys the cubic Hermite curve through them, past the last the last value
struct Axis
{
    std::vector<std::uint16_t> frames;
    std::vector<float> values, ins, outs;
    float At(float frame) const;
};

// A joint of a motion: what it drives (bits: 2 turn, 4 place, 8 scale, 0x10/0x20 an IK chain's hip turn; 1 and 0x40
// nothing), its channel (6 and 7 the camera's; for an IK hip the bend axis), the part (bone) and its three axes
struct Joint
{
    std::uint8_t kind = 0, channel = 0, part = 0;
    std::array<Axis, 3> axes;
};

struct Motion
{
    std::uint16_t last = 0;  // the last frame
    std::vector<Joint> joints;

    // The FCV in `data`; false and a reason in `error` when it isn't one this reader knows
    bool Parse(std::span<const std::uint8_t> data, std::string& error);
};

// Each part's own turn (radians, Rz * Ry * Rx) and place (millimetres, where the motion places it) at a frame
struct Locals
{
    std::vector<std::array<float, 3>> turn, place;
    std::vector<bool> placed;
};

// The parts' locals at `frame`; mirrored (a mirrored motion, RE4's Mot_attr 0x40) when `flip` is given: each bone's partner
// on the other side (-1 itself)
void Sample(const Motion& motion, float frame, std::size_t count, Locals& out, std::span<const int> flip = {});
// The motion's root travel at `frame` (its null joints, kind 1 the place and 0x40 the turn: what RE4 moves its models by);
// false when it has none
bool RootTravel(const Motion& motion, float frame, std::array<float, 3>& place, std::array<float, 3>& turn);
// Each bone's world matrix (model space, millimetres) for the locals: the parts' turns and places, then the IK chains (as
// Pose)
void Solve(std::span<const Bone> bones, const Motion& motion, const Locals& locals, std::vector<Mat4>& world);

// Each bone's world matrix (model space, millimetres) at `frame`: the parts' turns and places from the motion (their rest
// offsets where it doesn't place them), then the IK chains bent so their end reaches the place its keys give it: legs
// (the ankle; for kind 0x20 the keys place the toe) and arms (kind 0xA0: the hand's end, the hand's twist shared back)
void Pose(std::span<const Bone> bones, const Motion& motion, float frame, std::vector<Mat4>& world);
}  // namespace re4
