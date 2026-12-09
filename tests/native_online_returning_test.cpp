// A returning player (a name already saved) opens NETWORK PLAY after pressing Escape earlier (START on the way to the title menu): the keys and clicks
// left unread in the queues must not read as a Back on the screen's first frame (which sent the player back to the title menu)
#include "online_stubs.h"

#include <unistd.h>

using namespace Online;

int main()
{
    char folder[] = "/tmp/native_online_returning_XXXXXX";
    if (mkdtemp(folder) == nullptr)
    {
        return 2;
    }
    UseFolder(folder);
    Rules::AddSettings();
    Rules::UseSinglePlay([]() { return false; });
    static const NativeOnline::Layout layout = {.game = Game::File2, .cancel = 0x5433D0};
    NativeOnline::Use(layout);
    std::string problem;
    CHECK(SetUsername("Kevin", problem));

    constexpr int KeyEscape = 41;
    g_keys.push_back(KeyEscape);
    g_keys.push_back(KeyEscape);
    g_typed = "abc";
    Click(300, 200);
    g_events.push_back({PS2_MOUSE_WHEEL_DOWN, {0.5f, 0.5f}});

    Frames(3);
    CHECK(NativeOnline::Open());
    CHECK(g_cancelCalls == 0);
    CHECK(Has("NETWORK PLAY") && Has("HOST") && Has("JOIN"));
    CHECK(!NativeOnline::Look().entryOpen);

    // Escape pressed on the screen itself is still Back: the title menu again
    g_keys.push_back(KeyEscape);
    Frames(1);
    CHECK(g_cancelCalls == 1 && !NativeOnline::Open());
    return g_failures == 0 ? 0 : 1;
}
