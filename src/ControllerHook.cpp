#include <spdlog/spdlog.h>

#include "ModFramework.hpp"
#include "ControllerHook.hpp"
#include "TU8Debug.hpp"

static ControllerHook* g_controllerHook{ nullptr };
// TU8 port bisect switch (TU8Debug.ini ControllerHookMode): 0 = normal, 1 = call the game function only
// (no trainer processing at all), 2 = also feed trainer hotkeys but never modify the game's device data.
static int g_controllerHookMode{ 0 };

bool ControllerHook::m_hooked{ false };
bool ControllerHook::m_is_ignoring_input{ false };

ControllerHook::ControllerHook()
{
	if (g_controllerHook == nullptr && tu8debug::flag("DisableControllerHook")) {
		spdlog::warn("ControllerHook disabled by TU8Debug.ini");
		return;
	}
	if (g_controllerHook == nullptr) {
		g_controllerHookMode = GetPrivateProfileIntA("Debug", "ControllerHookMode", 0, tu8debug::ini_path());
		spdlog::info("ControllerHook mode {}", g_controllerHookMode);
		if (hook()) {
			spdlog::info("ControllerHook hooked successfully.");
			g_controllerHook = this;
		}
		else {
			spdlog::info("ControllerHook failed to hook.");
		}
	}
}

ControllerHook::~ControllerHook()
{
	if (m_controllerUpdateHook) {
		m_controllerUpdateHook->remove();
		m_controllerUpdateHook.reset();
	}

	g_controllerHook = nullptr;
}

bool ControllerHook::hook()
{
	const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandle(0));
	const uintptr_t sub14288CD10Fn = base + 0x27F8A30; // TU8 (TU6 0x288CD10, constant -0x942E0 shift of the surrounding HID code)

	m_controllerUpdateHook = std::make_unique<FunctionHook>(sub14288CD10Fn, &Sub14288CD10);

	m_hooked = m_controllerUpdateHook->create();

	return m_hooked;
}

void ControllerHook::Sub14288CD10(uintptr_t uknPtr, dmc5::HIDGamePadDevice*& gamePadDeviceP, uint64_t uknArg, uint64_t uknIndex)
{
	const auto Sub14288CD10Fn = g_controllerHook->m_controllerUpdateHook->get_original<decltype(Sub14288CD10)>();
	Sub14288CD10Fn(uknPtr, gamePadDeviceP, uknArg, uknIndex);

	if (g_controllerHookMode == 1) {
		return;
	}

	// TU8 port diagnostics: show what this hook sees (the target address was derived, not matched 1:1)
	{
		static uint64_t calls = 0;
		static uint32_t last_buttons = 0xFFFFFFFF;
		++calls;
		const uint32_t btn = gamePadDeviceP ? (uint32_t)gamePadDeviceP->buttons : 0xDEADu;
		if (calls == 1 || calls % 3000 == 0 || (btn != last_buttons && btn != 0 && btn != 0xDEADu)) {
			spdlog::info("[ControllerHook] call {} dev {:x} arg {:x} idx {:x} buttons {:x} ignoring {}",
				calls, (uintptr_t)gamePadDeviceP, uknArg, uknIndex, btn, m_is_ignoring_input);
		}
		last_buttons = btn;
	}

	if (gamePadDeviceP) {
		g_framework->on_gamepad_keys(*gamePadDeviceP);

		if(m_is_ignoring_input && g_controllerHookMode != 2)
		{
			gamePadDeviceP->buttons = 0;
			gamePadDeviceP->buttonsDown = 0;
			gamePadDeviceP->buttonsUp = 0;
			gamePadDeviceP->triggerL = 0.0f;
			gamePadDeviceP->triggerR = 0.0f;
		}
	}
}
