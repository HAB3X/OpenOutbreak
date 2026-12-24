// The Modern camera's driver: what holds the game's camera while the Modern or First person view is chosen in the PC menus'
// Camera tab, and the Modern camera itself (modern_camera.h). Written from the game's own camera code (docs/research/camera-decomp.md):
//
//  * The camera is the 0x70 byte block the game keeps at Layout::block (eye, target, field of view, near and far plane; the
//    decomp's `Camera`). Its apply function builds the projection and the view from it each time the frame is drawn, and the
//    walking code reads the eye and the target from it for the angle the stick is measured against.
//  * The game writes that block from the room's fixed cameras (RoomCam_SetFixed, _SetRail, _SetPath, once a frame from
//    RoomCam_Choose) and from the follow task that frames a door or an item's use. Each of those is overridden: the game's own
//    function runs (so the room's cut selection, lights and parts go on as the game has them) and then, while the view drives,
//    the camera it wants is written back over what the function wrote.
//  * Once a game frame, at the frame's end, the view's state moves on (look input, the aim, the walls) and the block is written.
#include "modern_camera.h"

#include "pc_input.h"

#include "modern_camera_config.h"
#include "first_person.h"
#include "modern_camera_game.h"
#include "modern_camera_rig.h"

#include "guest_memory.h"

#include "ps2/iop.h"
#include "ps2/recomp.h"
#include "ps2/runtime.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>

namespace ModernCamera
{
namespace
{
constexpr float VblankHz = 59.94f;
constexpr float MaxDt = 0.1f;
// The wheel's zoom range, times the framing's distance
constexpr float ZoomMin = 0.35f, ZoomMax = 1.8f, ZoomPerLine = 0.08f;
// Outbreak Studio asks for a picture from any viewpoint through a mailbox in main memory: magic, eye xyz, look xyz, field of view
constexpr uint32_t StudioMail = 0x01D60000;
constexpr uint32_t StudioMagic = 0x44555453; // "STUD"
// The pad's L3 and R3 in a mapped controller record (measured: held, they set these bits of its `cur`)
constexpr uint32_t PadL3 = 0x1000, PadR3 = 0x2000;
// A walking stick's magnitude at full push, and where the camera stick's number ranges end
constexpr float StickFull = 125.0f;
// How long after a L3 or R3 press the other may join it (the two together are the Alt view)
constexpr float ChordSeconds = 0.12f;
constexpr float MinEyeAboveFeet = 25.0f;
constexpr float MinBoom = 90.0f; // nearer than the characters' hide radius (80) she would vanish
// The game's walls for the camera: every kind of triangle that has the wall flag (the mask the game itself uses to find a wall
// in front of a character)
constexpr uint32_t WallMask = 0xFFFFFFFF;

enum class Mode
{
    Off,
    Modern,
    FirstPerson,
    Held, // a camera the native code or Outbreak Studio holds
};

struct Pose
{
    Vec3 eye, look;
    float fov = 0;
};

struct Held
{
    bool on = false;
    Pose pose;
};

const Layout* g_layout = nullptr;
const BiohazardControls::Layout* g_play = nullptr;
std::unique_ptr<Game> g_game;

Held g_held;
std::atomic<bool> g_mouseLook{false};
Mode g_mode = Mode::Off;

// What the Modern view remembers between frames
struct State
{
    bool have = false;
    float yaw = 0, pitch = 12;
    float side = 1, sideWanted = 1; // the shoulder: +1 as the Shoulder row says, -1 swapped; eased between
    float aim = 0;                  // how far the aim framing is in (0..1)
    float zoom = 1;
    bool alt = false;
    float recenterLeft = 0;         // seconds left of a swing behind her
    float boomFraction = 1;         // how much of the boom the walls leave, as the last frame found it
    float boomLength = 300;
    uint32_t prevFrames = 0;
    bool haveFrames = false;
    float now = 0;
    float dt = 1.0f / 30.0f; // the last game frame's length
    // The L3 and R3 chord
    float chordSince = -1;
    bool l3 = false, r3 = false, l3Seen = false, r3Seen = false;
    SideLag lag;
    Travel travel;
    BoomFollow boom;
    int cutForced = -1;
    Pose pose;      // the camera as the frame's end wrote it
    bool posed = false;
    uint8_t block[0x80] = {}; // the camera block as the frame's end left it
    bool blockKept = false;
    bool fpDriving = false;
};
State s;

// The inputs the pad's records and the mouse gave this frame
struct Input
{
    float mouseDx = 0, mouseDy = 0, wheel = 0;
    float stickX = 0, stickY = 0; // the camera stick, -1..1, +y up
    int stickMag = 0;
    bool menusOpen = false;
};
Input g_input;                   // filled over the frame: the pad's by the mapper, the mouse's at the frame's end
bool g_padSeen = false;

float F(uint32_t a)
{
    uint32_t w = rd32(a);
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}

bool HasTask(uint32_t task)
{
    uint32_t n = std::min<uint32_t>(rd32(g_play->taskCount), 8);
    for (uint32_t i = 0; i < n; i++)
    {
        if (rd32(g_play->taskList + 4 * i) == task)
        {
            return true;
        }
    }
    return false;
}

// Play: the game's loop without a cutscene over it (and File 1's game overlay in its play state, not its opening credits)
bool InPlay()
{
    if (!HasTask(g_play->gameTask) || HasTask(g_play->cutsceneTask))
    {
        return false;
    }
    return g_play->playState == 0 || rd8(g_play->playState) != g_play->openingState;
}

void CrosshairOff()
{
    Ps2Crosshair x{};
    ps2_set_crosshair(&x);
}

// The camera block as the game has it, kept and put back
void KeepBlock()
{
    const Layout& l = g_game->layout();
    for (uint32_t i = 0; i < l.blockSize; i += 4)
    {
        uint32_t w = rd32(l.block + i);
        std::memcpy(s.block + i, &w, 4);
    }
    s.blockKept = true;
}

void PutBlockBack()
{
    if (!s.blockKept)
    {
        return;
    }
    const Layout& l = g_game->layout();
    for (uint32_t i = 0; i < l.blockSize; i += 4)
    {
        uint32_t w;
        std::memcpy(&w, s.block + i, 4);
        wr32(l.block + i, w);
    }
}

void WritePose(const Pose& p)
{
    g_game->WriteCamera(p.eye, p.look);
    if (p.fov > 1.0f && p.fov < 170.0f)
    {
        g_game->SetFov(p.fov);
    }
}

// The room's own camera (cut) nearest an eye, so the room is drawn for what is seen from there
int NearestCut(Vec3 eye)
{
    int best = -1;
    float bestDistance = 1e30f;
    for (uint32_t i = 0; i < g_game->CutCount(); i++)
    {
        Vec3 e;
        if (g_game->CutEye(i, &e) && Length(e - eye) < bestDistance)
        {
            bestDistance = Length(e - eye);
            best = static_cast<int>(i);
        }
    }
    return best;
}

void ForceCutFor(const Config& c, Vec3 eye)
{
    if (!c.cutMatch)
    {
        if (s.cutForced >= 0)
        {
            g_game->ReleaseCut();
            s.cutForced = -1;
        }
        return;
    }
    int cut = NearestCut(eye);
    if (cut >= 0 && cut != s.cutForced)
    {
        g_game->ForceCut(static_cast<uint32_t>(cut));
        s.cutForced = cut;
    }
}

// How far along head -> eye the walls let the camera go (0..1): the game's own segment test along the boom and along four
// more lines moved a hand's width round it
void BoomProbes(Ps2Cpu* c, const Config& cfg, const Shot& shot, float* hits, int* count)
{
    *count = 0;
    Vec3 boom = shot.eye - shot.head;
    float length = Length(boom);
    if (length < 1.0f)
    {
        return;
    }
    Vec3 right = RightOf(s.yaw);
    constexpr float Spread = 22.0f;
    const Vec3 offsets[5] = {{}, right * Spread, right * -Spread, {0, Spread, 0}, {0, -Spread, 0}};
    const int n = cfg.wallProbes ? 5 : 1;
    for (int i = 0; i < n; i++)
    {
        Vec3 hit;
        Vec3 from = shot.head + offsets[i] * 0.0f, to = shot.eye + offsets[i];
        // (the rays start at the head, so a wall behind her doesn't count; the offsets only widen the far end)
        if (g_game->Cast(c, from, to, WallMask, &hit))
        {
            hits[(*count)++] = Length(hit - from) / Length(to - from);
        }
    }
}

// The camera's rigs for this frame: the main one and the aim one, as the settings and the Alt view give them
void Rigs(const Config& cfg, Rig* hip, Rig* aim)
{
    Presets(cfg, s.alt, hip, aim);
}

// The shot the state asks for, with the walls (when the casts are allowed: `c` null reuses the last frame's fraction)
Pose Compose(Ps2Cpu* c, const Config& cfg, bool cast)
{
    Rig hip, aim;
    Rigs(cfg, &hip, &aim);
    Rig rig = BlendRig(hip, aim, s.aim);
    if (cfg.lookAngleBoom > 0)
    {
        rig = BoomForPitch(rig, s.pitch, cfg.lookAngleBoom * (1.0f - s.aim));
    }
    rig.distance *= (s.aim > 0.5f ? 1.0f : s.zoom);
    Vec3 feet = g_game->PlayerPosition();
    Shot shot = ShotFor(feet, s.yaw, s.pitch, rig, s.side);
    if (cfg.crispStops > 0)
    {
        Vec3 lag = s.lag.Offset(feet, s.yaw, 1.0f / 30.0f, cfg.crispStops * (1.0f - s.aim));
        shot.eye = shot.eye + lag;
        shot.look = shot.look + lag;
    }
    Vec3 boom = shot.eye - shot.head;
    float length = std::max(Length(boom), 1.0f);
    if (cfg.camCollision && cast)
    {
        float hits[5];
        int n = 0;
        BoomProbes(c, cfg, shot, hits, &n);
        float wanted = ClearFraction(hits, n, length, cfg.camMargin, MinBoom);
        s.boomLength = s.boom.Update(wanted * length, 1.0f / 30.0f, cfg.camHold, cfg.camRecover);
        s.boomFraction = std::clamp(s.boomLength / length, MinBoom / length, 1.0f);
    }
    else if (!cfg.camCollision)
    {
        s.boomFraction = 1.0f;
    }
    shot.eye = shot.head + boom * s.boomFraction;
    // (never below her feet: a view looking up from behind her would put the eye under the floor)
    shot.eye.y = std::max(shot.eye.y, feet.y + MinEyeAboveFeet);
    // (the look point follows the eye: the view's direction is kept)
    Vec3 forward = LookDirection(s.yaw, s.pitch + rig.pitchTrim);
    shot.look = shot.eye + forward * 1000.0f + Vec3{0, -rig.lookDrop, 0};
    Pose p;
    p.eye = shot.eye;
    p.look = shot.look;
    p.fov = rig.fovDeg;
    return p;
}

// The camera stick and the mouse turn the view; the walking turns it too when it is to stay behind her
void LookInput(const Config& cfg, float dt)
{
    const Input& in = g_input;
    float pdir = cfg.invertPitch ? -1.0f : 1.0f;
    float aimScale = Lerp(1.0f, cfg.aimSensitivity, s.aim);
    float msens = cfg.mouseSensitivity * aimScale;
    // Mouse right turns the view clockwise seen from above, which is a smaller heading; mouse down looks down
    s.yaw = AngleWrap(s.yaw - in.mouseDx * msens);
    s.pitch += in.mouseDy * msens * pdir;
    float sspeed = cfg.stickSpeed * aimScale * dt;
    s.yaw = AngleWrap(s.yaw - in.stickX * sspeed);
    s.pitch -= in.stickY * sspeed * pdir;
    s.pitch = std::clamp(s.pitch, cfg.pitchMin, cfg.pitchMax);
    if (std::fabs(in.stickX) > 0 || std::fabs(in.stickY) > 0 || in.mouseDx != 0 || in.mouseDy != 0)
    {
        s.recenterLeft = 0;
    }
}

// Behind her: the view's yaw eased toward the way she travels, or swung to her heading by the Recenter control
void FollowAndRecenter(const Config& cfg, float dt, bool lookedThisFrame)
{
    float her = g_game->PlayerHeading();
    if (s.recenterLeft > 0)
    {
        float step = std::fabs(AngleDelta(s.yaw, her)) / std::max(s.recenterLeft, dt) * dt;
        s.yaw = AngleWrap(s.yaw + std::clamp(AngleDelta(s.yaw, her), -step, step));
        s.recenterLeft -= dt;
        return;
    }
    float heading = 0;
    bool moving = s.travel.Update(g_game->PlayerPosition(), dt, cfg.followHold, &heading);
    if (cfg.keepBehind && moving && !lookedThisFrame && s.aim < 0.2f)
    {
        float d = AngleDelta(s.yaw, heading);
        // (walking toward the camera, or sideways past a right angle, doesn't swing the view round)
        if (std::fabs(d) < 100.0f)
        {
            s.yaw = AngleWrap(s.yaw + d * Share(cfg.followStrength, dt));
        }
    }
}

// The aim: the framing moves toward the aim one while she aims; the game's own lock on an enemy turns the view onto it
void AimFrame(const Config& cfg, float dt, bool lookedThisFrame)
{
    bool aiming = cfg.modernAim && g_game->PlayerAiming();
    float to = aiming ? 1.0f : 0.0f;
    float speed = aiming ? cfg.aimBlendIn : cfg.aimBlendOut;
    s.aim = Approach(s.aim, to, dt / std::max(speed, 0.02f));
    Vec3 target;
    if (aiming && cfg.lockOnEnemy && !lookedThisFrame && g_game->AimTarget(&target))
    {
        Vec3 from = g_game->PlayerPosition() + Vec3{0, 130, 0};
        Vec3 d = target - from;
        float flat = std::sqrt(d.x * d.x + d.z * d.z);
        float yaw = std::atan2(d.x, d.z) * RadToDeg, pitch = std::atan2(-d.y, std::max(flat, 1.0f)) * RadToDeg;
        float k = Share(0.2f, dt);
        s.yaw = AngleWrap(s.yaw + AngleDelta(s.yaw, yaw) * k);
        s.pitch += (std::clamp(pitch, cfg.pitchMin, cfg.pitchMax) - s.pitch) * k;
    }
}

// The three camera controls: R3 swaps the shoulder, L3 swings the view behind her, both at once switch the Alt view
void Chords(float dt)
{
    if (s.chordSince >= 0)
    {
        s.chordSince += dt;
        if (s.chordSince >= ChordSeconds)
        {
            if (s.l3Seen && s.r3Seen)
            {
                s.alt = !s.alt;
                Ps2::Log("camera: Alt view %s", s.alt ? "on" : "off");
            }
            else if (s.l3Seen)
            {
                s.recenterLeft = 0.25f;
                Ps2::Log("camera: recenter");
            }
            else if (s.r3Seen)
            {
                s.sideWanted = -s.sideWanted;
                Ps2::Log("camera: shoulder swapped");
            }
            s.chordSince = -1;
            s.l3Seen = s.r3Seen = false;
        }
    }
}

void MouseAndWheel(float* dx, float* dy, float* wheel)
{
    *dx = *dy = *wheel = 0;
    float x = 0, y = 0;
    if (ps2_take_mouse_motion(&x, &y))
    {
        *dx = x;
        *dy = y;
    }
    float w = 0;
    // (with "Wheel changes weapon" on, the wheel is the weapons': src/pc_input.h takes it, and the camera's distance is its row's)
    if (!PcInput::WheelChangesWeapon() && ps2_take_mouse_wheel(&w))
    {
        *wheel = w;
    }
}

Pose HeldPose()
{
    if (rd32(StudioMail) == StudioMagic)
    {
        Pose p;
        p.eye = {F(StudioMail + 4), F(StudioMail + 8), F(StudioMail + 12)};
        p.look = {F(StudioMail + 16), F(StudioMail + 20), F(StudioMail + 24)};
        p.fov = F(StudioMail + 28);
        return p;
    }
    return g_held.pose;
}

void HandBack(bool restoreCamera)
{
    if (s.cutForced >= 0)
    {
        g_game->ReleaseCut();
        s.cutForced = -1;
    }
    g_game->RestoreArtwork();
    g_game->RestoreNearHide();
    g_game->RestoreEntityLight();
    CrosshairOff();
    g_mouseLook = false;
    if (g_mode == Mode::FirstPerson)
    {
        FirstPerson::HandBack(*g_game, restoreCamera);
    }
    else if (restoreCamera)
    {
        g_game->RestoreCutCamera();
    }
    s.have = false;
    s.posed = false;
    s.blockKept = false;
    s.lag.Reset();
    s.travel.Reset();
    s.boom.Reset();
    g_mode = Mode::Off;
}

// The mode this frame asks for
Mode WantedMode(const Config& cfg)
{
    if (rd32(StudioMail) == StudioMagic || g_held.on)
    {
        return Mode::Held;
    }
    if (cfg.view == View::Classic)
    {
        return Mode::Off;
    }
    // Network play keeps the game's own camera for everyone
    if (rd8(g_game->layout().playMode) != 0)
    {
        return Mode::Off;
    }
    if (!InPlay() || !g_game->PlayerLive())
    {
        return Mode::Off;
    }
    return cfg.view == View::FirstPerson ? Mode::FirstPerson : Mode::Modern;
}

void ModernFrame(Ps2Cpu* c, const Config& cfg, float dt, bool lookedThisFrame)
{
    if (!s.have)
    {
        // Behind her to start with
        s.yaw = g_game->PlayerHeading();
        s.pitch = 12;
        s.side = s.sideWanted = 1;
        s.aim = 0;
        s.zoom = 1;
        s.have = true;
        s.lag.Reset();
        s.travel.Reset();
        s.boom.Reset();
        s.boomFraction = 1;
    }
    s.side = Approach(s.side, s.sideWanted, dt / std::max(cfg.shoulderSwapTime, 0.02f) * 2.0f);
    if (g_input.wheel != 0 && s.aim < 0.5f)
    {
        s.zoom = std::clamp(s.zoom - g_input.wheel * ZoomPerLine, ZoomMin, ZoomMax);
    }
    LookInput(cfg, dt);
    AimFrame(cfg, dt, lookedThisFrame);
    FollowAndRecenter(cfg, dt, lookedThisFrame);
    Chords(dt);

    s.pose = Compose(c, cfg, true);
    s.posed = true;
    WritePose(s.pose);
    g_game->SetNearHideScale(cfg.drawDistance);
    if (cfg.charLight)
    {
        g_game->SetEntityLight(cfg.charLightRgb);
    }
    else
    {
        g_game->RestoreEntityLight();
    }
    g_game->ArtworkOptions(cfg.cutMatch, cfg.cutMatchMaxCuts, cfg.showHiddenObjects);
    g_game->KeepArtwork();
    ForceCutFor(cfg, s.pose.eye);

    Ps2Crosshair x{};
    x.visible = cfg.crosshair && s.aim > 0.05f;
    x.style = cfg.crosshairStyle;
    x.size = cfg.crosshairSize;
    x.gap = cfg.crosshairGap;
    x.thickness = cfg.crosshairThickness;
    x.rgb = cfg.crosshairRgb;
    x.opacity = std::clamp(s.aim, 0.0f, 1.0f);
    ps2_set_crosshair(&x);
    KeepBlock();
}

void FirstPersonFrame(const Config& cfg)
{
    FirstPerson::Look look;
    if (!g_input.menusOpen)
    {
        float msens = cfg.mouseSensitivity * 0.4f, pdir = cfg.invertPitch ? -1.0f : 1.0f;
        look.stickX = g_input.stickX;
        look.stickY = g_input.stickY * pdir;
        look.mouseYawDegrees = g_input.mouseDx * msens;
        look.mousePitchDegrees = -g_input.mouseDy * msens * pdir;
    }
    // False while it waits (no skeleton yet, or the game took the camera for a scene): the game's camera meanwhile
    s.fpDriving = FirstPerson::Frame(*g_game, look);
    if (s.fpDriving)
    {
        KeepBlock();
    }
    else
    {
        s.blockKept = false;
    }
}

void HeldFrame(const Config& cfg)
{
    Pose p = HeldPose();
    WritePose(p);
    g_game->KeepArtwork();
    ForceCutFor(cfg, p.eye);
    s.pose = p;
    s.posed = true;
    KeepBlock();
}
}

void Use(const Layout& layout, const BiohazardControls::Layout& play)
{
    g_layout = &layout;
    g_play = &play;
    g_game = std::make_unique<Game>(layout);
}

void Frame(Ps2Cpu* c)
{
    if (g_game == nullptr)
    {
        return;
    }
    uint32_t frames = rd32(g_game->layout().frames);
    if (!s.haveFrames)
    {
        s.haveFrames = true;
        s.prevFrames = frames;
        return;
    }
    float dt = std::clamp(static_cast<float>(frames - s.prevFrames) / VblankHz, 0.0f, MaxDt);
    s.prevFrames = frames;
    s.now += dt;
    s.dt = dt;
    if (dt <= 0)
    {
        return; // the same game frame
    }

    const Config cfg = ReadConfig();
    Mode wanted = WantedMode(cfg);
    float mdx = 0, mdy = 0, wheel = 0;
    MouseAndWheel(&mdx, &mdy, &wheel);
    g_input.mouseDx = mdx;
    g_input.mouseDy = mdy;
    g_input.wheel = wheel;
    g_input.menusOpen = ps2_menus_open() != 0;
    if (g_input.menusOpen)
    {
        g_input.mouseDx = g_input.mouseDy = g_input.wheel = 0;
    }

    if (wanted != g_mode)
    {
        Ps2::Log("camera: mode %d -> %d", static_cast<int>(g_mode), static_cast<int>(wanted));
        if (g_mode != Mode::Off)
        {
            HandBack(wanted == Mode::Off && g_mode != Mode::FirstPerson);
        }
        g_mode = wanted;
    }
    if (g_mode == Mode::Off)
    {
        g_padSeen = false;
        return;
    }
    g_mouseLook = g_mode == Mode::Modern || (g_mode == Mode::FirstPerson && s.fpDriving);
    bool looked = g_input.mouseDx != 0 || g_input.mouseDy != 0 || std::fabs(g_input.stickX) > 0.1f || std::fabs(g_input.stickY) > 0.1f;
    switch (g_mode)
    {
    case Mode::Modern:
        ModernFrame(c, cfg, dt, looked);
        break;
    case Mode::FirstPerson:
        FirstPersonFrame(cfg);
        break;
    case Mode::Held:
        HeldFrame(cfg);
        break;
    case Mode::Off:
        break;
    }
    g_padSeen = false;
}

void Hold(const float (&eye)[3], const float (&look)[3], float fov)
{
    g_held.on = true;
    g_held.pose = {{eye[0], eye[1], eye[2]}, {look[0], look[1], look[2]}, fov};
}

void Release() { g_held.on = false; }

namespace
{
// After a game function that wrote the camera block: what the view wants is written back over it
void CameraWritten(Ps2Cpu* c)
{
    if (g_mode == Mode::Modern && s.have)
    {
        const Config cfg = ReadConfig();
        // Her place now; the walls' answer is the frame's
        s.pose = Compose(c, cfg, false);
        WritePose(s.pose);
        g_game->ArtworkOptions(cfg.cutMatch, cfg.cutMatchMaxCuts, cfg.showHiddenObjects);
        g_game->KeepArtwork();
        KeepBlock();
    }
    else if ((g_mode == Mode::FirstPerson && s.fpDriving) || g_mode == Mode::Held)
    {
        PutBlockBack();
    }
}
}

void CutHandler(Ps2Cpu* c, Ps2Function original)
{
    original(c);
    CameraWritten(c);
}

void Follow(Ps2Cpu* c, Ps2Function original)
{
    original(c);
    if (g_mode != Mode::Off)
    {
        const Config cfg = ReadConfig();
        if (cfg.doorHold)
        {
            CameraWritten(c);
        }
    }
}


// She turns to the way the stick points from the view (the game's own walking turns her slowly, a few degrees a frame, and steps
// back when the stick points behind her), or to where the view looks while she aims: her heading is moved toward it before the game's
// step reads it, so the step sees her already facing the way she goes
static void TurnToView()
{
    const Config cfg = ReadConfig();
    const Layout& l = g_game->layout();
    const uint32_t record = g_game->PlayerRecord();
    const bool aiming = cfg.modernAim && g_game->PlayerAiming();
    if (g_game->PlayerBusy() || (!aiming && rd8(record + l.field.Action) > 1))
    {
        return;
    }
    const float here = g_game->PlayerHeading();
    float want = here;
    float speed = cfg.turnSpeed;
    if (aiming)
    {
        want = s.yaw;
        speed = 720.0f;
        // The game roots her while she aims; the stick walks her in the view's frame instead, slowly. The game resolves her against
        // the room's walls after this (its own collision step)
        const uint32_t ctrl = record + l.field.Actions;
        const int mag = static_cast<int16_t>(rd16(ctrl + 0x20));
        if (mag >= WalkStickMin)
        {
            const float angle = static_cast<int16_t>(rd16(ctrl + 0x22)) * (360.0f / 65536.0f);
            const float direction = (s.yaw + angle) * DegToRad;
            const float step = cfg.aimStrafeSpeed * s.dt * std::min(mag / StickFull, 1.0f);
            Vec3 p = g_game->PlayerPosition();
            p.x += std::sin(direction) * step;
            p.z += std::cos(direction) * step;
            g_game->SetPlayerPosition(p);
        }
    }
    else if (cfg.turnToCamera != TurnMode::Off)
    {
        const uint32_t ctrl = record + l.field.Actions;
        const int mag = static_cast<int16_t>(rd16(ctrl + 0x20));
        const float angle = static_cast<int16_t>(rd16(ctrl + 0x22)) * (360.0f / 65536.0f);
        if (mag >= WalkStickMin)
        {
            want = AngleWrap(s.yaw + angle);
        }
        else if (cfg.turnToCamera == TurnMode::Always)
        {
            want = s.yaw;
        }
        else
        {
            return;
        }
    }
    else
    {
        return;
    }
    const float step = speed * s.dt;
    g_game->SetPlayerHeading(AngleWrap(here + std::clamp(AngleDelta(here, want), -step, step)));
}

// The walking step (Player_SetStickButtons): for her, the view's yaw is what the stick is measured against (the block's eye and
// target); the "keep the old direction since the cut" the game sets when its fixed camera changes is not wanted, as this camera
// does not cut
void WalkStep(Ps2Cpu* c, Ps2Function original)
{
    constexpr uint32_t CutChangedAt = 4;
    const bool driving = g_mode == Mode::Modern || (g_mode == Mode::FirstPerson && s.fpDriving);
    if (!driving || c->r[4].uw[0] != g_game->PlayerRecord())
    {
        // With the game's own fixed cameras, she can be made to face the mouse pointer while she aims (src/pc_input.h)
        if (g_mode == Mode::Off && c->r[4].uw[0] == g_game->PlayerRecord())
        {
            PcInput::TurnToPointer(*g_game);
        }
        original(c);
        return;
    }
    const Layout& l = g_game->layout();
    const uint32_t changed = l.cuts + CutChangedAt;
    const uint8_t saved = rd8(changed);
    wr8(changed, 0);
    wr8(g_game->PlayerRecord() + l.field.Actions + ActWalkHold, 0);
    if (g_mode == Mode::Modern && s.have)
    {
        TurnToView();
    }
    original(c);
    wr8(changed, saved);
}

// The button mapper, for her record: the camera stick and L3 and R3 are the camera's, not the game's
void PadMap(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t record = c->r[4].uw[0];
    original(c);
    if (g_mode == Mode::Off || g_game == nullptr || record != g_game->PlayerRecord())
    {
        return;
    }
    const Layout& l = g_game->layout();
    const uint32_t ctrl = record + l.field.Actions;
    // The camera stick (the controller's right one): taken, the game sees it centred
    constexpr uint32_t StickMag = 0x28, StickAngle = 0x2A, StickX = 0x2C, StickY = 0x2E;
    int mag = static_cast<int16_t>(rd16(ctrl + StickMag));
    g_input.stickMag = mag;
    g_input.stickX = std::clamp(static_cast<int16_t>(rd16(ctrl + StickX)) / StickFull, -1.0f, 1.0f);
    g_input.stickY = std::clamp(-static_cast<int16_t>(rd16(ctrl + StickY)) / StickFull, -1.0f, 1.0f);
    if (g_mode == Mode::Modern || (g_mode == Mode::FirstPerson && s.fpDriving))
    {
        wr16(ctrl + StickMag, 0);
        wr16(ctrl + StickAngle, 0xC000);
        wr16(ctrl + StickX, 0);
        wr16(ctrl + StickY, 0);
    }
    // L3 and R3: the camera's own while the Modern camera drives, hidden from the game (R3 is an ad-lib there)
    uint32_t cur = rd32(ctrl + 8);
    bool l3 = (cur & PadL3) != 0, r3 = (cur & PadR3) != 0;
    if (g_mode == Mode::Modern)
    {
        if ((l3 && !s.l3) || (r3 && !s.r3))
        {
            if (s.chordSince < 0)
            {
                s.chordSince = 0;
            }
            s.l3Seen |= l3;
            s.r3Seen |= r3;
        }
        s.l3 = l3;
        s.r3 = r3;
        uint32_t hide = PadL3 | PadR3;
        wr32(ctrl + 8, cur & ~hide);
        wr32(ctrl + 0, rd32(ctrl + 0) & ~hide);
        wr32(ctrl + 4, rd32(ctrl + 4) & ~hide);
    }
    if (g_mode == Mode::FirstPerson && s.fpDriving)
    {
        FirstPerson::PadMap(*g_game);
    }
}

// The gun's elevation (update_local_actor_resource_pose_pitch_candidate, a0 a record): her branch eases the elevation toward
// the stick's up and down; with free aim it is the view's pitch instead
void GunElevation(Ps2Cpu* c, Ps2Function original)
{
    const uint32_t record = c->r[4].uw[0];
    if (g_mode != Mode::Modern || !s.have || record != g_game->PlayerRecord() || !ReadConfig().freeAim)
    {
        original(c);
        return;
    }
    // Looking down is a positive pitch and aiming up a positive elevation
    g_game->SetGunElevation(-s.pitch);
}

int MouseStick(uint32_t pressed, int (*game)(uint32_t))
{
    if (g_mouseLook)
    {
        return PS2_MOUSE_LOOK;
    }
    return game != nullptr ? game(pressed) : 0;
}
}
