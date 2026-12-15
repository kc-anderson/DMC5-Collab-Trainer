#pragma once
// TU8 port: crash diagnostics that survive REFramework replacing our unhandled-exception filter.
// A vectored handler (runs before REFramework's) writes Collab Trainer\Log\crash_report.txt for faults that are
// never part of normal control flow: executing non-module/NX memory (e.g. a jump through a null pointer), a fault
// inside sssiyan.dll, or (after startup) a fault in game code. It only logs; the exception continues
// to REFramework/the game unchanged. The report lists every trainer hook with the bytes currently at its site,
// where the MinHook relay really jumps, and whether its return slot still holds its install-time value.
#include <cstdint>

namespace crashreport {
    void install(const char* version);
    // Extra pointer-sized values worth seeing in a report (computed jump/call targets, type pointers).
    void watch(const char* name, const uintptr_t* value);
    // Called every frame (render thread); about once a second verifies every hook's site -> relay -> detour chain and
    // return slot, and logs "[HookWatch]" the first time one changes. Shows *when* a hook breaks, not only that it did.
    void check_hooks_periodic();
    // Hardware write-watchpoint (CPU debug registers) on up to 4 pointer-sized slots, armed on every thread when the
    // trainer is up and TU8Debug WatchJmpRet=1. Each write logs the writer (instruction, thread, stack) to
    // crash_report.txt; execution continues. Used to find what zeroes GameInput's detour return slots.
    void watch_writes(const char* name, uintptr_t* addr);
    void on_trainer_ready();
}
