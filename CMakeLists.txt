cmake_minimum_required(VERSION 3.24)

# macOS: one universal build (Apple silicon and Intel) that runs from macOS 11.
if (APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS the plugin runs on")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Architectures of the macOS build")
endif()

project(VolcaMos VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# The C++ runtime goes into the plugin, so a download works on a computer without Visual C++.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(PLUGINVAL_EXECUTABLE "" CACHE FILEPATH "Optional pluginval executable for the pluginval test")

include(FetchContent)
include(CTest)

# JUCE is pinned to the immutable commit behind tag 9.0.6, the same one TheMos and JunoMos use.
set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
set(JUCE_ENABLE_MODULE_SOURCE_GROUPS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    JUCE
    URL            https://github.com/juce-framework/JUCE/archive/654bdbc7a9db0dae90849b44abe91f339e9f0768.tar.gz
    URL_HASH       SHA256=152AC7A137BF738454EE49309AE969D0AE3ABDEEF7EBF1FB0C479C1F9CCC39B9
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(JUCE)

if (BUILD_TESTING)
    set(CATCH_INSTALL_DOCS OFF CACHE BOOL "" FORCE)
    set(CATCH_INSTALL_HELPERS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        Catch2
        URL            https://github.com/catchorg/Catch2/archive/9827c148c397289df17d3967692619a198032a24.tar.gz
        URL_HASH       SHA256=9F37D318E6BDFDCEDEE9260CFD5E769BDC0757D1F8A9AA978461E6BC6454E104
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(Catch2)
endif()

add_subdirectory(core)
add_subdirectory(plugin)
