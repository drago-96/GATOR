# Build-time copies of upstream CSI-FiSh files with GATOR's (few, exact) edits; the
# submodule itself is never modified. See GroupActions/PROVENANCE.md.
#
#   -DSRC_DIR=<CSI-FiSh/implementation> -DOUT_DIR=<dir> -DBITS=512 -DEDITS=asm|no_rdtsc
#
#   asm       p<BITS>/fp.s and p<BITS>/uint.s with `.hidden` for the data symbols that the
#             assembly addresses RIP-relative (p, fp_1, ..., uint_1). Without it they
#             cannot be linked into a shared object (the Python modules); upstream
#             links them into executables.
#   no_rdtsc  csidh.c with its unused x86-only rdtsc() helper commented out, so that
#             it compiles on other architectures (same edit as the native benchmark).
foreach(var SRC_DIR OUT_DIR BITS EDITS)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "${var} is required")
    endif()
endforeach()

# replace_once(<content var> <old> <new>): exactly one occurrence, or fail.
function(replace_once var old new)
    string(FIND "${${var}}" "${old}" first)
    string(FIND "${${var}}" "${old}" last REVERSE)
    if(first EQUAL -1 OR NOT first EQUAL last)
        message(FATAL_ERROR "PatchCsidh: expected exactly one occurrence of '${old}'")
    endif()
    string(REPLACE "${old}" "${new}" result "${${var}}")
    set(${var} "${result}" PARENT_SCOPE)
endfunction()

if(EDITS STREQUAL "asm")
    file(READ "${SRC_DIR}/p${BITS}/fp.s" fp)
    replace_once(fp ".intel_syntax noprefix\n"
        ".intel_syntax noprefix\n\n.hidden p\n.hidden fp_1\n.hidden r_squared_mod_p\n.hidden inv_min_p_mod_r\n.hidden p_minus_2\n.hidden p_minus_1_halves\n.hidden pbits\n.hidden uint_1\n")
    file(WRITE "${OUT_DIR}/p${BITS}/fp.s" "${fp}")

    file(READ "${SRC_DIR}/p${BITS}/uint.s" uint)
    replace_once(uint ".global uint_1\n" ".global uint_1\n.hidden uint_1\n")
    file(WRITE "${OUT_DIR}/p${BITS}/uint.s" "${uint}")
elseif(EDITS STREQUAL "no_rdtsc")
    file(READ "${SRC_DIR}/csidh.c" csidh)
    set(signature "static __inline__ uint64_t rdtsc(void)")
    string(FIND "${csidh}" "${signature}" start)
    if(start EQUAL -1)
        message(FATAL_ERROR "PatchCsidh: rdtsc() not found in csidh.c")
    endif()
    string(SUBSTRING "${csidh}" ${start} -1 rest)
    string(FIND "${rest}" "\n}" body_end)
    if(body_end EQUAL -1)
        message(FATAL_ERROR "PatchCsidh: end of rdtsc() not found in csidh.c")
    endif()
    math(EXPR length "${body_end} + 2")
    string(SUBSTRING "${csidh}" ${start} ${length} function)
    replace_once(csidh "${function}" "/*${function}*/")
    file(WRITE "${OUT_DIR}/csidh.c" "${csidh}")
else()
    message(FATAL_ERROR "PatchCsidh: unknown EDITS=${EDITS}")
endif()
