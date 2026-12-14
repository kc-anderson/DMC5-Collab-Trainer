#define INITGUID

#include <spdlog/spdlog.h>

#include "ModFramework.hpp"
#include "DInputHook.hpp"
#include "TU8Debug.hpp"

using namespace std;

static DInputHook* g_dinput_hook{ nullptr };

DInputHook::DInputHook(HWND wnd)
    : m_wnd{ wnd },
    m_is_ignoring_input{ false },
    m_do_once{ true }
{
    if (g_dinput_hook == nullptr && tu8debug::flag("DisableDInputHook")) {
        spdlog::warn("DInputHook disabled by TU8Debug.ini");
        return;
    }
    if (g_dinput_hook == nullptr) {
        if (hook()) {
            spdlog::info("DInputHook hooked successfully.");
            g_dinput_hook = this;
        }
        else {
            spdlog::info("DInputHook failed to hook.");
        }
    }
}

DInputHook::~DInputHook() {
    // Explicitly unhook the methods we hooked so we can reset g_dinputHook.
    m_get_device_state_hook.reset();

    g_dinput_hook = nullptr;
}

bool DInputHook::hook() {
    spdlog::info("Entering DInputHook::hook().");

    // All we do here is create an IDirectInputDevice so that we can get the
    // addresses of the methods we want to hook from its vtable.
    using DirectInput8CreateFn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);

    auto dinput8 = LoadLibrary("dinput8.dll");
    auto dinput8_create = (DirectInput8CreateFn)GetProcAddress(dinput8, "DirectInput8Create");

    if (dinput8_create == nullptr) {
        spdlog::info("Failed to find DirectInput8Create.");
        return false;
    }

    spdlog::info("Got DirectInput8Create {:p}", (void*)dinput8_create);

    auto instance = (HINSTANCE)GetModuleHandle(nullptr);
    IDirectInput* dinput{ nullptr };

    if (FAILED(dinput8_create(instance, DIRECTINPUT_VERSION, IID_IDirectInput8W, (LPVOID*)&dinput, nullptr))) {
        spdlog::info("Failed to create IDirectInput.");
        return false;
    }

    spdlog::info("Got IDirectInput {:p}", (void*)dinput);

    IDirectInputDevice* device{ nullptr };

    if (FAILED(dinput->CreateDevice(GUID_SysKeyboard, &device, nullptr))) {
        spdlog::info("Failed to create IDirectInputDevice.");
        dinput->Release();
        return false;
    }

    spdlog::info("Got IDirectInputDevice {:p}", (void*)device);

    // Get the addresses of the methods we want to hook.
    auto get_device_state = (*(uintptr_t**)device)[9];

    spdlog::info("Got IDirectInputDevice::GetDeviceState {:x}", get_device_state);

    device->Release();
    dinput->Release();

    // Hook them.
    m_get_device_state_hook = make_unique<FunctionHook>(get_device_state, (uintptr_t)&DInputHook::get_device_state);

    return m_get_device_state_hook->create();
}

HRESULT DInputHook::get_device_state_internal(IDirectInputDevice* device, DWORD size, LPVOID data) {
    auto original_get_device_state = (decltype(DInputHook::get_device_state)*)m_get_device_state_hook->get_original();

    spdlog::debug("getDeviceState");

    // If we are ignoring input then we call the original to remove buffered    
    // input events from the devices queue without modifying the out parameters.
    if (m_do_once && size == 256) {
        const auto hr_un = device->Unacquire();
        const auto hr_coop = device->SetCooperativeLevel(m_wnd, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
        const auto hr_acq = device->Acquire();
        spdlog::info("[DInputHook] keyboard device {:p}: Unacquire {:x}, SetCooperativeLevel(wnd {:x}) {:x}, Acquire {:x}",
            (void*)device, (uint32_t)hr_un, (uintptr_t)m_wnd, (uint32_t)hr_coop, (uint32_t)hr_acq);

        m_do_once = false;
    }

    auto res = original_get_device_state(device, size, data);

    // TU8 port diagnostics: log each distinct buffer size the game reads once (256 = keyboard).
    {
        static std::atomic<int> logged_sizes{ 0 };
        static DWORD seen[8]{};
        bool known = false;
        const int n = logged_sizes.load();
        for (int i = 0; i < n && i < 8; ++i) known = known || seen[i] == size;
        if (!known && n < 8) {
            seen[n] = size;
            logged_sizes.store(n + 1);
            spdlog::info("[DInputHook] game reads GetDeviceState size {} (result {:x})", size, (uint32_t)res);
        }
    }

    // Check if the input is keyboard
    bool is_input_valid = res == DI_OK && data != nullptr && size == 256;
    if (is_input_valid) {
        s_last_keyboard_read_ms.store(GetTickCount64());
    }

    // TU8 port: hotkeys no longer come from here (the game's buffer is empty on TU8); ModFramework polls the
    // keyboard each frame instead. This hook only blocks the game's keyboard while the menu has focus.

    // Diagnostics: does the game's own keyboard buffer ever contain a pressed key?
    if (is_input_valid) {
        static int s_seen = 0;
        if (s_seen < 20) {
            const auto* k = (const uint8_t*)data;
            for (int i = 0; i < 256; ++i) {
                if (k[i] & 0x80) {
                    ++s_seen;
                    spdlog::info("[DInputHook] game keyboard buffer has DIK {:#04x} down", i);
                    break;
                }
            }
        }
    }

    bool are_menu_keys_down = false;

    auto menu_keys = g_framework->get_menu_key();

    if (is_input_valid && !menu_keys.empty()) { // TU8 port: test the polled keyboard state, not the game buffer
        const auto& polled = g_framework->get_keyboard_state();
        are_menu_keys_down = true;
        for (auto key : menu_keys) {
            are_menu_keys_down = are_menu_keys_down && polled[key];
        }
    }

    // When ignoring or opening the menu we return this error so the game doesn't read the key inputs provided by DInput
    if(is_input_valid && (m_is_ignoring_input || are_menu_keys_down)) 
        res = HRESULT_FROM_WIN32(ERROR_READ_FAULT);

    return res;
}

HRESULT WINAPI DInputHook::get_device_state(IDirectInputDevice* device, DWORD size, LPVOID data) {
    return g_dinput_hook->get_device_state_internal(device, size, data);
}
