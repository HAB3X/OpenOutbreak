// The settings screen drawn by the game itself, in the game's own pause menu: File 1's in-play options screen is taken over here.
// Its tick and its draw are ours, so nothing is an overlay: panels are the game's solid-rectangle sprite and text its font
// engine, input is the game's own pad record, and the sounds are its own. The rows are the PC settings' model read as text
// (ps2/runtime.h's ps2_settings_*); the runtime's ui/menulayout.cpp says which tab each is on.
#pragma once

#include "ps2/recomp.h"
#include "ps2/runtime.h"

#include <cstdint>
#include <string>
#include <vector>

namespace NativeSettings
{
// Where one game keeps what the screen needs
struct Layout
{
    // The game's drawing helpers (main's code): the render state setter, the alpha blend, the solid rectangle (from a record of
    // x0, y0, x1, y1 as s16 and a colour), the active font's setters and the string draw
    uint32_t setRenderState, setBlend, solidBox;
    uint32_t fontOrder, fontPalette, fontColour, fontSize, fontCursor, drawString;
    // The font's shadow switch (a nonzero value: no black shadow behind each glyph, which would double the glyphs a frame can hold) and
    // the font's draw list (its glyph limit at +0x60, the glyphs drawn so far at +0x64)
    uint32_t fontShadow, fontList;
    // The options screen's state (its step is the first byte: 0 set-up, 1 running), the pad record (+0 pressed, +0x18 repeat),
    // the action word (bit 0x20 confirm) and the flag word the screen clears when it leaves
    uint32_t menuState, padRecord, actionWord, leaveFlag;
    // What the screen does when it leaves, as the game's own does: two functions (the second takes 0), after a sound; and the
    // sounds the game plays for a move, a choice and going back
    uint32_t leaveFirst, leaveSecond, soundMove, soundChoose, soundBack;
    // A function the game's own tick calls at the end of each running frame
    uint32_t frameEnd;
    // The game's own options record (the controller type at +0x2C, the screen position at +0x2D and +0x2E, vibration +0x2F,
    // brightness +0x30, sound +5, music +9, effects +0xA) and what it calls when one changes (each takes the new value; the screen
    // position takes both): the vibration pattern, the sound mode, the effects and music volumes
    uint32_t optionsRecord, applyVibration, applySound, applyEffects, applyMusic, applyScreen;
    // Quitting the scenario, as the game's own screen does it after its question and ten frames: the function that lets a player's
    // record go (its argument the record: the records start at `playerRecords`, 0x10E0 each, the player's number a byte at
    // `playerNumber`), two flag bytes set to 1, the leave function, and (in single play, as `sessionMode` says: 0) the byte that
    // sends the game to its title
    uint32_t releasePlayer, playerRecords, playerNumber, quitFlagA, quitFlagB, quitFlagC, titleFlag, sessionMode;
    // (quitFlagC: a third byte File 2 sets to 1 there too; 0 for File 1)
    // The window: the game's own picture list for its pause screen (12 bytes each: the title plate's two pieces, then the frame's),
    // drawn by its list drawer (the list, how many, a colour of -1) and followed by the screen's edge bars
    uint32_t drawSprites, windowList, windowPieces, drawEdges;
    // The game's active tasks (a count and a list of up to 8 function addresses) and the status task among them, which is the pause while it is up:
    // SELECT ends it in the game's own code without clearing `menuState`, so the screen is over when the task is gone
    uint32_t taskCount, taskList, statusTask;
};

// The main menu's options list (the title's own screen, taken over while it is choosing): where the title keeps its options state
// (a word holding the state's address: its step byte at +1, its cursor, a 16-bit word at +4, the byte at +2 and two words, the
// step's counter and the row count, at the offsets given) and the sound functions it plays (the title's sound event function, taking
// an event number: 2 a move, 1 back, 4 a choice; and the other function with 7 as it leaves)
struct TitleLayout
{
    uint32_t stateWord, counter, rowCount, sound, leaveSound;
};

// The difficulty select's third choice, Custom (its screen is 11 here, in the select's state): where the select keeps its state (a word holding its address, and the byte in it that says which select
// is up: 8 is the scenario select), and the overlay file it lives in. The Difficulty screen takes its place: the levels as boxes (Easy, Normal, Hard, Insane, Custom), Custom going on to the custom numbers with a START,
// drawn in the game's own style over the select, with the pad kept from the game while the select is up
struct SelectLayout
{
    const char* overlay;
    uint32_t stateWord, screen;
    uint32_t titleWord, difficulty; // the title's state (a word holding its address) and the difficulty's cursor byte in it
};

// The layout, and the game's own options as rows of the tabs they belong to (before Mods::Install collects the rows)
void Use(const Layout& layout);

// The button that leaves the scenario for the main menu (the pause settings' Quit tab)
void AddActions(std::vector<Ps2GameAction>& actions);

// Drawing for other features in the game's own look (src/hud.h): a solid box and a line of text, in the picture's 640 x 448
void DrawBox(Ps2Cpu* c, int x0, int y0, int x1, int y1, uint32_t rgba);
void DrawText(Ps2Cpu* c, int x, int y, uint32_t rgba, const std::string& text, int size);

// A sound as the main menu plays it, for our own screens over it (src/native_online.cpp): a move, a choice, going back
enum class MenuSound { Move, Choose, Back };
void PlaySound(Ps2Cpu* c, MenuSound sound);

// A line of text asked for in a box over the Difficulty screen, for another module (the rule sets' name): `accept` is given the text and
// answers "" to take it or what is wrong with it (the box stays up, saying so). The keyboard types into it; the pad and the mouse choose from its letters
// (Typing: whether it is up)
bool Typing();
void AskText(const std::string& title, const std::string& initial, size_t max, std::string (*accept)(const std::string&));

// Whether the screen is up (the game's own pointer help stands aside while it is)
bool Open();
// The pause settings asked to close at their next frame as their own Back does, by a button on them that goes on in play (photo
// mode's, src/photo.h). Nothing happens on the main menu's options or the Difficulty page
void AskLeave();

// The options screen's tick and draw (`original` as recompiled): ours once the game's own set-up has run
void Tick(Ps2Cpu* c, Ps2Function original);
void Draw(Ps2Cpu* c, Ps2Function original);

// The main menu's options list: its tick (ours while the list is choosing, the game's otherwise), and the list's draw callback (File 2
// only: nothing while ours is up). The title's frame has no window pieces to draw: boxes make it
void UseTitle(const TitleLayout& layout);
void UseSelect(const SelectLayout& layout);
// Each frame, before the game's frame end: the Custom row on the difficulty select, and its screen while it is up
void SelectFrame(Ps2Cpu* c);
// The game's own difficulty step (its logic and its drawing are one function): not run while the Difficulty screen is up
void DifficultyStep(Ps2Cpu* c, Ps2Function original);
void TitleTick(Ps2Cpu* c, Ps2Function original);
void TitleDraw(Ps2Cpu* c, Ps2Function original);

// Looking at the screens without a game (tools/ui_preview): while a record is set, boxes and text are written to it, in the picture's 640 x
// 448, instead of being drawn by the game's functions. kind 0 a box (x0, y0, x1, y1, rgba as the font takes colours: 0x80 is a channel's
// own value), kind 1 a line of text (x0, y0 the cursor, size the font's)
struct DrawOp
{
    int kind;
    int x0, y0, x1, y1;
    uint32_t rgba;
    int size;
    std::string text;
};
void RecordDrawing(std::vector<DrawOp>* out);
// While a list is set, every text a screen cuts to fit its place (a label or value shortened with "..", a description with more lines than
// the screen has) is added to it, whole: tests/ui_preview's check lists them
void RecordCuts(std::vector<std::string>* out);
// One screen drawn into the record: which is 0 the pause settings, 1 the main menu's options, 2 the Custom difficulty page; the tab, the
// row (-1: the tab list has the cursor), the first row shown and the pointer's place (-1: none), and whether the row's question is up; the style is BH_NATIVE_STYLE, set before the first call
void PreviewScreen(int which, int page, int row, int scroll, int mouseX, int mouseY, bool asking = false);
}
