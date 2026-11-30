#include "keynames.h"

#include <QHash>
#include <QKeyEvent>
#include <QMouseEvent>

namespace
{
// Which side's modifier: Qt names only the modifier, the system's own key code tells the side. On macOS that code is the
// virtual key code (Qt's Key_Control is Command there); on Windows the scan code (0xE0-prefixed right keys come as 0x1xx);
// on Linux (X11 and Wayland) the XKB key code
QString ModifierName(const QKeyEvent& event)
{
    struct Side
    {
        quint32 code;
        const char* name;
    };
#if defined(Q_OS_MACOS)
    const quint32 code = event.nativeVirtualKey();
    static const Side sides[] = {{56, "Left Shift"}, {60, "Right Shift"}, {59, "Left Ctrl"}, {62, "Right Ctrl"},
                                 {58, "Left Alt"},   {61, "Right Alt"},   {55, "Left GUI"},  {54, "Right GUI"}};
#elif defined(Q_OS_WIN)
    const quint32 code = event.nativeScanCode();
    static const Side sides[] = {{0x2A, "Left Shift"}, {0x36, "Right Shift"}, {0x1D, "Left Ctrl"}, {0x11D, "Right Ctrl"},
                                 {0x38, "Left Alt"},   {0x138, "Right Alt"},  {0x15B, "Left GUI"}, {0x15C, "Right GUI"}};
#else
    const quint32 code = event.nativeScanCode();
    static const Side sides[] = {{50, "Left Shift"}, {62, "Right Shift"}, {37, "Left Ctrl"}, {105, "Right Ctrl"},
                                 {64, "Left Alt"},   {108, "Right Alt"},  {133, "Left GUI"}, {134, "Right GUI"}};
#endif
    for (const Side& side : sides)
    {
        if (side.code == code)
        {
            return QLatin1String(side.name);
        }
    }
    // A modifier whose side the system didn't say (an offscreen test, a remote session): the left one
    switch (event.key())
    {
    case Qt::Key_Shift: return QStringLiteral("Left Shift");
#if defined(Q_OS_MACOS)
    case Qt::Key_Meta: return QStringLiteral("Left Ctrl");
    case Qt::Key_Control: return QStringLiteral("Left GUI");
#else
    case Qt::Key_Control: return QStringLiteral("Left Ctrl");
    case Qt::Key_Meta: return QStringLiteral("Left GUI");
#endif
    case Qt::Key_Alt: return QStringLiteral("Left Alt");
    default: return {};
    }
}
}

QString BindingName(const QKeyEvent& event)
{
    const int key = event.key();
    if (key == Qt::Key_Shift || key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Meta)
    {
        return ModifierName(event);
    }
    if (key >= Qt::Key_A && key <= Qt::Key_Z)
    {
        return QString(QChar(key));
    }
    if (key >= Qt::Key_0 && key <= Qt::Key_9)
    {
        return event.modifiers().testFlag(Qt::KeypadModifier) ? QStringLiteral("Keypad %1").arg(QChar(key))
                                                              : QString(QChar(key));
    }
    if (key >= Qt::Key_F1 && key <= Qt::Key_F12)
    {
        return QStringLiteral("F%1").arg(key - Qt::Key_F1 + 1);
    }
    static const QHash<int, QString> names = {
        {Qt::Key_Return, QStringLiteral("Return")},     {Qt::Key_Enter, QStringLiteral("Keypad Enter")},
        {Qt::Key_Tab, QStringLiteral("Tab")},           {Qt::Key_Space, QStringLiteral("Space")},
        {Qt::Key_Backspace, QStringLiteral("Backspace")}, {Qt::Key_Delete, QStringLiteral("Delete")},
        {Qt::Key_Insert, QStringLiteral("Insert")},     {Qt::Key_Home, QStringLiteral("Home")},
        {Qt::Key_End, QStringLiteral("End")},           {Qt::Key_PageUp, QStringLiteral("PageUp")},
        {Qt::Key_PageDown, QStringLiteral("PageDown")}, {Qt::Key_Up, QStringLiteral("Up")},
        {Qt::Key_Down, QStringLiteral("Down")},         {Qt::Key_Left, QStringLiteral("Left")},
        {Qt::Key_Right, QStringLiteral("Right")},       {Qt::Key_CapsLock, QStringLiteral("CapsLock")},
        {Qt::Key_Minus, QStringLiteral("-")},           {Qt::Key_Equal, QStringLiteral("=")},
        {Qt::Key_BracketLeft, QStringLiteral("[")},     {Qt::Key_BracketRight, QStringLiteral("]")},
        {Qt::Key_Semicolon, QStringLiteral(";")},       {Qt::Key_Apostrophe, QStringLiteral("'")},
        {Qt::Key_Comma, QStringLiteral(",")},           {Qt::Key_Period, QStringLiteral(".")},
        {Qt::Key_Slash, QStringLiteral("/")},           {Qt::Key_QuoteLeft, QStringLiteral("`")},
        {Qt::Key_Backslash, QStringLiteral("\\")},
    };
    return names.value(key);
}

QString BindingName(const QMouseEvent& event)
{
    switch (event.button())
    {
    // (the left button is what started the capture: it isn't offered, as in the Mac launcher)
    case Qt::RightButton: return QStringLiteral("Mouse Right");
    case Qt::MiddleButton: return QStringLiteral("Mouse Middle");
    case Qt::BackButton: return QStringLiteral("Mouse 4");
    case Qt::ForwardButton: return QStringLiteral("Mouse 5");
    default: return {};
    }
}
