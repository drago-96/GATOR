if(NOT DEFINED PYTHON_EXECUTABLE)
    message(FATAL_ERROR "PYTHON_EXECUTABLE is required")
endif()
if(NOT DEFINED PARAMS_SCRIPT)
    message(FATAL_ERROR "PARAMS_SCRIPT is required")
endif()
if(NOT DEFINED OUTPUT_FILE)
    message(FATAL_ERROR "OUTPUT_FILE is required")
endif()
if(NOT DEFINED MEDS_PARAM)
    message(FATAL_ERROR "MEDS_PARAM is required")
endif()

get_filename_component(OUTPUT_DIR "${OUTPUT_FILE}" DIRECTORY)
file(MAKE_DIRECTORY "${OUTPUT_DIR}")

execute_process(
    COMMAND "${PYTHON_EXECUTABLE}" "${PARAMS_SCRIPT}" -p "${MEDS_PARAM}"
    OUTPUT_FILE "${OUTPUT_FILE}"
    ERROR_VARIABLE error_output
    RESULT_VARIABLE result
)

if(NOT result EQUAL 0)
    message(FATAL_ERROR "Failed to generate MEDS params.h: ${error_output}")
endif()
