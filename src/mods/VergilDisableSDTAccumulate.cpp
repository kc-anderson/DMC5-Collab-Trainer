#include "VergilDisableSDTAccumulate.hpp"
//clang-format off
bool VergilDisableSDTAccumulate::cheaton{NULL};
uintptr_t VergilDisableSDTAccumulate::jmp_ret{NULL};
uintptr_t VergilDisableSDTAccumulate::func_addr{NULL};

static naked void accumfunc_detour() {
	__asm {
		cmp byte ptr [VergilDisableSDTAccumulate::cheaton], 0
		je originalcode
		jmp skip

		originalcode:
		call qword ptr [VergilDisableSDTAccumulate::func_addr]
		jmp skip

		skip:
		//movzx edx,al
		jmp qword ptr [VergilDisableSDTAccumulate::jmp_ret]
  }


}

//clang-format on
void VergilDisableSDTAccumulate::init_check_box_info() {
  m_check_box_name = m_prefix_check_box_name + std::string(get_name());
  m_hot_key_name   = m_prefix_hot_key_name + std::string(get_name());
}

std::optional<std::string> VergilDisableSDTAccumulate::on_initialize() {
  init_check_box_info();
  m_is_enabled          = &VergilDisableSDTAccumulate::cheaton;
  m_on_page             = Page_VergilSDT;
  m_full_name_string   = "Disable SDT Accumulate";
  m_author_string      = "V.P.Zadov";
  m_description_string = "Disable the \"accumulate\" skill. Works best with the "
                       "accumulate system rework.";

  set_up_hotkey();

  auto base = g_framework->get_module().as<HMODULE>(); // note HMODULE

  auto init_addr = m_patterns_cache->find_addr(base, "E8 ? ? ? ? 0F B6 D0 48 8B 43 50 48 8B 48 18 48 85 C9 0F 85 ? ? ? ? 85 D2 0F 85 ? ? ? ? 4C 8B 05 ? ? ? ? 48"); // TU8: DevilMayCry5.exe+5AC8F2
  if (!init_addr) {
    return "Unanable to find VergilDisableSDTAccumulate::init_addr pattern.";
  }

  // TU8: app.GameModel.isTag - old epilogue+prologue pattern now lands on a different function
  auto func_addr_temp = m_patterns_cache->find_addr(base, "48 89 6C 24 18 57 41 56 41 57 48 83 EC 30 45 8B F1 45 8B F8"); // TU8 +11975D0
  if (!func_addr_temp) {
    return "Unanable to find VergilDisableSDTAccumulate::func_addr pattern.";
  }
  VergilDisableSDTAccumulate::func_addr = func_addr_temp.value();

  if (!install_hook_absolute(init_addr.value(), m_accumulatefunc_hook, &accumfunc_detour, &jmp_ret, 5)) {
    spdlog::error("[{}] failed to initialize", get_name());
    return "Failed to initialize VergilDisableSDTAccumulate"; 
  }

  return Mod::on_initialize();
}

// void VergilDisableSDTAccumulate::on_config_load(const utility::Config& cfg) {}

// void VergilDisableSDTAccumulate::on_config_save(utility::Config& cfg) {}

// void VergilDisableSDTAccumulate::on_draw_ui() {}

// void VergilDisableSDTAccumulate::on_draw_debug_ui() {}
