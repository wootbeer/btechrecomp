# Local fixes to the upstream submodules, kept as patch files in
# lib-patches/<name>/ and applied to the submodule's working tree at
# configure time. A stamp in the submodule's Git folder records which patches
# (by content) the working tree has; when the set changes -- a patch added,
# changed or removed -- the working tree is reset to the submodule's own
# sources and all of its patches are applied again. (So don't keep other
# edits in a patched submodule's working tree.)
# The submodule is <name> (at the repo root) unless a folder (relative to the repo root) is
# given, as for submodules nested in another one.
find_package(Git REQUIRED)

function(btech_apply_lib_patches submodule)
    if (ARGC GREATER 1)
        set(dir "${CMAKE_SOURCE_DIR}/${ARGV1}")
    else()
        set(dir "${CMAKE_SOURCE_DIR}/${submodule}")
    endif()
    # CONFIGURE_DEPENDS and CMAKE_CONFIGURE_DEPENDS: adding, removing or changing a patch
    # re-runs the configure (and so this) on the next build, not just on a manual reconfigure.
    if (CMAKE_SCRIPT_MODE_FILE)
        file(GLOB patches "${CMAKE_SOURCE_DIR}/lib-patches/${submodule}/*.patch")
    else()
        file(GLOB patches CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/lib-patches/${submodule}/*.patch")
    endif()
    if (NOT CMAKE_SCRIPT_MODE_FILE)
        set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${patches})
    endif()
    list(SORT patches)

    set(state "")
    foreach(patch IN LISTS patches)
        get_filename_component(name "${patch}" NAME)
        file(SHA256 "${patch}" hash)
        string(APPEND state "${name} ${hash}\n")
    endforeach()

    # safe.directory: Git refuses to work in a checkout it thinks another user owns, which
    # Windows reports for folders created as Administrator.
    set(git "${GIT_EXECUTABLE}" -c safe.directory=*)
    execute_process(
        COMMAND ${git} rev-parse --absolute-git-dir
        WORKING_DIRECTORY "${dir}"
        RESULT_VARIABLE result OUTPUT_VARIABLE git_dir ERROR_VARIABLE error
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    if (NOT result EQUAL 0)
        message(FATAL_ERROR "Couldn't find the Git folder of ${dir}:\n${error}")
    endif()
    set(stamp "${git_dir}/btech-lib-patches.txt")
    # The tree's fingerprint: its changes from the submodule's own commit.
    # Checking each patch in reverse doesn't work once later patches change
    # lines an earlier one touched, so compare what the tree holds instead.
    macro(btech_tree_fingerprint out)
        execute_process(
            COMMAND ${git} diff HEAD --binary
            WORKING_DIRECTORY "${dir}"
            RESULT_VARIABLE fp_result OUTPUT_VARIABLE fp_diff ERROR_QUIET)
        execute_process(
            COMMAND ${git} status --porcelain --untracked-files=all
            WORKING_DIRECTORY "${dir}"
            OUTPUT_VARIABLE fp_status ERROR_QUIET)
        string(SHA256 ${out} "${fp_diff}\n--\n${fp_status}")
    endmacro()
    if (EXISTS "${stamp}")
        file(READ "${stamp}" applied)
        btech_tree_fingerprint(tree)
        if (fp_result EQUAL 0 AND applied STREQUAL "${state}tree ${tree}\n")
            return()   # same patches, and the tree still holds exactly them
        endif()
    endif()

    file(REMOVE "${stamp}")
    execute_process(
        COMMAND ${git} checkout -- .
        WORKING_DIRECTORY "${dir}"
        RESULT_VARIABLE result ERROR_VARIABLE error)
    if (NOT result EQUAL 0)
        message(FATAL_ERROR "Couldn't reset ${dir} to apply its patches:\n${error}")
    endif()
    # Files the patches added are untracked; remove them, or they can't be added again.
    execute_process(
        COMMAND ${git} clean -fdq
        WORKING_DIRECTORY "${dir}"
        RESULT_VARIABLE result ERROR_VARIABLE error)
    if (NOT result EQUAL 0)
        message(FATAL_ERROR "Couldn't clean ${dir} to apply its patches:\n${error}")
    endif()
    foreach(patch IN LISTS patches)
        execute_process(
            COMMAND ${git} apply --ignore-whitespace "${patch}"
            WORKING_DIRECTORY "${dir}"
            RESULT_VARIABLE result ERROR_VARIABLE error)
        if (NOT result EQUAL 0)
            message(FATAL_ERROR "Couldn't apply ${patch} to ${dir}:\n${error}")
        endif()
        message(STATUS "Applied ${patch} to ${dir}")
    endforeach()
    btech_tree_fingerprint(tree)
    file(WRITE "${stamp}" "${state}tree ${tree}\n")
endfunction()
