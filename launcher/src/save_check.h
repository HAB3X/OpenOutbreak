// Whether a save from a memory card is whole, by the game's own rules: the check numbers it writes into the save, and the icon files, which are
// the same in every save. A card's own check bytes miss a page that was copied, or a byte turned inside out; these do not.
#pragma once

#include "card_image.h"

enum class SaveVerdict { Sound, Damaged, NotASave };

SaveVerdict judge(const CardSave &save);
