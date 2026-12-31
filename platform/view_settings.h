// The player's own camera, as OPTIONS and settings.txt have it. The game's side asks for the numbers (port/play/view.h, the same order).
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum { VIEW_KIND, VIEW_ANGLE, VIEW_DISTANCE, VIEW_HEIGHT, VIEW_SHOULDER, VIEW_CROSSHAIR, VIEW_SETTINGS } ViewSetting;
typedef enum { VIEW_ORIGINAL, VIEW_THIRD_PERSON, VIEW_FIRST_PERSON, VIEW_KINDS } ViewKind;
typedef struct ViewRange { int32_t least, most, first; } ViewRange;

int32_t view_setting_number(ViewSetting which);
ViewRange view_setting_range(ViewSetting which);
void view_setting_keep(ViewSetting which, int32_t value);          // in the file too
const char *view_setting_name(ViewSetting which);
// For settings.c, by the name in the file; null and false where there is none
const char *view_setting_values(const char *name);
const char *view_setting_now(const char *name);
bool view_setting_set(const char *name, const char *value);
