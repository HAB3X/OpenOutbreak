#include "graphics.h"

#include <QDir>
#include <QFile>
#include <QList>
#include <QSaveFile>

namespace
{
QString GraphicsFile(const QString& settingsFolder) { return QDir(settingsFolder).filePath(QStringLiteral("graphics.txt")); }

// "name = value" with its name, as display.cpp's ReadGraphicsSettings reads it
bool IsRendererLine(const QString& line)
{
    if (line.startsWith(QLatin1Char('#')))
    {
        return false;
    }
    const int eq = line.indexOf(QLatin1Char('='));
    return eq > 0 && line.left(eq).trimmed() == QLatin1String("renderer");
}
}

QList<RendererChoice> RenderersOffered()
{
    QList<RendererChoice> offered;
#if defined(Q_OS_MACOS) && defined(Q_PROCESSOR_ARM)
    offered << RendererChoice{"metal", "Metal"};
#endif
    offered << RendererChoice{"hardware", "OpenGL"} << RendererChoice{"software", "Software (the PS2's own rules; slow)"};
    return offered;
}

QString ReadRenderer(const QString& settingsFolder)
{
    QFile file(GraphicsFile(settingsFolder));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        return {};
    }
    for (const QString& line : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n')))
    {
        if (IsRendererLine(line))
        {
            return line.mid(line.indexOf(QLatin1Char('=')) + 1).trimmed();
        }
    }
    return {};
}

bool WriteRenderer(const QString& settingsFolder, const QString& renderer, QString& error)
{
    QStringList lines;
    QFile in(GraphicsFile(settingsFolder));
    if (in.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        lines = QString::fromUtf8(in.readAll()).split(QLatin1Char('\n'));
        in.close();
        if (!lines.isEmpty() && lines.last().isEmpty())
        {
            lines.removeLast();
        }
    }
    const QString wanted = QStringLiteral("renderer = ") + renderer;
    bool replaced = false;
    for (QString& line : lines)
    {
        if (IsRendererLine(line))
        {
            line = wanted;
            replaced = true;
        }
    }
    if (!replaced)
    {
        lines << wanted;
    }
    QSaveFile out(GraphicsFile(settingsFolder));
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text) || out.write((lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8()) < 0 ||
        !out.commit())
    {
        error = QStringLiteral("The renderer couldn't be saved in %1: %2")
                    .arg(QDir::toNativeSeparators(GraphicsFile(settingsFolder)), out.errorString());
        return false;
    }
    return true;
}
