add_executable(core_tests core_tests.cpp)
target_link_libraries(core_tests PRIVATE sp_core)
add_test(NAME core COMMAND core_tests)

# Read-only checks against the real platform layer.
add_executable(platform_smoke platform_smoke.cpp)
target_link_libraries(platform_smoke PRIVATE sp_platform)
add_test(NAME platform COMMAND platform_smoke)

if(SYSTEMPULSE_BUILD_APP)
    find_package(Qt6 REQUIRED COMPONENTS Core Sql)
    add_executable(history_tests history_tests.cpp ${PROJECT_SOURCE_DIR}/src/app/HistoryStore.cpp)
    target_include_directories(history_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/app)
    target_link_libraries(history_tests PRIVATE sp_core Qt6::Core Qt6::Sql)
    add_test(NAME history COMMAND history_tests)
endif()
