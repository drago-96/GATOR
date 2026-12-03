// C++ view of the upstream CSIDH headers (native_signatures/CSI-FiSh/implementation).
//
// Upstream calls its multi-precision integer type `uint` (p512/params.h). In C++ this
// clashes with the `uint` typedef of <sys/types.h>; upstream itself is compiled as ISO
// C (-std=c11), where that typedef does not exist. While the upstream headers are
// included here, `uint` is renamed to uint_p512. The layout is unchanged and C
// functions are not name-mangled, so the C objects are used as compiled.
#ifndef CSIDH_UPSTREAM_HPP
#define CSIDH_UPSTREAM_HPP

// System headers that define or may use `uint`, included before the rename.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define uint uint_p512
extern "C" {
#include "csidh.h"
}
#undef uint

#endif
