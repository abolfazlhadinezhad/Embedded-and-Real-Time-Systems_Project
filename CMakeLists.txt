cmake_minimum_required(VERSION 3.21)

project(PeriodicTaskGenerator VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)

qt_add_executable(PeriodicTaskGenerator WIN32 src/main.cpp)
target_link_libraries(PeriodicTaskGenerator PRIVATE Qt6::Widgets)
