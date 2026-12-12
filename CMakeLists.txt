cmake_minimum_required(VERSION 3.24)
set(GENESIS_RECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/segagenesisrecomp" CACHE PATH "Genesis engine checkout")
# Local engine changes (lib-patches/segagenesisrecomp/), applied to the submodule at configure time.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyLibPatches.cmake")
btech_apply_lib_patches(segagenesisrecomp)
btech_apply_lib_patches(recomp-ui)
include("${GENESIS_RECOMP_ROOT}/cmake/GenesisTitle.cmake")
genesisrecomp_add_title(MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/title.json")

# Screen filters run on the CPU every frame: keep them fast in quick builds too
# (the last -O wins; this file's loops are written to vectorize).
# Add to Steam downloads its artwork with urlmon on Windows.
if(WIN32)
    target_link_libraries(BattleTechRecomp PRIVATE urlmon)
endif()
set_source_files_properties(src/screen_filter.c TARGET_DIRECTORY BattleTechRecomp
    PROPERTIES COMPILE_OPTIONS "-O3")

# MSYS2's SDL2 package is now sdl2-compat: its SDL2.dll loads SDL3.dll at run
# time, so the engine's import-based DLL staging misses SDL3.dll and the game
# only starts when MinGW64's bin folder is on PATH ("Failed loading SDL3
# library", 0xc0000142). Stage SDL3.dll and its own dependencies next to the exe.
if(WIN32 AND DEFINED GENESIS_MINGW_ROOT AND EXISTS "${GENESIS_MINGW_ROOT}/bin/SDL3.dll")
    add_custom_command(TARGET BattleTechRecomp POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${GENESIS_MINGW_ROOT}/bin/SDL3.dll" "$<TARGET_FILE_DIR:BattleTechRecomp>"
        COMMAND "${CMAKE_COMMAND}"
            "-DGENESIS_RUNTIME_EXE=$<TARGET_FILE:BattleTechRecomp>"
            "-DGENESIS_RUNTIME_LIBRARY=$<TARGET_FILE_DIR:BattleTechRecomp>/SDL3.dll"
            "-DGENESIS_RUNTIME_BIN=${GENESIS_MINGW_ROOT}/bin"
            "-DGENESIS_RUNTIME_OBJDUMP=${CMAKE_OBJDUMP}"
            -P "${GENESIS_RECOMP_ROOT}/cmake/GenesisStageRuntime.cmake"
        VERBATIM)
endif()
