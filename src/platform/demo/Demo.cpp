// Simulated data for non-Windows development builds. Nothing here reads or changes the system.
#include <algorithm>
#include <cmath>
#include "Services.h"

namespace sp {
namespace {

constexpr std::uint64_t GiB = 1024ull * 1024 * 1024;

class DemoMetrics final : public IMetricsSource {
public:
    SystemSample sample() override
    {
        t_ += 0.15;
        SystemSample s;
        s.cpuPercent = 35 + 25 * std::sin(t_) + 6 * std::sin(t_ * 4.3);
        s.gpuPercent = 25 + 18 * std::sin(t_ * 0.6 + 2);
        s.ramPercent = 58 + 4 * std::sin(t_ * 0.2);
        s.ramTotalBytes = 16 * GiB;
        s.ramUsedBytes = static_cast<std::uint64_t>(*s.ramPercent / 100.0 * s.ramTotalBytes);
        return s;
    }
private:
    double t_ = 0;
};

class DemoProcesses final : public IProcessService {
public:
    std::vector<ProcessInfo> list() override { return items_; }
    Result terminate(std::uint32_t pid) override
    {
        std::erase_if(items_, [pid](const ProcessInfo& p) { return p.pid == pid; });
        return Result::success();
    }
    Result setPriority(std::uint32_t pid, Priority priority) override
    {
        for (auto& p : items_)
            if (p.pid == pid)
                p.priority = priority;
        return Result::success();
    }
private:
    std::vector<ProcessInfo> items_{
        {4, "System", 0.4, GiB / 100, Priority::Unknown},
        {1204, "browser.exe", 7.2, GiB, Priority::Normal},
        {2310, "editor.exe", 2.1, GiB / 2, Priority::Normal},
        {3388, "indexer.exe", 0.8, GiB / 8, Priority::BelowNormal}};
};

class DemoStartup final : public IStartupService {
public:
    std::vector<StartupItem> list() override { return items_; }
    Result setEnabled(const StartupItem& item, bool enabled) override
    {
        for (auto& i : items_)
            if (i.name == item.name && i.source == item.source)
                i.enabled = enabled;
        return Result::success();
    }
private:
    std::vector<StartupItem> items_{
        {"ChatClient", "chat.exe --minimized", StartupSource::UserRun, true},
        {"CloudSync", "sync.exe /background", StartupSource::MachineRun, true},
        {"Updater.lnk", "Updater.lnk", StartupSource::UserFolder, false}};
};

} // namespace

std::unique_ptr<IMetricsSource> makeMetricsSource() { return std::make_unique<DemoMetrics>(); }
std::unique_ptr<IProcessService> makeProcessService() { return std::make_unique<DemoProcesses>(); }
std::unique_ptr<IStartupService> makeStartupService() { return std::make_unique<DemoStartup>(); }

} // namespace sp
