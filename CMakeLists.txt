cmake_minimum_required(VERSION 3.17)
project(AdaptorSignatureNative LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/NativeCores.cmake)

add_subdirectory(AdaptorSignatureC)

pybind11_add_module(pprf_native
    Puncturable_PRF/pprf_pybind.cpp
    $<TARGET_OBJECTS:pprf_core>
)
target_link_libraries(pprf_native PRIVATE OpenSSL::Crypto)
target_include_directories(pprf_native PRIVATE "${PPRF_REF_DIR}")
set_target_properties(pprf_native PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${ADAPTOR_SIGNATURE_ROOT}/Puncturable_PRF"
)

pybind11_add_module(csidh_py
    ${GROUP_ACTIONS_CSIDH_DIR}/CSIDHBindings.cpp
    ${GROUP_ACTIONS_CSIDH_DIR}/CSIDHAction.cpp
    ${GROUP_ACTIONS_CSIDH_DIR}/CSIFiShAction.cpp
    $<TARGET_OBJECTS:csidh_core>
)
target_link_libraries(csidh_py PRIVATE OpenSSL::Crypto "${GMP_LIBRARY}")
target_include_directories(csidh_py PRIVATE
    "${GROUP_ACTIONS_DIR}"
    "${GROUP_ACTIONS_CSIDH_DIR}"
    "${CSIDH_REF_DIR}"
    "${CSIDH_REF_DIR}/p${CSIDH_BITS}"
    "${GMP_INCLUDE_DIR}"
)
set_target_properties(csidh_py PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${ADAPTOR_SIGNATURE_ROOT}/GroupActions/CSIDH/implementation"
)

pybind11_add_module(meds_action_py
    ${GROUP_ACTIONS_MEDS_DIR}/MEDSBindings.cpp
    ${GROUP_ACTIONS_MEDS_DIR}/MEDSAction.cpp
    $<TARGET_OBJECTS:meds_core>
)
add_dependencies(meds_action_py generate_meds_params)
target_link_libraries(meds_action_py PRIVATE OpenSSL::Crypto)
target_include_directories(meds_action_py PRIVATE
    "${GROUP_ACTIONS_DIR}"
    "${GROUP_ACTIONS_MEDS_DIR}"
    "${MEDS_GENERATED_DIR}"
    "${MEDS_REF_DIR}"
)
target_compile_definitions(meds_action_py PRIVATE "${MEDS_PARAM}")
set_target_properties(meds_action_py PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${ADAPTOR_SIGNATURE_ROOT}/GroupActions/MEDS/ref"
)

pybind11_add_module(alteq_action_py
    ${GROUP_ACTIONS_ALTEQ_DIR}/ALTEQBindings.cpp
    ${GROUP_ACTIONS_ALTEQ_DIR}/ALTEQAction.cpp
    $<TARGET_OBJECTS:alteq_core>
)
add_dependencies(alteq_action_py generate_alteq_api)
target_link_libraries(alteq_action_py PRIVATE OpenSSL::Crypto)
target_include_directories(alteq_action_py PRIVATE
    "${GROUP_ACTIONS_DIR}"
    "${GROUP_ACTIONS_ALTEQ_DIR}"
    "${ALTEQ_GENERATED_DIR}"
    "${ALTEQ_REF_DIR}"
)
set_target_properties(alteq_action_py PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${ADAPTOR_SIGNATURE_ROOT}/GroupActions/ALTEQ/implementation"
)

pybind11_add_module(less_action_py
    ${GROUP_ACTIONS_LESS_DIR}/LESSBindings.cpp
    ${GROUP_ACTIONS_LESS_DIR}/LESSAction.cpp
    $<TARGET_OBJECTS:less_core>
)
target_link_libraries(less_action_py PRIVATE OpenSSL::Crypto)
target_include_directories(less_action_py PRIVATE
    "${GROUP_ACTIONS_DIR}"
    "${GROUP_ACTIONS_LESS_DIR}"
    ${LESS_INCLUDE_DIRS}
)
target_compile_definitions(less_action_py PRIVATE ${LESS_COMPILE_DEFINITIONS})
set_target_properties(less_action_py PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${ADAPTOR_SIGNATURE_ROOT}/GroupActions/LESS/implementation"
)

# Golden regression test for the native group actions (make test-golden); see
# tests/golden/golden_actions.cpp. Not built by default.
add_executable(golden_actions EXCLUDE_FROM_ALL
    tests/golden/golden_actions.cpp
    ${GROUP_ACTIONS_CSIDH_DIR}/CSIDHAction.cpp
    ${GROUP_ACTIONS_CSIDH_DIR}/CSIFiShAction.cpp
    ${GROUP_ACTIONS_ALTEQ_DIR}/ALTEQAction.cpp
    ${GROUP_ACTIONS_MEDS_DIR}/MEDSAction.cpp
    ${GROUP_ACTIONS_LESS_DIR}/LESSAction.cpp
    $<TARGET_OBJECTS:alteq_core>
    $<TARGET_OBJECTS:csidh_core>
    $<TARGET_OBJECTS:meds_core>
    $<TARGET_OBJECTS:less_core>
)
add_dependencies(golden_actions generate_meds_params generate_alteq_api)
target_include_directories(golden_actions PRIVATE
    ${GROUP_ACTIONS_DIR}
    ${GROUP_ACTIONS_ALTEQ_DIR}
    ${GROUP_ACTIONS_CSIDH_DIR}
    ${GROUP_ACTIONS_LESS_DIR}
    ${GROUP_ACTIONS_MEDS_DIR}
    ${CSIDH_REF_DIR}
    ${CSIDH_REF_DIR}/p${CSIDH_BITS}
    ${ALTEQ_GENERATED_DIR}
    ${ALTEQ_REF_DIR}
    ${MEDS_GENERATED_DIR}
    ${MEDS_REF_DIR}
    ${LESS_INCLUDE_DIRS}
    ${GMP_INCLUDE_DIR}
)
target_compile_definitions(golden_actions PRIVATE ${MEDS_PARAM} ${LESS_COMPILE_DEFINITIONS})
target_link_libraries(golden_actions PRIVATE OpenSSL::Crypto ${GMP_LIBRARY})
