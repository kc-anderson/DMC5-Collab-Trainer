
#include "DoppelWeaponSwitcher.hpp"
#include "mods/PlayerTracker.hpp"
#include "mods/DoppelNoComeBack.hpp"
#include "CrashReport.hpp"
#include "TU8Debug.hpp"
#include <algorithm>
#include <iterator>

uintptr_t DoppelWeaponSwitcher::updateweapon_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::resetweapon_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::fixparameter_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::fixjdc_jmp_ret{NULL};

uintptr_t DoppelWeaponSwitcher::jjdcaltcheck_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::doppeljjdc_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::doppeljjdc_jmp_jne{NULL};
uintptr_t DoppelWeaponSwitcher::doppelonlyjjdc_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::doppelonlyjjdc_jmp_call{NULL};
uintptr_t DoppelWeaponSwitcher::doppelonlyjjdcteleport_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::doppelonlyjjdcteleport_jmp_call{NULL};
uintptr_t DoppelWeaponSwitcher::setaction_fn{NULL};
uintptr_t DoppelWeaponSwitcher::spawncall_ret[4]{};

uintptr_t DoppelWeaponSwitcher::doppelidle1_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::doppelidle2_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::doppelidle3_jmp_ret{NULL};

uintptr_t DoppelWeaponSwitcher::doppelbeowulfcharge_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::soundchargestart_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::soundchargeend_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::soundchargelevel1_jmp_ret{NULL};
uintptr_t DoppelWeaponSwitcher::soundchargelevel2_jmp_ret{NULL};

uintptr_t DoppelWeaponSwitcher::yamatotype{NULL};
uintptr_t DoppelWeaponSwitcher::beowulftype{NULL};
uintptr_t DoppelWeaponSwitcher::forceedgetype{NULL};
// TU8 port: storage for the managed vtables the *type pointers above point to
static uintptr_t s_yamato_vt{ 0 };
static uintptr_t s_beowulf_vt{ 0 };
static uintptr_t s_forceedge_vt{ 0 };
uintptr_t DoppelWeaponSwitcher::weaponresetparameter{NULL};

uint32_t DoppelWeaponSwitcher::doppelweaponid{0};
uintptr_t DoppelWeaponSwitcher::doppelweaponparameter{NULL};
bool justjdcflag = false;

// TU8 port: decision trace for the doppel weapon swap (Kris: recall doesn't update the doppel's weapon).
// Written by the detours, logged from on_frame when TU8Debug Verbose=1. Counters only; no behaviour change.
uint32_t dws_tr_doppel_setaction{ 0 }; // updateweapon cheat path reached for the doppel
uint32_t dws_tr_swap{ 0 };             // ...and swapped
uint32_t dws_tr_skip_jjdc{ 0 };        // ...skipped: justjdcflag was 1
uint32_t dws_tr_skip_r14{ 0 };         // ...skipped: r14d was neither -1 nor 0
uint32_t dws_tr_last_r14{ 0 };
uint32_t dws_tr_last_vergil_weapon{ 0 };
uint32_t dws_tr_alt_set{ 0 };          // jjdcaltcheck wrote 1 (BeowulfCharge.isJust)
uint32_t dws_tr_jjdc_set{ 0 };         // doppeljjdc set the flag (isJudgeMentCutJR)
uint32_t dws_tr_fix_clear{ 0 };        // fixjdc cleared it (doppel JJdC)
uint32_t dws_tr_last_action{ 0 };      // app.PlayerVergilPL.Actions of the last doppel setAction (esi)

// TU8 port: "is the doppel being summoned or recalled?" The 1.23ca test was r14d == -1 or 0 at the doppel's
// setAction. In PlayerVergilPL.setAction r14 is only loaded on the ShotAir (0x7D2) path; on every other path it is
// whatever the caller left there. On TU6 the callers happened to leave 0/-1; on TU8 the recall path leaves a pointer,
// so recall never swapped (Kris, TU8.4 trace: recall r14d = 0x0D4D2250). Instead, the four setAction calls in
// generateDoppelGanger and comeBackDoppelGanger set dws_spawn_call around the call.
uint8_t dws_spawn_call{ 0 };
uint8_t dws_use_callsites{ 0 };        // 1 when all four call-site hooks are in; else the old r14 test is used
bool      DoppelWeaponSwitcher::cheaton{NULL};
// clang-format off
// only in clang/icl mode on x64, sorry

// TU8 port: setAction calls inside generateDoppelGanger / comeBackDoppelGanger (see dws_spawn_call).
// The detour replays the 5-byte call with dws_spawn_call set; stack alignment is unchanged (entered by jmp).
static naked void spawncall0_detour() {
    __asm {
        mov byte ptr [dws_spawn_call], 1
        call qword ptr [DoppelWeaponSwitcher::setaction_fn]
        mov byte ptr [dws_spawn_call], 0
        jmp qword ptr [DoppelWeaponSwitcher::spawncall_ret]
    }
}
static naked void spawncall1_detour() {
    __asm {
        mov byte ptr [dws_spawn_call], 1
        call qword ptr [DoppelWeaponSwitcher::setaction_fn]
        mov byte ptr [dws_spawn_call], 0
        jmp qword ptr [DoppelWeaponSwitcher::spawncall_ret + 8]
    }
}
static naked void spawncall2_detour() {
    __asm {
        mov byte ptr [dws_spawn_call], 1
        call qword ptr [DoppelWeaponSwitcher::setaction_fn]
        mov byte ptr [dws_spawn_call], 0
        jmp qword ptr [DoppelWeaponSwitcher::spawncall_ret + 16]
    }
}
static naked void spawncall3_detour() {
    __asm {
        mov byte ptr [dws_spawn_call], 1
        call qword ptr [DoppelWeaponSwitcher::setaction_fn]
        mov byte ptr [dws_spawn_call], 0
        jmp qword ptr [DoppelWeaponSwitcher::spawncall_ret + 24]
    }
}

static naked void updateweapon_detour() {
	__asm {
	    validation:
            cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
            jne code
            cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
            je cheatcode
            jmp code
        code:
            mov rcx, [rdi]
            mov r9d, r15d
            jmp qword ptr [DoppelWeaponSwitcher::updateweapon_jmp_ret]
        cheatcode:
            push r8
            push r10
            push r11
            push r12
            push r13
            push r14
            //exit if not doppelganger
            cmp byte ptr [rdi+0x17F0], 0
            je originalcode
            inc dword ptr [dws_tr_doppel_setaction]
            mov dword ptr [dws_tr_last_r14], r14d
            mov dword ptr [dws_tr_last_action], esi
            //normal vergil
            mov r11, [PlayerTracker::vergilentity]

            //don't swap on just judgement cuts
            cmp byte ptr [justjdcflag], 1
            je skip_jjdc
            //only when the doppel is being summoned or recalled (prevents it changing on trick)
            cmp byte ptr [dws_use_callsites], 1
            jne r14test
            cmp byte ptr [dws_spawn_call], 1
            je swapcondition
            inc dword ptr [dws_tr_skip_r14]
            jmp originalcode
        r14test: // 1.23ca's test, only if the call-site hooks couldn't be installed (unknown exe)
            cmp r14d, 0xFFFFFFFF
            je swapcondition
            cmp r14d, 0x0
            je swapcondition
            inc dword ptr [dws_tr_skip_r14]
            jmp originalcode
        skip_jjdc:
            inc dword ptr [dws_tr_skip_jjdc]
            jmp originalcode
        swapcondition:
            inc dword ptr [dws_tr_swap]
            //weaponid
            mov r12d, [r11+0x1978]
            mov dword ptr [dws_tr_last_vergil_weapon], r12d
            //doppeljdccharge
            mov r13, [r11+0x1908]
            //weaponmodel
            mov r14, [r11+0x1980]

            mov r14, [r14+0x10]
            mov r14, [r14+0x300]

            //load doppel weapon
            mov dword ptr [DoppelWeaponSwitcher::doppelweaponid], r12d

            //backup common parameter
            mov [DoppelWeaponSwitcher::doppelweaponparameter], r14

            //enable JC's and reset the JC status so the game doesn't get confused
            mov byte ptr [r13+0x10], 1
            mov byte ptr [r13+0x30], 0

            //if we don't have yamato equiped, turn off doppelganger JC charging.
            cmp [DoppelWeaponSwitcher::doppelweaponid], 0
            je updateweapon
            mov byte ptr [r13+0x10], 0

        updateweapon:
        //doppelganger model
            mov r8, [rdi+0x1980]
            mov r8, [r8+0x10]

            cmp byte ptr [DoppelWeaponSwitcher::doppelweaponid], 2
            je beowulfassign

            cmp byte ptr [DoppelWeaponSwitcher::doppelweaponid], 1
            je forceedgeassign

        yamatoassign:
            mov r10, [DoppelWeaponSwitcher::yamatotype]
            mov r10, [r10]
            jmp assignmain

        beowulfassign:
            mov r10, [DoppelWeaponSwitcher::beowulftype]
            mov r10, [r10]
            jmp assignmain

        forceedgeassign:
            mov r10, [DoppelWeaponSwitcher::forceedgetype]
            mov r10, [r10]

        assignmain:
            mov [r8], r10
            mov r11, [DoppelWeaponSwitcher::doppelweaponparameter]
            test r11, r11
            je originalcode
            mov[r8+0x300], r11
        originalcode:
            mov rcx, [rdi]
            mov r9d, r15d
            pop r14
            pop r13
            pop r12
            pop r11
            pop r10
            pop r8
            jmp qword ptr [DoppelWeaponSwitcher::updateweapon_jmp_ret]
	}
}
static naked void resetweapon_detour() {
    __asm {
    memory:
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne originalcode
        cmp byte ptr [DoppelWeaponSwitcher::cheaton],1
        jne originalcode
        mov rdx, [PlayerTracker::doppelweaponmodel]
        test rdx, rdx
        je originalcode
        cmp rbx, [rdx+0x10]
        jne originalcode
        mov rax, [DoppelWeaponSwitcher::yamatotype]
        mov rax, [rax]
        mov [rbx], rax
    originalcode:
        mov rax, [rbx]
        mov rdx, [DoppelWeaponSwitcher::weaponresetparameter]
        mov rdx, [rdx]
        jmp qword ptr[DoppelWeaponSwitcher::resetweapon_jmp_ret]
    }
}
static naked void fixparameter_detour() {
    __asm {
    validation:
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code

    cheatcode:
        mov rcx, [PlayerTracker::yamatocommonparameter]
        test rcx, rcx
        je code
        mov rax, [PlayerTracker::yamatocommonparameter]
        mov r9, [PlayerTracker::yamatocommonparameter]
    code:
        mov rcx, [rbx+0x50]
        mov r15, rax // TU8: r15 (TU6: r14)
        jmp qword ptr [DoppelWeaponSwitcher::fixparameter_jmp_ret]
    }
}
static naked void fixjdc_detour() {
    __asm {
    validation:
        cmp byte ptr [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code
    code:
        mov rax, [rdx]
        lea r9, [rbp-0x60]
        jmp qword ptr [DoppelWeaponSwitcher::fixjdc_jmp_ret]
    cheatcode:
        //check if just judgement cut
        cmp byte ptr [justjdcflag], 1
        jne originalcode

        //check if doppelganger
        cmp byte ptr [r13+0x17F0], 1
        jne originalcode

        //move yamato
        mov rax, [DoppelWeaponSwitcher::yamatotype]
        mov rax, [rax]
        mov byte ptr [justjdcflag], 0
        pushfq // keep the flags exactly as the original detour left them
        inc dword ptr [dws_tr_fix_clear]
        popfq
        jmp originalcode2
    originalcode:
        mov rax, [rdx]
    originalcode2:
        lea r9, [rbp-0x60]
        jmp qword ptr [DoppelWeaponSwitcher::fixjdc_jmp_ret]
    }
}

static naked void jjdcaltcheck_detour() {
    __asm {
    validation:
        mov [justjdcflag], al
        test al, al
        jz alt_notset
        inc dword ptr [dws_tr_alt_set]
    alt_notset:
        movzx ecx, al
        mov rax, [rbx+0x50]
        jmp qword ptr [DoppelWeaponSwitcher::jjdcaltcheck_jmp_ret]
    }
}
static naked void doppeljjdc_detour() {
    __asm {
    validation:
        cmp byte ptr [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code
    code:
        cmp byte ptr [rdi+0x00001C3D], 00
        jne jne_ret
        mov rdx, [rdi+0x000018B0]
        jmp jmp_ret
        
    cheatcode:
        cmp byte ptr [rdi+0x00001C3D], 00
        je forcejump
        mov [justjdcflag], 1
        pushfq // the jne at originalcode uses the flags of the cmp above
        inc dword ptr [dws_tr_jjdc_set]
        popfq
        jmp originalcode

    forcejump:
        cmp byte ptr [DoppelWeaponSwitcher::doppelweaponid], 0
            //jmp DevilMayCry5.exe+566D21
    originalcode:
        jne jne_ret
        mov rdx, [rdi+0x000018B0]
        jmp jmp_ret
    jne_ret:
        jmp qword ptr [DoppelWeaponSwitcher::doppeljjdc_jmp_jne]
    jmp_ret:
        jmp qword ptr [DoppelWeaponSwitcher::doppeljjdc_jmp_ret]
    }
}
static naked void doppelonlyjjdc_detour() {
    __asm {
    validation:
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code
    code:
        jmp jmp_call
    cheatcode:
        cmp r8, 0
        je jmp_ret
        jmp jmp_call
    jmp_call:
        call qword ptr [DoppelWeaponSwitcher::doppelonlyjjdc_jmp_call]
    jmp_ret:
        jmp qword ptr [DoppelWeaponSwitcher::doppelonlyjjdc_jmp_ret]
    }
}
static naked void doppelonlyjjdcteleport_detour() {
    __asm {
    validation:
        mov rdx, rdi
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne jmp_call
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        cmp byte ptr [DoppelNoComeBack::cheaton], 1
        je no_cum_back_check
        jmp jmp_call
    cheatcode:
        mov rdx, rdi
        cmp byte ptr [rdi+0x00001C3D], 00
        je jmp_ret
        jmp jmp_call
    jmp_call:
        call qword ptr[DoppelWeaponSwitcher::doppelonlyjjdcteleport_jmp_call]
    jmp_ret:
        jmp qword ptr[DoppelWeaponSwitcher::doppelonlyjjdcteleport_jmp_ret]
    no_cum_back_check:
        cmp byte ptr [DoppelNoComeBack::byJC], 1
        je jmp_ret
        jmp jmp_call
    }
}

static naked void doppelidle1_detour() {
    __asm {
    validation:
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code
    code:
        mov edi, [rdx+0x00001978]
        jmp qword ptr [DoppelWeaponSwitcher::doppelidle1_jmp_ret]
    cheatcode:
        cmp byte ptr [rdx+0x17F0], 0
        je code
        mov edi, [DoppelWeaponSwitcher::doppelweaponid]
        test edi, edi
        je code
        jmp qword ptr [DoppelWeaponSwitcher::doppelidle1_jmp_ret]
    }
}
static naked void doppelidle2_detour() {
    __asm {
    validation:
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code
    code:
        cmp edi, eax
        setne al
        jmp qword ptr[DoppelWeaponSwitcher::doppelidle2_jmp_ret]
    cheatcode:
        cmp eax, eax
        setne al
        jmp qword ptr [DoppelWeaponSwitcher::doppelidle2_jmp_ret]
    }
}
static naked void doppelidle3_detour() {
    __asm {
    validation:
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code
    code:
        mov eax, [rax+0x00001978]
        jmp qword ptr [DoppelWeaponSwitcher::doppelidle3_jmp_ret]
    cheatcode:
        cmp byte ptr [rax+0x17F0], 0
        je code
        //I think this won't be used??
        mov rcx, [DoppelWeaponSwitcher::doppelweaponid]
        test rcx, rcx
        je code
        mov eax, [DoppelWeaponSwitcher::doppelweaponid]
        jmp qword ptr [DoppelWeaponSwitcher::doppelidle3_jmp_ret]
    }
}

static naked void doppelbeowulfcharge_detour() {
    __asm {
    validation:
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code
    code:
        cmp dword ptr [rdx+0x00001978], 02
        jmp qword ptr [DoppelWeaponSwitcher::doppelbeowulfcharge_jmp_ret]
    cheatcode:
        cmp byte ptr [rdx+0x17F0], 0
        je code
        cmp dword ptr [DoppelWeaponSwitcher::doppelweaponid], 02
        jmp qword ptr [DoppelWeaponSwitcher::doppelbeowulfcharge_jmp_ret]
    }
}
static naked void soundchargestart_detour() {
    __asm {
    validation:
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code
    code:
        mov rcx, [rax+0x00001980]
            
        jmp qword ptr[DoppelWeaponSwitcher::soundchargestart_jmp_ret]
    cheatcode:
        mov rcx, [PlayerTracker::beowulfmodel]
        jmp qword ptr[DoppelWeaponSwitcher::soundchargestart_jmp_ret]
    }
}
static naked void soundchargeend_detour() {
    __asm {
    validation:
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code
    code:
        mov rdx, [rax+0x10]
        mov rcx, rbx
        jmp qword ptr [DoppelWeaponSwitcher::soundchargeend_jmp_ret]
    cheatcode:
        mov rax, [PlayerTracker::beowulfmodel]
        mov rdx, [rax+0x10]
        mov rcx, rbx
        jmp qword ptr[DoppelWeaponSwitcher::soundchargeend_jmp_ret]
    }
}
static naked void soundchargelevel1_detour() {
    __asm {
    validation:
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code
    code:
        mov rdx, [rcx+0x10]
        mov rcx, rbx
        jmp qword ptr [DoppelWeaponSwitcher::soundchargelevel1_jmp_ret]
    cheatcode:
        mov rax, [PlayerTracker::beowulfmodel]
        mov rdx, [rcx+0x10]
        mov rcx, rbx
        jmp qword ptr [DoppelWeaponSwitcher::soundchargelevel1_jmp_ret]
    }
}
static naked void soundchargelevel2_detour() {
    __asm {
    validation:
        cmp [PlayerTracker::playerid], 4 //change this to the char number obviously
        jne code
        cmp byte ptr [DoppelWeaponSwitcher::cheaton], 1
        je cheatcode
        jmp code
    code:
        mov rdx, [rcx+0x10]
        mov rcx, rbx
        jmp qword ptr [DoppelWeaponSwitcher::soundchargelevel2_jmp_ret]
    cheatcode:
        mov rax, [PlayerTracker::beowulfmodel]
        mov rdx, [rcx+0x10]
        mov rcx, rbx
        jmp qword ptr [DoppelWeaponSwitcher::soundchargelevel2_jmp_ret]
    }
}
// clang-format on

void DoppelWeaponSwitcher::init_check_box_info() {
  m_check_box_name = m_prefix_check_box_name + std::string(get_name());
  m_hot_key_name   = m_prefix_hot_key_name + std::string(get_name());
}

void DoppelWeaponSwitcher::on_sdk_init() {
  auto vt_of = [](const char* type_name) -> uintptr_t {
      auto t = sdk::find_type_definition(type_name);
      if (t == nullptr) {
          spdlog::error("[DoppelWeaponSwitcher] type {} not found", type_name);
          return 0;
      }
      auto vt = (uintptr_t)t->managed_vt;
      spdlog::info("[DoppelWeaponSwitcher] {} managed_vt = {:x}", type_name, vt);
      return vt;
  };
  s_yamato_vt    = vt_of("app.WeaponYamatoPL");
  s_beowulf_vt   = vt_of("app.WeaponBeowulf");
  s_forceedge_vt = vt_of("app.WeaponForceEdge");
}

std::optional<std::string> DoppelWeaponSwitcher::on_initialize() {
  init_check_box_info();

  auto base = g_framework->get_module().as<HMODULE>(); // note HMODULE
  uintptr_t staticbase = g_framework->get_module().as<uintptr_t>();
  m_is_enabled = &DoppelWeaponSwitcher::cheaton;
  m_on_page    = Page_VergilDoppel;
  m_full_name_string     = "Doppelganger Weapon Switcher";
  m_author_string        = "The HitchHiker";
  m_description_string   = "Assign different weapons to the Doppelganger.\n"
                        "The Doppelganger will use the weapon you had equipped when you summoned it."
                        "Recalling the Doppelganger using the dpad will update its weapon.\n"
                        "Just Judgement Cuts can be performed at any time regardless of the weapon the"
                        "Doppelganger has equipped.";
  
  set_up_hotkey();

  // TU8 port: these were hard-coded TU6 .data slots holding each Vergil weapon class' object info
  // (the pointer stored in a managed object's first qword). 1.24 kept the TU6 values on TU7, which is
  // why doppel weapon switching broke there. Take the managed vtable from the TDB by type name instead.
  // The values are filled in on_sdk_init (game thread, VM ready); TDB lookups are unsafe here.
  DoppelWeaponSwitcher::yamatotype    = (uintptr_t)&s_yamato_vt;
  DoppelWeaponSwitcher::beowulftype   = (uintptr_t)&s_beowulf_vt;
  DoppelWeaponSwitcher::forceedgetype = (uintptr_t)&s_forceedge_vt;

  DoppelWeaponSwitcher::weaponresetparameter = staticbase+0x7D17F78; // TU8 (TU6 0x7DEEDF8)
  /// <summary>
  /// Main function
  /// </summary>
  /// <returns></returns>
  auto updateweapon_addr = m_patterns_cache->find_addr(base, "48 8B 0F 45 8B CF");
  if (!updateweapon_addr) {
    return "Unable to find updateweapon pattern.";
  }
  if (!install_hook_absolute(updateweapon_addr.value(), m_updateweapon_hook, &updateweapon_detour, &updateweapon_jmp_ret, 6)) {
  //  return a error string in case something goes wrong
    spdlog::error("[{}] failed to initialize", get_name());
    return "Failed to initialize updateweapon";
  }
  /// <summary>
  /// Crash Prevention
  /// </summary>
  /// <returns></returns>
  auto resetweapon_addr = m_patterns_cache->find_addr(base, "48 8B 03 48 8B 15 ? ? ? ? 48 8B 08 E8 ? ? ? ? 84 C0 74 3C"); // TU8: DevilMayCry5.exe+3EB485
  if (!resetweapon_addr) {
      return "Unable to find resetweapon pattern.";
  }
  if (!install_hook_absolute(resetweapon_addr.value(), m_resetweapon_hook, &resetweapon_detour, &resetweapon_jmp_ret, 10)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize resetweapon";
  }

  // TU8: WeaponYamatoPL.createShell (the TU6 site's function, matched through the six xrefs to the Yamato parameter
  // type slot, TU6 0x7DF03E0 / TU8 0x7D19560). Session-1's first guess (+0x3287DE) was StartJudgementCutEnd.update,
  // which has the same instruction pair but is the wrong function. TU8 keeps the result in r15 instead of r14.
  auto fixparameter_addr = m_patterns_cache->find_addr(base, "48 8B 4B 50 4C 8B F8 48 83 79 18 00 0F 85 ? ? ? ? 48 89 BC 24 08 05 00 00 33 FF"); // TU8: DevilMayCry5.exe+1C06CF8
  if (!fixparameter_addr) {
      return "Unable to find fixparameter pattern.";
  }
  if (!install_hook_absolute(fixparameter_addr.value(), m_fixparameter_hook, &fixparameter_detour, &fixparameter_jmp_ret, 7)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize fixparameter";
  }
  /// <summary>
  /// Ensure doppelganger uses correct prefab during JDC
  /// </summary>
  /// <returns></returns>
  auto fixjdc_addr = m_patterns_cache->find_addr(base, "48 8B 02 4C 8D 4D A0 40");
  if (!fixjdc_addr) {
      return "Unable to find fixjdc pattern.";
  }
  if (!install_hook_absolute(fixjdc_addr.value(), m_fixjdc_hook, &fixjdc_detour, &fixjdc_jmp_ret, 7)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize fixjdc";
  }
  /// <summary>
  /// Ensures the doppelganger only just judgement cuts when using a non-yamato weapon
  /// </summary>
  /// <returns></returns>
  auto jjdcaltcheck_addr = m_patterns_cache->find_addr(base, "E9 ? ? ? ? C8 48 8B 43 50 48 83 78 18 00 0F 85 ? ? ? ? 85 C9 48 8B CB"); // TU8: DevilMayCry5.exe+5A66ED
  if (!jjdcaltcheck_addr) {
      return "Unable to find jjdcaltcheck pattern.";
  }
  if (!install_hook_absolute(jjdcaltcheck_addr.value()+3, m_jjdcaltcheck_hook, &jjdcaltcheck_detour, &jjdcaltcheck_jmp_ret, 7)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize jjdcaltcheck";
  }

  auto doppeljjdc_addr = m_patterns_cache->find_addr(base, "75 38 48 8B 97 B0 18 00 00");
  if (!doppeljjdc_addr) {
      return "Unable to find doppeljjdc pattern.";
  }
  if (!install_hook_absolute(doppeljjdc_addr.value(), m_doppeljjdc_hook, &doppeljjdc_detour, &doppeljjdc_jmp_ret, 9)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize doppeljjdc";
  }

  auto doppelonlyjjdc_addr = m_patterns_cache->find_addr(base, "E8 ? ? ? ? 48 8B 43 50 48 83 78 18 00 0F 85 ? ? ? ? 48 8B D7 48 8B CB E8 ? ? ? ? 48 8B 43 50 48 83 78 18 00 0F 85 ? ? ? ? 40 84 ED"); // TU8: DevilMayCry5.exe+45597B
  if (!doppelonlyjjdc_addr) {
      return "Unable to find doppelonlyjjdc pattern.";
  }
  if (!install_hook_absolute(doppelonlyjjdc_addr.value(), m_doppelonlyjjdc_hook, &doppelonlyjjdc_detour, &doppelonlyjjdc_jmp_ret, 5)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize doppelonlyjjdc";
  }
  
  auto doppelonlyjjdcteleport_addr = m_patterns_cache->find_addr(base, "48 8B D7 E8 ? ? ? ? 48 8B 43 50 48 83 78 18 00 0F 85 ? ? ? ? 48 8B 97 B0 18"); // TU8: DevilMayCry5.exe+455941
  if (!doppelonlyjjdcteleport_addr) {
      return "Unable to find doppelonlyjjdcteleport pattern.";
  }
  if (!install_hook_absolute(doppelonlyjjdcteleport_addr.value(), m_doppelonlyjjdcteleport_hook, &doppelonlyjjdcteleport_detour, &doppelonlyjjdcteleport_jmp_ret, 8)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize doppelonlyjjdcteleport";
  }

  DoppelWeaponSwitcher::doppeljjdc_jmp_jne = doppelonlyjjdcteleport_addr.value();
  crashreport::watch("DoppelWeaponSwitcher::doppeljjdc_jmp_jne", &DoppelWeaponSwitcher::doppeljjdc_jmp_jne);
  crashreport::watch("DoppelWeaponSwitcher::doppelonlyjjdc_jmp_call", &DoppelWeaponSwitcher::doppelonlyjjdc_jmp_call);
  crashreport::watch("DoppelWeaponSwitcher::doppelonlyjjdcteleport_jmp_call", &DoppelWeaponSwitcher::doppelonlyjjdcteleport_jmp_call);
  crashreport::watch("DoppelWeaponSwitcher s_yamato_vt", &s_yamato_vt);
  crashreport::watch("DoppelWeaponSwitcher s_beowulf_vt", &s_beowulf_vt);
  crashreport::watch("DoppelWeaponSwitcher s_forceedge_vt", &s_forceedge_vt);
  crashreport::watch("DoppelWeaponSwitcher::doppelweaponparameter", &DoppelWeaponSwitcher::doppelweaponparameter);
  // TU8 port: derive the call targets from the call instructions' rel32 instead of fixed distances
  DoppelWeaponSwitcher::doppelonlyjjdc_jmp_call = doppelonlyjjdc_addr.value() + 5 + *(int32_t*)(doppelonlyjjdc_addr.value() + 1);
  DoppelWeaponSwitcher::doppelonlyjjdcteleport_jmp_call = doppelonlyjjdcteleport_addr.value() + 3 + 5 + *(int32_t*)(doppelonlyjjdcteleport_addr.value() + 4);

  // TU8 port: recall/summon detection at the setAction calls in generateDoppelGanger / comeBackDoppelGanger.
  // Sites are fixed TU8 offsets inside methods from the TU8 table; each must be a `call` to the same function, which
  // must be PlayerVergilPL.setAction(Actions, ...) (+5BD9E0). Anything else: keep 1.23ca's r14 test.
  {
      const auto gen  = find_method_addr("app.PlayerVergilPL", "generateDoppelGanger");
      const auto come = find_method_addr("app.PlayerVergilPL", "comeBackDoppelGanger");
      if (gen && come) {
          const uintptr_t sites[4]{ *gen + 0x426, *gen + 0x5F9, *come + 0x222, *come + 0x2EF };
          void* detours[4]{ (void*)&spawncall0_detour, (void*)&spawncall1_detour, (void*)&spawncall2_detour, (void*)&spawncall3_detour };
          std::unique_ptr<FunctionHook>* hooks[4]{ &m_spawncall_hook[0], &m_spawncall_hook[1], &m_spawncall_hook[2], &m_spawncall_hook[3] };
          const uintptr_t expected = g_framework->get_module().as<uintptr_t>() + 0x5BD9E0; // TU8 PlayerVergilPL.setAction
          bool ok = true;
          for (auto site : sites) {
              const uintptr_t target = site + 5 + *(int32_t*)(site + 1);
              if (*(uint8_t*)site != 0xE8 || target != expected) {
                  spdlog::error("[DoppelWeaponSwitcher] doppel setAction call site {:x} doesn't verify (byte {:02x}, target {:x})",
                      site - g_framework->get_module().as<uintptr_t>(), *(uint8_t*)site, target);
                  ok = false;
              }
          }
          if (ok) {
              DoppelWeaponSwitcher::setaction_fn = expected;
              for (int i = 0; i < 4 && ok; ++i) {
                  ok = install_hook_absolute(sites[i], *hooks[i], detours[i], &DoppelWeaponSwitcher::spawncall_ret[i], 5);
              }
          }
          dws_use_callsites = ok ? 1 : 0;
          spdlog::info("[DoppelWeaponSwitcher] summon/recall detection: {}", ok ? "setAction call sites (TU8)" : "1.23ca r14 test");
      }
  }
  /// <summary>
  /// Make the doppelganger use proper idle animations
  /// </summary>
  /// <returns></returns>
  auto doppelidle1_addr = m_patterns_cache->find_addr(base, "8B BA 78 19 00 00 48");
  if (!doppelidle1_addr) {
      return "Unable to find doppelidle1 pattern.";
  }
  if (!install_hook_absolute(doppelidle1_addr.value(), m_doppelidle1_hook, &doppelidle1_detour, &doppelidle1_jmp_ret, 6)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize doppelidle1";
  }

  if (!install_hook_absolute(doppelidle1_addr.value()+0x1F, m_doppelidle2_hook, &doppelidle2_detour, &doppelidle2_jmp_ret, 5)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize doppelidle2";
  }

  auto doppelidle3_addr = m_patterns_cache->find_addr(base, "8B 80 78 19 00 00");
  if (!doppelidle3_addr) {
      return "Unable to find doppelidle3 pattern.";
  }
  if (!install_hook_absolute(doppelidle3_addr.value(), m_doppelidle3_hook, &doppelidle3_detour, &doppelidle3_jmp_ret, 6)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize doppelidle3";
  }
  /// <summary>
  /// Beowulf Charge for Doppel
  /// </summary>
  /// <returns></returns>
  auto doppelbeowulfcharge_addr = m_patterns_cache->find_addr(base, "83 BA 78 19 00 00 02 0F 94");
  if (!doppelbeowulfcharge_addr) {
      return "Unable to find doppelbeowulfcharge pattern.";
  }
  if (!install_hook_absolute(doppelbeowulfcharge_addr.value(), m_doppelbeowulfcharge_hook, &doppelbeowulfcharge_detour, &doppelbeowulfcharge_jmp_ret, 7)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize doppelbeowulfcharge";
  }

  auto soundchargestart_addr = m_patterns_cache->find_addr(base, "48 8B 88 80 19 00 00 48 85 C9 74 DB"); // TU8: unchanged (+952678), stray tab removed
  if (!soundchargestart_addr) {
      return "Unable to find soundchargestart pattern.";
  }
  if (!install_hook_absolute(soundchargestart_addr.value(), m_soundchargestart_hook, &soundchargestart_detour, &soundchargestart_jmp_ret, 7)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize soundchargestart";
  }

  auto soundchargeend_addr = m_patterns_cache->find_addr(base, "25 48 8B 50 10 48 8B CB");
  if (!soundchargeend_addr) {
      return "Unable to find soundchargeend pattern.";
  }
  if (!install_hook_absolute(soundchargeend_addr.value()+1, m_soundchargeend_hook, &soundchargeend_detour, &soundchargeend_jmp_ret, 7)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize soundchargeend";
  }

  auto soundchargelevel1_addr = m_patterns_cache->find_addr(base, "48 8B 51 10 48 8B CB 48 85 D2 0F 84 07");
  if (!soundchargelevel1_addr) {
      return "Unable to find soundchargelevel1 pattern.";
  }
  if (!install_hook_absolute(soundchargelevel1_addr.value(), m_soundchargelevel1_hook, &soundchargelevel1_detour, &soundchargelevel1_jmp_ret, 7)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize soundchargelevel1";
  }

  auto soundchargelevel2_addr = m_patterns_cache->find_addr(base, "48 8B 51 10 48 8B CB 48 85 D2 0F 84 56");
  if (!soundchargelevel2_addr) {
      return "Unable to find soundchargelevel2 pattern.";
  }
  if (!install_hook_absolute(soundchargelevel2_addr.value(), m_soundchargelevel2_hook, &soundchargelevel2_detour, &soundchargelevel2_jmp_ret, 7)) {
      //  return a error string in case something goes wrong
      spdlog::error("[{}] failed to initialize", get_name());
      return "Failed to initialize soundchargelevel2";
  }
  return Mod::on_initialize();
}

// during load
// void DoppelWeaponSwitcher::on_config_load(const utility::Config &cfg) {}
// during save
// void DoppelWeaponSwitcher::on_config_save(utility::Config &cfg) {}
// do something every frame
// TU8 port: one-shot check that the resolved weapon vtables match Vergil's real weapon objects.
static int read_equipped_weapon_info(uintptr_t vergil, uintptr_t* out) {
    __try {
        uintptr_t models = *(uintptr_t*)(vergil + 0x1980);
        if (models == 0) return 0;
        uintptr_t weapon = *(uintptr_t*)(models + 0x10);
        if (weapon == 0) return 0;
        *out = *(uintptr_t*)weapon;
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

static void trace_doppel_decisions() {
    // TU8 port: one line whenever a detour counter moves (Verbose=1 only)
    static uint32_t last[9]{};
    static bool last_flag = false;
    const uint32_t now[9]{ dws_tr_doppel_setaction, dws_tr_swap, dws_tr_skip_jjdc, dws_tr_skip_r14, dws_tr_alt_set,
        dws_tr_jjdc_set, dws_tr_fix_clear, dws_tr_last_r14, dws_tr_last_vergil_weapon };
    const bool flag = justjdcflag;
    if (std::equal(std::begin(now), std::end(now), std::begin(last)) && flag == last_flag) {
        return;
    }
    spdlog::info("[DoppelWeaponSwitcher] trace: doppel setAction {} (swap {}, skip-jjdcflag {}, skip-not-summon/recall {}), "
        "last action {} r14d {:x}, vergil weapon at last swap {}, doppelweaponid {}, justjdcflag {} (set by alt {}, by jjdc {}, "
        "cleared {}), cheat {}, detection {}", now[0], now[1], now[2], now[3], dws_tr_last_action, now[7], now[8],
        DoppelWeaponSwitcher::doppelweaponid, flag ? 1 : 0, now[4], now[5], now[6], DoppelWeaponSwitcher::cheaton ? 1 : 0,
        dws_use_callsites ? "call sites" : "r14");
    std::copy(std::begin(now), std::end(now), std::begin(last));
    last_flag = flag;
}

void DoppelWeaponSwitcher::on_frame() {
    if (tu8debug::verbose()) {
        trace_doppel_decisions();
    }
    static bool logged = false;
    if (logged || PlayerTracker::vergilentity == 0) {
        return;
    }
    uintptr_t info = 0;
    const int r = read_equipped_weapon_info(PlayerTracker::vergilentity, &info);
    if (r == 0) {
        return;
    }
    logged = true;
    if (r > 0) {
        spdlog::info("[DoppelWeaponSwitcher] check: equipped weapon object info {:x}; yamato {:x} beowulf {:x} forceedge {:x} -> {}",
            info, s_yamato_vt, s_beowulf_vt, s_forceedge_vt,
            (info == s_yamato_vt || info == s_beowulf_vt || info == s_forceedge_vt) ? "MATCH" : "NO MATCH (weapon switching will misbehave)");
    }
}
// will show up in debug window, dump ImGui widgets you want here
void DoppelWeaponSwitcher::on_draw_debug_ui() {
ImGui::Text("Weapon id: %X",DoppelWeaponSwitcher::doppelweaponid);
ImGui::Text("Weapon id: %X", DoppelWeaponSwitcher::doppelweaponparameter);
ImGui::Text("Weapon id: %X", DoppelWeaponSwitcher::weaponresetparameter);
ImGui::Text("Weapon id: %X", DoppelWeaponSwitcher::yamatotype);
ImGui::Text("Weapon id: %X", DoppelWeaponSwitcher::beowulftype);
ImGui::Text("Weapon id: %X", DoppelWeaponSwitcher::forceedgetype);
}
// will show up in main window, dump ImGui widgets you want here
// void DoppelWeaponSwitcher::on_draw_ui() {}
