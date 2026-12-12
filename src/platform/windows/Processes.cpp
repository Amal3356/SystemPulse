#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <unordered_map>
#include "Rules.h"
#include "Services.h"
#include "Util.h"

namespace sp {
namespace {

Priority fromClass(DWORD c)
{
    switch (c) {
    case IDLE_PRIORITY_CLASS: return Priority::Idle;
    case BELOW_NORMAL_PRIORITY_CLASS: return Priority::BelowNormal;
    case NORMAL_PRIORITY_CLASS: return Priority::Normal;
    case ABOVE_NORMAL_PRIORITY_CLASS: return Priority::AboveNormal;
    case HIGH_PRIORITY_CLASS: return Priority::High;
    default: return Priority::Unknown;
    }
}

DWORD toClass(Priority p)
{
    switch (p) {
    case Priority::Idle: return IDLE_PRIORITY_CLASS;
    case Priority::BelowNormal: return BELOW_NORMAL_PRIORITY_CLASS;
    case Priority::AboveNormal: return ABOVE_NORMAL_PRIORITY_CLASS;
    case Priority::High: return HIGH_PRIORITY_CLASS;
    default: return NORMAL_PRIORITY_CLASS;
    }
}

std::string nameOf(DWORD pid)
{
    win::Handle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snap)
        return {};
    PROCESSENTRY32W e{};
    e.dwSize = sizeof(e);
    for (BOOL more = Process32FirstW(snap.get(), &e); more; more = Process32NextW(snap.get(), &e))
        if (e.th32ProcessID == pid)
            return win::toUtf8(e.szExeFile);
    return {};
}

// Re-checked here, not only in the UI: the PID may have been reused since the list was drawn.
Result checkAllowed(std::uint32_t pid)
{
    const std::string name = nameOf(pid);
    if (name.empty())
        return Result::failure("The process is no longer running.");
    if (pid == GetCurrentProcessId() || isProtectedProcess(pid, name))
        return Result::failure(name + " is protected.");
    return Result::success();
}

class WindowsProcesses final : public IProcessService {
public:
    std::vector<ProcessInfo> list() override
    {
        std::vector<ProcessInfo> out;
        win::Handle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
        if (!snap)
            return out;

        FILETIME idle{}, kernel{}, user{};
        GetSystemTimes(&idle, &kernel, &user);
        const std::uint64_t system = win::toU64(kernel) + win::toU64(user);
        const std::uint64_t systemDelta = system - lastSystem_;

        std::unordered_map<DWORD, Times> seen;
        PROCESSENTRY32W e{};
        e.dwSize = sizeof(e);
        for (BOOL more = Process32FirstW(snap.get(), &e); more; more = Process32NextW(snap.get(), &e)) {
            if (e.th32ProcessID == 0)
                continue;
            ProcessInfo p;
            p.pid = e.th32ProcessID;
            p.name = win::toUtf8(e.szExeFile);

            win::Handle h(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p.pid));
            if (h) {
                PROCESS_MEMORY_COUNTERS mem{};
                if (GetProcessMemoryInfo(h.get(), &mem, sizeof(mem)))
                    p.memoryBytes = mem.WorkingSetSize;
                p.priority = fromClass(GetPriorityClass(h.get()));

                FILETIME created{}, exited{}, k{}, u{};
                if (GetProcessTimes(h.get(), &created, &exited, &k, &u)) {
                    const Times now{win::toU64(created), win::toU64(k) + win::toU64(u)};
                    const auto it = last_.find(p.pid);
                    if (lastSystem_ != 0 && it != last_.end() && it->second.created == now.created)
                        p.cpuPercent = cpuPercent(now.busy - it->second.busy, systemDelta);
                    seen.emplace(p.pid, now);
                }
            }
            out.push_back(std::move(p));
        }
        last_ = std::move(seen);
        lastSystem_ = system;
        return out;
    }

    Result terminate(std::uint32_t pid) override
    {
        if (auto r = checkAllowed(pid); !r.ok)
            return r;
        win::Handle h(OpenProcess(PROCESS_TERMINATE, FALSE, pid));
        if (!h)
            return win::fail("Opening the process", GetLastError());
        if (!TerminateProcess(h.get(), 1))
            return win::fail("Ending the process", GetLastError());
        return Result::success();
    }

    Result setPriority(std::uint32_t pid, Priority priority) override
    {
        if (auto r = checkAllowed(pid); !r.ok)
            return r;
        win::Handle h(OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid));
        if (!h)
            return win::fail("Opening the process", GetLastError());
        if (!SetPriorityClass(h.get(), toClass(priority)))
            return win::fail("Changing priority", GetLastError());
        return Result::success();
    }

private:
    struct Times { std::uint64_t created; std::uint64_t busy; };
    std::unordered_map<DWORD, Times> last_;
    std::uint64_t lastSystem_ = 0;
};

} // namespace

std::unique_ptr<IProcessService> makeProcessService() { return std::make_unique<WindowsProcesses>(); }

} // namespace sp
