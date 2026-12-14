#pragma once
// TU8 port: runtime switches for bisecting problems without rebuilding.
// File: <game>\Collab Trainer\Configs\TU8Debug.ini
//   [Debug]
//   DisableControllerHook=1
//   DisableDInputHook=1
//   SkipMods=ModNameA,ModNameB      (names as in the trainer log, e.g. InputSystem,DoppelWeaponSwitcher)
#include <windows.h>
#include <string>
#include <string_view>
#include <sstream>

namespace tu8debug {
    inline const char* ini_path() { return ".\\Collab Trainer\\Configs\\TU8Debug.ini"; }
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
}
