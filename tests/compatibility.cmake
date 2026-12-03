# The x86 loader maps system.dll without running its entry point.
file(MAKE_DIRECTORY "${ROOT}")
file(COPY "${HOOK}" "${INI}" DESTINATION "${ROOT}")
execute_process(COMMAND "${LOADER}" "${ROOT}/mfchax.dll" "${GAME}"
    RESULT_VARIABLE result ERROR_VARIABLE log TIMEOUT 10)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Failed to load KK9 ${DATECODE} (exit ${result}): ${log}")
endif()
foreach(expected IN ITEMS
        "Detected KK9 ${DATECODE}."
        "FreezeTimer: 50 verified menu call sites."
        "TileIndices: the tile atlas upload is hooked."
        "AllowHomeLAN: 192.168 networks accepted")
    string(FIND "${log}" "${expected}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Missing '${expected}' in startup log: ${log}")
    endif()
endforeach()
