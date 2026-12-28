find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(ARM_ASSEMBLER arm-none-eabi-as REQUIRED)
find_program(ARM_OBJCOPY arm-none-eabi-objcopy REQUIRED)

set(fixture_source "${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
set(fixture "${CMAKE_CURRENT_BINARY_DIR}/dual-screen.nds")
add_custom_command(
    OUTPUT "${fixture}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${fixture}"
    COMMAND "${Python3_EXECUTABLE}" "${fixture_source}/build_dual_screen.py" "${fixture}"
        --assembler "${ARM_ASSEMBLER}" --objcopy "${ARM_OBJCOPY}"
    DEPENDS "${fixture_source}/dual-screen.S" "${fixture_source}/build_dual_screen.py"
    VERBATIM
)
add_custom_target(nds_fixture DEPENDS "${fixture}")

add_executable(test_bridge test_bridge.c)
set_target_properties(test_bridge PROPERTIES
    C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
target_link_libraries(test_bridge PRIVATE gamehub_nds Threads::Threads)
add_dependencies(test_bridge nds_fixture)
add_dependencies(test_runner nds_fixture)
if(MSVC)
    target_compile_options(test_bridge PRIVATE /W4)
else()
    target_compile_options(test_bridge PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME nds_fixture_300_frames
    COMMAND test_runner "${fixture}" 300 --verify-dual-screen)
add_test(NAME nds_c_abi_lifecycle
    COMMAND test_bridge "${fixture}" "${CMAKE_CURRENT_BINARY_DIR}")
add_test(NAME nds_cli_errors
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/check_cli.py"
        "$<TARGET_FILE:test_runner>" "${fixture}")
set_tests_properties(nds_fixture_300_frames nds_c_abi_lifecycle nds_cli_errors PROPERTIES TIMEOUT 120)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_test(NAME nds_abi_exports
        COMMAND "${CMAKE_COMMAND}" "-DNM=${CMAKE_NM}" "-DLIBRARY=$<TARGET_FILE:gamehub_nds>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/check_exports.cmake")
endif()
