#include <windows.h>
#include <shlobj.h>
#include <array>
#include <filesystem>
#include <vector>
#include "Services.h"
#include "Util.h"

// Enable/disable writes the same StartupApproved values Task Manager uses,
// so nothing is deleted and both tools agree on the state.
namespace sp {
namespace {

constexpr const wchar_t* kRun = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t* kRun32 = L"Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t* kApproved =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\";

struct Location {
    HKEY root;
    const wchar_t* approvedLeaf;
};

Location locate(StartupSource s)
{
    switch (s) {
    case StartupSource::UserRun: return {HKEY_CURRENT_USER, L"Run"};
    case StartupSource::MachineRun: return {HKEY_LOCAL_MACHINE, L"Run"};
    case StartupSource::MachineRun32: return {HKEY_LOCAL_MACHINE, L"Run32"};
    case StartupSource::UserFolder: return {HKEY_CURRENT_USER, L"StartupFolder"};
    case StartupSource::CommonFolder: return {HKEY_LOCAL_MACHINE, L"StartupFolder"};
    }
    return {HKEY_CURRENT_USER, L"Run"};
}

bool isEnabled(StartupSource source, const std::wstring& name)
{
    const Location loc = locate(source);
    const std::wstring key = std::wstring(kApproved) + loc.approvedLeaf;
    std::array<BYTE, 64> data{};
    DWORD size = static_cast<DWORD>(data.size());
    if (RegGetValueW(loc.root, key.c_str(), name.c_str(), RRF_RT_REG_BINARY | RRF_SUBKEY_WOW6464KEY,
                     nullptr, data.data(), &size) != ERROR_SUCCESS || size == 0)
        return true; // no record means enabled
    return (data[0] & 1) == 0;
}

void readRunKey(std::vector<StartupItem>& out, HKEY root, const wchar_t* path, StartupSource source)
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, path, 0, KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS)
        return;
    for (DWORD i = 0;; ++i) {
        std::vector<wchar_t> name(16384);
        std::vector<wchar_t> value(32768);
        DWORD nameLen = static_cast<DWORD>(name.size());
        DWORD valueBytes = static_cast<DWORD>((value.size() - 1) * sizeof(wchar_t));
        DWORD type = 0;
        const LONG rc = RegEnumValueW(key, i, name.data(), &nameLen, nullptr, &type,
                                      reinterpret_cast<BYTE*>(value.data()), &valueBytes);
        if (rc == ERROR_NO_MORE_ITEMS)
            break;
        if (rc != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || nameLen == 0)
            continue;
        const std::wstring n(name.data(), nameLen);
        out.push_back({win::toUtf8(n), win::toUtf8(value.data()), source, isEnabled(source, n)});
    }
    RegCloseKey(key);
}

void readFolder(std::vector<StartupItem>& out, const KNOWNFOLDERID& id, StartupSource source)
{
    PWSTR raw = nullptr;
    if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &raw))) {
        CoTaskMemFree(raw);
        return;
    }
    const std::filesystem::path dir(raw);
    CoTaskMemFree(raw);

    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::wstring file = it->path().filename().wstring();
        if (file == L"desktop.ini")
            continue;
        out.push_back({win::toUtf8(file), win::toUtf8(it->path().wstring()), source, isEnabled(source, file)});
    }
}

class WindowsStartup final : public IStartupService {
public:
    std::vector<StartupItem> list() override
    {
        std::vector<StartupItem> out;
        readRunKey(out, HKEY_CURRENT_USER, kRun, StartupSource::UserRun);
        readRunKey(out, HKEY_LOCAL_MACHINE, kRun, StartupSource::MachineRun);
        readRunKey(out, HKEY_LOCAL_MACHINE, kRun32, StartupSource::MachineRun32);
        readFolder(out, FOLDERID_Startup, StartupSource::UserFolder);
        readFolder(out, FOLDERID_CommonStartup, StartupSource::CommonFolder);
        return out;
    }

    Result setEnabled(const StartupItem& item, bool enabled) override
    {
        const Location loc = locate(item.source);
        const std::wstring path = std::wstring(kApproved) + loc.approvedLeaf;
        HKEY key = nullptr;
        LONG rc = RegCreateKeyExW(loc.root, path.c_str(), 0, nullptr, 0,
                                  KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr, &key, nullptr);
        if (rc != ERROR_SUCCESS)
            return win::fail("Opening the startup setting", static_cast<DWORD>(rc));

        std::array<BYTE, 12> data{};
        data[0] = enabled ? 0x02 : 0x03;
        if (!enabled) { // bytes 4..11 record when it was disabled
            FILETIME now{};
            GetSystemTimeAsFileTime(&now);
            CopyMemory(data.data() + 4, &now, sizeof(now));
        }
        rc = RegSetValueExW(key, win::toWide(item.name).c_str(), 0, REG_BINARY,
                            data.data(), static_cast<DWORD>(data.size()));
        RegCloseKey(key);
        if (rc != ERROR_SUCCESS)
            return win::fail("Saving the startup setting", static_cast<DWORD>(rc));
        return Result::success();
    }
};

} // namespace

std::unique_ptr<IStartupService> makeStartupService() { return std::make_unique<WindowsStartup>(); }

} // namespace sp
