file(GLOB preset_files CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/presets/*.volcamos")
set(embedded "${CMAKE_CURRENT_BINARY_DIR}/factory_presets.cpp")
add_custom_command(
    OUTPUT "${embedded}"
    COMMAND "${CMAKE_COMMAND}" "-DOUT=${embedded}" "-DDIR=${CMAKE_SOURCE_DIR}/presets" -P "${CMAKE_SOURCE_DIR}/cmake/embed_presets.cmake"
    DEPENDS ${preset_files} "${CMAKE_SOURCE_DIR}/cmake/embed_presets.cmake"
    VERBATIM
)

add_library(volcamos_core STATIC Audition.cpp Dice.cpp Patch.cpp Volca.cpp "${embedded}")
target_include_directories(volcamos_core PUBLIC "${CMAKE_SOURCE_DIR}")
target_compile_features(volcamos_core PUBLIC cxx_std_20)
set_target_properties(volcamos_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if (MSVC)
    target_compile_options(volcamos_core PRIVATE /W4 /permissive- /MP)
endif()

if (BUILD_TESTING)
    add_executable(volcamos_core_tests tests/core_tests.cpp)
    target_link_libraries(volcamos_core_tests PRIVATE volcamos_core Catch2::Catch2WithMain)
    add_test(NAME volcamos_core_tests COMMAND volcamos_core_tests)
endif()
