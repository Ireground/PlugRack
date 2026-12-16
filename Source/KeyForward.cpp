#include "KeyForward.h"

#ifdef _WIN32
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
 #include <vector>
 #include <algorithm>
 #include <cwchar>

namespace
{
    LRESULT CALLBACK keyHook (int code, WPARAM wp, LPARAM lp);
    std::vector<HWND> windows;
    struct Editor { HWND window; KeyForward::Handler handler; };
    std::vector<Editor> editors;
    std::vector<WPARAM> eaten;        // keys whose release we swallow too
    HHOOK hook = nullptr;

    void startHook() { if (hook == nullptr) hook = SetWindowsHookExW (WH_KEYBOARD, keyHook, nullptr, GetCurrentThreadId()); }
    void stopHookIfUnused()
    {
        if (! windows.empty() || ! editors.empty() || hook == nullptr) return;
        UnhookWindowsHookEx (hook);
        hook = nullptr;
    }

    bool isOurs (HWND w)
    {
        const HWND root = GetAncestor (w, GA_ROOT);
        return std::find (windows.begin(), windows.end(), root) != windows.end();
    }

    bool isTextField (HWND f)
    {
        if (f == nullptr) return false;
        wchar_t cls[96] = {};
        GetClassNameW (f, cls, 95);
        return std::wcsstr (cls, L"Edit") != nullptr || std::wcsstr (cls, L"EDIT") != nullptr;
    }

    HWND reaperMain()
    {
        if (HWND h = FindWindowW (L"REAPERwnd", nullptr))
            return h;
        // not REAPER (or a different class name): use whatever owns PlugRack's own window
        for (auto w : windows)
            if (HWND owner = GetAncestor (w, GA_ROOTOWNER); owner != nullptr && owner != w)
                return owner;
        return nullptr;
    }

    LRESULT CALLBACK keyHook (int code, WPARAM wp, LPARAM lp)
    {
        if (code == HC_ACTION && (GetKeyState (VK_MENU) & 0x8000) == 0)
        {
            const bool up = (lp & 0x80000000) != 0;
            if (up)
            {
                if (auto it = std::find (eaten.begin(), eaten.end(), wp); it != eaten.end()) { eaten.erase (it); return 1; }
            }
            else if (const HWND focus = GetFocus())
                for (size_t i = 0; i < editors.size(); ++i)
                    if (focus == editors[i].window || IsChild (editors[i].window, focus))
                    {
                        const auto handler = editors[i].handler;      // a copy: the key may close the editor
                        if (handler ((int) wp, (GetKeyState (VK_CONTROL) & 0x8000) != 0, (GetKeyState (VK_SHIFT) & 0x8000) != 0))
                        {
                            if (std::find (eaten.begin(), eaten.end(), wp) == eaten.end()) eaten.push_back (wp);
                            return 1;
                        }
                        break;
                    }
        }
        if (code == HC_ACTION && wp == VK_SPACE
            && (GetKeyState (VK_CONTROL) & 0x8000) == 0 && (GetKeyState (VK_MENU) & 0x8000) == 0)
        {
            const HWND fg = GetForegroundWindow();
            if (fg != nullptr && isOurs (fg) && ! isTextField (GetFocus()))
                if (const HWND target = reaperMain())
                {
                    const bool up = (lp & 0x80000000) != 0;
                    PostMessageW (target, up ? WM_KEYUP : WM_KEYDOWN, wp, lp);
                    return 1;   // the plugin doesn't see it
                }
        }
        return CallNextHookEx (hook, code, wp, lp);
    }
}

void KeyForward::addWindow (void* h)
{
    if (h == nullptr) return;
    windows.push_back ((HWND) h);
    startHook();
}

void KeyForward::removeWindow (void* h)
{
    windows.erase (std::remove (windows.begin(), windows.end(), (HWND) h), windows.end());
    stopHookIfUnused();
}

void KeyForward::addEditor (void* h, Handler f)
{
    if (h == nullptr) return;
    editors.push_back ({ (HWND) h, std::move (f) });
    startHook();
}

void KeyForward::removeEditor (void* h)
{
    editors.erase (std::remove_if (editors.begin(), editors.end(), [h] (const Editor& e) { return e.window == (HWND) h; }), editors.end());
    stopHookIfUnused();
}

#else
void KeyForward::addWindow (void*) {}
void KeyForward::removeWindow (void*) {}
void KeyForward::addEditor (void*, Handler) {}
void KeyForward::removeEditor (void*) {}
#endif
