# btech_apply_lib_patches(<submodule>)
# Applies lib-patches/<submodule>/*.patch to that submodule's working tree.
# A stamp in the submodule's Git folder records the patches and the resulting
# tree. If either changed, the submodule is reset and every patch applied again,
# so don't keep other edits in a patched submodule.
find_package(Git REQUIRED)

function(btech_apply_lib_patches submodule)
    set(dir "${CMAKE_SOURCE_DIR}/${submodule}")
    # Adding, removing or changing a patch re-runs the configure on the next build.
    # Script mode (cmake -P) has no build to re-run.
    if (CMAKE_SCRIPT_MODE_FILE)
        file(GLOB patches "${CMAKE_SOURCE_DIR}/lib-patches/${submodule}/*.patch")
    else()
        file(GLOB patches CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/lib-patches/${submodule}/*.patch")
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
    # Fingerprint the tree's changes from the submodule's commit. (Reverse-checking
    # each patch fails once a later patch edits lines an earlier one touched.)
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
