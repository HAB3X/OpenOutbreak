// The renderer, the one display setting the games' PC menus don't have: graphics.txt's "renderer = metal|hardware|software"
// line in the game's settings folder (the runtime's display.cpp reads it; the game keeps the value when it writes the file
// again). The launcher changes only that line.
#pragma once

#include <QString>
#include <QStringList>

struct RendererChoice
{
    const char* value; // graphics.txt's word
    const char* label;
};

// The renderers this system can use: Metal on Apple-silicon Macs only (the runtime needs an Apple GPU for it), OpenGL and
// software everywhere
QList<RendererChoice> RenderersOffered();
// graphics.txt's renderer; empty when the file doesn't say (the game's own default applies)
QString ReadRenderer(const QString& settingsFolder);
bool WriteRenderer(const QString& settingsFolder, const QString& renderer, QString& error);
