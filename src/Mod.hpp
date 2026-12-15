#pragma once
// NOTE(): Doing this because clang-cl now gives
// errors when using __declspec(naked) in x64 
#ifdef __clang__
#define naked __attribute__ ((naked))
#else
#define naked __declspec(naked)
#endif

// Game can't use virtual keys unless the menu is open.
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

#include <vector>
#include <unordered_map>
#include <memory>

#include <imgui/imgui.h>

#include "sdk/ReClass.hpp"
#include "sdk/Offsets.hpp"
#include "utility/Config.hpp"
#include "utility/Scan.hpp"
#include "ModFramework.hpp"
#include "InitPatternsManager.hpp"

class IModValue {
public:
    using Ptr = std::unique_ptr<IModValue>;

    virtual ~IModValue() {};
    virtual bool draw(std::string_view name) = 0;
    virtual void draw_value(std::string_view name) = 0;
    virtual void config_load(const utility::Config& cfg) = 0;
    virtual void config_save(utility::Config& cfg) = 0;
};

// Convenience classes for imgui
template <typename T>
class ModValue : public IModValue {
public:
    using Ptr = std::unique_ptr<ModValue<T>>;

    static auto create(std::string_view config_name, T& default_value = T{}) {
        return std::make_unique<ModValue<T>>(config_name, default_value);
    }

    ModValue(std::string_view config_name, T default_value) 
        : m_config_name{ config_name },
        m_value{ default_value }
    {
    }

    virtual ~ModValue() override {};

    virtual void config_load(const utility::Config& cfg) override {
        auto v = cfg.get<T>(m_config_name);

        if (v) {
            m_value = *v;
        }
    };

    virtual void config_save(utility::Config& cfg) override {
        cfg.set<T>(m_config_name, m_value);
    };

    operator T&() {
        return m_value;
    }

    T& value() {
        return m_value;
    }

    const auto& get_config_name() const {
        return m_config_name;
    }

protected:
    T& m_value{};
    std::string m_config_name{ "Default_ModValue" };
};

class ModToggle : public ModValue<bool> {
public:
    using Ptr = std::unique_ptr<ModToggle>;

    ModToggle(std::string_view config_name, bool default_value) 
        : ModValue<bool>{ config_name, default_value } 
    { 
    }

    static auto create(std::string_view config_name, bool default_value = false) {
        return std::make_unique<ModToggle>(config_name, default_value);
    }

    bool draw(std::string_view name) override {
        ImGui::PushID(this);
        auto ret = ImGui::Checkbox(name.data(), &m_value);
        ImGui::PopID();

        return ret;
    }

    void draw_value(std::string_view name) override {
        ImGui::Text("%s: %i", name.data(), m_value);
    }

    bool toggle() {
        return m_value = !m_value;
    }
};

class ModFloat : public ModValue<float> {
public:
    using Ptr = std::unique_ptr<ModFloat>;

    ModFloat(std::string_view config_name, float default_value) 
        : ModValue<float>{ config_name, default_value } { }

    static auto create(std::string_view config_name, float default_value = 0.0f) {
        return std::make_unique<ModFloat>(config_name, default_value);
    }

    bool draw(std::string_view name) override {
        ImGui::PushID(this);
        auto ret = ImGui::InputFloat(name.data(), &m_value);
        ImGui::PopID();

        return ret;
    }

    void draw_value(std::string_view name) override {
        ImGui::Text("%s: %f", name.data(), m_value);
    }
};

class ModSlider : public ModFloat {
public:
    using Ptr = std::unique_ptr<ModSlider>;

    static auto create(std::string_view config_name, float mn = 0.0f, float mx = 1.0f, float default_value = 0.0f) {
        return std::make_unique<ModSlider>(config_name, mn, mx, default_value);
    }

    ModSlider(std::string_view config_name, float mn = 0.0f, float mx = 1.0f, float default_value = 0.0f)
        : ModFloat{ config_name, default_value },
        m_range{ mn, mx }
    {
    }

    bool draw(std::string_view name) override {
        ImGui::PushID(this);
        auto ret = ImGui::SliderFloat(name.data(), &m_value, m_range.x, m_range.y);
        ImGui::PopID();

        return ret;
    }

    void draw_value(std::string_view name) override {
        ImGui::Text("%s: %f [%f, %f]", name.data(), m_value, m_range.x, m_range.y);
    }

    auto& range() {
        return m_range;
    }

protected:
    Vector2f m_range{ 0.0f, 1.0f };
};

class ModInt32 : public ModValue<int32_t> {
public:
    using Ptr = std::unique_ptr<ModInt32>;

    static auto create(std::string_view config_name, uint32_t default_value = 0) {
        return std::make_unique<ModInt32>(config_name, default_value);
    }

    ModInt32(std::string_view config_name, uint32_t default_value = 0)
        : ModValue{ config_name, static_cast<int>(default_value) }
    {
    }

    bool draw(std::string_view name) override {
        ImGui::PushID(this);
        auto ret = ImGui::InputInt(name.data(), &m_value);
        ImGui::PopID();

        return ret;
    }

    void draw_value(std::string_view name) override {
        ImGui::Text("%s: %i", name.data(), m_value);
    }
};

class ModKey: public ModInt32 {
public:
    using Ptr = std::unique_ptr<ModKey>;

    static auto create(std::string_view config_name, int32_t default_value = UNBOUND_KEY) {
        return std::make_unique<ModKey>(config_name, default_value);
    }

    ModKey(std::string_view config_name, int32_t default_value = UNBOUND_KEY)
        : ModInt32{ config_name, static_cast<uint32_t>(default_value) }
    {
    }

    bool draw(std::string_view name) override {
        if (name.empty()) {
            return false;
        }

        ImGui::PushID(this);
        ImGui::Button(name.data());

        if (ImGui::IsItemHovered()) {
            auto& keys = g_framework->get_keyboard_state();

            for (auto k = 0; k < keys.size(); ++k) {
                if (keys[k]) {
                    m_value = is_erase_key(k) ? UNBOUND_KEY : k;
                    break;
                }
            }

            ImGui::SameLine();
            ImGui::Text("Press any key");
        }
        else {
            ImGui::SameLine();

            if (m_value >= 0 && m_value <= 255) {
                ImGui::Text("%i", m_value);
            }
            else {
                ImGui::Text("Not bound");
            }
        }

        ImGui::PopID();

        return true;
    }

    bool is_key_down() const {
        if (m_value < 0 || m_value > 255) {
            return false;
        }

        return g_framework->get_keyboard_state()[(uint8_t)m_value] != 0;
    }

    bool is_key_down_once() {
        auto down = is_key_down();

        if (!m_was_key_down && down) {
            m_was_key_down = true;
            return true;
        }

        if (!down) {
            m_was_key_down = false;
        }

        return false;
    }

    bool is_erase_key(int k) const {
        switch (k) {
        case DIK_ESCAPE:
        case DIK_BACKSPACE:
            return true;

        default:
            return false;
        }
    }

    static constexpr int32_t UNBOUND_KEY = -1;

protected:
    bool m_was_key_down{ false };
};

class Mod {
protected:
    using ValueList = std::vector<std::reference_wrapper<IModValue>>;

public:
    enum Page : uint32_t {
        Page_None,
        Page_Breaker,
        Page_Wiresnatch,
        Page_Nero,
        Page_DanteSDT,
        Page_DanteCheat,
        Page_CommonCheat,
        Page_VergilSDT,
        Page_VergilTrick,
        Page_VergilDoppel,
        Page_VergilCheat,
        Page_VergilVFXSettings,
        Page_GameMode,
        Page_BloodyPalace,
        Page_Balance,
        Page_Enemies,
        Page_Encounters,
        Page_Camera,
        Page_QOL,
        Page_Mechanics,
        Page_EnemyStep,
        Page_Animation,
        Page_Taunt, 
        Page_Gilver,
		Page_SecretMission,
        Page_Count
    };

    enum Input {
		Input_Sword         = 0x1,
		Input_Gun           = 0x2,
		Input_Jump          = 0x4,
		Input_Taunt         = 0x8,
		Input_LockOn        = 0x10,
        Input_ChangeTarget  = 0x20,
        Input_DPad          = 0x40,
        Input_DevilTrigger  = 0x80,
        Input_DPadUp        = 0x100,
        Input_DPadDown      = 0x200,
        Input_DPadLeft      = 0x400,
        Input_DPadRight     = 0x800, 
        Input_Style         = 0x1000,
        Input_RightTrigger  = 0x4000,
        Input_LeftTrigger   = 0x2000,
        Input_ResetCamera   = 0x8000,
        Input_SDT           = 0x10000
    };

	static inline std::unique_ptr<InitPatternsManager> m_patterns_cache = nullptr;

	// TU8 port: managed methods whose old byte patterns no longer hit the right function on TU8.
	// on_initialize runs on the trainer's own thread, possibly before the game's VM is up, so the TDB/VM
	// (sdk::find_method_definition) must NOT be used here: it invokes managed code (get_FullName) and crashed
	// in the VM's stack scan. Instead: fixed RVAs taken from the TU8 il2cpp dump, used only when the exe's PE
	// timestamp is the TU8 build they came from; otherwise the fallback byte pattern.
	static constexpr uint32_t TU8_EXE_TIMESTAMP = 0x6A8B9C06;

	static bool is_known_tu8_exe() {
		static const bool known = [] {
			auto base = (uintptr_t)GetModuleHandle(nullptr);
			auto dos = (IMAGE_DOS_HEADER*)base;
			auto nt = (IMAGE_NT_HEADERS64*)(base + dos->e_lfanew);
			const bool ok = nt->FileHeader.TimeDateStamp == TU8_EXE_TIMESTAMP;
			spdlog::info("[TU8] exe timestamp {:X} ({})", nt->FileHeader.TimeDateStamp, ok ? "known TU8 build" : "unknown build, using patterns only");
			return ok;
		}();
		return known;
	}

	// TU8 port: target of a relative jump/call, from the instruction's own displacement (PORTING rule 3).
	// disp_addr: address of the rel8/rel32, next_insn: address of the following instruction. Must run before a hook
	// covers those bytes: refuses (nullopt) if a trainer hook's jmp already overlaps them. TU8.1-TU8.6 read several
	// displacements after hooking, i.e. MinHook's jmp bytes (DoppelWeaponSwitcher JJdC calls -> the JJC crash).
	static std::optional<uintptr_t> rel_target(uintptr_t disp_addr, int disp_size, uintptr_t next_insn) {
		if (FunctionHook::patched_bytes(disp_addr, (size_t)disp_size)) {
			spdlog::error("[TU8] rel_target: displacement at {:x} is already overwritten by a hook",
				disp_addr - (uintptr_t)GetModuleHandle(nullptr));
			return std::nullopt;
		}
		const int64_t disp = disp_size == 1 ? *(const int8_t*)disp_addr : *(const int32_t*)disp_addr;
		return next_insn + disp;
	}

	static std::optional<uintptr_t> find_method_addr(std::string_view type_name, std::string_view method) {
		struct Entry { std::string_view type, method; uint32_t rva; };
		static constexpr Entry table[] = {
			{ "System.Collections.Generic.List`1<app.EnemyManager.EnemyPrefabManager.EnemyPrefabInfo>", "Add", 0x2051030 },
			{ "app.ui3500GUI", "doOnClosed", 0x1269440 },
			{ "app.PlayerVergilPL", "updateCommandType", 0x46DD00 },
			{ "app.fsm2.player.pl0800.StartJudgementCutEnd", "update", 0x328720 },
			{ "app.EnemyManager", "requestAddObject", 0x18C4630 },
			{ "app.PlayerCameraController", "RequestBossCamera", 0xC0F7F0 },
			{ "app.player.pl0300.PlayerVergil", "checkDevilTriggerCancel", 0xA0ED70 },
			{ "app.player.pl0300.PlayerVergil", "updateLockOnTargetOnEnemy", 0xA00AC0 },
			{ "app.fsm2.player.PositionControllerAction", "updatePosition", 0x67CB00 },
			{ "app.PlayerVergilPL", "checkAirTrick", 0x5CBED0 },
			{ "app.fsm2.player.pl0800.TrickAction", "getRange", 0x1C1FBB0 },
			{ "app.ui2120GUI", "setupCostumeList", 0x380450 },
		};
		if (!is_known_tu8_exe()) {
			return std::nullopt;
		}
		for (const auto& e : table) {
			if (e.type == type_name && e.method == method) {
				spdlog::info("[TU8] {}::{} -> DevilMayCry5.exe+{:X}", type_name, method, e.rva);
				return (uintptr_t)GetModuleHandle(nullptr) + e.rva;
			}
		}
		spdlog::error("[TU8] method {}::{} not in the TU8 table", type_name, method);
		return std::nullopt;
	}

	// Same, but falls back to a TU8 byte pattern on an unknown exe build.
	static std::optional<uintptr_t> find_method_addr(std::string_view type_name, std::string_view method, const std::string& fallback_pattern) {
		if (auto fn = find_method_addr(type_name, method)) {
			return fn;
		}
		auto res = m_patterns_cache->find_addr(g_framework->get_module().as<HMODULE>(), fallback_pattern);
		if (res) {
			spdlog::info("[TU8] {}::{} resolved by fallback pattern -> DevilMayCry5.exe+{:X}", type_name, method, *res - g_framework->get_module().as<uintptr_t>());
		}
		return res;
	}

    virtual ~Mod() {};
    virtual std::string_view get_name() const { return "UnknownMod"; };
    // can be used for ModValues, like Mod_ValueName
    virtual std::string generate_name(std::string_view name) { return std::string{ get_name() } + "_" + name.data(); }

	// Wrapper for easy install of hooks.
	// \param offset : offset from game exe base where hook will be installed 
	// \param hook : FunctionHook object instance
	// \param detour : Function pointer to your naked detour function.
	// if your detour function is called my_detour then just pass &my_detour
	// \param ret : Pointer to a variable that will get return address
	// \param next_instruction_offset : Optional offset to the next instruction to calculate return address automatically
	// leave this blank to get return address from minhook, note that minhook copies overwritten bytes automatically.
	inline bool install_hook_offset(ptrdiff_t offset, std::unique_ptr<FunctionHook>& hook, void* detour, uintptr_t* ret, ptrdiff_t next_instruction_offset = 0) {
		uintptr_t base = g_framework->get_module().as<uintptr_t>();
		uintptr_t location = base + offset;
#ifdef _DEBUG
		if (hook) {
			throw std::runtime_error("Install hook called multiple times with same instance\n");
		}
		printf("Installing offset hook at location: %p\n", location);
#endif
		hook = std::make_unique<FunctionHook>(location, detour);
		// TU8 port: the return slot must be valid before the hook goes live. 1.23ca set it after create(); a game
		// thread running through the site in between (create() even writes a log line) jumped to 0.
		const uintptr_t prev_ret = *ret;
		if (next_instruction_offset) {
			*ret = location + next_instruction_offset;
		}
		else {
			*ret = hook->get_original(); // the trampoline exists once MH_CreateHook succeeded
		}
		hook->set_ret_slot(ret); // TU8 port: checked by the crash report
		if (!hook->create()) {
			*ret = prev_ret;
			spdlog::error("Failed to create hook!");
			return false;
		}
		return true;
	}

	// same deal but using absolute address
	inline bool install_hook_absolute(uintptr_t location, std::unique_ptr<FunctionHook>& hook, void* detour, uintptr_t* ret, ptrdiff_t next_instruction_offset = 0) {
#ifdef _DEBUG
		if (hook) {
			throw std::runtime_error("Install hook called multiple times with same instance\n");
		}
		printf("Installing absolute hook at location: %p\n", location);
#endif
		hook = std::make_unique<FunctionHook>(location, detour);
		// TU8 port: the return slot must be valid before the hook goes live. 1.23ca set it after create(); a game
		// thread running through the site in between (create() even writes a log line) jumped to 0.
		const uintptr_t prev_ret = *ret;
		if (next_instruction_offset) {
			*ret = location + next_instruction_offset;
		}
		else {
			*ret = hook->get_original(); // the trampoline exists once MH_CreateHook succeeded
		}
		hook->set_ret_slot(ret); // TU8 port: checked by the crash report
		if (!hook->create()) {
			*ret = prev_ret;
			spdlog::error("Failed to create hook!");
			return false;
		}
		return true;
	}

    //Calls after all mods has been initialized; Should be pure virtual but then i need to override this in all mods.............
    virtual void after_all_inits() {};

    //Do all sdk::get_smth here
    virtual void on_sdk_init() {};

    // Called when ModFramework::initialize finishes in the first render frame
    // Returns an error string if it fails
    virtual std::optional<std::string> on_initialize() { return std::nullopt; }

    // Functionally equivalent, but on_frame will always get called, on_draw_ui can be disabled by ModFramework
    virtual void on_frame() {}
    virtual void on_draw_ui() {}
	virtual void on_draw_debug_ui() {}
    bool* m_is_enabled{ nullptr };
    // TU8 port: set when on_initialize() failed; the mod is then kept out of the UI/config/frame loops.
    std::string m_init_error{};
    bool init_failed() const { return !m_init_error.empty(); }
    //bool& m_is_enabled = *ischecked;
    int m_on_page = Page_None;
    //ModKey modkeytoggle = ModKey("hotkey_on");
    std::string m_full_name_string = "Mod Name";
    std::string m_raw_full_name = "Mod Name";
    std::string m_author_string = "Author Name";
    std::string m_description_string = "Description of the mod.\nNew line commands should work";
    virtual void on_config_load(const utility::Config& cfg) {}
    virtual void on_config_save(utility::Config& cfg) {}
    // Game-specific callbacks
    /*
    virtual void on_pre_update_transform(RETransform* transform) {};
    virtual void on_update_transform(RETransform* transform) {};
    virtual void on_pre_update_camera_controller(RopewayPlayerCameraController* controller) {};
    virtual void on_update_camera_controller(RopewayPlayerCameraController* controller) {};
    virtual void on_pre_update_camera_controller2(RopewayPlayerCameraController* controller) {};
    virtual void on_update_camera_controller2(RopewayPlayerCameraController* controller) {};
    */

  protected:
    const std::string m_prefix_check_box_name = "##";
    const std::string m_prefix_hot_key_name   = "key ";

    std::string m_check_box_name{};
    std::string m_hot_key_name{};

public:
    virtual void init_check_box_info() { return; };
    virtual std::string get_checkbox_name() { return "UnknownMod"; };
	virtual std::string get_hotkey_name() { return "UnknownMod"; };


	virtual void set_up_hotkey() {
        m_raw_full_name = m_full_name_string;

        // Not ideal
        if (m_raw_full_name.size() > 4) {
            if (m_raw_full_name.substr(m_raw_full_name.size() - 4, 4) == " (+)") {
                m_raw_full_name = m_raw_full_name.substr(0, m_raw_full_name.size() - 4);
            }
        }

		g_keyBinds.Get()->AddBind(std::string(get_name()),
			[this]() {

				if (init_failed() || m_is_enabled == nullptr) return;
				*m_is_enabled = !*m_is_enabled;

                {
                    ImGuiToast toast(*m_is_enabled ? ImGuiToastType_Success : ImGuiToastType_Error, 500);

                    toast.set_title("%s: %s", m_raw_full_name.c_str(), *m_is_enabled ? "Activated!" : "Deactivated!");

                    g_framework->queue_notification(toast);
                }
			}, OnState_Press);
	}
};