cmake_minimum_required(VERSION 3.20)
project(GameHubNds LANGUAGES C CXX)

set(melonds_revision b86390e4428bf38ce4c1ce0e9ca446d6d25955e8)
set(melonds_source "${CMAKE_CURRENT_SOURCE_DIR}/vendor/melonDS")
find_package(Git REQUIRED)
execute_process(
    COMMAND "${GIT_EXECUTABLE}" -C "${melonds_source}" rev-parse HEAD
    RESULT_VARIABLE melonds_git_result
    OUTPUT_VARIABLE melonds_head
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
if(NOT melonds_git_result STREQUAL "0" OR NOT melonds_head STREQUAL melonds_revision)
    message(FATAL_ERROR
        "melonDS must be checked out at ${melonds_revision}. Run git submodule update --init.")
endif()

# Apply the two runtime fixes to a build-local export of the pinned commit.
set(melonds_patches "${CMAKE_CURRENT_SOURCE_DIR}/melonds-1.1-runtime.patch")
if(MSVC)
    list(APPEND melonds_patches "${CMAKE_CURRENT_SOURCE_DIR}/melonds-1.1-msvc.patch")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${melonds_patches})
set(melonds_patch_sha "")
foreach(patch IN LISTS melonds_patches)
    file(SHA256 "${patch}" patch_sha)
    string(APPEND melonds_patch_sha "${patch_sha}")
endforeach()
if(MSVC)
    string(SHA256 melonds_patch_sha "${melonds_patch_sha}")
endif()
string(SUBSTRING "${melonds_revision}" 0 12 revision_id)
string(SUBSTRING "${melonds_patch_sha}" 0 12 patch_id)
set(melonds_prepared "${CMAKE_CURRENT_BINARY_DIR}/vendor/${revision_id}-${patch_id}")
if(NOT EXISTS "${melonds_prepared}/.prepared")
    set(archive "${CMAKE_CURRENT_BINARY_DIR}/melonds-source.tar")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" -C "${melonds_source}" -c core.autocrlf=false archive --format=tar
            "--output=${archive}" "${melonds_revision}"
        COMMAND_ERROR_IS_FATAL ANY)
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${melonds_prepared}")
    file(REMOVE "${archive}")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}/vendor"
            "${GIT_EXECUTABLE}" -C "${melonds_prepared}" apply --whitespace=error ${melonds_patches}
        COMMAND_ERROR_IS_FATAL ANY)
    file(TOUCH "${melonds_prepared}/.prepared")
endif()

set(BUILD_QT_SDL OFF CACHE BOOL "Build melonDS Qt/SDL frontend" FORCE)
set(ENABLE_OGLRENDERER OFF CACHE BOOL "Build melonDS OpenGL renderer" FORCE)
set(ENABLE_JIT OFF CACHE BOOL "Build melonDS JIT" FORCE)
set(ENABLE_GDBSTUB OFF CACHE BOOL "Build melonDS GDB stub" FORCE)
set(ENABLE_LTO OFF CACHE BOOL "Enable melonDS LTO" FORCE)
set(ENABLE_LTO_RELEASE OFF CACHE BOOL "Enable melonDS Release LTO" FORCE)
set(melonds_binary "${CMAKE_CURRENT_BINARY_DIR}/melonds")
add_subdirectory("${melonds_prepared}" "${melonds_binary}" EXCLUDE_FROM_ALL)
if(MSVC)
    # melonDS uses C++20 designated initializers and GCC builtins.
    set_target_properties(core PROPERTIES CXX_STANDARD 20)
    target_compile_options(core PUBLIC "/FI${CMAKE_CURRENT_SOURCE_DIR}/src/msvc_compat.h")
    target_compile_options(core PUBLIC /wd4068) # GCC pragmas in upstream headers
    target_compile_options(core PRIVATE /MP /utf-8 /Zc:char8_t-)
    target_compile_options(teakra PRIVATE /MP /utf-8)
endif()
find_package(Threads REQUIRED)

add_library(gamehub_nds SHARED
    src/melonds_adapter.cpp
    src/melonds_platform.cpp
    src/session.cpp
)
target_compile_features(gamehub_nds PRIVATE cxx_std_20)
target_compile_definitions(gamehub_nds PRIVATE GH_NDS_BUILD_LIBRARY)
target_include_directories(gamehub_nds PUBLIC include)
target_include_directories(gamehub_nds SYSTEM PRIVATE
    "${melonds_prepared}/src" "${melonds_binary}/src")
target_link_libraries(gamehub_nds PRIVATE core Threads::Threads)
set_target_properties(gamehub_nds PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(export_map "${CMAKE_CURRENT_SOURCE_DIR}/src/gamehub_nds.map")
    target_link_options(gamehub_nds PRIVATE "LINKER:--version-script,${export_map}" "LINKER:-z,defs")
    set_property(TARGET gamehub_nds APPEND PROPERTY LINK_DEPENDS "${export_map}")
endif()

add_library(gamehub_player SHARED src/player.cpp)
target_compile_features(gamehub_player PRIVATE cxx_std_20)
target_compile_definitions(gamehub_player PRIVATE GH_PLAYER_BUILD_LIBRARY)
target_link_libraries(gamehub_player PUBLIC gamehub_nds PRIVATE Threads::Threads)
set_target_properties(gamehub_player PROPERTIES CXX_EXTENSIONS OFF
    CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES
    BUILD_RPATH_USE_ORIGIN YES INSTALL_RPATH "$ORIGIN"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

add_executable(test_runner tests/test_runner.cpp)
target_compile_features(test_runner PRIVATE cxx_std_20)
set_target_properties(test_runner PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(test_runner PRIVATE gamehub_nds)

foreach(target gamehub_nds gamehub_player test_runner)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
        target_compile_definitions(${target} PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
    add_executable(test_player tests/test_player.cpp)
    target_compile_features(test_player PRIVATE cxx_std_20)
    target_link_libraries(test_player PRIVATE gamehub_player Threads::Threads)
    add_dependencies(test_player nds_fixture)
    add_test(NAME nds_desktop_worker
        COMMAND test_player "${CMAKE_CURRENT_BINARY_DIR}/tests/dual-screen.nds")
    set_tests_properties(nds_desktop_worker PROPERTIES TIMEOUT 120)
endif()
