// A model's motion as Resident Evil 4 plays it (its MOTION_INFO: game/motion.cpp's MotionSetCore, MotionMove,
// MotionSequenceCtrl, MotionGetSpeed and MotionHokan in the decomp, read for the rules; this is our own code): a motion stepped
// through its sequence a game frame at a time, the root travel it gives the model, and its pose, blended from the pose before
// it over the frames asked.
#pragma once

#include "re4_motion.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace re4
{
// A sequence key: the motion frame to show (10.6 fixed point), a sound (number + 1, 0 none), free bits the motion's owner
// reads (a grab's catch frame, a hit's frame, turning allowed...)
struct SequenceKey
{
    std::uint16_t frame = 0;
    std::uint8_t sound = 0, free = 0;
};

// A .seq: a key a game frame
struct Sequence
{
    std::uint8_t flag = 0;   // bit 0: played backwards (Mot_attr 0x1000)
    std::vector<SequenceKey> keys;
    bool Parse(std::span<const std::uint8_t> data, std::string& error);
};

using Vec3 = std::array<float, 3>;

// MotionSetCore's flags (Mot_attr)
enum MotionFlags : std::uint32_t
{
    MoveByRoot = 1,    // the root travel moves the model
    Backwards = 2,
    Loop = 4,
    Paused = 8,
    Mirrored = 0x40,
};

// What MotionMove's step reached (Mot_state)
enum MotionState : std::uint16_t
{
    Looped = 1,
    LoopedBack = 2,
    Ended = 4,
    EndedBack = 8,
};

class MotionPlayer
{
public:
    // MotionSetCore: `motion` from sequence key (or frame) `frame`, blended from the pose now over `blend` frames
    void Set(const Motion* motion, const Sequence* sequence, int blend, std::uint32_t flags, int frame);
    // MotionMove's motion step: the travel this frame (model space, millimetres, before the model's own turn) and the turn
    // about y, the pose at the key being shown, then the sequence moved on. Returns the state reached
    std::uint16_t Move(Vec3& travel, float& turnY);
    // Each bone's world matrix of the pose (model space, millimetres), blended
    void Pose(std::span<const Bone> bones, std::span<const int> flip, std::vector<Mat4>& world);

    const Motion* motion() const { return m_motion; }
    float speed = 1.0f;                 // Seq_speed: sequence keys a game frame
    SequenceKey key, keyOld, keyOld2;   // Seq, Seq_old (the key just shown), Seq_old2
    float sequenceFrame = 0;
    std::uint16_t state = 0;
    std::uint32_t flags = 0;
    float shownFrame = 0;               // the motion frame of the pose (Mot_frame)

private:
    float FrameOf(const SequenceKey& k) const { return static_cast<float>(k.frame >> 6) + static_cast<float>(k.frame & 0x3F) / 64.0f; }
    void SequenceStep();

    const Motion* m_motion = nullptr;
    const Sequence* m_sequence = nullptr;
    std::uint16_t m_keys = 0;           // Seq_frame_num
    Vec3 m_rootPlace{}, m_rootTurn{}, m_placeLoop{}, m_turnLoop{};
    int m_blendFrames = 0, m_blendLeft = 0;
    std::vector<Mat4> m_from;           // each bone's local matrix when the blend began
    std::vector<Mat4> m_local;          // each bone's local matrix as last posed
};
}  // namespace re4
