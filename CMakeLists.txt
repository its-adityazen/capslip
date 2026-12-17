cmake_minimum_required(VERSION 3.20)
project(CapSlip VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(capslip WIN32
    src/main.cpp
    src/slip_detector.hpp
    src/stats_store.hpp
)

target_link_libraries(capslip PRIVATE user32 shell32)

if(MSVC)
    target_compile_options(capslip PRIVATE /W4 /WX /O2)
    set_property(TARGET capslip PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    target_compile_options(capslip PRIVATE -Wall -Wextra -Werror -O2 -municode)
    target_link_options(capslip PRIVATE -static -static-libgcc -static-libstdc++ -mwindows -municode)
endif()
