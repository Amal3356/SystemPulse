#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>

namespace sp {

// Processes that must never be terminated or re-prioritised from the UI.
inline bool isProtectedProcess(std::uint32_t pid, std::string name)
{
    if (pid == 0 || pid == 4)
        return true;
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    static constexpr std::array<std::string_view, 13> names{
        "system", "registry", "smss.exe", "csrss.exe", "wininit.exe", "winlogon.exe",
        "services.exe", "lsass.exe", "svchost.exe", "dwm.exe", "memory compression",
        "init", "systemd"};
    return std::find(names.begin(), names.end(), name) != names.end();
}

// CPU share of the whole machine from two cumulative time readings (same unit).
inline double cpuPercent(std::uint64_t busyDelta, std::uint64_t totalDelta)
{
    if (totalDelta == 0)
        return 0.0;
    return std::clamp(100.0 * static_cast<double>(busyDelta) / static_cast<double>(totalDelta), 0.0, 100.0);
}

} // namespace sp
