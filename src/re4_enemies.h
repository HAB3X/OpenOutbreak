// Resident Evil 4's enemies in Outbreak, played by RE4's own rules rather than Outbreak's: their skeletons posed by RE4's
// motions each frame (packs/re4/re4_motion.h) and their behaviour RE4's. Work in progress.
#pragma once

#include "ps2/recomp.h"

namespace Re4Enemies
{
// The game's skeleton walk of a model (a0 a node, a1 its parent's world matrix; `original` as recompiled): an RE4 enemy's
// nodes' local matrices written before its root is walked
void SkeletonWalk(Ps2Cpu* c, Ps2Function original);
}
