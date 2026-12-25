// A presenter that shows nothing, for a headless run that draws with the Vulkan renderer (display.cpp): the GPU renderer needs a
// presenter for its interface, and Vulkan has no window or presenter of its own until step V4 (docs/vulkan.md). A replay
// (--gs-replay) reads its pictures back from the renderer, so it needs none.
#include "presenter.h"

namespace Ps2
{
namespace
{
class NullPresenter : public Presenter
{
public:
    explicit NullPresenter(NativeGraphics::GpuApi api) : api_(api) {}
    NativeGraphics::GpuApi RendererApi() const override { return api_; }
    SDL_WindowFlags PrepareWindow() override { return 0; }
    bool Open(SDL_Window*, bool) override { return true; }
    bool OpenRenderer() override { return true; }
    void RenderThreadStart() override {}
    void SetVsync(bool) override {}
    void UseShown(NativeGraphics::ShownTexture&) override {}
    void UsePixels(const Gs::DisplayImage&) override {}
    void PictureSize(u32* width, u32* height) const override
    {
        *width = 0;
        *height = 0;
    }
    void* Present(const WindowFrame&, bool) override { return nullptr; }
    void DropFence(void*) override {}
    bool Capture(const WindowFrame&, bool, std::vector<u32>&) override { return false; }
    Ui::OverlayDevice* Overlay() override { return nullptr; }

private:
    NativeGraphics::GpuApi api_;
};
}

std::unique_ptr<Presenter> MakeNullPresenter(NativeGraphics::GpuApi api) { return std::make_unique<NullPresenter>(api); }
}
