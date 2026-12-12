# SystemPulse

Cross-platform performance monitor in C++20 and Qt 6: CPU, GPU and RAM graphs,
process management, startup app manager and stored history.

## Build on Windows
Needs Qt 6.4+, CMake 3.21+, Visual Studio 2022 and (for temperatures) the .NET 8 SDK.
Run from a "x64 Native Tools" prompt, replacing the Qt path with yours:

    cmake -S . -B build -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
    cmake --build build --config Release
    ctest --test-dir build -C Release
    C:\Qt\6.8.3\msvc2022_64\bin\windeployqt build\src\app\Release\SystemPulse.exe
    dotnet publish tools\sensor-bridge -c Release -r win-x64 --self-contained -o build\src\app\Release

(Add Qt's `bin` folder to PATH before running ctest.)
Alternatively, push to GitHub: `.github/workflows/windows.yml` builds and packages it.

## Build on Linux
Needs CMake 3.21+, a C++20 compiler, and Qt 6 Widgets and Sql development packages.
On Debian/Ubuntu, install `build-essential cmake qt6-base-dev libqt6sql6-sqlite`,
then run:

    cmake -S . -B build
    cmake --build build --parallel
    ctest --test-dir build --output-on-failure

Linux reads CPU and memory usage from `/proc`, GPU utilization from the DRM sysfs
interface when the driver exposes it, and per-user XDG autostart entries. Process
termination and priority changes are limited by the permissions of the running user.
Temperature readings are currently Windows-only.

## Layout
- `src/core` - plain C++ types, interfaces and rules
- `src/platform/windows` - Win32 code, no Qt
- `src/platform/linux` - Linux `/proc`, `/sys`, process, and XDG autostart support
- `src/platform/demo` - simulated data for platforms without native support
- `src/app` - Qt Widgets UI and SQLite history
- `tools/sensor-bridge` - C# temperature helper (LibreHardwareMonitor)

## Notes
- Run as administrator for temperatures and for changing all-users startup entries.
- CPU temperatures may need the PawnIO driver (https://pawnio.eu); unsupported sensors show N/A.
- Disabling a startup app uses the same setting as Task Manager; nothing is deleted.

## Not yet included
Task Scheduler logon tasks, packaged (Store) startup apps, per-core graphs,
tray icon, alerts, installer.
