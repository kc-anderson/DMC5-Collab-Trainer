#include "InfDT.hpp"
#include "PlayerTracker.hpp"
uintptr_t InfDT::jmp_ret{NULL};
bool InfDT::cheaton{NULL};

float desireddt = 10000.0;

// clang-format off
// only in clang/icl mode on x64, sorry

static naked void detour() {
	__asm {
        cmp byte ptr [InfDT::cheaton], 1
        je cheatcode
        jmp code

    cheatcode:
        minss xmm0, [desireddt]
		jmp qword ptr [InfDT::jmp_ret]

    code:
        minss xmm0, [rdi+00001110h]
        jmp qword ptr [InfDT::jmp_ret]
	}
}

// clang-format on

void InfDT::init_check_box_info() {
  m_check_box_name = m_prefix_check_box_name + std::string(get_name());
  m_hot_key_name   = m_prefix_hot_key_name + std::string(get_name());
}

std::optional<std::string> InfDT::on_initialize() {
  init_check_box_info();

  m_is_enabled          = &InfDT::cheaton;
  m_on_page             = Page_CommonCheat;

  m_full_name_string   = "Infinite DT";
  m_author_string      = "SSSiyan";
  m_description_string = "Freeze Player DT to max.";

  set_up_hotkey();

  // TU8 port: the clamp this hooked (minss xmm0,[rdi+1110h] in app.Player DT update) is now a
  // comiss/cmovbe sequence, so instead of a code hook the gauge is held at max every frame.
  // app.Player: +0x1110 devilTriggerGauge, +0x1114 maxDevilTriggerGauge (TU8 il2cpp dump).
  return Mod::on_initialize();
}

static void hold_dt_at_max(uintptr_t player) {
    __try {
        float* gauge = (float*)(player + 0x1110);
        const float max_gauge = *(float*)(player + 0x1114);
        if (max_gauge > 0.0f && *gauge < max_gauge) {
            *gauge = max_gauge;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void InfDT::on_frame() {
    if (!cheaton || PlayerTracker::playerentity == 0) {
        return;
    }
    hold_dt_at_max(PlayerTracker::playerentity);
}

// void InfDT::on_draw_ui() {}
