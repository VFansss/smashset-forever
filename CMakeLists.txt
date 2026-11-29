cmake_minimum_required(VERSION 3.24)

set(SMASHSET_PROJECT_INFO_PATH "${CMAKE_CURRENT_SOURCE_DIR}/config/project_info.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SMASHSET_PROJECT_INFO_PATH}")
file(READ "${SMASHSET_PROJECT_INFO_PATH}" SMASHSET_PROJECT_INFO_JSON)

string(JSON SMASHSET_PROJECT_NAME GET "${SMASHSET_PROJECT_INFO_JSON}" "name")
string(JSON SMASHSET_PROJECT_SLUG GET "${SMASHSET_PROJECT_INFO_JSON}" "slug")
string(JSON SMASHSET_PROJECT_VERSION GET "${SMASHSET_PROJECT_INFO_JSON}" "version")
string(JSON SMASHSET_PROJECT_LICENSE GET "${SMASHSET_PROJECT_INFO_JSON}" "license")
string(JSON SMASHSET_PROJECT_DESCRIPTION GET "${SMASHSET_PROJECT_INFO_JSON}" "description")
string(JSON SMASHSET_LINKS_COUNT LENGTH "${SMASHSET_PROJECT_INFO_JSON}" "links")

set(SMASHSET_LINK_REPOSITORY "")
set(SMASHSET_LINK_ORIGINAL_SITE "")
set(SMASHSET_LINK_ORIGINAL_ARCHIVE "")
set(SMASHSET_LINK_DONATIONS "")
set(SMASHSET_GENERATED_LINKS_ENTRIES "")

function(smashset_escape_cpp_string out_var raw_text)
    string(REPLACE "\\" "\\\\" escaped "${raw_text}")
    string(REPLACE "\"" "\\\"" escaped "${escaped}")
    set(${out_var} "${escaped}" PARENT_SCOPE)
endfunction()

if(SMASHSET_LINKS_COUNT GREATER 0)
    math(EXPR SMASHSET_LINKS_LAST "${SMASHSET_LINKS_COUNT} - 1")
    foreach(IDX RANGE 0 ${SMASHSET_LINKS_LAST})
        string(JSON LINK_ID GET "${SMASHSET_PROJECT_INFO_JSON}" "links" ${IDX} "id")
        string(JSON LINK_TYPE GET "${SMASHSET_PROJECT_INFO_JSON}" "links" ${IDX} "type")
        string(JSON LINK_NAME GET "${SMASHSET_PROJECT_INFO_JSON}" "links" ${IDX} "name")
        string(JSON LINK_URL GET "${SMASHSET_PROJECT_INFO_JSON}" "links" ${IDX} "url")
        string(JSON LINK_NOTE GET "${SMASHSET_PROJECT_INFO_JSON}" "links" ${IDX} "note")

        if(LINK_TYPE STREQUAL "repository" AND SMASHSET_LINK_REPOSITORY STREQUAL "")
            set(SMASHSET_LINK_REPOSITORY "${LINK_URL}")
        elseif(LINK_TYPE STREQUAL "official" AND SMASHSET_LINK_ORIGINAL_SITE STREQUAL "")
            set(SMASHSET_LINK_ORIGINAL_SITE "${LINK_URL}")
        elseif(LINK_TYPE STREQUAL "download" AND SMASHSET_LINK_ORIGINAL_ARCHIVE STREQUAL "")
            set(SMASHSET_LINK_ORIGINAL_ARCHIVE "${LINK_URL}")
        elseif(LINK_TYPE STREQUAL "donation" AND SMASHSET_LINK_DONATIONS STREQUAL "")
            set(SMASHSET_LINK_DONATIONS "${LINK_URL}")
        endif()

        smashset_escape_cpp_string(ESC_ID "${LINK_ID}")
        smashset_escape_cpp_string(ESC_TYPE "${LINK_TYPE}")
        smashset_escape_cpp_string(ESC_NAME "${LINK_NAME}")
        smashset_escape_cpp_string(ESC_URL "${LINK_URL}")
        smashset_escape_cpp_string(ESC_NOTE "${LINK_NOTE}")
        string(APPEND SMASHSET_GENERATED_LINKS_ENTRIES
            "    ProjectLink{\"${ESC_ID}\", \"${ESC_TYPE}\", \"${ESC_NAME}\", \"${ESC_URL}\", \"${ESC_NOTE}\"},\n")
    endforeach()
endif()

project(smashset_forever
    VERSION ${SMASHSET_PROJECT_VERSION}
    DESCRIPTION "${SMASHSET_PROJECT_DESCRIPTION}"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SMASHSET_BUILD_APP "Build SDL3 desktop/web application" ON)
option(SMASHSET_BUILD_TESTS "Build headless unit tests" ON)
option(SMASHSET_WASM_SINGLE_FILE "Embed WASM binary inside smashset.js (-sSINGLE_FILE=1) for offline file:// HTML" OFF)
set(SMASHSET_PRIVATE_BUNDLE_CPP "" CACHE FILEPATH
    "Opt-in path to gitignored generated private asset bundle C++ unit")

set(SMASHSET_PRIVATE_BUNDLE_ENABLED 0)
set(SMASHSET_PRIVATE_BUNDLE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/core/private_bundle_stub.cpp")
if(SMASHSET_PRIVATE_BUNDLE_CPP AND EXISTS "${SMASHSET_PRIVATE_BUNDLE_CPP}")
    set(SMASHSET_PRIVATE_BUNDLE_ENABLED 1)
    set(SMASHSET_PRIVATE_BUNDLE_SOURCE "${SMASHSET_PRIVATE_BUNDLE_CPP}")
endif()

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/build_info.hpp.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/core/build_info.hpp"
    @ONLY
)

# Player-facing version label (1.0.0 on tagged releases, 1.0.0+<commit>[.dirty] otherwise), refreshed on every
# build so a new commit never shows a stale hash. See cmake/VersionLabel.cmake.
set(SMASHSET_VERSION_LABEL_ARGS
    -DVERSION=${SMASHSET_PROJECT_VERSION}
    -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
    -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/generated/core/version_label.hpp
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/VersionLabel.cmake
)
execute_process(COMMAND ${CMAKE_COMMAND} ${SMASHSET_VERSION_LABEL_ARGS})
add_custom_target(smashset_version_label ALL
    COMMAND ${CMAKE_COMMAND} ${SMASHSET_VERSION_LABEL_ARGS}
    BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/generated/core/version_label.hpp
    COMMENT "Refreshing SmashSet Forever version label"
    VERBATIM
)

function(smashset_apply_warnings target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4)
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

include(FetchContent)

# CI build cache: when SMASHSET_DEPS_SRC_DIR points at already-downloaded dependency sources (restored from
# the GitHub Actions cache), use them instead of cloning. Unset locally, so local builds are unchanged.
if(DEFINED ENV{SMASHSET_DEPS_SRC_DIR})
    file(TO_CMAKE_PATH "$ENV{SMASHSET_DEPS_SRC_DIR}" _smashset_deps)
    if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_SDL3 AND EXISTS "${_smashset_deps}/sdl3-src/CMakeLists.txt")
        set(FETCHCONTENT_SOURCE_DIR_SDL3 "${_smashset_deps}/sdl3-src")
    endif()
    if(NOT DEFINED FETCHCONTENT_SOURCE_DIR_TINYSOUNDFONT AND EXISTS "${_smashset_deps}/tinysoundfont-src/tsf.h")
        set(FETCHCONTENT_SOURCE_DIR_TINYSOUNDFONT "${_smashset_deps}/tinysoundfont-src")
    endif()
endif()

FetchContent_Declare(
    TinySoundFont
    GIT_REPOSITORY https://github.com/schellingb/TinySoundFont.git
    GIT_TAG a3621a19c6504885cd9583e6e26c35bc954fc8ec
)
FetchContent_MakeAvailable(TinySoundFont)

add_library(smashset_core STATIC
    src/core/asset_locator.cpp
    src/core/asset_source.cpp
    src/core/audio_events.cpp
    src/core/bitmap_font.cpp
    src/core/bmp_loader.cpp
    src/core/debug_cheat.cpp
    src/core/engine.cpp
    src/core/forever_config.cpp
    src/core/framebuffer.cpp
    src/core/game_data.cpp
    src/core/input.cpp
    src/core/key_config.cpp
    src/core/key_item_set.cpp
    src/core/midi_synth.cpp
    src/core/save_transfer.cpp
    src/core/palette_config.cpp
    src/core/pe_icon.cpp
    src/core/ranking.cpp
    src/core/shift_jis.cpp
    src/core/software_text_renderer.cpp
    src/core/soundfont_backend.cpp
    src/core/stage_patterns.cpp
    src/core/touch_controls.cpp
    src/core/unifont_jp_data.cpp
    src/core/zip_archive.cpp
    "${SMASHSET_PRIVATE_BUNDLE_SOURCE}"
    src/game/bg_scroller.cpp
    src/game/menu_controller.cpp
    src/game/menu_window.cpp
    src/game/message_log.cpp
    src/game/scenes.cpp
    src/game/trial/gameplay_assets.cpp
    src/game/trial/stage_generator.cpp
    src/game/trial/trial_bosses.cpp
    src/game/trial/trial_effects.cpp
    src/game/trial/trial_items.cpp
    src/game/trial/trial_physics.cpp
    src/game/trial/trial_render.cpp
    src/game/trial/trial_session.cpp
    src/game/vs/vs_cpu.cpp
    src/game/vs/vs_physics.cpp
    src/game/vs/vs_prediction.cpp
    src/game/vs/vs_render.cpp
    src/game/vs/vs_session.cpp
    src/translations/localization.cpp
)
add_dependencies(smashset_core smashset_version_label)
target_include_directories(smashset_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)
target_include_directories(smashset_core SYSTEM PRIVATE
    "${tinysoundfont_SOURCE_DIR}"
)
smashset_apply_warnings(smashset_core)

if(SMASHSET_BUILD_APP)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
    if(EMSCRIPTEN)
        set(SDL_PTHREADS OFF CACHE BOOL "" FORCE)
        # The portal mounts the existing save volume before calling SDL_main.
        set(SDL_EMSCRIPTEN_PERSISTENT_PATH "" CACHE STRING "" FORCE)
    endif()

    FetchContent_Declare(
        SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-3.4.20
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(SDL3)

    add_library(smashset_platform STATIC
        src/platform/audio/save_modem_audio.cpp
        src/platform/audio/null_music_player.cpp
        src/platform/audio/null_sound_player.cpp
        src/platform/audio/sdl_midi_music_player.cpp
        src/platform/audio/sdl_sound_player.cpp
        src/platform/input/sdl_gamepad_manager.cpp
        src/platform/input/touch_overlay_renderer.cpp
        src/platform/text/null_text_renderer.cpp
    )
    if(WIN32)
        target_sources(smashset_platform PRIVATE
            src/platform/audio/win32_midi_music_player.cpp
            src/platform/text/win32_gdi_text_renderer.cpp
            src/platform/console/win32_console.cpp
        )
        target_link_libraries(smashset_platform PRIVATE winmm gdi32)
    elseif(ANDROID)
        target_sources(smashset_platform PRIVATE src/platform/console/android_console.cpp)
        target_link_libraries(smashset_platform PRIVATE log)
    else()
        target_sources(smashset_platform PRIVATE src/platform/console/null_console.cpp)
    endif()
    target_link_libraries(smashset_platform
        PUBLIC smashset_core
        PRIVATE SDL3::SDL3
    )
    smashset_apply_warnings(smashset_platform)

    if(ANDROID)
        # Android loads the game as libmain.so from the Java SDLActivity (see android/). SDL3 is linked
        # statically into it, so GameActivity.getLibraries() only lists "main".
        add_library(smashset SHARED
            src/platform/main_sdl3.cpp
        )
        set_target_properties(smashset PROPERTIES OUTPUT_NAME "main")
    else()
        add_executable(smashset
            src/platform/main_sdl3.cpp
        )
    endif()
    target_link_libraries(smashset PRIVATE
        smashset_core
        smashset_platform
        SDL3::SDL3
    )
    if(ANDROID)
        target_link_libraries(smashset PRIVATE android log)
        # 16 KB page-size compatible ELF segments (Android 15+ devices).
        target_link_options(smashset PRIVATE "-Wl,-z,max-page-size=16384")
    endif()
    smashset_apply_warnings(smashset)
    if(MINGW)
        # Self-contained smashset.exe: link libgcc, libstdc++ and winpthread statically. Some MinGW
        # distributions (e.g. MSYS2, used by CI) default to the DLLs, which players do not have.
        target_link_options(smashset PRIVATE -static)
    endif()
    if(WIN32)
        # Embed the application icon (packaging/windows/smashset.ico, generated from media/logo.svg).
        # GUI subsystem: no console window on double-click (use --console, or launch from a terminal).
        set_target_properties(smashset PROPERTIES WIN32_EXECUTABLE ON)
        enable_language(RC)
        set(SMASHSET_WINDOWS_ICON "${CMAKE_SOURCE_DIR}/packaging/windows/smashset.ico")
        configure_file(packaging/windows/smashset.rc.in "${CMAKE_BINARY_DIR}/smashset.rc" @ONLY)
        target_sources(smashset PRIVATE "${CMAKE_BINARY_DIR}/smashset.rc")
    endif()
    if(EMSCRIPTEN)
        target_sources(smashset PRIVATE src/platform/web_save_data.cpp)
        set_target_properties(smashset PROPERTIES
            OUTPUT_NAME "smashset"
            SUFFIX ".js"
        )
        target_link_options(smashset PRIVATE
            "-sMODULARIZE=1"
            "-sEXPORT_NAME=createSmashSetModule"
            "-sINVOKE_RUN=0"
            "-sALLOW_MEMORY_GROWTH=1"
            "-sINITIAL_MEMORY=67108864"
            "-sMAXIMUM_MEMORY=536870912"
            "-sEXPORTED_FUNCTIONS=_main,_smashset_web_set_touch_pad,_smashset_web_is_private_bundle,_smashset_web_get_tick_count,_smashset_web_get_frame_hash,_smashset_web_flush_saves,_smashset_web_load_soundfont_file,_smashset_web_has_soundfont"
            "-sEXPORTED_RUNTIME_METHODS=callMain,FS,HEAPF32,UTF8ToString,ccall"
            "-lidbfs.js"
        )
        if(SMASHSET_WASM_SINGLE_FILE)
            target_link_options(smashset PRIVATE "-sSINGLE_FILE=1")
        endif()
    endif()
endif()

if(SMASHSET_BUILD_TESTS)
    enable_testing()

    add_executable(smashset_tests
        tests/test_asset_locator.cpp
        tests/test_asset_vfs.cpp
        tests/test_bitmap_font.cpp
        tests/test_bmp_loader.cpp
        tests/test_debug_mode.cpp
        tests/test_forever_config.cpp
        tests/test_framebuffer.cpp
        tests/test_game_data.cpp
        tests/test_gamepad_support.cpp
        tests/test_input.cpp
        tests/test_key_config.cpp
        tests/test_key_item_set.cpp
        tests/test_keyconf_scene.cpp
        tests/test_localization.cpp
        tests/test_main.cpp
        tests/test_menu_scenes.cpp
        tests/test_midi_synth.cpp
        tests/test_save_transfer.cpp
        tests/test_palette_config.cpp
        tests/test_pe_icon.cpp
        tests/test_phase4_parity.cpp
        tests/test_ranking.cpp
        tests/test_shift_jis.cpp
        tests/test_singleplay_modes.cpp
        tests/test_software_text_renderer.cpp
        tests/test_stage_patterns.cpp
        tests/test_touch_controls.cpp
        tests/test_trial_bosses.cpp
        tests/test_trial_items.cpp
        tests/test_trial_physics.cpp
        tests/test_trial_stage_gen.cpp
        tests/test_vs_mode.cpp
    )
    target_link_libraries(smashset_tests PRIVATE smashset_core)
    target_compile_definitions(smashset_tests PRIVATE
        SMASHSET_REPO_ROOT="${CMAKE_SOURCE_DIR}"
    )
    smashset_apply_warnings(smashset_tests)

    add_test(NAME smashset_unit_tests COMMAND smashset_tests)
endif()
