#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace sp {

struct SystemSample {
    std::optional<double> cpuPercent;
    std::optional<double> ramPercent;
    std::optional<double> gpuPercent;
    std::uint64_t ramUsedBytes = 0;
    std::uint64_t ramTotalBytes = 0;
};

enum class Priority { Idle, BelowNormal, Normal, AboveNormal, High, Unknown };

struct ProcessInfo {
    std::uint32_t pid = 0;
    std::string name;                 // UTF-8
    std::optional<double> cpuPercent; // empty on first sighting or access denied
    std::uint64_t memoryBytes = 0;
    Priority priority = Priority::Unknown;
};

enum class StartupSource { UserRun, MachineRun, MachineRun32, UserFolder, CommonFolder };

struct StartupItem {
    std::string name;    // registry value or file name, UTF-8
    std::string command; // UTF-8
    StartupSource source = StartupSource::UserRun;
    bool enabled = true;
    std::string displayName; // optional friendly name; name remains the stable identifier
};

struct Result {
    bool ok = true;
    std::string error;
    static Result success() { return {}; }
    static Result failure(std::string message) { return {false, std::move(message)}; }
};

} // namespace sp
