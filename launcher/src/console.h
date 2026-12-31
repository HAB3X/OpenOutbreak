// Windows opens a black window for a program that writes text, unless it is told not to.
#pragma once

#include <QProcess>

#ifdef Q_OS_WINDOWS
#include <qt_windows.h>
#endif

inline void withoutAConsole([[maybe_unused]] QProcess &process) {
#ifdef Q_OS_WINDOWS
    process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *made) { made->flags |= CREATE_NO_WINDOW; });
#endif
}
