// Biohazard Outbreak for Mac: the recompiled executable and its overlays on the PS2 runtime
#include "audio_cues.h"
#include "cheats.h"
#include "rules.h"
#include "comfort.h"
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
#include "network.h"
#include "partner_ai.h"
#include "pointer.h"
#include "re4_objects.h"
#include "re4_effects_game.h"
#include "re4_enemies.h"
#include "restroom_mirrors.h"
#include "leon.h"
#include "original.h"
#include "hud.h"
#include "converted_movies.h"
#include "jukebox.h"
#include "native_settings.h"
#include "sixty_fps.h"
#include "narrator.h"
#include "sound_mix.h"
#include "text_map.h"
#include "transplant.h"
#include "ps2/runtime.h"
#include "tsnd.h"
#include "native_online.h"
#include "online_room.h"
#include "typing.h"
#include "widescreen.h"

#include "ps2/recomp.h"

// The scene's first-hit segment query (src/first_person_aim.cpp), as recompiled
extern "C" void game_0054d420(Ps2Cpu* c);

// netwk's software keyboard's step (src/typing.cpp), its body as recompiled
extern "C" void netwk_00553820(Ps2Cpu* c);
extern "C" void netwk_soft_keyboard_step(Ps2Cpu* c)
{
    Typing::SoftKeyboardStep();
    netwk_00553820(c);
}

// A key of the USB keyboard in the software keyboard: the Mac's keys type Latin characters, not romaji (src/typing.cpp)
extern "C" void netwk_005a51c0(Ps2Cpu* c);
extern "C" void netwk_00555860(Ps2Cpu* c);
extern "C" void netwk_00555e50(Ps2Cpu* c);
extern "C" void netwk_00555b40(Ps2Cpu* c);
extern "C" void netwk_00555c70(Ps2Cpu* c);
extern "C" void netwk_005556c0(Ps2Cpu* c);
extern "C" void netwk_005a75b0(Ps2Cpu* c);
extern "C" void netwk_005be590(Ps2Cpu* c);
extern "C" void netwk_00553790(Ps2Cpu* c);
static const Typing::SoftKeyboard g_softKeyboard{-0x5C20, 0x664, netwk_00555860, netwk_00555e50,
                                                    {netwk_00555b40, netwk_00555c70, netwk_005556c0, netwk_005a75b0},
                                                    netwk_005be590, netwk_00553790};
extern "C" void netwk_usb_key(Ps2Cpu* c) { Typing::UsbKey(c, g_softKeyboard, netwk_005a51c0); }

// netwk's connection setup step: the configuration list skipped (src/network.cpp)
extern "C" void netwk_005c88c0(Ps2Cpu* c);
extern "C" void netwk_setup_step(Ps2Cpu* c) { Network::SetupStep(c, Network::File1Setup, netwk_005c88c0); }

// netwk's flow of screens: the console's questions answered (src/network.cpp)
extern "C" void netwk_00596d90(Ps2Cpu* c);
extern "C" void netwk_flow_step(Ps2Cpu* c) { Network::FlowStep(c, Network::File1Flow, netwk_00596d90); }

// netwk's KDDI browser steps: stood in for while our own lobby is the target (src/network.cpp)
extern "C" void netwk_0058b3d0(Ps2Cpu* c);
extern "C" void netwk_browser_step(Ps2Cpu* c) { Network::BrowserStep(c, netwk_0058b3d0); }
extern "C" void netwk_005985b0(Ps2Cpu* c);
extern "C" void netwk_00570950(Ps2Cpu* c);
extern "C" void netwk_0057ce00(Ps2Cpu* c);
extern "C" void netwk_portal_step(Ps2Cpu* c)
{
    static const Network::Portal portal{netwk_00570950, netwk_0057ce00, -23472, 8300};
    Network::PortalStep(c, portal, netwk_005985b0);
}

// netwk's chat log's line writer: a line is dropped, with a log line, while the chat ring's index is not a line number (containment; src/network.cpp)
extern "C" void netwk_005a81d0(Ps2Cpu* c);

extern "C" void netwk_chat_line(Ps2Cpu* c) { Network::ChatLineStep(c, 0x3065F4, netwk_005a81d0); }

// netwk's DNAS state machine: answered as passed while BH_LOBBY points the game at our own lobby (src/network.cpp)
extern "C" void netwk_00593740(Ps2Cpu* c);
extern "C" void netwk_dnas_step(Ps2Cpu* c) { Network::DnasStep(c, netwk_00593740); }

// The lobby's cursor engines: the cursors the game moves each frame kept for the pointer (src/menus_lobby.cpp)
extern "C" void netwk_005432f0(Ps2Cpu* c);
extern "C" void netwk_menu_cursor(Ps2Cpu* c) { Menus::LobbyCursor(c, Menus::LobbyEngine::Byte, netwk_005432f0); }
extern "C" void netwk_00543610(Ps2Cpu* c);
extern "C" void netwk_menu_cursor_held(Ps2Cpu* c) { Menus::LobbyCursor(c, Menus::LobbyEngine::Byte, netwk_00543610); }
extern "C" void netwk_00543840(Ps2Cpu* c);
extern "C" void netwk_menu_cursor_held_fast(Ps2Cpu* c) { Menus::LobbyCursor(c, Menus::LobbyEngine::Byte, netwk_00543840); }
extern "C" void netwk_00543480(Ps2Cpu* c);
extern "C" void netwk_menu_cursor_word(Ps2Cpu* c) { Menus::LobbyCursor(c, Menus::LobbyEngine::Half, netwk_00543480); }
extern "C" void netwk_00543ac0(Ps2Cpu* c);
extern "C" void netwk_list_cursor(Ps2Cpu* c) { Menus::LobbyCursor(c, Menus::LobbyEngine::List, netwk_00543ac0); }

// The partners' think and its perception, SINGLE.BIN's (src/partner_ai.cpp)
extern "C" void single_00822440(Ps2Cpu* c);
static void PartnerAiThink(Ps2Cpu* c) { PartnerAi::Think(c, PartnerAi::File1, single_00822440); }
// (then a partner told to Stay or Hold by its key: src/comfort_partners.cpp)
extern "C" void single_partner_think(Ps2Cpu* c) { Comfort::PartnerThink(c, PartnerAiThink); }
extern "C" void single_00822520(Ps2Cpu* c);
extern "C" void single_partner_perceive(Ps2Cpu* c) { PartnerAi::Perceive(c, PartnerAi::File1, single_00822520); }
extern "C" void single_00833250(Ps2Cpu* c);
extern "C" void single_partner_pick_item(Ps2Cpu* c) { PartnerAi::PickItem(c, PartnerAi::File1, single_00833250); }

// The executable's text functions: where each string is drawn is kept for the pointer (src/text_map.h)
extern "C" void f_001b43c0(Ps2Cpu* c);
extern "C" void f_001b5fb0(Ps2Cpu* c);
static void TextMapDraw(Ps2Cpu* c) { TextMap::Draw(c, f_001b43c0); }
// a string drawn: Leon's card's lines in the special characters' card's (src/leon.h: he is off unless OO_LEON is on), then the pointer's map of it
extern "C" void text_draw(Ps2Cpu* c) { Leon::Text(c, TextMapDraw); }
extern "C" void text_draw_net(Ps2Cpu* c) { TextMap::Draw(c, f_001b5fb0); }

// The main loop's frame, then the menus' sounds the pointer owes them (src/pointer.h) and Resident Evil 4's room objects used (src/re4_objects.h)
extern "C" void f_001b9070(Ps2Cpu* c);
extern "C" void game_frame(Ps2Cpu* c)
{
    f_001b9070(c);
    Pointer::Frame(c);
    AudioCues::Frame(c, PartnerAi::File1, 0x23BD90);
    Re4Objects::Frame(c);
    Re4Enemies::ThrownFrame(c);
    Re4Effects::Step(c);
    Leon::Frame();
}

// A model's skeleton walk: RE4's enemies' bones posed first (src/re4_enemies.h), then each node walked noted for 60 fps
// animation (src/sixty_fps.h); and the zombies' frame routine, as recompiled
extern "C" void f_00192c00(Ps2Cpu* c);
static void Re4SkeletonWalk(Ps2Cpu* c) { Re4Enemies::SkeletonWalk(c, f_00192c00); }
extern "C" void re4_skeleton_walk(Ps2Cpu* c) { SixtyFps::SkeletonWalk(c, Re4SkeletonWalk); }
extern "C" void game_00664290(Ps2Cpu* c);
static void ZombieFrame(Ps2Cpu* c) { Re4Objects::ZombieFrame(c, game_00664290); }
extern "C" void re4_enemy_frame(Ps2Cpu* c) { Re4Enemies::EnemyFrame(c, ZombieFrame); }
// an enemy's hit spheres placed for the frame: an RE4 brain's count kept
MOD_OVERRIDE(re4_enemy_spheres, Re4Enemies::EnemySpheres, game_005ab840)
// the aim's target finder: an RE4 box only when no enemy would do
MOD_OVERRIDE(re4_aim_target, Re4Enemies::AimTarget, game_0062d6a0)

// The jukebox (src/jukebox.cpp): a stream's music request and the script op that plays music
MOD_OVERRIDE(jukebox_request, Jukebox::RequestStream, f_001b87f0)
// Converted movies (src/converted_movies.cpp): CRI's player calls that queue and start a movie, and the game's own movie
// functions that show its pictures and end it
MOD_OVERRIDE(converted_movie_entry, ConvertedMovies::EntryAfs, f_00162548)
MOD_OVERRIDE(converted_movie_start, ConvertedMovies::StartAfs, f_0015f250)
MOD_OVERRIDE(converted_movie_start_loop, ConvertedMovies::StartAfsLoop, f_00162608)
MOD_OVERRIDE(converted_movie_set_loop, ConvertedMovies::SetLoop, f_001623a0)
MOD_OVERRIDE(converted_movie_start_list, ConvertedMovies::StartSeamless, f_00162310)
MOD_OVERRIDE(converted_movie_release, ConvertedMovies::ReleaseSeamless, f_001624e8)
MOD_OVERRIDE(converted_movie_update, ConvertedMovies::Update, submain_00349ec0)
MOD_OVERRIDE(converted_movie_destroy, ConvertedMovies::Destroy, submain_00349e20)
MOD_OVERRIDE(converted_movie_stop, ConvertedMovies::StopPlayback, submain_00349de0)
MOD_OVERRIDE(converted_movie_silence, ConvertedMovies::StopAndSilence, submain_0034a320)
extern "C" void f_00129b58(Ps2Cpu* c);
extern "C" void submain_00349680(Ps2Cpu* c);
MOD_OVERRIDE(jukebox_script_music, Jukebox::ScriptMusic, game_0065d5f0)

// The cameras (src/modern_camera.cpp): the game frame, the button mapper and the game's camera handlers, as recompiled
extern "C" void f_0019ecb0(Ps2Cpu* c);
static void SixtyFrameEnd(Ps2Cpu* c) { SixtyFps::FrameEnd(c, f_0019ecb0); }
extern "C" void mods_frame_end(Ps2Cpu* c) { Mods::FrameEnd(c, SixtyFrameEnd); }
MOD_OVERRIDE(mods_pad_map, ModernCamera::PadMap, f_001afc60)
MOD_OVERRIDE(game_walk_step, ModernCamera::WalkStep, game_006307e0)
MOD_OVERRIDE(game_camera_fixed_cut, ModernCamera::CutHandler, game_0058ec70)
MOD_OVERRIDE(game_camera_rail_cut, ModernCamera::CutHandler, game_0058ed80)
MOD_OVERRIDE(game_camera_spline_cut, ModernCamera::CutHandler, game_0058f230)
MOD_OVERRIDE(game_camera_follow, ModernCamera::Follow, game_005a9080)
// (the gun's elevation: ModernCamera's free aim over RE4's boxes' over the game's)
extern "C" void game_00556800(Ps2Cpu* c);
static void BoxGunElevation(Ps2Cpu* c) { Re4Enemies::GunElevation(c, game_00556800); }
static void CameraGunElevation(Ps2Cpu* c) { ModernCamera::GunElevation(c, BoxGunElevation); }
extern "C" void game_gun_elevation(Ps2Cpu* c) { FirstPersonAim::GunElevation(c, CameraGunElevation); }
// J's Bar's restroom mirrors while the Modern or first-person camera drives (src/restroom_mirrors.h)
MOD_OVERRIDE(room_group_draw, RestroomMirrors::RoomGroup, game_00680ab0)
// The scenario rules (src/rules_hooks.cpp)
MOD_OVERRIDE(rules_enemy_set_up, Rules::EnemySetUp, game_00689980)
MOD_OVERRIDE(rules_enemy_notices, Rules::EnemyNotices, game_00603640)
MOD_OVERRIDE(rules_item_spots, Rules::ItemSpots, game_00561f90)
// The doors' motion played faster (src/comfort_door.cpp): Char_StepDoor
MOD_OVERRIDE(comfort_door, Comfort::DoorStep, game_0063cad0)
// The menus' fades at once, and file reads without the library's waits (src/comfort_fades.cpp, comfort_loading.cpp)
MOD_OVERRIDE(comfort_fade_step, Comfort::FadeStep, f_001ba570)
MOD_OVERRIDE(comfort_read_status, Comfort::ReadStatus, f_00129a88)
// (the status screen's pause: the room's script and the enemies' update left out while it is up, src/comfort_pause.cpp)
MOD_OVERRIDE(comfort_pause_script, Comfort::PauseWorkers, game_0065a9e0)
MOD_OVERRIDE(comfort_pause_things, Comfort::PauseWorkers, game_00651340)
MOD_OVERRIDE(comfort_pause_time, Comfort::PauseTime, game_005cdfc0)
MOD_OVERRIDE(comfort_subtitle, Comfort::SubtitleDraw, game_006ac010)
// (the save image's copy of the save block, and a loaded save put back into it: comfort_unlock.cpp keeps its unlocks out of the save)
MOD_OVERRIDE(comfort_unlock_save_image, Comfort::UnlockSaveImage, f_001c3510)
MOD_OVERRIDE(comfort_unlock_save_loaded, Comfort::UnlockSaveLoaded, f_001c3700)
// The cheats (src/cheats.cpp): the functions whose code the cheats' codes patched, as recompiled
MOD_OVERRIDE(cheat_single_play, Cheats::SinglePlay, f_001af4d0)
MOD_OVERRIDE(cheat_ammo, Cheats::Ammo, game_00581a00)
MOD_OVERRIDE(cheat_item_use, Cheats::ItemUse, game_00581b30)
MOD_OVERRIDE(cheat_gauge_over_time, Cheats::GaugeOverTime, game_006359d0)
MOD_OVERRIDE(cheat_gauge_bite, Cheats::GaugeBite, game_0062e6a0)
// (an enemy's damage taken off: a Ganado's hit noted, src/re4_enemies.cpp, then RE4's head rules, src/guest_weapons.cpp, then
// the one-hit cheat)
extern "C" void game_0060f0c0(Ps2Cpu* c);
static void CheatEnemyDamage(Ps2Cpu* c) { Cheats::EnemyDamage(c, game_0060f0c0); }
static void WeaponsEnemyDamage(Ps2Cpu* c) { GuestWeapons::EnemyDamage(c, CheatEnemyDamage); }
extern "C" void cheat_enemy_damage(Ps2Cpu* c) { Re4Enemies::EnemyDamage(c, WeaponsEnemyDamage); }
MOD_OVERRIDE(cheat_player_damage, Cheats::PlayerDamage, game_0062f130)
MOD_OVERRIDE(cheat_death_check, Cheats::DeathCheck, game_0062ee10)
MOD_OVERRIDE(cheat_movement, Cheats::Movement, game_0062ca30)
MOD_OVERRIDE(cheat_timers, Cheats::Timers, game_0065a8c0)
MOD_OVERRIDE(cheat_collision, Cheats::Collision, game_00631ca0)
// Resident Evil 4's weapons' own rules (src/guest_weapons.cpp): the characters' update, a character's control step (after
// RE4's room objects have held the player still while he uses one, src/re4_objects.cpp), the rounds loaded
extern "C" void game_006383e0(Ps2Cpu* c);
static void GuestPlayersUpdate(Ps2Cpu* c) { GuestWeapons::CharactersUpdate(c, game_006383e0); }
// (and then, as the characters' update, left out while the status screen is up and the game is set to stop)
extern "C" void guest_characters_update(Ps2Cpu* c) { Comfort::PauseWorkers(c, GuestPlayersUpdate); }
extern "C" void game_00637c60(Ps2Cpu* c);
static void WeaponsControlStep(Ps2Cpu* c) { GuestWeapons::ControlStep(c, game_00637c60); }
static void ObjectsControlStep(Ps2Cpu* c) { Re4Objects::ControlStep(c, WeaponsControlStep); }
extern "C" void guest_control_step(Ps2Cpu* c) { Re4Enemies::ControlStep(c, ObjectsControlStep); }
MOD_OVERRIDE(guest_load_rounds, GuestWeapons::LoadRounds, game_00583450)
MOD_OVERRIDE(guest_magazine_swap, GuestWeapons::MagazineSwap, game_005833d0)
// (the pack slot a reload takes from: each kind of rounds a weapon loads, not only its first)
MOD_OVERRIDE(guest_reload_slot, GuestWeapons::ReloadSlot, game_00556070)
// (a model file longer than 0x180000: its textures unpacked past its end, not over it)
MOD_OVERRIDE(guest_file_read, GuestWeapons::FileRead, f_001a96e0)
MOD_OVERRIDE(guest_texture_unpack, GuestWeapons::TextureUnpack, f_001ae810)
MOD_OVERRIDE(guest_texture_take, GuestWeapons::TextureTake, f_001d0250)
// (the item icons past the game's 117: the icon file's setup and an icon's address)
MOD_OVERRIDE(guest_icon_setup, GuestWeapons::IconSetup, game_006a5cb0)
MOD_OVERRIDE(guest_icon_address, GuestWeapons::IconAddress, game_006a71b0)
// (the shots' frames: the Mine Thrower's dart runs RE4's mine)
MOD_OVERRIDE(guest_shot_frame, GuestWeapons::ShotFrame, game_00552940)
// (a block from a heap's top: the models' heap made bigger in the extra main memory)
MOD_OVERRIDE(guest_heap_top, GuestWeapons::HeapTop, f_0018d6b0)
// (a character's weapon fired: the player's noted, GuestWeapons::PlayerFiredThisFrame)
extern "C" void game_005521b0(Ps2Cpu* c);
static void WeaponsFire(Ps2Cpu* c) { GuestWeapons::Fire(c, game_005521b0); }
extern "C" void guest_fire(Ps2Cpu* c) { FirstPersonAim::Fire(c, WeaponsFire); }
// (an item used: RE4's healing items give RE4's life back)
extern "C" void game_00581ce0(Ps2Cpu* c);
static void RulesHealOriginal(Ps2Cpu* c) { Rules::Heal(c, game_00581ce0); }
extern "C" void guest_heal(Ps2Cpu* c) { GuestWeapons::Heal(c, RulesHealOriginal); }
// (an attack's sweep: RE4's grenades' blasts reach as far as RE4's)
MOD_OVERRIDE(guest_sweep, GuestWeapons::Sweep, game_005aa9b0)
// (the item messages' second table: the RE4 ammunition's names and descriptions)
MOD_OVERRIDE(guest_message_pickup, GuestWeapons::MessageByKind, game_006acbc0)
MOD_OVERRIDE(guest_message_kind, GuestWeapons::MessageByKind, game_006ace70)
MOD_OVERRIDE(guest_message_status, GuestWeapons::MessageByItem, game_006ade30)
// The inventory size (src/inventory_size.h): the item room and adding, the extra slots, and the status screen's cells
INVENTORY_OVERRIDE(inventory_room, Room, Inventory::File1, game_005c1c50)
INVENTORY_OVERRIDE(inventory_add_item, AddItem, Inventory::File1, game_005c1a60)
INVENTORY_OVERRIDE(inventory_add_extra, AddExtraItem, Inventory::File1, game_005c1ac0)
INVENTORY_OVERRIDE(inventory_extra_room, ExtraRoom, Inventory::File1, game_005c1cd0)
INVENTORY_OVERRIDE(inventory_status_build, StatusBuild, Inventory::File1, game_006ad960)
INVENTORY_OVERRIDE(inventory_status_refresh, StatusPlayerArgument, Inventory::File1, game_006ae0f0)
INVENTORY_OVERRIDE(inventory_status_input, StatusShownPlayer, Inventory::File1, game_006afbe0)
INVENTORY_OVERRIDE(inventory_status_action, StatusShownPlayer, Inventory::File1, game_006b0a40)
INVENTORY_OVERRIDE(inventory_status_layout, StatusAllPlayers, Inventory::File1, game_006aa210)
INVENTORY_OVERRIDE(inventory_status_list, StatusShownPlayer, Inventory::File1, game_006b1d00)
INVENTORY_OVERRIDE(inventory_status_draw, StatusPlayerArgument, Inventory::File1, game_006b4470)
// File 2's enemies (src/transplant.cpp): the enemies' stand-in routine, as recompiled
MOD_OVERRIDE(game_enemy_stand_in, Transplant::StandIn, game_00601ed0)
MOD_OVERRIDE(cheat_available, Cheats::Available, demo_00554ec0)
MOD_OVERRIDE(cheat_scenario_select_a, Cheats::ScenarioSelect, demo_00542640)
// Leon on the character select, through the special characters' list. He is out of the game unless it is built with OO_LEON on:
// without it every Leon hook here is the game's own function (src/leon.h)
// (the select's tick, 0x545AB0: Leon's, then the costume picker drawn over its costume label)
extern "C" void demo_00545ab0(Ps2Cpu* c);
static void LeonSelectStep(Ps2Cpu* c) { Leon::SelectStep(c, demo_00545ab0); }
extern "C" void select_step(Ps2Cpu* c) { Costumes::Step(c, LeonSelectStep); }
// The select's work: the select's step byte (5), its costume flags (0x787C) and counts (0x78DC); the title work's highlighted character
// (0xC) and chosen costume (0xD); the title's sound function (0x1B6EF0)
static const Costumes::Layout g_costumes = {.step = 0x5, .costumes = 0x787C, .costumeCount = 0x78DC, .character = 0xC, .choice = 0xD,
                                            .sound = 0x1B6EF0};
MOD_OVERRIDE(leon_npc_name, Leon::NpcName, f_001c0180)
MOD_OVERRIDE(leon_textures_load, Leon::TexturesLoad, f_001d5500)
MOD_OVERRIDE(leon_voice_start, Leon::VoiceStart, f_001331d0)
MOD_OVERRIDE(leon_motion_start, Leon::MotionStart, game_0055b6d0)
MOD_OVERRIDE(cheat_scenario_select_b, Cheats::ScenarioSelect, demo_0054dc10)
MOD_OVERRIDE(cheat_scenario_select_c, Cheats::ScenarioSelect, demo_0054e2f0)
MOD_OVERRIDE(cheat_scenario_select_d, Cheats::ScenarioSelect, demo_0054ee40)
// The 3D's projection: widescreen's aspect while the picture is (src/widescreen.cpp)
extern "C" void f_0018f0e0(Ps2Cpu* c);
extern "C" void widescreen_set_projection(Ps2Cpu* c) { Widescreen::SetProjection(c, f_0018f0e0); }

// The settings screen drawn by the game itself (src/native_settings.h): File 1's in-play options screen, taken over. Helpers are main's
// (the fade's render state and blend, the solid rectangle net_flps0004, the font's setters and string draw), the state the game
// overlay's (0x720BE0 the options state, 0x3063E0 the pad record, 0x48C020 the action word, 0x48C024 the leave flag)
static const NativeSettings::Layout g_nativeSettings = {.setRenderState = 0x195970, .setBlend = 0x1ae430, .solidBox = 0x1aae10,
                                                        .fontOrder = 0x1b4340, .fontPalette = 0x1b4370, .fontColour = 0x1b4380,
                                                        .fontSize = 0x1b4300, .fontCursor = 0x1b4320, .drawString = 0x1b43c0, .fontShadow = 0x1b4360, .fontList = 0x29cd80,
                                                        .menuState = 0x720be0, .padRecord = 0x3063e0, .actionWord = 0x48c020,
                                                        .leaveFlag = 0x48c024, .leaveFirst = 0x6ae930, .leaveSecond = 0x6ab4e0,
                                                        .soundMove = 0x1b6ec0, .soundChoose = 0x1b6ea0, .soundBack = 0x1b6eb0,
                                                        .frameEnd = 0x1ae010, .optionsRecord = 0x306590, .applyVibration = 0x1b9060,
                                                        .applySound = 0x1b6d70, .applyEffects = 0x1b6da0, .applyMusic = 0x1b6e30,
                                                        .applyScreen = 0x1ae9d0, .releasePlayer = 0x637ed0, .playerRecords = 0x476dd0,
                                                        .playerNumber = 0x48bf7d, .quitFlagA = 0x48c007, .quitFlagB = 0x48c006,
                                                        .titleFlag = 0x306659, .sessionMode = 0x1af500, .drawSprites = 0x6b9650, .windowList = 0x6ff350,
                                                        .windowPieces = 25, .drawEdges = 0x6b5a20, .taskCount = 0x23bb30, .taskList = 0x29b0d0, .statusTask = 0x6b9450};
// The main menu's options list (the demo overlay's: its state word 0x23BE40, the step's counter at +0x154, the row count at +0x168,
// the title's sound function 0x1B6EF0 and the one called as it leaves 0x1BA7A0)
static const NativeSettings::TitleLayout g_nativeTitle = {.stateWord = 0x23be40, .counter = 0x154, .rowCount = 0x168,
                                                          .sound = 0x1b6ef0, .leaveSound = 0x1ba7a0};
// The main menu's NETWORK PLAY row (the title's step for it, run each frame while it is chosen): the Online screens first (src/native_online.h),
// then the row's own step; "back to the menu" is the title's own function
static const NativeOnline::Layout g_nativeOnline = {.game = Online::Game::File1, .cancel = 0x5403b0};
MOD_OVERRIDE(native_network_row, NativeOnline::NetworkRow, demo_005423b0)
MOD_OVERRIDE(native_title_options_tick, NativeSettings::TitleTick, demo_00549b00)
MOD_OVERRIDE(native_difficulty_step, NativeSettings::DifficultyStep, demo_005482f0)
MOD_OVERRIDE(native_options_tick, NativeSettings::Tick, game_006b9d20)
MOD_OVERRIDE(native_options_draw, NativeSettings::Draw, game_006b89a0)

// The menus' pictures shown a step sooner (src/menu_pictures.h). Each address is the decompilation's: start_dma_send, flSndControll,
// sceGsSyncV, mwPlySwitchToIdle, flPs2State's vcount and swapWait, gDiscLockOn
extern "C" void f_001ab9c0(Ps2Cpu* c);
extern "C" void f_00113130(Ps2Cpu* c);
extern "C" void f_0015f790(Ps2Cpu* c);
MOD_OVERRIDE(menu_wait_flip, MenuPictures::WaitFlip, f_001a84a0)
MOD_OVERRIDE(menu_send, MenuPictures::Send, f_0018cf10)
static const MenuPictures::Layout g_menuPictures = {.send = f_0018cf10,
                                                    .soundStep = f_001ab9c0,
                                                    .waitBlank = f_00113130,
                                                    .waitBlankInMovie = f_0015f790,
                                                    .vblanksSinceFrame = 0x281E0C,
                                                    .flipInterval = 0x281E04,
                                                    .movieOn = 0x23BAF4};

// 60 fps animation (src/sixty_fps.h): the frame's pieces and where its state is, File 1's. The wait and the sending are the ones
// above: they know whether the picture before was a menu's
extern "C" void f_001aed60(Ps2Cpu* c);
extern "C" void f_001b91f0(Ps2Cpu* c);
extern "C" void f_0018d0e0(Ps2Cpu* c);
extern "C" void f_0018d7c0(Ps2Cpu* c);
extern "C" void f_0019fee0(Ps2Cpu* c);
static const SixtyFps::Layout g_sixtyFps = {.drawTail = f_001b91f0,
                                            .waitTransfer = f_0018d0e0,
                                            .waitFlip = menu_wait_flip,
                                            .kick = menu_send,
                                            .packetSwap = f_0018d7c0,
                                            .drawEnvironment = f_0019fee0,
                                            .vblanksSinceFrame = 0x281E0C,
                                            .flipInterval = 0x281E04,
                                            .flipWaiting = 0x281E10,
                                            .chainState = {0x2821A0, 0x28219C},
                                            .taskCount = 0x23BB30,
                                            .tasks = 0x29B0D0,
                                            .playTask = 0x341B80,
                                            .sceneTask = 0x341AF0,
                                            .statusTask = 0x6B9450,
                                            .objectCount = 0x470902,
                                            .objectMatrices = 0x470BB0,
                                            .cameraEye = 0x306338,
                                            .cameraTarget = 0x306344,
                                            .cameraFov = 0x306380,
                                            .cutChanged = 0x3AEF54};
// the game's draw phase, then RE4's effects into the same picture (src/re4_effects_game.h)
static void DrawPhaseAndEffects(Ps2Cpu* c)
{
    f_001aed60(c);
    Re4Effects::Draw(c);
}
extern "C" void sixty_draw_phase(Ps2Cpu* c) { SixtyFps::DrawPhase(c, DrawPhaseAndEffects); }

// Skip intro movies: the demo overlay's start-up sequences' START check (src/intro.cpp)
extern "C" void demo_00540cb0(Ps2Cpu* c);
extern "C" void f_001bae80(Ps2Cpu* c);
extern "C" void boot_sequence_step(Ps2Cpu* c) { Intro::SkipNotice(c, f_001bae80, Intro::StartUpFile1); }
extern "C" void intro_start_pressed(Ps2Cpu* c) { Intro::StartPressed(c, demo_00540cb0, Intro::File1); }

int main(int argc, char** argv)
{
    static Ps2GameInfo game = {"Biohazard Outbreak", "SLPM_654.28", 1294104};
    // Its 3D masks red's lowest bit (FBMSK 1), which nothing reads back or shows: replays of File 1's bar, File 2's Training
    // Ground and its zoo drew every picture the same without it, 3 to 35 times faster (runtime.h's gsLooseFrameMasks)
    game.gsLooseFrameMasks = 1;
    // Its text is drawn a glyph at a time, each a region of its texture (REGION_CLAMP) blended over its shadow: each one a
    // shader blend on a copy of the frame, a command buffer of its own. GL's blending draws it with the text's edges a few
    // steps of 255 different (the replay of the character select: at most 4, all on the text) and nothing else; the select
    // went from 21-23 frames a second to 30 (runtime.h's gsRoundedRegionBlends)
    game.gsRoundedRegionBlends = 1;
    // VIF1 and VU1 on a thread of their own (runtime.h's vu1Thread): its VIF1 codes have no interrupt bit, and VU1 was most of
    // the EE's time in its 3D
    game.vu1Thread = 1;
    // 32 MB of main memory beyond the PS2's (runtime.h's extraRamMb): the models' heap is made there, 28 MB where the game's is
    // 14 (src/guest_weapons.h, HeapTop); then the converted movies' picture (src/converted_movies.h)
    game.extraRamMb = 32 + ConvertedMovies::FrameMemoryMb;
    game.patch = Leon::Patch;
    Mods::ClassicNotOfferedWith(Leon::Chosen); // (Leon is ours: he and the untouched game cannot go together)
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
    BiohazardControls::Apply(game, BiohazardControls::File1);
    game.networkDns = Network::LobbyRedirected() ? "127.0.0.1" : Network::ObsrvDns;   // (with BH_LOBBY no name is looked up outside this machine)
    game.typing = Typing::Typing;
    Intro::AddSettings();
    SixtyFps::Use(g_sixtyFps);
    MenuPictures::Use(g_menuPictures);
    NativeSettings::Use(g_nativeSettings);
    SoundMix::Use();
    // Converted movies: the game's movie record, its debug frame number and "preparing" byte, and a megabyte of extra main
    // memory for the picture (after the models' heap's 32 MB)
    static const ConvertedMovies::Layout movies = {"file1", 0x23BC70, 0x23BD20, 0x3065CF, 0x04000000, f_00129b58,
                                                   submain_00349680, converted_movie_destroy, f_00162548};
    ConvertedMovies::Use(movies);
    Narrator::Use();
    AudioCues::Use();
    NativeSettings::UseTitle(g_nativeTitle);
    NativeOnline::Use(g_nativeOnline);
    OnlineRoom::Use();
    static const Hud::Layout hud = {0x23ba98};
    Hud::Use(hud);
    static const Jukebox::Layout jukebox = {"file1", 0x306590, 0x1b87f0, 0x23BB30, 0x29B0D0, 0x341B80, 0x341AF0, 0x6B9450};
    Jukebox::Use(jukebox);
    // The first-person aim: the game's list of attacks in progress and its scene's first-hit segment query
    static const FirstPersonAim::Layout aim = {0x23bda0, game_0054d420};
    FirstPersonAim::Use(aim);
    static const NativeSettings::SelectLayout select = {"PROG/DEMO.BIN", 0x3065fc, 4, 0x23be34, 0xe};
    NativeSettings::UseSelect(select);
    Comfort::Use(Comfort::File1);
    Costumes::Use(g_costumes);
    Costumes::AddSettings();
    Mods::Install(game, ModernCamera::File1, BiohazardControls::File1, Cheats::File1);
    GuestWeapons::Use(GuestWeapons::File1);
    Re4Objects::Use(Re4Objects::File1);
    PartnerAi::SetIgnored(Re4Enemies::PartnersLeave);   // (the partners leave RE4's boxes and the snakes in them alone)
    Tsnd::Register();
    Network::RegisterLoadHigh();
    Network::RegisterUsbSearcher();
    Network::RegisterAveWrapper();
    return ps2_main(argc, argv, &game);
}
