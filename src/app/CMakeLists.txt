find_package(Qt6 REQUIRED COMPONENTS Widgets Sql)
set(CMAKE_AUTOMOC ON)

add_executable(SystemPulse WIN32
    main.cpp
    MainWindow.cpp
    DashboardPage.cpp
    HistoryPage.cpp
    ProcessPage.cpp
    StartupPage.cpp
    LineGraph.cpp
    HistoryStore.cpp
    TemperatureClient.cpp)

target_link_libraries(SystemPulse PRIVATE sp_core sp_platform Qt6::Widgets Qt6::Sql)
