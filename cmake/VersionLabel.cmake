# Computes the user-facing version label and writes it to a generated header (run at build time).
#
#   1.0.0                 commit tagged v1.0.0 (matching config/project_info.json) with no local changes
#   1.0.0+830a28f         any other commit (e.g. master after a merge, feature branches)
#   1.0.0+830a28f.dirty   uncommitted changes to tracked files
#   1.0.0                 no Git available (e.g. building from a source archive)
#
# Inputs: VERSION, SOURCE_DIR, OUTPUT. The header is rewritten only when the label changes, so unchanged
# builds do not recompile anything.

set(label "${VERSION}")
find_package(Git QUIET)
if(GIT_FOUND AND EXISTS "${SOURCE_DIR}/.git")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
        WORKING_DIRECTORY "${SOURCE_DIR}"
        OUTPUT_VARIABLE git_hash
        RESULT_VARIABLE hash_rc
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET)
    if(hash_rc EQUAL 0 AND NOT git_hash STREQUAL "")
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" tag --points-at HEAD
            WORKING_DIRECTORY "${SOURCE_DIR}"
            OUTPUT_VARIABLE git_tags
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" status --porcelain --untracked-files=no
            WORKING_DIRECTORY "${SOURCE_DIR}"
            OUTPUT_VARIABLE git_dirty
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)

        string(REPLACE "\n" ";" tag_list "${git_tags}")
        list(FIND tag_list "v${VERSION}" release_tag_index)
        if(NOT git_dirty STREQUAL "")
            set(label "${VERSION}+${git_hash}.dirty")
        elseif(release_tag_index EQUAL -1)
            set(label "${VERSION}+${git_hash}")
        endif()
    endif()
endif()

set(content "#pragma once\n\n#include <string_view>\n\nnamespace smashset::build_info {\n\n"
            "/// Version shown to players: plain on tagged releases, with +<commit>[.dirty] otherwise.\n"
            "inline constexpr std::string_view kAppVersionLabel = \"${label}\";\n\n"
            "}  // namespace smashset::build_info\n")
if(EXISTS "${OUTPUT}")
    file(READ "${OUTPUT}" previous)
else()
    set(previous "")
endif()
if(NOT previous STREQUAL content)
    file(WRITE "${OUTPUT}" "${content}")
    message(STATUS "SmashSet Forever version label: ${label}")
endif()
