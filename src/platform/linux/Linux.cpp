#include <algorithm>
#include <charconv>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <vector>
#include "Rules.h"
#include "Services.h"

namespace sp {
namespace {

namespace fs = std::filesystem;

bool parseUnsigned(const std::string& value, std::uint64_t& parsed)
{
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), parsed);
    return error == std::errc{} && end == value.data() + value.size();
}

struct CpuTimes {
    std::uint64_t total = 0;
    std::uint64_t idle = 0;
};

bool readCpuTimes(CpuTimes& times)
{
    std::ifstream input("/proc/stat");
    std::string label;
    if (!(input >> label) || label != "cpu")
        return false;

    std::uint64_t values[8]{};
    for (auto& value : values) {
        if (!(input >> value))
            break;
        times.total += value;
    }
    times.idle = values[3] + values[4];
    return times.total > 0;
}

std::optional<double> readGpuUsage()
{
    std::error_code ec;
    const fs::path drm("/sys/class/drm");
    fs::directory_iterator it(drm, ec);
    if (ec)
        return std::nullopt;

    std::optional<double> busiest;
    for (const fs::directory_entry& entry : it) {
        const std::string name = entry.path().filename().string();
        if (name.size() < 5 || name.compare(0, 4, "card") != 0 ||
            !std::all_of(name.begin() + 4, name.end(), [](unsigned char c) { return std::isdigit(c); }))
            continue;

        std::ifstream input(entry.path() / "device" / "gpu_busy_percent");
        double usage = 0;
        if (input >> usage && std::isfinite(usage) && usage >= 0)
            busiest = std::max(busiest.value_or(0.0), std::min(usage, 100.0));
    }
    return busiest;
}

class LinuxMetrics final : public IMetricsSource {
public:
    LinuxMetrics()
    {
        havePreviousCpu_ = readCpuTimes(previousCpu_);
    }

    SystemSample sample() override
    {
        SystemSample sample;
        CpuTimes current;
        if (readCpuTimes(current)) {
            const std::uint64_t totalDelta = havePreviousCpu_ && current.total >= previousCpu_.total
                                                 ? current.total - previousCpu_.total
                                                 : 0;
            const std::uint64_t idleDelta = current.idle >= previousCpu_.idle
                                                ? current.idle - previousCpu_.idle
                                                : totalDelta;
            if (totalDelta > 0 && totalDelta >= idleDelta)
                sample.cpuPercent = cpuPercent(totalDelta - idleDelta, totalDelta);
            previousCpu_ = current;
            havePreviousCpu_ = true;
        }

        std::ifstream memory("/proc/meminfo");
        std::string key;
        std::uint64_t value = 0;
        std::string unit;
        std::uint64_t totalKb = 0;
        std::uint64_t availableKb = 0;
        bool haveAvailable = false;
        while (memory >> key >> value >> unit) {
            if (key == "MemTotal:")
                totalKb = value;
            else if (key == "MemAvailable:") {
                availableKb = value;
                haveAvailable = true;
            }
        }
        if (totalKb > 0 && haveAvailable && availableKb <= totalKb) {
            sample.ramTotalBytes = totalKb * 1024;
            sample.ramUsedBytes = (totalKb - availableKb) * 1024;
            sample.ramPercent = cpuPercent(sample.ramUsedBytes, sample.ramTotalBytes);
        }
        sample.gpuPercent = readGpuUsage();
        return sample;
    }

private:
    CpuTimes previousCpu_;
    bool havePreviousCpu_ = false;
};

struct ProcessTimes {
    std::uint64_t start = 0;
    std::uint64_t busy = 0;
    std::uint64_t memory = 0;
    long nice = 0;
    std::string name;
};

bool readProcessTimes(std::uint32_t pid, ProcessTimes& result)
{
    std::ifstream stat("/proc/" + std::to_string(pid) + "/stat");
    std::string line;
    if (!std::getline(stat, line))
        return false;

    const auto open = line.find('(');
    const auto close = line.rfind(')');
    if (open == std::string::npos || close == std::string::npos || close <= open)
        return false;
    result.name = line.substr(open + 1, close - open - 1);

    std::istringstream fields(line.substr(close + 1));
    std::string field;
    std::vector<std::string> values;
    while (fields >> field)
        values.push_back(field);
    if (values.size() <= 19)
        return false;

    // The remaining fields start at proc(5)'s state field (field 3).
    std::uint64_t user = 0;
    std::uint64_t system = 0;
    if (!parseUnsigned(values[11], user) || !parseUnsigned(values[12], system) ||
        !parseUnsigned(values[19], result.start))
        return false;
    const auto [niceEnd, niceError] =
        std::from_chars(values[16].data(), values[16].data() + values[16].size(), result.nice);
    if (niceError != std::errc{} || niceEnd != values[16].data() + values[16].size())
        return false;
    result.busy = user + system;

    std::ifstream statm("/proc/" + std::to_string(pid) + "/statm");
    std::uint64_t virtualPages = 0;
    std::uint64_t residentPages = 0;
    if (statm >> virtualPages >> residentPages) {
        const long pageSize = sysconf(_SC_PAGESIZE);
        if (pageSize > 0)
            result.memory = residentPages * static_cast<std::uint64_t>(pageSize);
    }
    return true;
}

Priority priorityFromNice(long nice)
{
    if (nice >= 15)
        return Priority::Idle;
    if (nice >= 5)
        return Priority::BelowNormal;
    if (nice <= -10)
        return Priority::High;
    if (nice <= -5)
        return Priority::AboveNormal;
    return Priority::Normal;
}

int niceFromPriority(Priority priority)
{
    switch (priority) {
    case Priority::Idle: return 19;
    case Priority::BelowNormal: return 10;
    case Priority::AboveNormal: return -5;
    case Priority::High: return -10;
    case Priority::Normal:
    case Priority::Unknown: return 0;
    }
    return 0;
}

std::optional<std::uint32_t> parsePid(std::string_view text)
{
    std::uint32_t pid = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), pid);
    if (error != std::errc{} || end != text.data() + text.size() || pid == 0)
        return std::nullopt;
    return pid;
}

Result checkProcess(std::uint32_t pid, ProcessTimes& process)
{
    if (pid == 0 || !readProcessTimes(pid, process))
        return Result::failure("The process is no longer running or cannot be read.");
    if (pid == 1 || pid == static_cast<std::uint32_t>(getpid()) ||
        isProtectedProcess(pid, process.name))
        return Result::failure(process.name + " is protected.");
    return Result::success();
}

std::string systemError(const char* operation)
{
    return std::string(operation) + " failed: " + std::strerror(errno);
}

class LinuxProcesses final : public IProcessService {
public:
    std::vector<ProcessInfo> list() override
    {
        CpuTimes system;
        const bool haveSystem = readCpuTimes(system);
        const std::uint64_t systemDelta = haveSystem && system.total >= previousSystem_
                                              ? system.total - previousSystem_
                                              : 0;
        const long ticksPerSecond = sysconf(_SC_CLK_TCK);
        std::map<std::uint32_t, ProcessTimes> current;
        std::vector<ProcessInfo> processes;
        std::error_code ec;
        for (fs::directory_iterator it("/proc", ec), end; !ec && it != end; it.increment(ec)) {
            const auto pid = parsePid(it->path().filename().string());
            if (!pid)
                continue;
            ProcessTimes times;
            if (!readProcessTimes(*pid, times))
                continue;

            ProcessInfo process;
            process.pid = *pid;
            process.name = times.name;
            process.memoryBytes = times.memory;
            process.priority = priorityFromNice(times.nice);
            const auto previous = previous_.find(*pid);
            if (ticksPerSecond > 0 && systemDelta > 0 && previous != previous_.end() &&
                previous->second.start == times.start && times.busy >= previous->second.busy) {
                process.cpuPercent = cpuPercent(times.busy - previous->second.busy, systemDelta);
            }
            current.emplace(*pid, times);
            processes.push_back(std::move(process));
        }
        if (haveSystem)
            previousSystem_ = system.total;
        previous_ = std::move(current);
        return processes;
    }

    Result terminate(std::uint32_t pid) override
    {
        ProcessTimes process;
        if (const Result result = checkProcess(pid, process); !result.ok)
            return result;
        if (kill(static_cast<pid_t>(pid), SIGTERM) != 0)
            return Result::failure(systemError("Sending the terminate signal"));
        return Result::success();
    }

    Result setPriority(std::uint32_t pid, Priority priority) override
    {
        ProcessTimes process;
        if (const Result result = checkProcess(pid, process); !result.ok)
            return result;
        if (setpriority(PRIO_PROCESS, static_cast<id_t>(pid), niceFromPriority(priority)) != 0)
            return Result::failure(systemError("Changing process priority"));
        return Result::success();
    }

private:
    std::map<std::uint32_t, ProcessTimes> previous_;
    std::uint64_t previousSystem_ = 0;
};

fs::path autostartDirectory()
{
    const char* configured = std::getenv("XDG_CONFIG_HOME");
    if (configured && *configured) {
        fs::path path(configured);
        if (path.is_absolute())
            return path / "autostart";
    }
    const char* home = std::getenv("HOME");
    return home && *home ? fs::path(home) / ".config" / "autostart" : fs::path();
}

struct DesktopEntry {
    std::string name;
    std::string command;
    bool enabled = true;
};

bool readDesktopEntry(const fs::path& path, DesktopEntry& entry)
{
    std::ifstream input(path);
    if (!input)
        return false;

    bool inEntry = false;
    bool foundEntry = false;
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.size() >= 2 && line.front() == '[' && line.back() == ']') {
            inEntry = line == "[Desktop Entry]";
            foundEntry = foundEntry || inEntry;
            continue;
        }
        if (!inEntry)
            continue;
        const auto separator = line.find('=');
        if (separator == std::string::npos)
            continue;
        const std::string key = line.substr(0, separator);
        const std::string value = line.substr(separator + 1);
        if (key == "Name")
            entry.name = value;
        else if (key == "Exec")
            entry.command = value;
        else if (key == "Hidden" && value == "true")
            entry.enabled = false;
        else if (key == "X-GNOME-Autostart-enabled" && value == "false")
            entry.enabled = false;
    }
    return foundEntry;
}

std::string setDesktopEnabled(const std::string& contents, bool enabled)
{
    std::vector<std::string> lines;
    std::istringstream input(contents);
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        lines.push_back(std::move(line));
    }

    std::size_t start = lines.size();
    std::size_t end = lines.size();
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (lines[i] == "[Desktop Entry]") {
            start = i;
            end = lines.size();
            for (std::size_t j = i + 1; j < lines.size(); ++j) {
                if (!lines[j].empty() && lines[j].front() == '[') {
                    end = j;
                    break;
                }
            }
            break;
        }
    }
    if (start == lines.size())
        return {};

    bool hasHidden = false;
    bool hasGnomeEnabled = false;
    for (std::size_t i = start + 1; i < end; ++i) {
        const auto separator = lines[i].find('=');
        if (separator == std::string::npos)
            continue;
        const std::string key = lines[i].substr(0, separator);
        if (key == "Hidden") {
            lines[i] = std::string("Hidden=") + (enabled ? "false" : "true");
            hasHidden = true;
        } else if (key == "X-GNOME-Autostart-enabled") {
            lines[i] = std::string("X-GNOME-Autostart-enabled=") + (enabled ? "true" : "false");
            hasGnomeEnabled = true;
        }
    }
    std::size_t insertAt = end;
    if (!hasHidden)
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(insertAt++),
                     std::string("Hidden=") + (enabled ? "false" : "true"));
    if (!hasGnomeEnabled)
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(insertAt),
                     std::string("X-GNOME-Autostart-enabled=") + (enabled ? "true" : "false"));

    std::string updated;
    for (const std::string& outputLine : lines) {
        updated += outputLine;
        updated.push_back('\n');
    }
    return updated;
}

Result writeAtomically(const fs::path& path, const std::string& contents)
{
    struct stat original {};
    if (stat(path.c_str(), &original) != 0)
        return Result::failure(systemError("Reading startup file permissions"));

    std::string pattern = path.string() + ".XXXXXX";
    std::vector<char> temporary(pattern.begin(), pattern.end());
    temporary.push_back('\0');
    const int fd = mkstemp(temporary.data());
    if (fd < 0)
        return Result::failure(systemError("Creating temporary startup file"));

    int failure = fchmod(fd, original.st_mode & 0777) == 0 ? 0 : errno;
    std::size_t written = 0;
    while (failure == 0 && written < contents.size()) {
        const ssize_t count = write(fd, contents.data() + written, contents.size() - written);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0) {
            if (count == 0)
                errno = EIO;
            failure = errno;
            break;
        }
        written += static_cast<std::size_t>(count);
    }
    if (failure == 0 && fsync(fd) != 0)
        failure = errno;
    const int closeResult = close(fd);
    if (failure == 0 && closeResult != 0)
        failure = errno;
    if (failure == 0 && rename(temporary.data(), path.c_str()) != 0)
        failure = errno;
    if (failure == 0)
        return Result::success();

    unlink(temporary.data());
    errno = failure;
    return Result::failure(systemError("Updating startup entry"));
}

class LinuxStartup final : public IStartupService {
public:
    std::vector<StartupItem> list() override
    {
        std::vector<StartupItem> items;
        const fs::path directory = autostartDirectory();
        if (directory.empty())
            return items;

        std::error_code ec;
        for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
            const fs::path path = it->path();
            if (path.extension() != ".desktop")
                continue;
            DesktopEntry entry;
            if (!readDesktopEntry(path, entry))
                continue;
            const std::string filename = path.filename().string();
            items.push_back({filename, entry.command, StartupSource::UserFolder, entry.enabled,
                             entry.name});
        }
        return items;
    }

    Result setEnabled(const StartupItem& item, bool enabled) override
    {
        const fs::path filename(item.name);
        if (item.source != StartupSource::UserFolder || filename.has_parent_path() ||
            filename.filename() != filename || filename.extension() != ".desktop")
            return Result::failure("Only per-user XDG autostart entries can be changed.");

        const fs::path directory = autostartDirectory();
        if (directory.empty())
            return Result::failure("The per-user XDG autostart directory is unavailable.");
        const fs::path path = directory / filename;
        std::ifstream input(path);
        if (!input)
            return Result::failure("The startup entry is no longer available.");
        const std::string contents((std::istreambuf_iterator<char>(input)),
                                   std::istreambuf_iterator<char>());
        if (input.bad())
            return Result::failure("Could not read the startup entry.");
        DesktopEntry entry;
        if (!readDesktopEntry(path, entry))
            return Result::failure("The startup entry is not a valid Desktop Entry file.");
        const std::string updated = setDesktopEnabled(contents, enabled);
        if (updated.empty())
            return Result::failure("The startup entry is not a valid Desktop Entry file.");
        return writeAtomically(path, updated);
    }
};

} // namespace

std::unique_ptr<IMetricsSource> makeMetricsSource() { return std::make_unique<LinuxMetrics>(); }
std::unique_ptr<IProcessService> makeProcessService() { return std::make_unique<LinuxProcesses>(); }
std::unique_ptr<IStartupService> makeStartupService() { return std::make_unique<LinuxStartup>(); }

} // namespace sp
