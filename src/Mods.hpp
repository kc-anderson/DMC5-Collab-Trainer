#pragma once
#include "Mod.hpp"
#include <filesystem>
#include <atomic>
#include "fw-imgui/ui.hpp"
#include "InitPatternsManager.hpp"
#include "events/Events.hpp"
#include "mods/Coroutine/Coroutines.hpp"
class Mods {
public:
    Mods();
    virtual ~Mods() {}

    std::optional<std::string> on_initialize(const bool& load_configs);

    void on_frame() const;
    void on_draw_ui() const;
    void on_draw_debug_ui() const;
    void draw_entry(Mod* mod);
    Mod* get_mod(const std::string& modName) const;
    const std::string& get_focused_mod() const;
    void set_focused_mod(const std::string& modName) const;
    void on_pagelist_ui(int page, float indent = 0.f);
    void save_mods();
    void load_mods(const std::optional<utility::Config>& cfg = std::nullopt) const;
    /*void static addressseek();
    std::string get_module_path(void* address) const;*/
    auto& get_config()
    {
        return m_config;
    }

	// TU8 port: names of mods that failed on_initialize() and were disabled
	const auto& get_failed_mods() const {
		return m_failed_mods;
	}

	const auto& get_mods() const {
        return m_mods;
    }

private:
    mutable std::string m_focused_mod;
    std::vector<std::unique_ptr<Mod>> m_mods;
    std::vector<std::string> m_failed_mods;
    utility::Config m_config;

    std::unique_ptr<Coroutines::Coroutine<void(Mods::*)(), Mods*>> m_init_sdk_coroutine = std::make_unique<Coroutines::Coroutine<void(Mods::*)(), Mods*>>(&Mods::init_sdk, true, true);

    std::atomic<bool> m_all_initialized{ false };
    std::atomic<bool> m_sdk_init_started{ false };

    void init_sdk()
    {
        if (!m_all_initialized.load()) {
            return;
        }
        // TU8 port: with current REFramework the trainer initializes earlier in the boot, and this
        // coroutine's first tick can run before the game's managers exist (InputSystem then called
        // get_object_method on a null app.PadInput and crashed). Keep retrying until the pad input exists.
        auto pad_manager = reframework::get_globals()->get("app.PadManager");
        if (pad_manager == nullptr || *(uintptr_t*)((uintptr_t)pad_manager + 0x60) == 0) {
            return;
        }
        // the hooked game function can run on several job threads at once: only one may do the init
        bool expected = false;
        if (!m_sdk_init_started.compare_exchange_strong(expected, true)) {
            return;
        }
        spdlog::info("[TU8] game managers ready, running on_sdk_init");
        for (const auto& i : m_mods)
            if (!i->init_failed())
                i->on_sdk_init();
        m_init_sdk_coroutine->stop();
        m_init_sdk_coroutine = nullptr;
    }
};