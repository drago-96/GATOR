cmake_minimum_required(VERSION 3.17)
project(AdaptorSignatureC LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/NativeCores.cmake")

# The native protocol is built as one Python module per group action,
# adaptor_signature_c_<action>, containing the protocol (src/), the PPRF, the
# action's GroupActions wrapper and the action's core. The cores never share a
# binary and each module only sees its own action's headers. The Python package
# (__init__.py) re-exports all modules; `adaptor_signature_c` builds them all.
add_custom_target(adaptor_signature_c)

set(GATOR_PROTOCOL_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/SignatureTypes.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Hash.cpp
)

# add_gator_module(<action> <module source> SOURCES ... [INCLUDE_DIRS ...]
#                  [DEFINITIONS ...] [LIBRARIES ...] [DEPENDS ...])
function(add_gator_module action module_source)
    cmake_parse_arguments(ARG "" "" "SOURCES;INCLUDE_DIRS;DEFINITIONS;LIBRARIES;DEPENDS" ${ARGN})
    set(target adaptor_signature_c_${action})
    pybind11_add_module(${target}
        src/${module_source}
        ${GATOR_PROTOCOL_SOURCES}
        ${ARG_SOURCES}
        $<TARGET_OBJECTS:pprf_core>
    )
    if(ARG_DEPENDS)
        add_dependencies(${target} ${ARG_DEPENDS})
    endif()
    target_include_directories(${target} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${PPRF_REF_DIR}
        ${GROUP_ACTIONS_DIR}
        ${ARG_INCLUDE_DIRS}
    )
    target_compile_definitions(${target} PRIVATE ${ARG_DEFINITIONS})
    target_link_libraries(${target} PRIVATE OpenSSL::Crypto ${ARG_LIBRARIES})
    set_target_properties(${target} PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_dependencies(adaptor_signature_c ${target})
endfunction()

add_gator_module(zpstar ZpStarModule.cpp
    SOURCES ${GROUP_ACTIONS_ZPSTAR_DIR}/ZpStarAction.cpp
    INCLUDE_DIRS ${GROUP_ACTIONS_ZPSTAR_DIR}
)

add_gator_module(less LESSModule.cpp
    SOURCES ${GROUP_ACTIONS_LESS_DIR}/LESSAction.cpp $<TARGET_OBJECTS:less_core>
    INCLUDE_DIRS ${GROUP_ACTIONS_LESS_DIR} ${LESS_INCLUDE_DIRS}
    DEFINITIONS ${LESS_COMPILE_DEFINITIONS}
)

add_gator_module(meds MEDSModule.cpp
    SOURCES ${GROUP_ACTIONS_MEDS_DIR}/MEDSAction.cpp $<TARGET_OBJECTS:meds_core>
    INCLUDE_DIRS ${GROUP_ACTIONS_MEDS_DIR} ${MEDS_GENERATED_DIR} ${MEDS_REF_DIR}
    DEFINITIONS ${MEDS_PARAM}
    DEPENDS generate_meds_params
)

add_gator_module(alteq ALTEQModule.cpp
    SOURCES ${GROUP_ACTIONS_ALTEQ_DIR}/ALTEQAction.cpp $<TARGET_OBJECTS:alteq_core>
    INCLUDE_DIRS ${GROUP_ACTIONS_ALTEQ_DIR} ${ALTEQ_GENERATED_DIR} ${ALTEQ_REF_DIR}
    DEPENDS generate_alteq_api
)

# CSIDH and CSI-FiSh share the CSIDH core (CSI-FiSh = CSIDH + class group structure).
add_gator_module(csidh CSIDHModule.cpp
    SOURCES
        ${GROUP_ACTIONS_CSIDH_DIR}/CSIDHAction.cpp
        ${GROUP_ACTIONS_CSIDH_DIR}/CSIFiShAction.cpp
        $<TARGET_OBJECTS:csidh_core>
    INCLUDE_DIRS
        ${GROUP_ACTIONS_CSIDH_DIR}
        ${CSIDH_REF_DIR}
        ${CSIDH_REF_DIR}/p${CSIDH_BITS}
        ${GMP_INCLUDE_DIR}
    LIBRARIES ${GMP_LIBRARY}
)
