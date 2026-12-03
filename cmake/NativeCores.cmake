include_guard(GLOBAL)

get_filename_component(ADAPTOR_SIGNATURE_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

set(MEDS_PARAM MEDS9923 CACHE STRING "MEDS parameter set used by native MEDS targets")
set(CSIDH_BITS 512 CACHE STRING "CSIDH backend bit size")
set(CSIDH_USE_ASM AUTO CACHE STRING "Use CSIDH optimized assembly when available: AUTO, ON, or OFF")
set_property(CACHE CSIDH_USE_ASM PROPERTY STRINGS AUTO ON OFF)
set(LESS_CATEGORY 252 CACHE STRING "LESS reference CATEGORY parameter. Category 1 is 252.")
set(LESS_TARGET 192 CACHE STRING "LESS reference TARGET parameter within the selected CATEGORY.")
set(LESS_IMPLEMENTATION AUTO CACHE STRING "LESS backend: AUTO, REFERENCE, NEON, or AVX2")
set(ALTEQ_API lp1 CACHE STRING "ALTEQ reference parameter set: fe1, fe3, fe5, lp1, lp3, or lp5")
set(ALTEQ_SINGLE_ACTION_LANES 1 CACHE STRING "Lanes used for a single ALTEQ action (1 avoids redundant work)")
set_property(CACHE LESS_CATEGORY PROPERTY STRINGS 252 400 548)
set_property(CACHE LESS_IMPLEMENTATION PROPERTY STRINGS AUTO REFERENCE NEON AVX2)
set_property(CACHE ALTEQ_API PROPERTY STRINGS fe1 fe3 fe5 lp1 lp3 lp5)

function(enable_native_c_optimizations target_name)
    target_compile_options(${target_name} PRIVATE
        $<$<COMPILE_LANGUAGE:C>:-O3>
        $<$<COMPILE_LANGUAGE:C>:-march=native>
        $<$<COMPILE_LANGUAGE:C>:-mtune=native>
        $<$<COMPILE_LANGUAGE:C>:-funroll-loops>
        $<$<COMPILE_LANGUAGE:C>:-ftree-vectorize>
    )
    message(STATUS "${target_name} optimization flags: -O3 -march=native -mtune=native -funroll-loops -ftree-vectorize")
endfunction()

set(CSIDH_REF_DIR "${ADAPTOR_SIGNATURE_ROOT}/GroupActions/CSIDH/implementation")
set(MEDS_REF_DIR "${ADAPTOR_SIGNATURE_ROOT}/GroupActions/MEDS/ref")
set(LESS_REF_DIR "${ADAPTOR_SIGNATURE_ROOT}/GroupActions/LESS/implementation")
set(LESS_OPT_DIR "${ADAPTOR_SIGNATURE_ROOT}/GroupActions/LESS/optimized")
set(ALTEQ_REF_DIR "${ADAPTOR_SIGNATURE_ROOT}/GroupActions/ALTEQ/implementation")
set(GROUP_ACTIONS_DIR "${ADAPTOR_SIGNATURE_ROOT}/GroupActions")
set(GROUP_ACTIONS_ALTEQ_DIR "${GROUP_ACTIONS_DIR}/ALTEQ")
set(GROUP_ACTIONS_CSIDH_DIR "${GROUP_ACTIONS_DIR}/CSIDH")
set(GROUP_ACTIONS_LESS_DIR "${GROUP_ACTIONS_DIR}/LESS")
set(GROUP_ACTIONS_MEDS_DIR "${GROUP_ACTIONS_DIR}/MEDS")
set(GROUP_ACTIONS_ZPSTAR_DIR "${GROUP_ACTIONS_DIR}/ZpStar")
set(LESS_INCLUDE_DIR "${LESS_REF_DIR}/include")
set(LESS_INCLUDE_DIRS "${LESS_INCLUDE_DIR}")
set(PPRF_REF_DIR "${ADAPTOR_SIGNATURE_ROOT}/Puncturable_PRF")
set(MEDS_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated/meds/${MEDS_PARAM}")
set(MEDS_PARAMS_H "${MEDS_GENERATED_DIR}/meds_params.h")
set(ALTEQ_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated/alteq/${ALTEQ_API}")
set(ALTEQ_API_H "${ALTEQ_GENERATED_DIR}/api.h")

find_package(OpenSSL REQUIRED)
find_package(PkgConfig QUIET)
set(PYBIND11_FINDPYTHON ON)
find_package(Python COMPONENTS Interpreter Development.Module REQUIRED)
find_package(pybind11 CONFIG REQUIRED)

if(PkgConfig_FOUND)
    pkg_check_modules(GMP QUIET gmp)
endif()
find_path(GMP_INCLUDE_DIR gmp.h HINTS ${GMP_INCLUDE_DIRS})
find_library(GMP_LIBRARY NAMES gmp HINTS ${GMP_LIBRARY_DIRS})
if(NOT GMP_INCLUDE_DIR OR NOT GMP_LIBRARY)
    message(FATAL_ERROR "GMP is required for native CSIDH/CSI-FiSH actions")
endif()

if(LESS_CATEGORY STREQUAL "252")
    set_property(CACHE LESS_TARGET PROPERTY STRINGS 192 68 45)
    set(LESS_ALLOWED_TARGETS 192 68 45)
elseif(LESS_CATEGORY STREQUAL "400")
    set_property(CACHE LESS_TARGET PROPERTY STRINGS 220 102)
    set(LESS_ALLOWED_TARGETS 220 102)
elseif(LESS_CATEGORY STREQUAL "548")
    set_property(CACHE LESS_TARGET PROPERTY STRINGS 345 137)
    set(LESS_ALLOWED_TARGETS 345 137)
else()
    message(FATAL_ERROR "Unsupported LESS_CATEGORY=${LESS_CATEGORY}; expected 252, 400, or 548")
endif()

if(NOT LESS_TARGET IN_LIST LESS_ALLOWED_TARGETS)
    message(FATAL_ERROR "Unsupported LESS_TARGET=${LESS_TARGET} for LESS_CATEGORY=${LESS_CATEGORY}")
endif()
message(STATUS "LESS parameters: CATEGORY=${LESS_CATEGORY}, TARGET=${LESS_TARGET}")

set(LESS_PARAMETER_DEFINITIONS
    "CATEGORY=${LESS_CATEGORY}"
    "TARGET=${LESS_TARGET}"
)
set(LESS_COMPILE_DEFINITIONS ${LESS_PARAMETER_DEFINITIONS})

string(TOUPPER "${LESS_IMPLEMENTATION}" LESS_IMPLEMENTATION_NORMALIZED)
if(LESS_IMPLEMENTATION_NORMALIZED STREQUAL "AUTO")
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64|ARM64|AARCH64)$")
        set(LESS_SELECTED_IMPLEMENTATION NEON)
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64|i[3-6]86)$")
        set(LESS_SELECTED_IMPLEMENTATION AVX2)
    else()
        set(LESS_SELECTED_IMPLEMENTATION REFERENCE)
    endif()
elseif(LESS_IMPLEMENTATION_NORMALIZED STREQUAL "REFERENCE" OR
       LESS_IMPLEMENTATION_NORMALIZED STREQUAL "NEON" OR
       LESS_IMPLEMENTATION_NORMALIZED STREQUAL "AVX2")
    set(LESS_SELECTED_IMPLEMENTATION "${LESS_IMPLEMENTATION_NORMALIZED}")
else()
    message(FATAL_ERROR "LESS_IMPLEMENTATION must be AUTO, REFERENCE, NEON, or AVX2")
endif()

if(LESS_SELECTED_IMPLEMENTATION STREQUAL "NEON")
    set(LESS_INCLUDE_DIR "${LESS_OPT_DIR}/common/include")
    set(LESS_INCLUDE_DIRS "${LESS_OPT_DIR}/neon/include" "${LESS_OPT_DIR}/common/include")
    list(APPEND LESS_COMPILE_DEFINITIONS USE_NEON)
    set(LESS_CORE_SOURCES
        "${LESS_OPT_DIR}/common/lib/codes.c"
        "${LESS_OPT_DIR}/common/lib/fips202.c"
        "${LESS_OPT_DIR}/common/lib/keccakf1600.c"
        "${LESS_OPT_DIR}/common/lib/monomial.c"
        "${LESS_OPT_DIR}/common/lib/rng.c"
        "${LESS_OPT_DIR}/common/lib/utils.c"
    )
    set(LESS_CORE_OPTIONS -flax-vector-conversions -ftree-vectorize -funroll-loops)
elseif(LESS_SELECTED_IMPLEMENTATION STREQUAL "AVX2")
    set(LESS_INCLUDE_DIR "${LESS_OPT_DIR}/common/include")
    set(LESS_INCLUDE_DIRS "${LESS_OPT_DIR}/avx2/include" "${LESS_OPT_DIR}/common/include")
    list(APPEND LESS_COMPILE_DEFINITIONS USE_AVX2)
    if(APPLE)
        set(LESS_KECCAK_SOURCE "${LESS_REF_DIR}/lib/keccakf1600.c")
        set(LESS_AVX2_ASM_SOURCE "")
    else()
        set(LESS_KECCAK_SOURCE "${LESS_OPT_DIR}/common/lib/keccakf1600.c")
        set(LESS_AVX2_ASM_SOURCE "${LESS_OPT_DIR}/avx2/lib/KeccakP-1600-AVX2.s")
        set_source_files_properties("${LESS_AVX2_ASM_SOURCE}" PROPERTIES LANGUAGE ASM)
    endif()
    set(LESS_CORE_SOURCES
        "${LESS_OPT_DIR}/common/lib/codes.c"
        "${LESS_OPT_DIR}/common/lib/fips202.c"
        "${LESS_KECCAK_SOURCE}"
        "${LESS_OPT_DIR}/common/lib/monomial.c"
        "${LESS_OPT_DIR}/common/lib/rng.c"
        "${LESS_OPT_DIR}/common/lib/utils.c"
        ${LESS_AVX2_ASM_SOURCE}
    )
    set(LESS_CORE_OPTIONS -mavx2 -mavx -mbmi2 -mbmi -ftree-vectorize -funroll-loops)
else()
    set(LESS_CORE_SOURCES
        "${LESS_REF_DIR}/lib/codes.c"
        "${LESS_REF_DIR}/lib/fips202.c"
        "${LESS_REF_DIR}/lib/keccakf1600.c"
        "${LESS_REF_DIR}/lib/monomial.c"
        "${LESS_REF_DIR}/lib/rng.c"
        "${LESS_REF_DIR}/lib/utils.c"
    )
    set(LESS_CORE_OPTIONS "")
endif()
message(STATUS "LESS implementation: ${LESS_SELECTED_IMPLEMENTATION}")
message(STATUS "ALTEQ parameter set: ${ALTEQ_API}")

if(NOT TARGET generate_meds_params)
    add_custom_command(
        OUTPUT "${MEDS_PARAMS_H}"
        COMMAND "${CMAKE_COMMAND}"
            "-DPYTHON_EXECUTABLE=${Python_EXECUTABLE}"
            "-DPARAMS_SCRIPT=${MEDS_REF_DIR}/params.py"
            "-DOUTPUT_FILE=${MEDS_PARAMS_H}"
            "-DMEDS_PARAM=${MEDS_PARAM}"
            -P "${ADAPTOR_SIGNATURE_ROOT}/cmake/GenerateMedsParams.cmake"
        DEPENDS "${MEDS_REF_DIR}/params.py"
        COMMENT "Generating MEDS params.h for ${MEDS_PARAM}"
        VERBATIM
    )

    add_custom_target(generate_meds_params DEPENDS "${MEDS_PARAMS_H}")
endif()

if(NOT TARGET generate_alteq_api)
    add_custom_command(
        OUTPUT "${ALTEQ_API_H}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${ALTEQ_GENERATED_DIR}"
        COMMAND "${CMAKE_COMMAND}"
            "-DALTEQ_REF_DIR=${ALTEQ_REF_DIR}"
            "-DOUTPUT_FILE=${ALTEQ_API_H}"
            "-DALTEQ_API=${ALTEQ_API}"
            -P "${ADAPTOR_SIGNATURE_ROOT}/cmake/GenerateAlteqApi.cmake"
        DEPENDS
            "${ALTEQ_REF_DIR}/api/head_api.h"
            "${ALTEQ_REF_DIR}/api/api_${ALTEQ_API}.h"
            "${ALTEQ_REF_DIR}/api/tail_api.h"
        COMMENT "Generating ALTEQ api.h for ${ALTEQ_API}"
        VERBATIM
    )

    add_custom_target(generate_alteq_api DEPENDS "${ALTEQ_API_H}")
endif()

if(NOT TARGET pprf_core)
    add_library(pprf_core OBJECT
        "${PPRF_REF_DIR}/pprf.cpp"
        "${PPRF_REF_DIR}/GGMTree.cpp"
        "${PPRF_REF_DIR}/Utils.c"
    )
    set_target_properties(pprf_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(pprf_core PUBLIC "${PPRF_REF_DIR}")
    target_link_libraries(pprf_core PUBLIC OpenSSL::Crypto pybind11::pybind11)
endif()

if(NOT TARGET alteq_core)
    add_library(alteq_core OBJECT
        "${ALTEQ_REF_DIR}/alteq_action_wrapper.c"
        "${ALTEQ_REF_DIR}/atf.c"
        "${ALTEQ_REF_DIR}/field.c"
        "${ALTEQ_REF_DIR}/matrix.c"
    )
    add_dependencies(alteq_core generate_alteq_api)
    set_target_properties(alteq_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(alteq_core PUBLIC
        "${ALTEQ_GENERATED_DIR}"
        "${ALTEQ_REF_DIR}"
    )
    target_compile_definitions(alteq_core PRIVATE ALTEQ_SINGLE_ACTION_LANES=${ALTEQ_SINGLE_ACTION_LANES})
    enable_native_c_optimizations(alteq_core)
endif()

if(NOT TARGET csidh_core)
    string(TOUPPER "${CSIDH_USE_ASM}" CSIDH_USE_ASM_NORMALIZED)
    set(CSIDH_ASM_UINT "${CSIDH_REF_DIR}/p${CSIDH_BITS}/uint.s")
    set(CSIDH_ASM_FP "${CSIDH_REF_DIR}/p${CSIDH_BITS}/fp.s")
    set(CSIDH_ASM_PLATFORM_SUPPORTED FALSE)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$" AND NOT APPLE)
        set(CSIDH_ASM_PLATFORM_SUPPORTED TRUE)
    endif()
    set(CSIDH_ASM_FILES_AVAILABLE FALSE)
    if(EXISTS "${CSIDH_ASM_UINT}" AND EXISTS "${CSIDH_ASM_FP}")
        set(CSIDH_ASM_FILES_AVAILABLE TRUE)
    endif()
    set(CSIDH_ASM_AVAILABLE FALSE)
    if(CSIDH_ASM_FILES_AVAILABLE AND CSIDH_ASM_PLATFORM_SUPPORTED)
        set(CSIDH_ASM_AVAILABLE TRUE)
    endif()

    if(CSIDH_USE_ASM_NORMALIZED STREQUAL "AUTO")
        set(CSIDH_USE_SELECTED_ASM "${CSIDH_ASM_AVAILABLE}")
    elseif(CSIDH_USE_ASM_NORMALIZED STREQUAL "ON" OR
           CSIDH_USE_ASM_NORMALIZED STREQUAL "1" OR
           CSIDH_USE_ASM_NORMALIZED STREQUAL "YES" OR
           CSIDH_USE_ASM_NORMALIZED STREQUAL "TRUE")
        if(NOT CSIDH_ASM_AVAILABLE)
            message(FATAL_ERROR "CSIDH_USE_ASM=${CSIDH_USE_ASM} requested, but p${CSIDH_BITS}/uint.s and p${CSIDH_BITS}/fp.s are not available for ${CMAKE_SYSTEM_NAME}/${CMAKE_SYSTEM_PROCESSOR}")
        endif()
        set(CSIDH_USE_SELECTED_ASM TRUE)
    elseif(CSIDH_USE_ASM_NORMALIZED STREQUAL "OFF" OR
           CSIDH_USE_ASM_NORMALIZED STREQUAL "0" OR
           CSIDH_USE_ASM_NORMALIZED STREQUAL "NO" OR
           CSIDH_USE_ASM_NORMALIZED STREQUAL "FALSE")
        set(CSIDH_USE_SELECTED_ASM FALSE)
    else()
        message(FATAL_ERROR "CSIDH_USE_ASM must be AUTO, ON, or OFF")
    endif()

    if(CSIDH_USE_SELECTED_ASM)
        set(CSIDH_UINT_SOURCE "${CSIDH_ASM_UINT}")
        set(CSIDH_FP_SOURCE "${CSIDH_ASM_FP}")
        set_source_files_properties("${CSIDH_UINT_SOURCE}" "${CSIDH_FP_SOURCE}" PROPERTIES LANGUAGE ASM)
        message(STATUS "CSIDH arithmetic: optimized assembly (${CSIDH_UINT_SOURCE}, ${CSIDH_FP_SOURCE})")
    else()
        set(CSIDH_UINT_SOURCE "${CSIDH_REF_DIR}/uint.c")
        set(CSIDH_FP_SOURCE "${CSIDH_REF_DIR}/fp.c")
        message(STATUS "CSIDH arithmetic: generic C")
    endif()

    set(CSIDH_CORE_SOURCES
        "${CSIDH_REF_DIR}/p${CSIDH_BITS}/constants.c"
        "${CSIDH_REF_DIR}/rng.c"
        "${CSIDH_UINT_SOURCE}"
        "${CSIDH_FP_SOURCE}"
        "${CSIDH_REF_DIR}/mont.c"
        "${CSIDH_REF_DIR}/csidh.c"
        "${CSIDH_REF_DIR}/reduce.c"
        "${CSIDH_REF_DIR}/classgroup.c"
        "${CSIDH_REF_DIR}/group_wrapper.cpp"
    )
    set(CSIDH_RANDOMBYTES_SOURCES
        "${CSIDH_REF_DIR}/p${CSIDH_BITS}/constants.c"
        "${CSIDH_REF_DIR}/rng.c"
        "${CSIDH_REF_DIR}/mont.c"
        "${CSIDH_REF_DIR}/csidh.c"
        "${CSIDH_REF_DIR}/reduce.c"
        "${CSIDH_REF_DIR}/classgroup.c"
    )
    if(NOT CSIDH_USE_SELECTED_ASM)
        list(APPEND CSIDH_RANDOMBYTES_SOURCES "${CSIDH_UINT_SOURCE}" "${CSIDH_FP_SOURCE}")
    endif()
    set_source_files_properties(${CSIDH_RANDOMBYTES_SOURCES}
        PROPERTIES COMPILE_DEFINITIONS "randombytes=csidh_randombytes")

    add_library(csidh_core OBJECT ${CSIDH_CORE_SOURCES})
    set_target_properties(csidh_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(csidh_core PUBLIC
        "${CSIDH_REF_DIR}"
        "${CSIDH_REF_DIR}/p${CSIDH_BITS}"
        "${GMP_INCLUDE_DIR}"
    )
    target_link_libraries(csidh_core PUBLIC OpenSSL::Crypto)
endif()

if(NOT TARGET meds_core)
    add_library(meds_core OBJECT
        "${MEDS_REF_DIR}/util.c"
        "${MEDS_REF_DIR}/fips202.c"
        "${MEDS_REF_DIR}/matrixmod.c"
        "${MEDS_REF_DIR}/randombytes.c"
    )
    add_dependencies(meds_core generate_meds_params)
    set_target_properties(meds_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(meds_core PUBLIC
        "${MEDS_GENERATED_DIR}"
        "${MEDS_REF_DIR}"
    )
    target_compile_definitions(meds_core PRIVATE "${MEDS_PARAM}")
    enable_native_c_optimizations(meds_core)
    target_link_libraries(meds_core PUBLIC OpenSSL::Crypto)
endif()

if(NOT TARGET less_core)
    add_library(less_core OBJECT ${LESS_CORE_SOURCES})
    set_target_properties(less_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(less_core PUBLIC ${LESS_INCLUDE_DIRS})
    if(LESS_CORE_OPTIONS)
        target_compile_options(less_core PRIVATE
            $<$<COMPILE_LANGUAGE:C>:${LESS_CORE_OPTIONS}>
        )
    endif()
    target_compile_definitions(less_core PRIVATE
        ${LESS_COMPILE_DEFINITIONS}
        shake128_absorb=less_shake128_absorb
        shake128_squeezeblocks=less_shake128_squeezeblocks
        shake128_inc_init=less_shake128_inc_init
        shake128_inc_absorb=less_shake128_inc_absorb
        shake128_inc_finalize=less_shake128_inc_finalize
        shake128_inc_squeeze=less_shake128_inc_squeeze
        shake256_absorb=less_shake256_absorb
        shake256_squeezeblocks=less_shake256_squeezeblocks
        shake256_inc_init=less_shake256_inc_init
        shake256_inc_absorb=less_shake256_inc_absorb
        shake256_inc_finalize=less_shake256_inc_finalize
        shake256_inc_squeeze=less_shake256_inc_squeeze
        shake128=less_shake128
        shake256=less_shake256
        sha3_256_inc_init=less_sha3_256_inc_init
        sha3_256_inc_absorb=less_sha3_256_inc_absorb
        sha3_256_inc_finalize=less_sha3_256_inc_finalize
        sha3_256=less_sha3_256
        sha3_384_inc_init=less_sha3_384_inc_init
        sha3_384_inc_absorb=less_sha3_384_inc_absorb
        sha3_384_inc_finalize=less_sha3_384_inc_finalize
        sha3_384=less_sha3_384
        sha3_512_inc_init=less_sha3_512_inc_init
        sha3_512_inc_absorb=less_sha3_512_inc_absorb
        sha3_512_inc_finalize=less_sha3_512_inc_finalize
        sha3_512=less_sha3_512
        KeccakF1600_StateExtractBytes=less_KeccakF1600_StateExtractBytes
        KeccakF1600_StateXORBytes=less_KeccakF1600_StateXORBytes
        KeccakF1600_StatePermute=less_KeccakF1600_StatePermute
        platform_csprng_state=less_platform_csprng_state
        initialize_csprng=less_initialize_csprng
        initialize_csprng_ds=less_initialize_csprng_ds
    )
endif()
