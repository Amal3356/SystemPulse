#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include "Rules.h"
#include "Services.h"
#include "Util.h"

namespace sp {
namespace {

class WindowsMetrics final : public IMetricsSource {
public:
    WindowsMetrics()
    {
        if (PdhOpenQueryW(nullptr, 0, &query_) == ERROR_SUCCESS) {
            if (PdhAddEnglishCounterW(query_, L"\\GPU Engine(*)\\Utilization Percentage", 0, &gpu_) != ERROR_SUCCESS)
                gpu_ = nullptr;
            PdhCollectQueryData(query_);
        }
        readCpuTimes(idle_, total_);
    }

    ~WindowsMetrics() override
    {
        if (query_)
            PdhCloseQuery(query_);
    }

    SystemSample sample() override
    {
        SystemSample s;

        std::uint64_t idle = 0, total = 0;
        if (readCpuTimes(idle, total)) {
            const auto totalDelta = total - total_;
            const auto idleDelta = idle - idle_;
            if (totalDelta > 0 && totalDelta >= idleDelta)
                s.cpuPercent = cpuPercent(totalDelta - idleDelta, totalDelta);
            idle_ = idle;
            total_ = total;
        }

        MEMORYSTATUSEX mem{};
        mem.dwLength = sizeof(mem);
        if (GlobalMemoryStatusEx(&mem)) {
            s.ramTotalBytes = mem.ullTotalPhys;
            s.ramUsedBytes = mem.ullTotalPhys - mem.ullAvailPhys;
            s.ramPercent = cpuPercent(s.ramUsedBytes, s.ramTotalBytes);
        }

        s.gpuPercent = readGpu();
        return s;
    }

private:
    static bool readCpuTimes(std::uint64_t& idle, std::uint64_t& total)
    {
        FILETIME i{}, k{}, u{};
        if (!GetSystemTimes(&i, &k, &u))
            return false;
        idle = win::toU64(i);
        total = win::toU64(k) + win::toU64(u); // kernel time already includes idle
        return true;
    }

    // Each instance is one process on one engine. Sum per engine, report the busiest.
    std::optional<double> readGpu()
    {
        if (!gpu_ || PdhCollectQueryData(query_) != ERROR_SUCCESS)
            return std::nullopt;

        DWORD size = 0, count = 0;
        if (PdhGetFormattedCounterArrayW(gpu_, PDH_FMT_DOUBLE, &size, &count, nullptr) !=
            static_cast<PDH_STATUS>(PDH_MORE_DATA))
            return std::nullopt;

        std::vector<PDH_FMT_COUNTERVALUE_ITEM_W> items(size / sizeof(PDH_FMT_COUNTERVALUE_ITEM_W) + 1);
        if (PdhGetFormattedCounterArrayW(gpu_, PDH_FMT_DOUBLE, &size, &count, items.data()) != ERROR_SUCCESS)
            return std::nullopt;

        std::map<std::wstring, double> engines;
        for (DWORD i = 0; i < count; ++i) {
            const DWORD status = items[i].FmtValue.CStatus;
            if (status != PDH_CSTATUS_VALID_DATA && status != PDH_CSTATUS_NEW_DATA)
                continue;
            const std::wstring name = items[i].szName; // pid_N_luid_..._eng_N_engtype_X
            const auto pos = name.find(L"_luid_");
            engines[pos == std::wstring::npos ? name : name.substr(pos)] += items[i].FmtValue.doubleValue;
        }

        double busiest = 0.0;
        for (const auto& [_, value] : engines)
            busiest = std::max(busiest, value);
        return std::min(busiest, 100.0);
    }

    PDH_HQUERY query_ = nullptr;
    PDH_HCOUNTER gpu_ = nullptr;
    std::uint64_t idle_ = 0;
    std::uint64_t total_ = 0;
};

} // namespace

std::unique_ptr<IMetricsSource> makeMetricsSource() { return std::make_unique<WindowsMetrics>(); }

} // namespace sp
