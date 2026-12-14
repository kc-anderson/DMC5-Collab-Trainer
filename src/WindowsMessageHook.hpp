#pragma once

#include <functional>

#include <Windows.h>

#define RE_TOGGLE_CURSOR WM_APP + 1

// This type of hook replaces a windows message procedure so that it can intercept
// messages sent to the window.
class WindowsMessageHook {
public:
    std::function<bool(HWND&, UINT&, WPARAM&, LPARAM&)> on_message;

    WindowsMessageHook() = delete;
    WindowsMessageHook(const WindowsMessageHook& other) = delete;
    WindowsMessageHook(WindowsMessageHook&& other) = delete;
    WindowsMessageHook(HWND wnd);
    virtual ~WindowsMessageHook();

    // This gets called automatically by the destructor but you can call it
    // explicitly if you need to remove the message hook for some reason.
    bool remove();

    auto is_valid() const {
        return m_original_proc != nullptr;
    }

    auto get_original() const {
        return m_original_proc;
    }

    // TU8 port: l_param = 1 marks the message as a mod's own ("internal") cursor request, the same convention
    // REFramework uses. With l_param = 0, REFramework (which uses the same WM_APP+1 message) took the trainer's request
    // for the *game's* cursor state and later restored the wrong state.
    inline void window_toggle_cursor(bool toggle) {
      ::PostMessage(m_wnd, RE_TOGGLE_CURSOR, toggle, 1);
    }

    auto get_window() const {
        return m_wnd;
    }

    WindowsMessageHook& operator=(const WindowsMessageHook& other) = delete;
    WindowsMessageHook& operator=(const WindowsMessageHook&& other) = delete;

private:
    HWND m_wnd;
    WNDPROC m_original_proc;
};