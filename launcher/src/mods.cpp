#include "mods.h"

#include "../../drawing/texture_name.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>

namespace {
// What a mod changes, in words that are the same for the same thing
QStringList changes(const Mod &mod) {
    QStringList all;
    for (const QString &name : mod.textures)
        all << name.section(u'-', 0, 1);
    for (const ModModel &model : mod.models)
        all << model.replaces;
    return all;
}
}

QList<Mod> Mods::all() const {
    QFile file(m_home + QStringLiteral("/mods.json"));
    QList<Mod> mods;
    if (!file.open(QIODevice::ReadOnly))
        return mods;
    for (const QJsonValue &value : QJsonDocument::fromJson(file.readAll()).array()) {
        const QJsonObject one = value.toObject();
        Mod mod;
        mod.id = one[QStringLiteral("id")].toString();
        mod.name = one[QStringLiteral("name")].toString();
        mod.source = one[QStringLiteral("source")].toString();
        mod.content = one[QStringLiteral("content")].toString().toLatin1();
        mod.isOn = one[QStringLiteral("on")].toBool();
        for (const QJsonValue &game : one[QStringLiteral("games")].toArray())
            mod.games << game.toInt();
        mod.textures = one[QStringLiteral("textures")].toVariant().toStringList();
        mod.texturesSeen = one[QStringLiteral("texturesSeen")].toInt();
        mod.size = one[QStringLiteral("size")].toInteger();
        for (const QJsonValue &entry : one[QStringLiteral("models")].toArray()) {
            const QJsonObject model = entry.toObject();
            mod.models << ModModel{model[QStringLiteral("file")].toString(), model[QStringLiteral("replaces")].toString(), model[QStringLiteral("canReplace")].toVariant().toStringList()};
        }
        if (!mod.id.isEmpty() && !mod.id.contains(u'/') && QDir(folderOf(mod.id)).exists())      // one whose folder has gone is no more
            mods << mod;
    }
    return mods;
}

bool Mods::keep(const QList<Mod> &mods) const {
    QJsonArray list;
    for (const Mod &mod : mods) {
        QJsonArray games, models;
        for (const int game : {1, 2})
            if (mod.games.contains(game))
                games << game;
        for (const ModModel &model : mod.models)
            models << QJsonObject{{QStringLiteral("file"), model.file}, {QStringLiteral("replaces"), model.replaces}, {QStringLiteral("canReplace"), QJsonArray::fromStringList(model.canReplace)}};
        list << QJsonObject{{QStringLiteral("id"), mod.id}, {QStringLiteral("name"), mod.name}, {QStringLiteral("source"), mod.source},
                            {QStringLiteral("content"), QString::fromLatin1(mod.content)}, {QStringLiteral("on"), mod.isOn}, {QStringLiteral("games"), games},
                            {QStringLiteral("textures"), QJsonArray::fromStringList(mod.textures)}, {QStringLiteral("texturesSeen"), mod.texturesSeen}, {QStringLiteral("size"), mod.size},
                            {QStringLiteral("models"), models}};
    }
    QSaveFile file(m_home + QStringLiteral("/mods.json"));
    return QDir().mkpath(m_home) && file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(list).toJson(QJsonDocument::Compact)) > 0 && file.commit();
}

bool Mods::add(Mod mod, const QString &ready, const QString &instead) const {
    QList<Mod> mods = all();
    if (!QDir().mkpath(m_home + QStringLiteral("/mods")) || !QDir().rename(ready, folderOf(mod.id)))
        return false;
    const auto old = std::find_if(mods.begin(), mods.end(), [&instead](const Mod &one) { return one.id == instead; });
    if (old == mods.end())
        return keep(QList<Mod>{mod} + mods);
    mod.name = old->name;
    mod.isOn = old->isOn;
    for (qsizetype i = 0; i < std::min(mod.models.size(), old->models.size()); i++)
        if (mod.models[i].canReplace.contains(old->models[i].replaces))
            mod.models[i].replaces = old->models[i].replaces;
    *old = mod;
    return keep(mods) && QDir(folderOf(instead)).removeRecursively();
}

QString Mods::twinOf(const QList<Mod> &mods, const Mod &mod) {
    const QSet<QString> textures(mod.textures.begin(), mod.textures.end());
    for (const Mod &one : mods)
        if (one.content == mod.content || (!textures.isEmpty() && one.source == mod.source && QSet<QString>(one.textures.begin(), one.textures.end()) == textures))
            return one.id;
    return {};
}

void Mods::clearUnfinished() const {
    const QDir folder(m_home + QStringLiteral("/mods"));
    for (const QString &name : folder.entryList({QStringLiteral(".new-*")}, QDir::Dirs | QDir::Hidden))
        QDir(folder.filePath(name)).removeRecursively();
}

bool Mods::remove(const QString &id) const {
    QList<Mod> mods = all();
    const bool isThere = mods.removeIf([&id](const Mod &mod) { return mod.id == id; }) > 0;
    return isThere && keep(mods) && QDir(folderOf(id)).removeRecursively();
}

Mods::Hidden Mods::hidden(const QList<Mod> &mods, const QString &id) {
    const auto own = std::find_if(mods.begin(), mods.end(), [&id](const Mod &mod) { return mod.id == id; });
    if (own == mods.end() || !own->isOn)
        return {};
    const QStringList list = changes(*own);
    QSet<QString> left(list.begin(), list.end());
    Hidden found;
    for (auto mod = mods.begin(); mod != own; mod++) {
        if (!mod->isOn || !mod->games.intersects(own->games))
            continue;
        const QStringList theirs = changes(*mod);
        const qsizetype before = left.size();
        left.subtract(QSet<QString>(theirs.begin(), theirs.end()));
        if (left.size() < before)
            found.by << mod->name;
    }
    found.isWhole = left.isEmpty();
    return found;
}

QString Mods::writeList(int game) const {
    QByteArray lines;
    for (const Mod &mod : all()) {
        if (!mod.isOn || !mod.games.contains(game))
            continue;
        const QByteArray folder = QFile::encodeName(folderOf(mod.id)) + '/';
        for (const QString &name : mod.textures)
            lines += "texture\t" + name.toUtf8() + '\t' + folder + "textures/" + name.toUtf8() + ".dds\n";
        for (const ModModel &model : mod.models)
            if (!model.replaces.isEmpty())
                lines += "character\t" + model.replaces.toUtf8() + '\t' + folder + model.file.toUtf8() + '\n';
    }
    const QString path = m_home + QStringLiteral("/mods%1.txt").arg(game);
    QSaveFile file(path);
    if (lines.isEmpty() || !file.open(QIODevice::WriteOnly) || file.write(lines) != lines.size() || !file.commit())
        return {};
    return path;
}
