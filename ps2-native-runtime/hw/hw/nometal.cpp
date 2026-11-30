// Metal's device where there's no Metal (not an Apple host): none, so the hardware renderer draws through OpenGL
#include "gpudevice.h"

namespace NativeGraphics
{
std::unique_ptr<GpuDevice> MakeMetalDevice(HardwareStats&, const Gs::Gs&) { return nullptr; }
}
