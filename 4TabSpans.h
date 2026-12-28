/* 4TabSpans.h — the pixel scan behind the GDI window shape (Build 4.45), included by 4Tab.cpp
   and by tests/. A row is mostly long runs of one kind, so x86/x64 test four pixels per pass
   (SSE2, their baseline) and finish with the scalar loop; ARM64 runs the scalar loop. */
#pragma once
#if defined(_M_IX86) || defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#define SPAN_SSE2 1
#endif

#define SPAN_IS_KEY(px) (((px) & 0x00FFFFFF) == 0x00FF00FF)    /* KEY_COLOR as BGRA */

#ifdef SPAN_SSE2
/* one bit per pixel of p[0..3], set where it is KEY_COLOR */
static __forceinline int SpanKeyMask(const DWORD* p)
{
    const __m128i v = _mm_and_si128(_mm_loadu_si128((const __m128i*)p), _mm_set1_epi32(0x00FFFFFF));
    return _mm_movemask_ps(_mm_castsi128_ps(_mm_cmpeq_epi32(v, _mm_set1_epi32(0x00FF00FF))));
}
#endif

/* first x in [x, right) that is not KEY_COLOR, else right */
static __forceinline int SpanSkipKey(const DWORD* p, int x, int right)
{
#ifdef SPAN_SSE2
    while (x + 4 <= right && SpanKeyMask(p + x) == 0xF) x += 4;
#endif
    while (x < right && SPAN_IS_KEY(p[x])) x++;
    return x;
}

/* first x in [x, right) that is KEY_COLOR, else right */
static __forceinline int SpanSkipSolid(const DWORD* p, int x, int right)
{
#ifdef SPAN_SSE2
    while (x + 4 <= right && !SpanKeyMask(p + x)) x += 4;
#endif
    while (x < right && !SPAN_IS_KEY(p[x])) x++;
    return x;
}
