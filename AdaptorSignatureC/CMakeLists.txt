cmake_minimum_required(VERSION 3.17)
project(AdaptorSignatureC LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/NativeCores.cmake")

pybind11_add_module(adaptor_signature_c
    src/Bindings.cpp
    src/SignatureTypes.cpp
    src/Hash.cpp
    src/Instantiations.cpp
    ${GROUP_ACTIONS_ZPSTAR_DIR}/ZpStarAction.cpp
    ${GROUP_ACTIONS_CSIDH_DIR}/CSIDHAction.cpp
    ${GROUP_ACTIONS_CSIDH_DIR}/CSIFiShAction.cpp
    ${GROUP_ACTIONS_ALTEQ_DIR}/ALTEQAction.cpp
    ${GROUP_ACTIONS_MEDS_DIR}/MEDSAction.cpp
    ${GROUP_ACTIONS_LESS_DIR}/LESSAction.cpp
    $<TARGET_OBJECTS:pprf_core>
    $<TARGET_OBJECTS:alteq_core>
    $<TARGET_OBJECTS:csidh_core>
    $<TARGET_OBJECTS:meds_core>
    $<TARGET_OBJECTS:less_core>
)

add_dependencies(adaptor_signature_c generate_meds_params generate_alteq_api)

target_include_directories(adaptor_signature_c PRIVATE
    ${ADAPTOR_SIGNATURE_ROOT}
    ${GROUP_ACTIONS_DIR}
    ${GROUP_ACTIONS_ALTEQ_DIR}
    ${GROUP_ACTIONS_CSIDH_DIR}
    ${GROUP_ACTIONS_LESS_DIR}
    ${GROUP_ACTIONS_MEDS_DIR}
    ${GROUP_ACTIONS_ZPSTAR_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${PPRF_REF_DIR}
    ${CSIDH_REF_DIR}
    ${CSIDH_REF_DIR}/p${CSIDH_BITS}
    ${ALTEQ_GENERATED_DIR}
    ${ALTEQ_REF_DIR}
    ${MEDS_GENERATED_DIR}
    ${MEDS_REF_DIR}
    ${LESS_INCLUDE_DIRS}
    ${GMP_INCLUDE_DIR}
)

target_compile_definitions(adaptor_signature_c PRIVATE
    ${MEDS_PARAM}
    ${LESS_COMPILE_DEFINITIONS}
)
target_link_libraries(adaptor_signature_c PRIVATE OpenSSL::Crypto ${GMP_LIBRARY})

set_target_properties(adaptor_signature_c PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)
