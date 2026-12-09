// File 3's title: the game's title screen (its picture and menu) with the name File 3 goes by, OpenOutbreak, over the game's logo. A setting (the Game rules
// tab) chooses which game's colours the banner has: File 1's red, File 2's blue, or one of them at random each time the game starts (the default).
// The game's own title art is File 2's: File 1's title movie is on File 1's disc only, so the background itself is not File 1's (docs/file3-architecture.md).
#include "file3.h"
#include "file3_ui.h"

#include "mod_settings.h"
#include "native_settings.h"
#include "ui_kit.h"

#include <cstdlib>
#include <ctime>

namespace File3
{
namespace
{
constexpr uint32_t TitleState = 0x24AC70;      // the title task's state word: 3 while its main menu is up
const char* const BackgroundChoices[] = {"Random", "File 1", "File 2", nullptr};
int g_row = -1;
int g_random = -1;                             // the random pick for this run (0 File 1, 1 File 2)

int Theme()
{
    const int choice = g_row >= 0 ? ModSettings::Choice(g_row) : 0;
    if (choice == 1 || choice == 2)
    {
        return choice - 1;
    }
    if (g_random < 0)
    {
        std::srand(static_cast<unsigned>(std::time(nullptr)));
        g_random = std::rand() & 1;
    }
    return g_random;
}
}

void AddTitleSettings()
{
    g_row = ModSettings::Add({"Game rules", "Title", "Title background", "Whose colours the title banner has",
                              BackgroundChoices, 0});
}

bool TitleCovering() { return Active() && rd32(TitleState) == 3; }

void TitleFrame(Ps2Cpu* c)
{
    if (!Active() || rd32(TitleState) != 3)
    {
        return;
    }
    const int theme = Theme();
    const uint32_t accent = theme == 0 ? Ui::Colour::File1 : Ui::Colour::File2;
    const uint32_t deep = theme == 0 ? Ui::Rgb(48, 10, 12) : Ui::Rgb(8, 18, 52);
    constexpr int x0 = 24, y0 = 70, x1 = 616, y1 = 262;
    Ui::Solid(c, {x0, y0, x1, y1}, deep);
    NativeSettings::DrawBox(c, x0, y0, x1, y0 + 3, accent);
    NativeSettings::DrawBox(c, x0, y1 - 3, x1, y1, accent);
    const std::string name = "OPENOUTBREAK";
    NativeSettings::DrawText(c, (640 - Ui::TextWidth(name, 0x30)) / 2, 126, Ui::Colour::Text, name, 0x30);
    const std::string line = theme == 0 ? "File 1  and  File 2  in one game" : "File 2  and  File 1  in one game";
    NativeSettings::DrawText(c, (640 - Ui::TextWidth(line, 0x14)) / 2, 192, accent, line, 0x14);
}
}
