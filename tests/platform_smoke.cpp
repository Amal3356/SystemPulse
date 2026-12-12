#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include "Check.h"
#include "Services.h"
#ifdef __linux__
#include <unistd.h>
#endif

int main()
{
    auto metrics = sp::makeMetricsSource();
    auto processes = sp::makeProcessService();
    processes->list();
    std::this_thread::sleep_for(std::chrono::seconds(1));

    const auto s = metrics->sample();
    CHECK(s.ramTotalBytes > 0);
    CHECK(s.ramUsedBytes <= s.ramTotalBytes);
    const auto list = processes->list();
    CHECK(!list.empty());
#ifdef __linux__
    CHECK(!processes->terminate(static_cast<std::uint32_t>(getpid())).ok);
    CHECK(!processes->setPriority(static_cast<std::uint32_t>(getpid()), sp::Priority::Normal).ok);

    const std::filesystem::path config =
        std::filesystem::temp_directory_path() / ("systempulse-test-" + std::to_string(getpid()));
    std::filesystem::remove_all(config);
    std::filesystem::create_directories(config / "autostart");
    const std::filesystem::path entryPath = config / "autostart" / "sample.desktop";
    {
        std::ofstream entry(entryPath);
        entry << "[Desktop Entry]\nName=Sample App\nExec=sample-app\n";
    }

    const char* oldConfig = std::getenv("XDG_CONFIG_HOME");
    const std::string savedConfig = oldConfig ? oldConfig : "";
    const bool hadConfig = oldConfig != nullptr;
    setenv("XDG_CONFIG_HOME", config.c_str(), 1);
    auto startupService = sp::makeStartupService();
    auto startupItems = startupService->list();
    CHECK(startupItems.size() == 1);
    CHECK(startupItems.front().displayName == "Sample App");
    CHECK(startupService->setEnabled(startupItems.front(), false).ok);
    startupItems = startupService->list();
    CHECK(startupItems.size() == 1 && !startupItems.front().enabled);
    CHECK(startupService->setEnabled(startupItems.front(), true).ok);
    startupItems = startupService->list();
    CHECK(startupItems.size() == 1 && startupItems.front().enabled);
    if (hadConfig)
        setenv("XDG_CONFIG_HOME", savedConfig.c_str(), 1);
    else
        unsetenv("XDG_CONFIG_HOME");
    std::filesystem::remove_all(config);
#endif
    const auto startup = sp::makeStartupService()->list();

    std::printf("cpu=%.1f ram=%.1f gpu=%.1f processes=%zu startup=%zu\n",
                s.cpuPercent.value_or(-1), s.ramPercent.value_or(-1), s.gpuPercent.value_or(-1),
                list.size(), startup.size());
}
