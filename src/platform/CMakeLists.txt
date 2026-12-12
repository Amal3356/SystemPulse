if(WIN32)
    add_library(sp_platform STATIC
        windows/Metrics.cpp
        windows/Processes.cpp
        windows/Startup.cpp)
    target_compile_definitions(sp_platform PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
    target_link_libraries(sp_platform PUBLIC sp_core PRIVATE pdh psapi advapi32 shell32 ole32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_library(sp_platform STATIC linux/Linux.cpp)
    target_link_libraries(sp_platform PUBLIC sp_core)
else()
    # Simulated data for platforms without a native implementation.
    add_library(sp_platform STATIC demo/Demo.cpp)
    target_link_libraries(sp_platform PUBLIC sp_core)
endif()
