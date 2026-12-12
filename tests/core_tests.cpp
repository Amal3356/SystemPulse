#include "Check.h"
#include "Rules.h"

int main()
{
    CHECK(sp::isProtectedProcess(4, "anything"));
    CHECK(sp::isProtectedProcess(700, "LSASS.EXE"));
    CHECK(!sp::isProtectedProcess(1200, "notepad.exe"));
    CHECK(sp::cpuPercent(0, 0) == 0.0);
    CHECK(sp::cpuPercent(25, 100) == 25.0);
    CHECK(sp::cpuPercent(200, 100) == 100.0);
    std::puts("core tests passed");
}
