// Biohazard Outbreak File 2 for Mac: the recompiled executable and its overlays on the PS2 runtime
#include "audio_cues.h"
#include "cheats.h"
#include "rules.h"
#include "comfort.h"
#include "file3.h"
#include "file3_ui.h"
#include "controls.h"
#include "first_person_aim.h"
#include "costumes.h"
#include "guest_weapons.h"
#include "intro.h"
#include "menu_pictures.h"
#include "menus.h"
#include "modern_camera.h"
#include "inventory_size.h"
#include "mods.h"
#include "hud.h"
#include "converted_movies.h"
#include "jukebox.h"
#include "native_settings.h"
#include "network.h"
#include "partner_ai.h"
#include "sixty_fps.h"
#include "narrator.h"
#include "sound_mix.h"
#include "pointer.h"
#include "text_map.h"
#include "ps2/runtime.h"
#include "tsnd.h"
#include "native_online.h"
#include "online_room.h"
#include "typing.h"
#include "widescreen.h"

#include "ps2/recomp.h"

#ifdef FILE3
#include "file3_registry.h"
#include "file3_rooms.h"
#endif

// The scene's first-hit segment query (src/first_person_aim.cpp), as recompiled
extern "C" void game_0054bab0(Ps2Cpu* c);

// netwk's software keyboard's step (src/typing.cpp), its body as recompiled
extern "C" void netwk_00552f10(Ps2Cpu* c);
extern "C" void netwk_soft_keyboard_step(Ps2Cpu* c)
{
    Typing::SoftKeyboardStep();
    netwk_00552f10(c);
}

// A key of the USB keyboard in the software keyboard: the Mac's keys type Latin characters, not romaji (src/typing.cpp)
extern "C" void netwk_0059fef0(Ps2Cpu* c);
extern "C" void netwk_00555080(Ps2Cpu* c);
extern "C" void netwk_00555660(Ps2Cpu* c);
extern "C" void netwk_00555350(Ps2Cpu* c);
extern "C" void netwk_00555480(Ps2Cpu* c);
extern "C" void netwk_00554ee0(Ps2Cpu* c);
extern "C" void netwk_005a25d0(Ps2Cpu* c);
extern "C" void netwk_005b6c80(Ps2Cpu* c);
extern "C" void netwk_00552e80(Ps2Cpu* c);
static const Typing::SoftKeyboard g_softKeyboard{-0x5DDC, 0x668, netwk_00555080, netwk_00555660,
                                                    {netwk_00555350, netwk_00555480, netwk_00554ee0, netwk_005a25d0},
                                                    netwk_005b6c80, netwk_00552e80};
extern "C" void netwk_usb_key(Ps2Cpu* c) { Typing::UsbKey(c, g_softKeyboard, netwk_0059fef0); }

// netwk's connection setup step: the configuration list skipped (src/network.cpp)
extern "C" void netwk_005bfd40(Ps2Cpu* c);
extern "C" void netwk_setup_step(Ps2Cpu* c) { Network::SetupStep(c, Network::File2Setup, netwk_005bfd40); }

// netwk's flow of screens: the console's questions answered (src/network.cpp)
extern "C" void netwk_005c99f0(Ps2Cpu* c);
extern "C" void netwk_flow_step(Ps2Cpu* c) { Network::FlowStep(c, Network::File2Flow, netwk_005c99f0); }

// netwk's KDDI browser step: stood in for while our own lobby is the target (src/network.cpp)
extern "C" void netwk_0058ba80(Ps2Cpu* c);
extern "C" void netwk_browser_step(Ps2Cpu* c) { Network::BrowserStep(c, netwk_0058ba80); }
extern "C" void netwk_005ca6c0(Ps2Cpu* c);
extern "C" void netwk_005719f0(Ps2Cpu* c);
extern "C" void netwk_0057e2f0(Ps2Cpu* c);
extern "C" void netwk_portal_step(Ps2Cpu* c)
{
    static const Network::Portal portal{netwk_005719f0, netwk_0057e2f0, -23460, 8200};
    Network::PortalStep(c, portal, netwk_005ca6c0);
}

// netwk's DNAS state machine: answered as passed while BH_LOBBY points the game at our own lobby (src/network.cpp)
extern "C" void netwk_00591670(Ps2Cpu* c);
extern "C" void netwk_dnas_step(Ps2Cpu* c) { Network::DnasStep(c, netwk_00591670); }

// The lobby's cursor engines: the cursors the game moves each frame kept for the pointer (src/menus_lobby.cpp)
extern "C" void netwk_005477b0(Ps2Cpu* c);
extern "C" void netwk_menu_cursor(Ps2Cpu* c) { Menus::LobbyCursor(c, Menus::LobbyEngine::Byte, netwk_005477b0); }
extern "C" void netwk_00547ad0(Ps2Cpu* c);
extern "C" void netwk_menu_cursor_held(Ps2Cpu* c) { Menus::LobbyCursor(c, Menus::LobbyEngine::Byte, netwk_00547ad0); }
extern "C" void netwk_00547d00(Ps2Cpu* c);
extern "C" void netwk_menu_cursor_held_fast(Ps2Cpu* c) { Menus::LobbyCursor(c, Menus::LobbyEngine::Byte, netwk_00547d00); }
extern "C" void netwk_00547940(Ps2Cpu* c);
extern "C" void netwk_menu_cursor_word(Ps2Cpu* c) { Menus::LobbyCursor(c, Menus::LobbyEngine::Half, netwk_00547940); }
extern "C" void netwk_00547f80(Ps2Cpu* c);
extern "C" void netwk_list_cursor(Ps2Cpu* c) { Menus::LobbyCursor(c, Menus::LobbyEngine::List, netwk_00547f80); }

// The partners' think and its perception, SINGLE.BIN's (src/partner_ai.cpp)
extern "C" void single_007e99d0(Ps2Cpu* c);
static void PartnerAiThink(Ps2Cpu* c) { PartnerAi::Think(c, PartnerAi::File2, single_007e99d0); }
// (then a partner told to Stay or Hold by its key: src/comfort_partners.cpp)
extern "C" void single_partner_think(Ps2Cpu* c) { Comfort::PartnerThink(c, PartnerAiThink); }
extern "C" void single_007e9ad0(Ps2Cpu* c);
extern "C" void single_partner_perceive(Ps2Cpu* c) { PartnerAi::Perceive(c, PartnerAi::File2, single_007e9ad0); }
extern "C" void single_007e3aa0(Ps2Cpu* c);
extern "C" void single_partner_pick_item(Ps2Cpu* c) { PartnerAi::PickItem(c, PartnerAi::File2, single_007e3aa0); }

// The menus' pictures shown a step sooner (src/menu_pictures.h). Each address is the decompilation's: start_dma_send, Sound_SendRequests,
// sceGsSyncV, mwPlySwitchToIdle, flPs2State's vcount and swapWait, gDiscLockOn
extern "C" void f_001ac140(Ps2Cpu* c);
extern "C" void f_00113098(Ps2Cpu* c);
extern "C" void f_0015f710(Ps2Cpu* c);
MOD_OVERRIDE(menu_wait_flip, MenuPictures::WaitFlip, f_001a8990)
MOD_OVERRIDE(menu_send, MenuPictures::Send, f_0018d2f0)
static const MenuPictures::Layout g_menuPictures = {.send = f_0018d2f0,
                                                    .soundStep = f_001ac140,
                                                    .waitBlank = f_00113098,
                                                    .waitBlankInMovie = f_0015f710,
                                                    .vblanksSinceFrame = 0x28FFCC,
                                                    .flipInterval = 0x28FFC4,
                                                    .movieOn = 0x24ACFC};

// 60 fps animation (src/sixty_fps.h): File 2's pieces of the frame and where its state is. Each function is File 1's twin by name in
// the decompilation's maps (flFlip, flPS2DmaWait, flmwFlip, start_dma_send, flPS2SystemTmpBuffFlush, flPS2DrawPreparation, the
// frame's draw phase and the skeleton walk), and each variable File 1's by the shared symbol files; the play task is the one
// `register_unique_render_callback_up_to_eight` registers in the in-game setup (src/SLPM_656.92/submain/own1.c)
extern "C" void f_001af3a0(Ps2Cpu* c);
extern "C" void f_001ba360(Ps2Cpu* c);
extern "C" void f_0018d4c0(Ps2Cpu* c);
extern "C" void f_0018dba0(Ps2Cpu* c);
extern "C" void f_001a05c0(Ps2Cpu* c);
extern "C" void f_001930f0(Ps2Cpu* c);
static const SixtyFps::Layout g_sixtyFps = {.drawTail = f_001ba360,
                                            .waitTransfer = f_0018d4c0,
                                            .waitFlip = menu_wait_flip,
                                            .kick = menu_send,
                                            .packetSwap = f_0018dba0,
                                            .drawEnvironment = f_001a05c0,
                                            .vblanksSinceFrame = 0x28FFCC,
                                            .flipInterval = 0x28FFC4,
                                            .flipWaiting = 0x28FFD0,
                                            .chainState = {0x290360, 0x29035C},
                                            .taskCount = 0x24AD3C,
                                            .tasks = 0x2AA890,
                                            .playTask = 0x344CB0,
                                            .sceneTask = 0x344C10,
                                            .statusTask = 0x6C8FA0,
                                            .objectCount = 0x475052,
                                            .objectMatrices = 0x475300,
                                            .cameraEye = 0x313548,
                                            .cameraTarget = 0x313554,
                                            .cameraFov = 0x313590,
                                            .cutChanged = 0x3B31D4};
extern "C" void sixty_draw_phase(Ps2Cpu* c) { SixtyFps::DrawPhase(c, f_001af3a0); }
extern "C" void sixty_skeleton_walk(Ps2Cpu* c) { SixtyFps::SkeletonWalk(c, f_001930f0); }

// The settings screen drawn by the game itself (src/native_settings.h): File 2's in-play options screen, taken over. File 2 keeps
// the same options record at 0x3137A0 (the offsets are File 1's), so the same rows serve; the helpers, the state and the two functions
// are File 2's twins of File 1's (found by name in the decomp's maps), its window's sprite list the one at 0x740160
static const NativeSettings::Layout g_nativeSettings = {.setRenderState = 0x196050, .setBlend = 0x1aea70, .solidBox = 0x1ab530,
                                                        .fontOrder = 0x1b5010, .fontPalette = 0x1b5040, .fontColour = 0x1b5050,
                                                        .fontSize = 0x1b4fd0, .fontCursor = 0x1b4ff0, .drawString = 0x1b5090,
                                                        .fontShadow = 0x1b5030, .fontList = 0x2ac540,
                                                        .menuState = 0x767250, .padRecord = 0x3135f0, .actionWord = 0x491360,
                                                        .leaveFlag = 0x491364, .leaveFirst = 0x6be350, .leaveSecond = 0x6bb0f0,
                                                        .soundMove = 0x1b7fd0, .soundChoose = 0x1b7fb0, .soundBack = 0x1b7fc0,
                                                        .frameEnd = 0x1ae6e0, .optionsRecord = 0x3137a0, .applyVibration = 0x1ba1c0,
                                                        .applySound = 0x1b7e60, .applyEffects = 0x1b7e90, .applyMusic = 0x1b7f10,
                                                        .applyScreen = 0x1af010, .releasePlayer = 0x63da40, .playerRecords = 0x47bd30,
                                                        .playerNumber = 0x4912bd, .quitFlagA = 0x491347, .quitFlagB = 0x491346,
                                                        .quitFlagC = 0x4912ca, .titleFlag = 0x313879, .sessionMode = 0x1afb40,
                                                        .drawSprites = 0x6c91a0, .windowList = 0x740160, .windowPieces = 25,
                                                        .drawEdges = 0x6c55e0, .taskCount = 0x24ad3c, .taskList = 0x2aa890, .statusTask = 0x6c8fa0};
// The main menu's options list (the demo overlay's: its state word 0x24B08C, the step's counter at +0x15C, the row count at +0x170,
// the title's sound function 0x1B8000 and the one called as it leaves 0x1BB9E0); its draw callback is silenced while ours is up
static const NativeSettings::TitleLayout g_nativeTitle = {.stateWord = 0x24b08c, .counter = 0x15c, .rowCount = 0x170,
                                                          .sound = 0x1b8000, .leaveSound = 0x1bb9e0};
// The main menu's NETWORK PLAY row (the title's step for it, run each frame while it is chosen): the Online screens first (src/native_online.h),
// then the row's own step; "back to the menu" is the title's own function
static const NativeOnline::Layout g_nativeOnline = {.game = Online::Game::File2, .cancel = 0x5433d0};
MOD_OVERRIDE(native_network_row, NativeOnline::NetworkRow, demo_00551060)
MOD_OVERRIDE(native_title_options_tick, NativeSettings::TitleTick, demo_0055c7d0)
MOD_OVERRIDE(native_difficulty_step, NativeSettings::DifficultyStep, demo_005577a0)
MOD_OVERRIDE(native_title_options_draw, NativeSettings::TitleDraw, demo_0055cb80)
MOD_OVERRIDE(native_options_tick, NativeSettings::Tick, game_006c9870)
MOD_OVERRIDE(native_options_draw, NativeSettings::Draw, game_006c8510)
// The character select's tick (0x553C30: a0 the title work, a1 the select work), then the costume picker drawn over its costume label
// (src/costumes.h). The select's work: its step byte, costume flags and counts; the title work's highlighted character and chosen
// costume; the title's sound function
MOD_OVERRIDE(select_step, Costumes::Step, demo_00553c30)
static const Costumes::Layout g_costumes = {.step = 0, .costumes = 0, .costumeCount = 0, .character = 0xC, .choice = 0xD, .sound = 0x1b8000};

// The scenario rules (src/rules_hooks.cpp), at File 2's functions matching File 1's
MOD_OVERRIDE(rules_enemy_set_up, Rules::EnemySetUp, game_006976a0)
MOD_OVERRIDE(rules_enemy_notices, Rules::EnemyNotices, game_00611720)
MOD_OVERRIDE(rules_item_spots, Rules::ItemSpots, game_00566110)
// The cameras and the cheats at File 2's functions matching File 1's (src/file1.cpp, docs/mods.md). The collection's and the
// scenario select's cheats aren't offered here (File 2's save data is laid out otherwise: src/cheats.cpp)
// The waiting room's window (its chat is drawn by this step, inside the lobby's 2D pass: src/hud.h): what OpenOutbreak draws on the waiting room is drawn after it
MOD_OVERRIDE(netwk_waiting_room_step, Hud::LobbyDraw, netwk_005b04e0)
extern "C" void f_0019f390(Ps2Cpu* c);
static void SixtyFrameEnd(Ps2Cpu* c) { SixtyFps::FrameEnd(c, f_0019f390); }
extern "C" void mods_frame_end(Ps2Cpu* c) { Mods::FrameEnd(c, SixtyFrameEnd); }
MOD_OVERRIDE(mods_pad_map, ModernCamera::PadMap, f_001b08b0)
MOD_OVERRIDE(game_walk_step, ModernCamera::WalkStep, game_00636040)
// The doors' motion played faster and the subtitles' box (src/comfort_door.cpp, comfort_subtitle.cpp)
MOD_OVERRIDE(comfort_door, Comfort::DoorStep, game_006434f0)
// The menus' fades at once, and file reads without the library's waits (src/comfort_fades.cpp, comfort_loading.cpp)
MOD_OVERRIDE(comfort_fade_step, Comfort::FadeStep, f_001bb740)
MOD_OVERRIDE(comfort_read_status, Comfort::ReadStatus, f_00129a08)
// (the status screen's pause: the room's script and the enemies' update left out while it is up, src/comfort_pause.cpp)
MOD_OVERRIDE(comfort_pause_script, Comfort::PauseWorkers, game_0066bd40)
MOD_OVERRIDE(comfort_pause_things, Comfort::PauseWorkers, game_006621d0)
MOD_OVERRIDE(comfort_pause_time, Comfort::PauseTime, game_005cf310)
MOD_OVERRIDE(comfort_subtitle, Comfort::SubtitleDraw, game_006bb7e0)
MOD_OVERRIDE(game_camera_fixed_cut, ModernCamera::CutHandler, game_00595410)
MOD_OVERRIDE(game_camera_rail_cut, ModernCamera::CutHandler, game_00595520)
MOD_OVERRIDE(game_camera_spline_cut, ModernCamera::CutHandler, game_005959c0)
MOD_OVERRIDE(game_camera_follow, ModernCamera::Follow, game_005aa6c0)
extern "C" void game_00557b30(Ps2Cpu* c);
static void CameraGunElevation(Ps2Cpu* c) { ModernCamera::GunElevation(c, game_00557b30); }
extern "C" void game_gun_elevation(Ps2Cpu* c) { FirstPersonAim::GunElevation(c, CameraGunElevation); }
MOD_OVERRIDE(cheat_single_play, Cheats::SinglePlay, f_001afb10)
MOD_OVERRIDE(cheat_ammo, Cheats::Ammo, game_00586500)
MOD_OVERRIDE(cheat_item_use, Cheats::ItemUse, game_005867a0)
MOD_OVERRIDE(cheat_gauge_over_time, Cheats::GaugeOverTime, game_0063b1f0)
MOD_OVERRIDE(cheat_gauge_bite, Cheats::GaugeBite, game_00633950)
// (an enemy's damage taken off: RE4's head rules, src/guest_weapons.cpp, then the one-hit cheat)
extern "C" void game_00615a40(Ps2Cpu* c);
static void CheatEnemyDamage(Ps2Cpu* c) { Cheats::EnemyDamage(c, game_00615a40); }
extern "C" void cheat_enemy_damage(Ps2Cpu* c) { GuestWeapons::EnemyDamage(c, CheatEnemyDamage); }
MOD_OVERRIDE(cheat_player_damage, Cheats::PlayerDamage, game_00634720)
MOD_OVERRIDE(cheat_death_check, Cheats::DeathCheck, game_00634350)
MOD_OVERRIDE(cheat_movement, Cheats::Movement, game_006318e0)
MOD_OVERRIDE(cheat_timers, Cheats::Timers, game_0066bc20)
MOD_OVERRIDE(cheat_collision, Cheats::Collision, game_00637630)

// The executable's text functions: where each string is drawn is kept for the pointer (src/text_map.h)
extern "C" void f_001b5090(Ps2Cpu* c);
extern "C" void f_001b7130(Ps2Cpu* c);
extern "C" void text_draw(Ps2Cpu* c) { TextMap::Draw(c, f_001b5090); }
extern "C" void text_draw_net(Ps2Cpu* c) { TextMap::Draw(c, f_001b7130); }

// The jukebox (src/jukebox.cpp): a stream's music request and the script op that plays music
MOD_OVERRIDE(jukebox_request, Jukebox::RequestStream, f_001b9800)
// Converted movies (src/converted_movies.cpp): CRI's player calls that queue and start a movie, and the game's own movie
// functions that show its pictures and end it
MOD_OVERRIDE(converted_movie_entry, ConvertedMovies::EntryAfs, f_001624c8)
MOD_OVERRIDE(converted_movie_start, ConvertedMovies::StartAfs, f_0015f1d0)
MOD_OVERRIDE(converted_movie_start_loop, ConvertedMovies::StartAfsLoop, f_00162588)
MOD_OVERRIDE(converted_movie_set_loop, ConvertedMovies::SetLoop, f_00162320)
MOD_OVERRIDE(converted_movie_start_list, ConvertedMovies::StartSeamless, f_00162290)
MOD_OVERRIDE(converted_movie_release, ConvertedMovies::ReleaseSeamless, f_00162468)
MOD_OVERRIDE(converted_movie_update, ConvertedMovies::Update, submain_0034d600)
MOD_OVERRIDE(converted_movie_destroy, ConvertedMovies::Destroy, submain_0034d560)
MOD_OVERRIDE(converted_movie_stop, ConvertedMovies::StopPlayback, submain_0034d520)
MOD_OVERRIDE(converted_movie_silence, ConvertedMovies::StopAndSilence, submain_0034da60)
extern "C" void f_00129ad8(Ps2Cpu* c);
extern "C" void submain_0034cb60(Ps2Cpu* c);
MOD_OVERRIDE(jukebox_script_music, Jukebox::ScriptMusic, game_0066eb00)

// The main loop's frame, then the menus' sounds the pointer owes them (src/pointer.h)
extern "C" void f_001ba1d0(Ps2Cpu* c);
extern "C" void game_frame(Ps2Cpu* c)
{
    f_001ba1d0(c);
    Pointer::Frame(c);
    AudioCues::Frame(c, PartnerAi::File2, 0);
}
// The 3D's projection: widescreen's aspect while the picture is (src/widescreen.cpp)
extern "C" void f_0018f4c0(Ps2Cpu* c);
extern "C" void widescreen_set_projection(Ps2Cpu* c) { Widescreen::SetProjection(c, f_0018f4c0); }

// Skip intro movies: the demo overlay's start-up sequences' START check (src/intro.cpp)
extern "C" void demo_0054f250(Ps2Cpu* c);
extern "C" void f_001bc2a0(Ps2Cpu* c);
// Resident Evil 4's weapons and items (src/guest_weapons.cpp), at File 2's functions matching File 1's (docs/mods.md): the
// characters' update and control step, the reload's pack slot, a weapon fired, the shots' frames, an item used, an attack's
// sweep, the item messages and icons, a model file's textures, and a hit's damage and critical roll (an RE4 weapon keeps the
// number of the Outbreak weapon it's made like: its own damage laid for its hits)
extern "C" void game_0063eaf0(Ps2Cpu* c);
static void GuestPlayersUpdate(Ps2Cpu* c) { GuestWeapons::CharactersUpdate(c, game_0063eaf0); }
// (and then, as the characters' update, left out while the status screen is up and the game is set to stop)
extern "C" void guest_characters_update(Ps2Cpu* c) { Comfort::PauseWorkers(c, GuestPlayersUpdate); }
MOD_OVERRIDE(guest_control_step, GuestWeapons::ControlStep, game_0063d780)
MOD_OVERRIDE(guest_reload_slot, GuestWeapons::ReloadSlot, game_00556ee0)
extern "C" void game_00551b60(Ps2Cpu* c);
static void WeaponsFire(Ps2Cpu* c) { GuestWeapons::Fire(c, game_00551b60); }
extern "C" void guest_fire(Ps2Cpu* c) { FirstPersonAim::Fire(c, WeaponsFire); }
MOD_OVERRIDE(guest_shot_frame, GuestWeapons::ShotFrame, game_00552320)
extern "C" void game_00586940(Ps2Cpu* c);
static void RulesHealOriginal(Ps2Cpu* c) { Rules::Heal(c, game_00586940); }
extern "C" void guest_heal(Ps2Cpu* c) { GuestWeapons::Heal(c, RulesHealOriginal); }
MOD_OVERRIDE(guest_sweep, GuestWeapons::Sweep, game_005acef0)
MOD_OVERRIDE(guest_message_pickup, GuestWeapons::MessageByKind, game_006bc4b0)
MOD_OVERRIDE(guest_message_kind, GuestWeapons::MessageByKind, game_006bc850)
MOD_OVERRIDE(guest_message_status, GuestWeapons::MessageByItem, game_006bd890)
MOD_OVERRIDE(guest_icon_setup, GuestWeapons::IconSetup, game_006b54d0)
MOD_OVERRIDE(guest_icon_address, GuestWeapons::IconAddress, game_006b68d0)
MOD_OVERRIDE(guest_file_read, GuestWeapons::FileRead, f_001a9b30)
MOD_OVERRIDE(guest_texture_unpack, GuestWeapons::TextureUnpack, f_001aee20)
MOD_OVERRIDE(guest_texture_take, GuestWeapons::TextureTake, f_001d3a30)
MOD_OVERRIDE(guest_damage_calc, GuestWeapons::DamageCalc, game_0057ce40)
MOD_OVERRIDE(guest_critical_roll, GuestWeapons::CriticalRoll, game_0063c390)
// The inventory size (src/inventory_size.h): the item room and adding, the extra slots, and the status screen's cells
INVENTORY_OVERRIDE(inventory_room, Room, Inventory::File2, game_005c65b0)
INVENTORY_OVERRIDE(inventory_add_item, AddItem, Inventory::File2, game_005c63c0)
INVENTORY_OVERRIDE(inventory_add_extra, AddExtraItem, Inventory::File2, game_005c6420)
INVENTORY_OVERRIDE(inventory_extra_room, ExtraRoom, Inventory::File2, game_005c6630)
INVENTORY_OVERRIDE(inventory_status_build, StatusBuild, Inventory::File2, game_006bd3c0)
INVENTORY_OVERRIDE(inventory_status_refresh, StatusPlayerArgument, Inventory::File2, game_006bdb50)
INVENTORY_OVERRIDE(inventory_status_input, StatusShownPlayer, Inventory::File2, game_006bf640)
INVENTORY_OVERRIDE(inventory_status_action, StatusShownPlayer, Inventory::File2, game_006c0520)
INVENTORY_OVERRIDE(inventory_status_layout, StatusAllPlayers, Inventory::File2, game_006b9b10)
INVENTORY_OVERRIDE(inventory_status_list, StatusShownPlayer, Inventory::File2, game_006c17d0)
INVENTORY_OVERRIDE(inventory_status_draw, StatusPlayerArgument, Inventory::File2, game_006c3ff0)

extern "C" void boot_sequence_step(Ps2Cpu* c) { Intro::SkipNotice(c, f_001bc2a0, Intro::StartUpFile2); }
extern "C" void intro_start_pressed(Ps2Cpu* c) { Intro::StartPressed(c, demo_0054f250, Intro::File2); }

int main(int argc, char** argv)
{
#ifdef FILE3
    // File 3: File 2's program (the engine) with File 1's scenarios in its disc's NETBIO00.DAT (src/file3.h)
    File3::Use({File3::kScenarios, std::size(File3::kScenarios), File3::kRooms, std::size(File3::kRooms)});
    Hud::Add(File3::SelectFrame);
    Hud::Add(File3::TitleFrame);
    Hud::Add(File3::RoomFrame);
    static Ps2GameInfo game = {"OpenOutbreak File 3", "SLPM_656.92", 1356096};
#else
    static Ps2GameInfo game = {"Biohazard Outbreak File 2", "SLPM_656.92", 1356096};
#endif
    // Its 3D masks red's lowest bit (FBMSK 1), which nothing reads back or shows: replays of File 1's bar, File 2's Training
    // Ground and its zoo drew every picture the same without it, 3 to 35 times faster (runtime.h's gsLooseFrameMasks)
    game.gsLooseFrameMasks = 1;
    // Its text is drawn a glyph at a time, each a region of its texture (REGION_CLAMP) blended over its shadow: each one a
    // shader blend on a copy of the frame, a command buffer of its own. GL's blending draws it with the text's edges a few
    // steps of 255 different (the replays of the character and partner selects: at most 4, on 3% of the pixels, all on the
    // text) and nothing else; the selects went from 7-22 frames a second to 30 (runtime.h's gsRoundedRegionBlends)
    game.gsRoundedRegionBlends = 1;
    // VIF1 and VU1 on a thread of their own (runtime.h's vu1Thread): its VIF1 codes have no interrupt bit, and VU1 was most of
    // the EE's time in its 3D
    game.vu1Thread = 1;
    // Drawn by Metal at 4x unless the player chooses otherwise (OpenGL where there's no Apple GPU): Metal makes the GS's rules
    // exactly, and its replay of the heaviest scene (the zoo with zombies) takes a quarter to two fifths of an M4's GPU at 4x, an
    // estimated half to two thirds of a base M1's (docs/PERFORMANCE.md); a 1280 x 960 window on a Retina screen shows 4x's
    // picture at nearly its own pixels
    game.gsRenderer = "metal";
    game.gsScale = 4;
    // The left stick moves her only past 0.41 of its push (--control's stick: still at 0.40, walking at 0.42, in File 1's bar and
    // File 2's zoo): the PC menus' Compensate game deadzone starts a gamepad's push there
    game.stickDeadzone = 0.42f;
    // The PC menus in the game's own menus' look (the runtime's ui/menutheme.h)
    game.menuTheme = "outbreak";
    // Widescreen (16:9) unless the player chooses the TV's 4:3: the 3D wider (src/widescreen.cpp), the 2D keeping its shape
    game.widescreen = PS2_WIDESCREEN_ON;
    BiohazardControls::Apply(game, BiohazardControls::File2);
    game.networkDns = Network::LobbyRedirected() ? "127.0.0.1" : Network::ObsrvDns;   // (with BH_LOBBY no name is looked up outside this machine)
    game.typing = Typing::Typing;
    Intro::AddSettings();
    SixtyFps::Use(g_sixtyFps);
    MenuPictures::Use(g_menuPictures);
    NativeSettings::Use(g_nativeSettings);
    SoundMix::Use();
    // Main memory beyond the PS2's 32 MB (runtime.h's extraRamMb), which the game itself never sees
    game.extraRamMb = ConvertedMovies::FrameMemoryMb;
    // Converted movies: the game's movie record, its debug frame number and "preparing" byte, and a megabyte of extra main
    // memory for the picture (the only extra memory File 2 has)
    static const ConvertedMovies::Layout movies = {"file2", 0x24AEB0, 0x24B054, 0x3137DF, 0x02000000, f_00129ad8,
                                                   submain_0034cb60, converted_movie_destroy, f_001624c8};
    ConvertedMovies::Use(movies);
    Narrator::Use();
    AudioCues::Use();
    NativeSettings::UseTitle(g_nativeTitle);
    NativeOnline::Use(g_nativeOnline);
    OnlineRoom::Use();
    static const Hud::Layout hud = {0x24aca0};
    Hud::Use(hud);
    static const Jukebox::Layout jukebox = {"file2", 0x3137a0, 0x1b9800, 0x24AD3C, 0x2AA890, 0x344CB0, 0x344C10, 0x6C8FA0};
    Jukebox::Use(jukebox);
    // The first-person aim: the game's list of attacks in progress and its scene's first-hit segment query
    static const FirstPersonAim::Layout aim = {0x24af58, game_0054bab0};
    FirstPersonAim::Use(aim);
    static const NativeSettings::SelectLayout select = {"BIN/1.DAT", 0x24b080, 8, 0x24b070, 0xe};
    NativeSettings::UseSelect(select);
    Comfort::Use(Comfort::File2);
    Costumes::Use(g_costumes);
    Costumes::AddSettings();
#ifdef FILE3
    File3::AddRules();
    File3::AddTitleSettings();
#endif
    Mods::Install(game, ModernCamera::File2, BiohazardControls::File2, Cheats::File2);
    GuestWeapons::Use(GuestWeapons::File2);
    Tsnd::Register();
    Network::RegisterLoadHigh();
    Network::RegisterUsbSearcher();
    Network::RegisterAveWrapper();
    return ps2_main(argc, argv, &game);
}
