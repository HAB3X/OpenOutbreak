// The name the games' bindings.txt gives a key or mouse button: SDL's scancode names ("A", "Left Shift", "Return") and the
// runtime's mouse names ("Mouse Right"; input.cpp's KeyFromName reads both). Empty for one the games can't bind.
#pragma once

#include <QString>

class QKeyEvent;
class QMouseEvent;

QString BindingName(const QKeyEvent& event);
QString BindingName(const QMouseEvent& event);
