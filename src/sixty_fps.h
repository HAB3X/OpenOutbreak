// 60 fps animation (the PC menus' Display tab, experimental, off by default): the game keeps its 30 steps a second, and before
// each step's picture a picture of its own is drawn, halfway: every skeleton's bones, the room's objects and the camera put
// halfway between where the last step left them and where this one did, drawn by the game's own draw phase, then put back.
// The game shows a picture each vertical blank instead of each second one; its logic, timers and AI run as they did.
//
// docs/research/sixty-fps.md has the evidence (the frame's order, the draw phase being apart from the logic and leaving nothing
// the logic reads, the measurements) and the known issues. Both games: each game's layout is in src/file1.cpp and src/file2.cpp.
#pragma once

#include "ps2/recomp.h"

#include <cstdint>

namespace SixtyFps
{
// Where one game keeps what this needs (docs/research/sixty-fps.md has each one's evidence)
struct Layout
{
    // The frame's end's pieces, as recompiled: the 2D drawn at the frame's end (text, the HUD's strips, fades), the wait for the
    // last picture's transfer, the wait for the flip, the transfer of the picture built, the next packet buffer made ready, and
    // the next picture's drawing environment (its clear) put first in it
    Ps2Function drawTail, waitTransfer, waitFlip, kick, packetSwap, drawEnvironment;
    uint32_t vblanksSinceFrame;   // u32: the vertical blanks counted since the frame's end
    uint32_t flipInterval;        // u32 x2: the blanks a picture is held for, less one: now, and from the next flip on
    uint32_t flipWaiting;         // u32: 1 while the frame's end waits for a flip not yet made
    uint32_t chainState[2];       // u32: words the frame's end sets after the drawing environment (to 0 and to -1)
    uint32_t taskCount, tasks;    // the draw phase's task list: its count (u32) and the task functions (u32 each)
    uint32_t playTask, sceneTask, statusTask; // the tasks of play, of a scene the game plays, of the status screen
    uint32_t objectCount, objectMatrices;     // the room's objects (u16) and their matrices (64 bytes each)
    // The camera the draw phase makes its view and projection from (the camera update is the draw phase's own): the eye and the
    // point looked at (3 f32 each), the field of view (f32), and the byte set in the step the fixed cut changed
    uint32_t cameraEye, cameraTarget, cameraFov, cutChanged;
};

// Whether the picture being made is play's or a scene's (not the status screen's, the menus' or a load's)
bool PlayShown();

// The game's layout, and the Display tab's row (before Mods::Install collects the rows)
void Use(const Layout& layout);

// The skeleton walk (a0 a node, a1 its parent's world matrix; `next` the rest of the chain): the node noted as walked this
// step, its world matrix final once the walk returns
void SkeletonWalk(Ps2Cpu* c, Ps2Function next);

// The frame's draw phase (the task list run after the logic; `next` the rest of the chain, the game's own last): with 60 fps on
// in play or a scene, run for the halfway picture, which is then shown, and run again for the step's own
void DrawPhase(Ps2Cpu* c, Ps2Function next);

// Whether the draw phase now running draws the halfway picture: something drawn into the scene from our own code within the
// draw phase is put halfway between its last step's place and this step's for it, as the skeletons are
bool DrawingHalfway();

// The frame's end (`next` the rest of the chain): after a halfway picture, the step's picture is shown when the game's own
// frame end would show it, the halfway one having been shown one blank before
void FrameEnd(Ps2Cpu* c, Ps2Function next);
}
