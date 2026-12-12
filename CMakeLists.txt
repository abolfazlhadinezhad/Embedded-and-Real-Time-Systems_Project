cmake_minimum_required(VERSION 3.21)

project(PeriodicTaskGenerator VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)

if(MSVC)
    add_compile_options(/utf-8)
endif()

set(phase1_font_files
    font/IRANSansX-Regular.ttf
    font/IRANSansX-Medium.ttf
    font/IRANSansX-Bold.ttf
)

set(phase1_window_sources src/AppFonts.cpp src/MainWindow.cpp src/CsvManager.cpp src/GanttChart.cpp)

qt_add_executable(PeriodicTaskGenerator WIN32 src/main.cpp ${phase1_window_sources})

add_library(phase1_core STATIC src/Task.cpp src/TaskGenerator.cpp src/TaskMetrics.cpp)
target_include_directories(phase1_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
add_library(phase2_core STATIC src/JobGenerator.cpp src/EdfScheduler.cpp)
target_link_libraries(phase2_core PUBLIC phase1_core)
target_link_libraries(PeriodicTaskGenerator PRIVATE phase2_core Qt6::Widgets)

qt_add_resources(PeriodicTaskGenerator "phase1_fonts"
    PREFIX "/fonts"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/font"
    FILES ${phase1_font_files}
)

if(WIN32)
    install(TARGETS PeriodicTaskGenerator
        RUNTIME_DEPENDENCY_SET phase1_runtime
        RUNTIME DESTINATION bin
    )
    install(IMPORTED_RUNTIME_ARTIFACTS Qt6::QWindowsIntegrationPlugin
        RUNTIME_DEPENDENCY_SET phase1_runtime
        RUNTIME DESTINATION bin/platforms
        LIBRARY DESTINATION bin/platforms
    )
    get_filename_component(compiler_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    install(RUNTIME_DEPENDENCY_SET phase1_runtime
        DIRECTORIES "$<TARGET_FILE_DIR:Qt6::Core>" "${compiler_bin}"
        PRE_EXCLUDE_REGEXES "^(api|ext)-ms-"
        POST_EXCLUDE_REGEXES "[/\\\\][Ss][Yy][Ss][Tt][Ee][Mm]32[/\\\\]"
        RUNTIME DESTINATION bin
    )
    set(deploy_qt_config "${CMAKE_CURRENT_BINARY_DIR}/deploy/qt.conf")
    file(WRITE "${deploy_qt_config}" "[Paths]\nPlugins=.\n")
    install(FILES "${deploy_qt_config}" DESTINATION bin)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(phase2_scheduler_tests tests/SchedulerTests.cpp)
    target_link_libraries(phase2_scheduler_tests PRIVATE phase2_core)
    add_test(NAME phase2_scheduler COMMAND phase2_scheduler_tests)

    add_executable(phase1_core_tests tests/TaskCoreTests.cpp)
    target_link_libraries(phase1_core_tests PRIVATE phase1_core)
    add_test(NAME phase1_core COMMAND phase1_core_tests)

    add_executable(phase1_csv_tests tests/CsvTests.cpp src/CsvManager.cpp)
    target_link_libraries(phase1_csv_tests PRIVATE phase1_core Qt6::Core)
    add_test(NAME phase1_csv COMMAND phase1_csv_tests)

    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    add_executable(phase1_gui_tests tests/GuiTests.cpp ${phase1_window_sources})
    target_link_libraries(phase1_gui_tests PRIVATE phase2_core Qt6::Widgets Qt6::Test)
    qt_add_resources(phase1_gui_tests "phase1_test_fonts"
        PREFIX "/fonts"
        BASE "${CMAKE_CURRENT_SOURCE_DIR}/font"
        FILES ${phase1_font_files}
    )
    add_test(NAME phase1_gui COMMAND phase1_gui_tests)
    set_tests_properties(phase1_gui PROPERTIES TIMEOUT 20)
endif()
