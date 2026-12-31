#include "shortcut.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>

#ifdef Q_OS_WINDOWS
#include <qt_windows.h>

#include <objbase.h>
#include <shlobj.h>
#endif

namespace {
#ifdef Q_OS_WINDOWS
// Windows writes its shortcuts itself
bool writeLink(const QString &path, const QString &program, const QString &words) {
    const auto wide = [](const QString &text) { return reinterpret_cast<const wchar_t *>(text.utf16()); };
    const QString target = QDir::toNativeSeparators(program), folder = QDir::toNativeSeparators(QCoreApplication::applicationDirPath()), to = QDir::toNativeSeparators(path);
    const bool mustEnd = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    IShellLinkW *link = nullptr;
    IPersistFile *file = nullptr;
    const bool made = SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void **>(&link))) &&
                      SUCCEEDED(link->SetPath(wide(target))) && SUCCEEDED(link->SetArguments(wide(words))) && SUCCEEDED(link->SetWorkingDirectory(wide(folder))) &&
                      SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void **>(&file))) && SUCCEEDED(file->Save(wide(to), TRUE));
    if (file)
        file->Release();
    if (link)
        link->Release();
    if (mustEnd)
        CoUninitialize();
    return made;
}
#else
bool writeProgram(const QString &path, const QString &text) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(text.toUtf8()) >= 0 && file.flush() &&
           file.setPermissions(file.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser | QFileDevice::ExeGroup | QFileDevice::ExeOther);
}
#endif
}

QString makeShortcut(const QString &folder, int file, const QStringList &options, QString *fault) {
    const QString name = QStringLiteral("Biohazard Outbreak File %1").arg(file), program = QCoreApplication::applicationFilePath();
#if defined(Q_OS_MACOS)
    // The smallest app there is: a script and the list that every app needs
    const QString app = folder + u'/' + name + QStringLiteral(".app"), inside = app + QStringLiteral("/Contents/MacOS");
    QStringList words{program};
    words << options;
    for (QString &word : words)
        word = u'\'' + word.replace(u'\'', QStringLiteral("'\\''")) + u'\'';
    const bool made = QDir().mkpath(inside) &&
        writeProgram(inside + QStringLiteral("/start"), QStringLiteral("#!/bin/sh\nexec %1 --play file%2\n").arg(words.join(u' ')).arg(file)) &&
        writeProgram(app + QStringLiteral("/Contents/Info.plist"), QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<plist version=\"1.0\"><dict>\n"
            "<key>CFBundleExecutable</key><string>start</string>\n<key>CFBundleName</key><string>%1</string>\n"
            "<key>CFBundleIdentifier</key><string>openoutbreak.shortcut.file%2</string>\n<key>CFBundlePackageType</key><string>APPL</string>\n"
            "</dict></plist>\n").arg(name).arg(file));
    const QString path = app;
#elif defined(Q_OS_LINUX)
    const QString path = folder + QStringLiteral("/outbreak-file%1.desktop").arg(file);
    QString start;
    for (const QString &word : QStringList{program} + options)
        start += QStringLiteral("\"%1\" ").arg(word);
    const bool made = writeProgram(path, QStringLiteral("[Desktop Entry]\nType=Application\nName=%1\nExec=%2--play file%3\n").arg(name, start).arg(file));
#elif defined(Q_OS_WINDOWS)
    const QString path = folder + u'/' + name + QStringLiteral(".lnk");
    QString words;
    for (const QString &word : options)
        words += u'"' + QDir::toNativeSeparators(word) + QStringLiteral("\" ");       // no name of a file has a " in it
    const bool made = writeLink(path, program, words + QStringLiteral("--play file%1").arg(file));
#endif
    if (!made)
        *fault = QStringLiteral("Couldn\u2019t Create Shortcut.");
    return made ? path : QString();
}
