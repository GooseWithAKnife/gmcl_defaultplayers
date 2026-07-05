#pragma once

// MSVC removed the MMX intrinsics _mm_cvttps_pi32 and _mm_empty from x64,
// but sourcesdk-minimal's public/mathlib/ssemath.h defines a FORCEINLINE
// helper that references them. USE_STDC_FOR_SIMD is unconditionally reset
// to 0 near the top of that header, so a compile define does not help.
// Stub the two intrinsics so the header parses. Our module never touches
// mathlib code paths, so the stubs are never actually called.

#if defined(_WIN64) && !defined(_M_IX86)

#include <xmmintrin.h>

static inline __m64 _mm_cvttps_pi32(__m128) { __m64 z{}; return z; }
static inline void  _mm_empty(void) {}

#endif
