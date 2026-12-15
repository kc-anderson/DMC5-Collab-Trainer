#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <unordered_set>
#include <spdlog/spdlog.h>

#include "utility/FunctionHook.hpp"
#include "Mod.hpp"
#include "CrashReport.hpp"
#include "TU8Debug.hpp"

// See CrashReport.hpp. Everything here runs inside a vectored exception handler on the faulting thread, so it
// avoids the heap, spdlog and locks it might already hold: fixed buffers, snprintf, WriteFile.

namespace {
    const char* g_version = "?";
    HMODULE g_self = nullptr;
    volatile LONG g_reports = 0;
    constexpr LONG MAX_REPORTS = 6;

    volatile LONG g_ready = 0; // set on the first watchdog call (mods initialised, REFramework's startup probes done)
    volatile LONG g_game_reports = 0;
    constexpr LONG MAX_GAME_REPORTS = 3;

    // Hardware write-watchpoints (TU8Debug WatchJmpRet=1): up to 4 pointer-sized slots, DR0-DR3 on every thread.
    struct WriteWatch { const char* name; uintptr_t* addr; };
    WriteWatch g_ww[4]{};
    volatile LONG g_ww_count = 0;
    volatile LONG g_ww_hits = 0;
    constexpr LONG MAX_WW_HITS = 24;

    struct Watched { const char* name; const uintptr_t* value; };
    Watched g_watched[64]{};
    volatile LONG g_watched_count = 0;

    char g_buf[1 << 17];
    size_t g_len = 0;

    void w(const char* fmt, ...) {
        if (g_len >= sizeof(g_buf) - 1) return;
        va_list ap;
        va_start(ap, fmt);
        const int n = _vsnprintf_s(g_buf + g_len, sizeof(g_buf) - g_len, _TRUNCATE, fmt, ap);
        va_end(ap);
        if (n > 0) g_len += (size_t)n; else g_len = sizeof(g_buf) - 1;
    }

    bool readable(uintptr_t p, size_t n) {
        if (p < 0x10000) return false;
        MEMORY_BASIC_INFORMATION mbi{};
        if (!VirtualQuery((LPCVOID)p, &mbi, sizeof(mbi))) return false;
        if (mbi.State != MEM_COMMIT) return false;
        if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
        return p + n <= (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
    }

    // Module list snapshot, taken outside the handler (install + watchdog). TU8.4 used GetModuleHandleEx /
    // GetModuleFileName in the handler; both can take the loader lock. The JJC repro on TU8.4 left no report, no
    // REFramework dump and no WER record (consistent with the handler blocking). The handler now only reads this table.
    struct ModInfo { uintptr_t base, end; char name[48]; };
    ModInfo g_mods[2][256]{};
    volatile LONG g_mod_count[2]{};
    volatile LONG g_mod_cur = 0;

    const ModInfo* find_mod(uintptr_t a) {
        if (a < 0x10000) return nullptr;
        const LONG cur = g_mod_cur;
        const LONG n = g_mod_count[cur];
        for (LONG i = 0; i < n; ++i) {
            if (a >= g_mods[cur][i].base && a < g_mods[cur][i].end) return &g_mods[cur][i];
        }
        return nullptr;
    }

    HMODULE module_of(uintptr_t a) {
        const ModInfo* m = find_mod(a);
        return m ? (HMODULE)m->base : nullptr;
    }

    // "DevilMayCry5.exe+1A4BC30", or "" when the address is not inside a module
    const char* sym(uintptr_t a, char* out, size_t n) {
        out[0] = 0;
        const ModInfo* m = find_mod(a);
        if (!m) return out;
        _snprintf_s(out, n, _TRUNCATE, "%s+%llX", m->name, (unsigned long long)(a - m->base));
        return out;
    }

    void refresh_modules() {
        HMODULE hm[256]{};
        DWORD needed = 0;
        const HANDLE proc = GetCurrentProcess();
        if (!K32EnumProcessModules(proc, hm, sizeof(hm), &needed)) return;
        const LONG n = (LONG)((needed / sizeof(HMODULE)) < 256 ? needed / sizeof(HMODULE) : 256);
        const LONG next = 1 - g_mod_cur;
        for (LONG i = 0; i < n; ++i) {
            MODULEINFO mi{};
            K32GetModuleInformation(proc, hm[i], &mi, sizeof(mi));
            auto& e = g_mods[next][i];
            e.base = (uintptr_t)mi.lpBaseOfDll;
            e.end = e.base + mi.SizeOfImage;
            e.name[0] = 0;
            K32GetModuleBaseNameA(proc, hm[i], e.name, sizeof(e.name));
        }
        g_mod_count[next] = n;
        MemoryBarrier();
        g_mod_cur = next;
    }

    char g_report_path[MAX_PATH]{}; // built at install (GetModuleFileName takes the loader lock)

    void append_to_file(const char* data, size_t len) {
        if (!g_report_path[0]) return;
        const HANDLE f = CreateFileA(g_report_path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return;
        DWORD written = 0;
        WriteFile(f, data, (DWORD)len, &written, nullptr);
        FlushFileBuffers(f);
        CloseHandle(f);
    }

    void flush_to_file() { append_to_file(g_buf, g_len); }

    // Where a hook's site really leads right now. Shared by the crash report and the periodic watchdog.
    struct HookState {
        const char* status = "ok";
        uintptr_t relay = 0, final_dest = 0, ret_now = 0;
        unsigned char site[8]{};
        bool ret_changed = false, ret_null = false;
        bool bad() const { return strcmp(status, "ok") != 0 || ret_changed || ret_null; }
    };

    HookState inspect(const FunctionHook& h) {
        HookState st{};
        const uintptr_t t = h.target();
        if (t == 0) { st.status = "removed"; return st; }
        if (!readable(t, 8)) { st.status = "SITE UNREADABLE"; return st; }
        memcpy(st.site, (const void*)t, 8);
        if (st.site[0] != 0xE9) {
            st.status = "SITE NOT PATCHED";
        } else {
            st.relay = t + 5 + *(const int32_t*)(t + 1);
            if (!readable(st.relay, 14)) {
                st.status = "RELAY UNREADABLE";
            } else {
                const auto* r = (const unsigned char*)st.relay;
                st.final_dest = (r[0] == 0xFF && r[1] == 0x25 && *(const int32_t*)(st.relay + 2) == 0)
                    ? *(const uintptr_t*)(st.relay + 6) : st.relay;
                if (st.final_dest != h.destination()) st.status = "DEST MISMATCH";
            }
        }
        if (const uintptr_t* slot = h.ret_slot()) {
            st.ret_now = *slot;
            st.ret_changed = st.ret_now != h.ret_expected();
            st.ret_null = st.ret_now == 0;
        }
        return st;
    }

    void owner_name(const FunctionHook& h, char* out, size_t n) {
        if (!h.owner()) { strcpy_s(out, n, "?"); return; }
        const auto name = static_cast<const Mod*>(h.owner())->get_name();
        _snprintf_s(out, n, _TRUNCATE, "%.*s", (int)name.size(), name.data());
    }

    void report_hooks() {
        w("\n-- trainer hooks (site bytes / where the site really jumps / return slot) --\n");
        unsigned total = 0, bad = 0;
        const bool looked = FunctionHook::try_for_each_hook([&](const FunctionHook& h) {
            ++total;
            char s1[160], s2[160], owner[96];
            owner_name(h, owner, sizeof(owner));
            const HookState st = inspect(h);
            if (st.bad()) ++bad;
            const auto* b = st.site;
            w("  %-28s %-26s %02X %02X %02X %02X %02X %02X %02X %02X  relay=%llX dest=%llX (detour %llX) %s",
                owner, sym(h.target(), s1, sizeof(s1)), b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7],
                (unsigned long long)st.relay, (unsigned long long)st.final_dest, (unsigned long long)h.destination(),
                st.status);
            if (h.ret_slot()) {
                w("  ret=%llX %s%s", (unsigned long long)st.ret_now, sym(st.ret_now, s2, sizeof(s2)),
                    st.ret_changed ? "  RET CHANGED" : (st.ret_null ? "  RET NULL" : ""));
            }
            w("\n");
        });
        if (looked) w("  %u hooks, %u with problems\n", total, bad);
        else w("  hook registry busy (another thread is adding hooks); not listed\n");
    }

    void write_report(EXCEPTION_POINTERS* ep) {
        const auto* er = ep->ExceptionRecord;
        const auto* c = ep->ContextRecord;
        {
            // One line first, so something is on disk even if the full report below can't finish.
            char line[256];
            const int n = _snprintf_s(line, sizeof(line), _TRUNCATE,
                "\n-- fault %08lX at %llX, rsp %llX, thread %lu (full report follows if it can be written)\n",
                er->ExceptionCode, (unsigned long long)(uintptr_t)er->ExceptionAddress, (unsigned long long)c->Rsp,
                GetCurrentThreadId());
            if (n > 0) append_to_file(line, (size_t)n);
        }
        g_len = 0;
        char s[160];
        SYSTEMTIME st{};
        GetLocalTime(&st);
        w("\n==== crash report %04u-%02u-%02u %02u:%02u:%02u.%03u  trainer %s  thread %lu  (first-chance) ====\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, g_version,
            GetCurrentThreadId());
        w("code %08lX at %llX %s", er->ExceptionCode, (unsigned long long)(uintptr_t)er->ExceptionAddress,
            sym((uintptr_t)er->ExceptionAddress, s, sizeof(s)));
        if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2) {
            const auto kind = er->ExceptionInformation[0];
            w("  (%s %llX)", kind == 8 ? "execute" : kind == 1 ? "write" : "read",
                (unsigned long long)er->ExceptionInformation[1]);
        }
        w("\n");
#define REG(n) w("%-4s %016llX %s\n", #n, (unsigned long long)c->n, sym(c->n, s, sizeof(s)))
        REG(Rip); REG(Rsp); REG(Rax); REG(Rbx); REG(Rcx); REG(Rdx); REG(Rsi); REG(Rdi); REG(Rbp);
        REG(R8); REG(R9); REG(R10); REG(R11); REG(R12); REG(R13); REG(R14); REG(R15);
#undef REG
        w("EFlags %08lX\n", c->EFlags);

        w("\n-- stack (module addresses annotated) --\n");
        for (int i = 0; i < 96; ++i) {
            const uintptr_t p = c->Rsp + i * 8;
            if (!readable(p, 8)) { w("  rsp+%03X unreadable\n", i * 8); break; }
            const uintptr_t v = *(const uintptr_t*)p;
            sym(v, s, sizeof(s));
            if (i < 16 || s[0]) w("  rsp+%03X %016llX %s\n", i * 8, (unsigned long long)v, s);
        }

        const LONG nw = g_watched_count < 64 ? g_watched_count : 64;
        if (nw > 0) {
            w("\n-- watched values --\n");
            for (LONG i = 0; i < nw; ++i) {
                const uintptr_t v = g_watched[i].value ? *g_watched[i].value : 0;
                w("  %-40s %016llX %s\n", g_watched[i].name, (unsigned long long)v, sym(v, s, sizeof(s)));
            }
        }

        report_hooks();
        flush_to_file();
    }

    void report_write_watch(EXCEPTION_POINTERS* ep, DWORD64 dr6) {
        char buf[2048];
        size_t len = 0;
        auto add = [&](const char* fmt, auto... args) {
            if (len < sizeof(buf)) {
                const int n = _snprintf_s(buf + len, sizeof(buf) - len, _TRUNCATE, fmt, args...);
                len = n > 0 ? len + (size_t)n : sizeof(buf) - 1;
            }
        };
        char s1[160];
        const auto* c = ep->ContextRecord;
        add("\n-- WRITE to watched slot (thread %lu): ", GetCurrentThreadId());
        for (int i = 0; i < 4; ++i) {
            if ((dr6 & (1ull << i)) && i < g_ww_count) {
                add("%s now %llX %s; ", g_ww[i].name, (unsigned long long)*g_ww[i].addr, sym(*g_ww[i].addr, s1, sizeof(s1)));
            }
        }
        add("\n   writer: instruction before %llX %s\n", (unsigned long long)c->Rip, sym(c->Rip, s1, sizeof(s1)));
        for (int i = 0; i < 48; ++i) {
            const uintptr_t p = c->Rsp + i * 8;
            if (!readable(p, 8)) break;
            const uintptr_t v = *(const uintptr_t*)p;
            if (sym(v, s1, sizeof(s1))[0]) add("   rsp+%03X %016llX %s\n", i * 8, (unsigned long long)v, s1);
        }
        append_to_file(buf, len);
    }

    LONG CALLBACK veh(EXCEPTION_POINTERS* ep) {
        const auto* er = ep->ExceptionRecord;
        const DWORD code = er->ExceptionCode;
        if (code == EXCEPTION_SINGLE_STEP && g_ww_count > 0) {
            const DWORD64 dr6 = ep->ContextRecord->Dr6;
            if (dr6 & 0xF) {
                if (InterlockedIncrement(&g_ww_hits) <= MAX_WW_HITS) report_write_watch(ep, dr6);
                ep->ContextRecord->Dr6 = 0;
                return EXCEPTION_CONTINUE_EXECUTION;
            }
            return EXCEPTION_CONTINUE_SEARCH;
        }
        if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION &&
            code != EXCEPTION_PRIV_INSTRUCTION) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        const uintptr_t at = (uintptr_t)er->ExceptionAddress;
        const HMODULE m = module_of(at);
        const bool exec = code == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2 &&
            er->ExceptionInformation[0] == 8;
        // Faults in game code only once the trainer is up: REFramework probes game code under SEH during startup
        // (TU8.3 logged those). A detour jumping through a corrupted (non-zero) return slot lands in game code.
        const bool game_fault = g_ready && m == GetModuleHandleA(nullptr);
        if (!(exec || m == nullptr || m == g_self)) {
            if (!game_fault || InterlockedIncrement(&g_game_reports) > MAX_GAME_REPORTS) {
                return EXCEPTION_CONTINUE_SEARCH;
            }
        }
        if (InterlockedIncrement(&g_reports) > MAX_REPORTS) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        write_report(ep);
        return EXCEPTION_CONTINUE_SEARCH;
    }
}

void crashreport::watch(const char* name, const uintptr_t* value) {
    const LONG i = InterlockedIncrement(&g_watched_count) - 1;
    if (i < 64) {
        g_watched[i] = { name, value };
    }
}

void crashreport::install(const char* version) {
    static bool installed = false;
    if (installed) return;
    installed = true;
    g_version = version;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        (LPCSTR)&crashreport::install, &g_self);
    GetModuleFileNameA(nullptr, g_report_path, MAX_PATH);
    if (char* slash = strrchr(g_report_path, '\\')) slash[1] = 0;
    strcat_s(g_report_path, "Collab Trainer\\Log\\crash_report.txt");
    refresh_modules();
    AddVectoredExceptionHandler(1, veh);
}

void crashreport::check_hooks_periodic() {
    on_trainer_ready();
    static ULONGLONG next = 0, next_modules = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 1000;
    if (now >= next_modules) { // keep the handler's module table current (DLLs loaded after startup)
        next_modules = now + 10000;
        refresh_modules();
    }
    static std::unordered_set<uintptr_t> reported;
    unsigned checked = 0;
    FunctionHook::try_for_each_hook([&](const FunctionHook& h) {
        ++checked;
        if (h.target() == 0 || reported.count(h.target())) return;
        const HookState st = inspect(h);
        if (!st.bad()) return;
        reported.insert(h.target());
        char owner[96], s1[160], s2[160];
        owner_name(h, owner, sizeof(owner));
        spdlog::error("[HookWatch] {} hook at {} changed: {} (site {:02X} {:02X} {:02X} {:02X} {:02X}, relay {:x} -> {:x}, "
            "detour {:x}){}{}", owner, sym(h.target(), s1, sizeof(s1)), st.status, st.site[0], st.site[1], st.site[2],
            st.site[3], st.site[4], st.relay, st.final_dest, h.destination(),
            st.ret_changed ? ", return slot changed to " : (st.ret_null ? ", return slot is 0" : ""),
            st.ret_changed ? sym(st.ret_now, s2, sizeof(s2)) : "");
    });
    static bool announced = false;
    if (!announced && checked > 0) {
        announced = true;
        spdlog::info("[HookWatch] watching {} hooks (checked once a second; only changes are logged)", checked);
    }
}

namespace {
    DWORD g_watch_tid = 0;
    DWORD g_applied[2048]{};
    int g_applied_n = 0;

    bool applied(DWORD tid) {
        for (int i = 0; i < g_applied_n; ++i) if (g_applied[i] == tid) return true;
        return false;
    }

    // Sets DR0-DR3 (write, 8 bytes) on every thread not yet seen. A thread whose DR7 already has enabled breakpoints
    // (someone else's) is left alone. Nothing allocates while a thread is suspended.
    int apply_write_watch() {
        const LONG n = g_ww_count;
        DWORD64 dr7 = 0;
        for (LONG i = 0; i < n; ++i) dr7 |= (1ull << (i * 2)) | (1ull << (16 + i * 4)) | (2ull << (18 + i * 4));
        const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE) return 0;
        THREADENTRY32 te{ sizeof(te) };
        int done = 0;
        const DWORD pid = GetCurrentProcessId();
        for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
            if (te.th32OwnerProcessID != pid || te.th32ThreadID == g_watch_tid || applied(te.th32ThreadID)) continue;
            if (g_applied_n >= 2048) break;
            g_applied[g_applied_n++] = te.th32ThreadID;
            const HANDLE t = OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
            if (!t) continue;
            if (SuspendThread(t) != (DWORD)-1) {
                CONTEXT ctx{};
                ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
                if (GetThreadContext(t, &ctx) && (ctx.Dr7 & 0xFF) == 0) {
                    if (n > 0) ctx.Dr0 = (DWORD64)g_ww[0].addr;
                    if (n > 1) ctx.Dr1 = (DWORD64)g_ww[1].addr;
                    if (n > 2) ctx.Dr2 = (DWORD64)g_ww[2].addr;
                    if (n > 3) ctx.Dr3 = (DWORD64)g_ww[3].addr;
                    ctx.Dr7 = dr7;
                    if (SetThreadContext(t, &ctx)) ++done;
                }
                ResumeThread(t);
            }
            CloseHandle(t);
        }
        CloseHandle(snap);
        return done;
    }

    DWORD WINAPI watch_thread(LPVOID) {
        int total = 0;
        for (;;) {
            const int now = apply_write_watch();
            total += now;
            if (now > 0) spdlog::info("[WriteWatch] watchpoints set on {} more thread(s) ({} total)", now, total);
            Sleep(1000);
        }
    }
}

void crashreport::watch_writes(const char* name, uintptr_t* addr) {
    const LONG i = g_ww_count;
    if (i < 4 && ((uintptr_t)addr & 7) == 0) {
        g_ww[i] = { name, addr };
        g_ww_count = i + 1;
    }
}

void crashreport::on_trainer_ready() {
    if (InterlockedExchange(&g_ready, 1) != 0) return;
    if (g_ww_count > 0 && tu8debug::flag("WatchJmpRet")) {
        CreateThread(nullptr, 0, watch_thread, nullptr, 0, &g_watch_tid);
        spdlog::info("[WriteWatch] watching {} slot(s) for writes (TU8Debug WatchJmpRet=1)", (int)g_ww_count);
    }
}
