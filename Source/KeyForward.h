#pragma once
#include <functional>

// Windows only: when one of PlugRack's plugin windows has focus, the spacebar is passed to
// REAPER's main window so play/stop keeps working. Does nothing on other systems.
namespace KeyForward
{
    void addWindow (void* nativeHandle);
    void removeWindow (void* nativeHandle);

    // PlugRack's own window: gets Ctrl+Z, Ctrl+Y, Enter, Esc, Del... before REAPER does.
    // The handler receives the Windows key code and returns true if it used the key.
    using Handler = std::function<bool (int keyCode, bool ctrl, bool shift)>;
    void addEditor (void* nativeHandle, Handler);
    void removeEditor (void* nativeHandle);
}
