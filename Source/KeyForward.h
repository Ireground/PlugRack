#pragma once

// Windows only: when one of PlugRack's plugin windows has focus, the spacebar is passed to
// REAPER's main window so play/stop keeps working. Does nothing on other systems.
namespace KeyForward
{
    void addWindow (void* nativeHandle);
    void removeWindow (void* nativeHandle);
}
