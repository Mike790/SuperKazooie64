cmake_minimum_required(VERSION 3.26)
project(SK64Mario C)
# Keep the original games' overlapping headers and preprocessor flags isolated.
set_property(DIRECTORY PROPERTY INCLUDE_DIRECTORIES "")
set_property(DIRECTORY PROPERTY COMPILE_DEFINITIONS "")
set(CMAKE_C_STANDARD 11)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(GS "${ROOT}/.build/sm64-source")
set(LUS "${ROOT}/Lighthouse-1.2.2/libultraship")
file(GLOB ACTIONS "${GS}/src/game/mario*.c")
add_library(SK64Mario SHARED
    ${ACTIONS}
    "${GS}/src/game/camera.c"
    "${GS}/src/game/platform_displacement.c"
    "${GS}/src/game/sk64_input.c"
    "${GS}/src/game/sk64_helpers.c"
    "${GS}/src/game/interaction.c"
    "${GS}/src/engine/math_util.c"
    "${GS}/src/engine/surface_collision.c"
    "${GS}/src/engine/graph_node.c"
    bridge.c
    host_services.c
    host_memory.c
)
target_include_directories(SK64Mario PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}" compat "${GS}" "${GS}/include" "${GS}/src" "${GS}/src/game"
    "${LUS}/include" "${LUS}/include/libultraship")
target_compile_definitions(SK64Mario PRIVATE SK64_BUILD VERSION_US=1 ENABLE_RUMBLE=0 F3DEX_GBI_2=1 GBI_FLOATS=1 _LANGUAGE_C _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
target_compile_options(SK64Mario PRIVATE /O2 /Gy /wd4244 /wd4305 /wd4267 /wd4018)
target_link_options(SK64Mario PRIVATE /OPT:REF /OPT:ICF)
