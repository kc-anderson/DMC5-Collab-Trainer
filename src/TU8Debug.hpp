#pragma once
// TU8 port: runtime switches for bisecting problems without rebuilding.
// File: <game>\Collab Trainer\Configs\TU8Debug.ini
//   [Debug]
//   DisableControllerHook=1
//   DisableDInputHook=1
//   SkipMods=ModNameA,ModNameB      (names as in the trainer log, e.g. InputSystem,DoppelWeaponSwitcher)
//   Verbose=1                       input/UI diagnostics in the trainer log (off by default: they add MBs per session)
#include <windows.h>
#include <string>
#include <string_view>
#include <sstream>
#include <spdlog/spdlog.h>

namespace tu8debug {
    // Absolute path next to the game exe: GetPrivateProfile* falls back to the Windows dir for relative paths.
    inline const char* ini_path() {
        static std::string path = [] {
            char buf[MAX_PATH]{};
            GetModuleFileNameA(nullptr, buf, MAX_PATH);
            std::string p{ buf };
            auto pos = p.find_last_of("\\/");
            p = (pos == std::string::npos) ? std::string{} : p.substr(0, pos + 1);
            return p + "Collab Trainer\\Configs\\TU8Debug.ini";
        }();
        return path.c_str();
    }
    inline bool flag(const char* key) { return GetPrivateProfileIntA("Debug", key, 0, ini_path()) != 0; }
    inline bool skip_mod(std::string_view name) {
        char buf[4096]{};
        GetPrivateProfileStringA("Debug", "SkipMods", "", buf, sizeof(buf), ini_path());
        std::stringstream ss{ std::string{ buf } };
        std::string item;
        while (std::getline(ss, item, ',')) {
            while (!item.empty() && (item.front() == ' ' || item.front() == '\t')) item.erase(item.begin());
            while (!item.empty() && (item.back() == ' ' || item.back() == '\t')) item.pop_back();
            if (!item.empty() && item == name) return true;
        }
        return false;
    }
    // read once; diagnostics are on hot paths
    inline bool verbose() {
        static const bool v = flag("Verbose");
        return v;
    }
}

// Diagnostic log line, only written with Verbose=1 in TU8Debug.ini.
#define TU8_VLOG(...) do { if (tu8debug::verbose()) { spdlog::info(__VA_ARGS__); } } while (0)
