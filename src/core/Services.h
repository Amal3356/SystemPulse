#pragma once
#include <memory>
#include "Types.h"

namespace sp {

class IMetricsSource {
public:
    virtual ~IMetricsSource() = default;
    virtual SystemSample sample() = 0;
};

class IProcessService {
public:
    virtual ~IProcessService() = default;
    virtual std::vector<ProcessInfo> list() = 0;
    virtual Result terminate(std::uint32_t pid) = 0;
    virtual Result setPriority(std::uint32_t pid, Priority priority) = 0;
};

class IStartupService {
public:
    virtual ~IStartupService() = default;
    virtual std::vector<StartupItem> list() = 0;
    virtual Result setEnabled(const StartupItem& item, bool enabled) = 0;
};

// Implemented once per platform; the linker picks the right one.
std::unique_ptr<IMetricsSource> makeMetricsSource();
std::unique_ptr<IProcessService> makeProcessService();
std::unique_ptr<IStartupService> makeStartupService();

} // namespace sp
