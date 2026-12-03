cmake_minimum_required(VERSION 3.28)
project(MyGB VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Tipo de compilación por defecto si no se especifica por CLI
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING
        "Choose the type of build (Debug, Release, RelWithDebInfo, MinSizeRel, Profile)." FORCE)
endif()

if(NOT CMAKE_CONFIGURATION_TYPES)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        "Debug" "Release" "MinSizeRel" "RelWithDebInfo" "Profile")
endif()

# Configuración para profiling con perf (-O3 -g -fno-omit-frame-pointer):
#   - Opción 1: cmake -B build -DCMAKE_BUILD_TYPE=Profile
#   - Opción 2: cmake -B build -DENABLE_PROFILING=ON
option(ENABLE_PROFILING "Compile with optimizations and frame pointers (-O3 -g -fno-omit-frame-pointer) for perf profiling" OFF)

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
    if(ENABLE_PROFILING)
        add_compile_options(-O3 -g -fno-omit-frame-pointer)
    else()
        add_compile_options(
            "$<$<CONFIG:Profile>:-O3>"
            "$<$<CONFIG:Profile>:-g>"
            "$<$<CONFIG:Profile>:-fno-omit-frame-pointer>"
            "$<$<CONFIG:Profile>:-DNDEBUG>"
        )
    endif()
endif()

# Buscamos SDL2
find_package(SDL2 REQUIRED)

enable_testing()

set(CORE_SOURCES "src/cpu.cpp" "src/bus.cpp" "src/ppu.cpp" "src/cartridge.cpp" "src/mbc/mbc1.cpp" "src/mbc/mbc3.cpp" "src/apu.cpp")

# ---  EMULADOR ---
add_executable(MyGB src/main.cpp src/ui.cpp ${CORE_SOURCES})
target_include_directories(MyGB PRIVATE ${SDL2_INCLUDE_DIRS} "src")
target_link_libraries(MyGB PRIVATE ${SDL2_LIBRARIES})

# --- LOS TESTS (Blargg) ---
add_executable(MyGB_Tests tests/main_test.cpp ${CORE_SOURCES})
target_include_directories(MyGB_Tests PRIVATE ${SDL2_INCLUDE_DIRS} "src")
target_link_libraries(MyGB_Tests PRIVATE ${SDL2_LIBRARIES})

# --- BENCHMARK (Headless, sin SDL2) ---
add_executable(MyGB_Benchmark benchmarks/main_benchmark.cpp ${CORE_SOURCES})
target_include_directories(MyGB_Benchmark PRIVATE "src")

add_test(NAME BlarggTests COMMAND MyGB_Tests)