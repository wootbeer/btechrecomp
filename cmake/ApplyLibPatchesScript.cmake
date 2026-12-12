# Apply lib-patches/ to the submodules without configuring a build:
#   cmake -P cmake/ApplyLibPatchesScript.cmake
# tools/android_build.py runs this before Gradle, which compiles the engine's
# Android Java sources (patched by lib-patches) before CMake's own configure.
get_filename_component(CMAKE_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
include("${CMAKE_CURRENT_LIST_DIR}/ApplyLibPatches.cmake")
btech_apply_lib_patches(segagenesisrecomp)
btech_apply_lib_patches(recomp-ui)
