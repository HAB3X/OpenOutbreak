#include "file_window.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>

#include <QPointer>

namespace {
constexpr SDL_DialogFileFilter discs[] = {{"Disc Images", "iso;img;bin;cue"}, {"All Files", "*"}}, cards[] = {{"PS2 Memory Cards", "ps2"}};

struct Question {
    QPointer<QObject> context;
    std::function<void(const QString &, const QString &)> chosen;
};

// SDL may call this in a thread of its own
void SDLCALL answered(void *data, const char *const *files, int) {
    const std::unique_ptr<Question> question(static_cast<Question *>(data));
    const QString path = files && *files ? QString::fromUtf8(*files) : QString(), fault = files ? QString() : QString::fromUtf8(SDL_GetError());
    if (question->context)
        QMetaObject::invokeMethod(question->context, [chosen = question->chosen, path, fault] { chosen(path, fault); }, Qt::QueuedConnection);
}
}

void showFileWindow(FileKind kind, QObject *context, std::function<void(const QString &, const QString &)> chosen) {
    const SDL_DialogFileFilter *const filters = kind == FileKind::Card ? cards : discs;
    const int count = int(kind == FileKind::Card ? std::size(cards) : std::size(discs));
    SDL_ShowOpenFileDialog(answered, new Question{context, std::move(chosen)}, nullptr, filters, count, nullptr, false);
}
