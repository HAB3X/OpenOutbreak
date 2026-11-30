// Metal's presenter where there's no Metal (not an Apple host): none, so OpenGL's draws the window (display.cpp)
#include "presenter.h"

namespace Ps2
{
std::unique_ptr<Presenter> MakeMetalPresenter() { return nullptr; }
}
