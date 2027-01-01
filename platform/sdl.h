// SDL3 gives the window, the keyboard, the controllers and the sound device. It is looked for when one of them is asked for, not when
// the program is built, so the tests, which open none, need no SDL.
#pragma once

#define SDL_MAIN_HANDLED        // the program has its own main
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_metal.h>
#include <SDL3/SDL_vulkan.h>

#define SDL_CALLS(X)                                                                                                     \
    X(SDL_SetMainReady) X(SDL_Init) X(SDL_Quit) X(SDL_GetError) X(SDL_PollEvent) X(SDL_CreateWindow) X(SDL_GetWindowSizeInPixels)    \
    X(SDL_GetWindowFlags) X(SDL_SetWindowFullscreen) X(SDL_SetWindowFullscreenMode) X(SDL_GetDisplayForWindow) X(SDL_GetCurrentDisplayMode)             \
    X(SDL_CreateSurfaceFrom) X(SDL_AddSurfaceAlternateImage) X(SDL_DestroySurface) X(SDL_CreateColorCursor)                   \
    X(SDL_SetCursor) X(SDL_DestroyCursor) X(SDL_SetWindowRelativeMouseMode) X(SDL_ShowCursor) X(SDL_HideCursor) X(SDL_Metal_CreateView) X(SDL_Metal_GetLayer)                                    \
    X(SDL_Vulkan_GetInstanceExtensions) X(SDL_Vulkan_CreateSurface) X(SDL_Vulkan_LoadLibrary) X(SDL_ShowSimpleMessageBox) X(SDL_GetWindowSize) X(SDL_GetKeyFromScancode)       \
    X(SDL_GetKeyName) X(SDL_OpenGamepad) X(SDL_CloseGamepad) X(SDL_GetGamepadID) X(SDL_GetGamepadButton)                 \
    X(SDL_GetGamepadAxis) X(SDL_RumbleGamepad) X(SDL_GetGamepadButtonLabel) X(SDL_GetGamepadType) X(SDL_SetGamepadLED) X(SDL_GetGamepadProperties) X(SDL_GetBooleanProperty) X(SDL_SetHint) X(SDL_PushEvent)              \
    X(SDL_SetWindowSize) X(SDL_GetDisplayUsableBounds) X(SDL_AttachVirtualJoystick) X(SDL_DetachVirtualJoystick) X(SDL_OpenJoystick)                   \
    X(SDL_CloseJoystick) X(SDL_SetJoystickVirtualButton) X(SDL_SetJoystickVirtualAxis) X(SDL_UpdateJoysticks)            \
    X(SDL_OpenAudioDeviceStream) X(SDL_ResumeAudioStreamDevice) X(SDL_PutAudioStreamData) X(SDL_DestroyAudioStream)             \
    X(SDL_GetAudioPlaybackDevices) X(SDL_GetAudioRecordingDevices) X(SDL_GetAudioStreamData) X(SDL_GetAudioDeviceName) X(SDL_GetAudioDeviceFormat) X(SDL_free) X(SDL_GetClipboardText)

typedef struct SdlCalls {
#define X(name) __typeof__(name) *name;
    SDL_CALLS(X)
#undef X
} SdlCalls;
extern SdlCalls sdl;

// Stops the program with a message when SDL3 is not there.
void sdl_load(void);
