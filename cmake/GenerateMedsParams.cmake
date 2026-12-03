# Generates MEDS's params.h (all parameter sets) and api.h (for MEDS_PARAM) with
# upstream's params.py, like upstream's Makefile: `params.py -p`, `params.py -a <set>`.
foreach(var PYTHON_EXECUTABLE PARAMS_SCRIPT PARAMS_H API_H MEDS_PARAM)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "${var} is required")
    endif()
endforeach()

get_filename_component(PARAMS_DIR "${PARAMS_SCRIPT}" DIRECTORY)
get_filename_component(OUTPUT_DIR "${PARAMS_H}" DIRECTORY)
file(MAKE_DIRECTORY "${OUTPUT_DIR}")

foreach(job "PARAMS_H;-p" "API_H;-a;${MEDS_PARAM}")
    list(POP_FRONT job output_var)
    execute_process(
        COMMAND "${PYTHON_EXECUTABLE}" -I "${PARAMS_SCRIPT}" ${job}
        WORKING_DIRECTORY "${PARAMS_DIR}"
        OUTPUT_FILE "${${output_var}}"
        ERROR_VARIABLE error_output
        RESULT_VARIABLE result
    )
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Failed to generate ${${output_var}}: ${error_output}")
    endif()
endforeach()
