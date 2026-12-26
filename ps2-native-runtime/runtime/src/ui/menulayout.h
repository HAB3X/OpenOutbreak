// The Outbreak ports' Options as the player sees them: which tab each setting is on, its place there and the name it is shown by.
// The settings themselves are built by the runtime and the game (menus.cpp), each on the page its saved choice is named after
// (options.txt), so a row can move or be renamed here without a player losing what they chose
#pragma once

#include "menusinternal.h"

#include <functional>
#include <vector>

namespace Ps2::Ui
{
// The rows of `built` put on their tabs. A row the layout does not name keeps its own heading, on its page's tab above Advanced, so
// no row is ever lost. `resetBindings` puts every key and controller button back
std::vector<Page> ArrangeOutbreakTabs(const std::vector<Page>& built, SettingsContext context, const std::function<void()>& resetBindings);
}
