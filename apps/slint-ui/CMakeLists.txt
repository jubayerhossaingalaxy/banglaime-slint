# Suborno Slint UI layer (C++ + Slint). Engine/TSF untouched:
# src/core and src/platform/windows remain the source of truth.
# Candidate window stays native Win32 in the TSF DLL; Slint owns
# Settings, Top Bar preview, Installer, About/Welcome.
cmake_minimum_required(VERSION 3.21)
project(SubornoSlintUi LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(Slint
    GIT_REPOSITORY https://github.com/slint-ui/slint.git
    GIT_TAG v1.9.2
    SOURCE_SUBDIR api/cpp
)
FetchContent_MakeAvailable(Slint)

add_executable(SubornoSlintUi src/main.cpp)
slint_target_sources(SubornoSlintUi
    ui/settings.slint
    ui/topbar.slint
    ui/candidate.slint
    ui/installer.slint
)
target_link_libraries(SubornoSlintUi PRIVATE Slint::Slint)
if(WIN32)
    target_compile_definitions(SubornoSlintUi PRIVATE UNICODE _UNICODE NOMINMAX)
endif()
