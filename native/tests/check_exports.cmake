execute_process(COMMAND "${NM}" -D --defined-only --format=posix "${LIBRARY}"
    RESULT_VARIABLE result OUTPUT_VARIABLE symbols)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "nm failed to inspect the bridge")
endif()

string(REGEX MATCHALL "[^\n]+" lines "${symbols}")
set(actual "")
foreach(line IN LISTS lines)
    string(REGEX MATCH "^[^ ]+" symbol "${line}")
    list(APPEND actual "${symbol}")
endforeach()
list(SORT actual)
set(expected
    gh_nds_abi_version gh_nds_copy_video gh_nds_create gh_nds_destroy
    gh_nds_get_status gh_nds_last_error gh_nds_load_rom gh_nds_reset
    gh_nds_step gh_nds_stop gh_nds_unload)
if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "Unexpected ABI export table: ${actual}")
endif()
message(STATUS "Verified the 11 C-ABI exports")
