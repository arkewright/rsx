#pragma once

#include <algorithm>
#include <bit>
#include <cassert>
#include <cerrno>
#include <cinttypes>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <strings.h>
#include <unistd.h>

#include <directx/dxgiformat.h>
#include <wsl/winadapter.h>
#include <DirectXMath.h>

struct SDL_Window;
using RSXWindow = SDL_Window *;

// Legacy MSVC / IDA fixed-width keywords (macros so `unsigned __int64` / `unsigned __int8` parse validly)
#ifndef __int8
#define __int8 char
#endif
#ifndef __int16
#define __int16 short
#endif
#ifndef __int32
#define __int32 int
#endif
#ifndef __int64
#define __int64 long
#endif
static_assert(sizeof(__int64) == 8);
using _WORD = std::uint16_t;
using errno_t = int;

#ifndef _MAX_PATH
#define _MAX_PATH MAX_PATH
#endif

#ifndef MAKEFOURCC
#define MAKEFOURCC(ch0, ch1, ch2, ch3) \
    (static_cast<std::uint32_t>(static_cast<std::uint8_t>(ch0)) | \
     (static_cast<std::uint32_t>(static_cast<std::uint8_t>(ch1)) << 8u) | \
     (static_cast<std::uint32_t>(static_cast<std::uint8_t>(ch2)) << 16u) | \
     (static_cast<std::uint32_t>(static_cast<std::uint8_t>(ch3)) << 24u))
#endif

// Calling conventions and inline/alignment attributes
#ifndef __fastcall
#define __fastcall
#endif
#ifndef __vectorcall
#define __vectorcall
#endif
#ifndef CALLBACK
#define CALLBACK
#endif
#ifndef __forceinline
#define __forceinline __attribute__((always_inline)) inline
#endif
#ifndef FORCEINLINE
#define FORCEINLINE __attribute__((always_inline)) inline
#endif

// Narrow string literal macros
#ifndef _T
#define _T(x) x
#endif
#ifndef TEXT
#define TEXT(x) x
#endif

// Array size macro compatible with constexpr contexts
#ifndef ARRAYSIZE
#define ARRAYSIZE(a) (sizeof(a) / sizeof(*(a)))
#endif

// RIFF WAV format tags
#ifndef WAVE_FORMAT_PCM
#define WAVE_FORMAT_PCM 0x0001
#endif
#ifndef WAVE_FORMAT_IEEE_FLOAT
#define WAVE_FORMAT_IEEE_FLOAT 0x0003
#endif

// Byte/word extraction matching Win32 <minwindef.h>
#ifndef LOBYTE
#define LOBYTE(w) (static_cast<std::uint8_t>(static_cast<std::uintptr_t>(w) & 0xffu))
#endif
#ifndef HIBYTE
#define HIBYTE(w) (static_cast<std::uint8_t>((static_cast<std::uintptr_t>(w) >> 8) & 0xffu))
#endif
#ifndef LOWORD
#define LOWORD(l) (static_cast<std::uint16_t>(static_cast<std::uintptr_t>(l) & 0xffffu))
#endif
#ifndef HIWORD
#define HIWORD(l) (static_cast<std::uint16_t>((static_cast<std::uintptr_t>(l) >> 16) & 0xffffu))
#endif

inline void ZeroMemory(void *dst, std::size_t len) noexcept
{
    std::memset(dst, 0, len);
}

inline void Sleep(std::uint32_t milliseconds) noexcept
{
    usleep(static_cast<useconds_t>(milliseconds) * 1000u);
}

// Safe bounds-checked CRT wrappers compatible with MSVC Annex-K semantics
inline errno_t memcpy_s(void *dst, std::size_t dstSize, void const *src, std::size_t count) noexcept
{
    if (count == 0)
        return 0;
    if (dst == nullptr)
        return EINVAL;
    if (src == nullptr or dstSize < count)
    {
        std::memset(dst, 0, dstSize);
        return (src == nullptr) ? EINVAL : ERANGE;
    }
    std::memmove(dst, src, count);
    return 0;
}

inline std::size_t strnlen_s(char const *str, std::size_t maxCount) noexcept
{
    return (str == nullptr) ? 0u : ::strnlen(str, maxCount);
}

inline errno_t strcpy_s(char *dst, std::size_t dstSize, char const *src) noexcept
{
    if (dst == nullptr or dstSize == 0)
        return EINVAL;
    if (src == nullptr)
    {
        dst[0] = '\0';
        return EINVAL;
    }
    std::size_t const len = ::strnlen(src, dstSize);
    if (len >= dstSize)
    {
        dst[0] = '\0';
        return ERANGE;
    }
    std::memcpy(dst, src, len + 1);
    return 0;
}

template <std::size_t N>
inline errno_t strcpy_s(char (&dst)[N], char const *src) noexcept
{
    return strcpy_s(dst, N, src);
}

inline errno_t strncpy_s(char *dst, std::size_t dstSize, char const *src, std::size_t count) noexcept
{
    if (dst == nullptr or dstSize == 0)
        return EINVAL;
    if (count == 0)
    {
        dst[0] = '\0';
        return 0;
    }
    if (src == nullptr)
    {
        dst[0] = '\0';
        return EINVAL;
    }
    std::size_t const maxCopy = std::min(count, dstSize - 1);
    std::size_t const copyLen = ::strnlen(src, maxCopy);
    if (copyLen == dstSize - 1 and count >= dstSize and src[copyLen] != '\0')
    {
        dst[0] = '\0';
        return ERANGE;
    }
    std::memcpy(dst, src, copyLen);
    dst[copyLen] = '\0';
    return 0;
}

template <std::size_t N>
inline errno_t strncpy_s(char (&dst)[N], char const *src, std::size_t count) noexcept
{
    return strncpy_s(dst, N, src, count);
}

inline errno_t fopen_s(FILE **outFile, char const *filename, char const *mode) noexcept
{
    if (outFile == nullptr)
        return EINVAL;
    *outFile = nullptr;
    if (filename == nullptr or mode == nullptr)
        return EINVAL;
    *outFile = std::fopen(filename, mode);
    return (*outFile != nullptr) ? 0 : errno;
}

inline int sprintf_s(char *buf, std::size_t bufSize, char const *fmt, ...) noexcept
{
    if (buf == nullptr or bufSize == 0 or fmt == nullptr)
        return -1;
    va_list args;
    va_start(args, fmt);
    int const ret = std::vsnprintf(buf, bufSize, fmt, args);
    va_end(args);
    return ret;
}

template <std::size_t N>
inline int sprintf_s(char (&buf)[N], char const *fmt, ...) noexcept
{
    va_list args;
    va_start(args, fmt);
    int const ret = std::vsnprintf(buf, N, fmt, args);
    va_end(args);
    return ret;
}

#ifndef sscanf_s
#define sscanf_s std::sscanf
#endif

inline int _stricmp(char const *a, char const *b) noexcept
{
    return ::strcasecmp(a, b);
}

inline int _strnicmp(char const *a, char const *b, std::size_t n) noexcept
{
    return ::strncasecmp(a, b, n);
}

inline char *_strdup(char const *s) noexcept
{
    return ::strdup(s);
}

inline void *_aligned_malloc(std::size_t size, std::size_t alignment) noexcept
{
    void *ptr = nullptr;
    std::size_t const effAlign = std::max(alignment, sizeof(void *));
    if (::posix_memalign(&ptr, effAlign, size) != 0)
        return nullptr;
    return ptr;
}

inline void _aligned_free(void *ptr) noexcept
{
    std::free(ptr);
}

// Bit intrinsics (deliberately typed as uint32_t* rather than LP64 unsigned long* to prevent stack overwrites)
inline std::uint8_t _BitScanForward(std::uint32_t *index, std::uint32_t mask) noexcept
{
    if (mask == 0)
        return 0;
    *index = static_cast<std::uint32_t>(std::countr_zero(mask));
    return 1;
}

inline std::uint8_t _BitScanReverse(std::uint32_t *index, std::uint32_t mask) noexcept
{
    if (mask == 0)
        return 0;
    *index = 31u - static_cast<std::uint32_t>(std::countl_zero(mask));
    return 1;
}

inline std::uint8_t _BitScanReverse64(std::uint32_t *index, std::uint64_t mask) noexcept
{
    if (mask == 0)
        return 0;
    *index = 63u - static_cast<std::uint32_t>(std::countl_zero(mask));
    return 1;
}

inline std::uint32_t __popcnt(std::uint32_t value) noexcept
{
    return static_cast<std::uint32_t>(std::popcount(value));
}

inline std::uint64_t __popcnt64(std::uint64_t value) noexcept
{
    return static_cast<std::uint64_t>(std::popcount(value));
}

inline std::uint8_t _bittestandset64(std::int64_t *base, std::int64_t bit) noexcept
{
    std::uint64_t const mask = 1ULL << (static_cast<std::uint64_t>(bit) & 63u);
    auto *u = reinterpret_cast<std::uint64_t *>(base);
    std::uint8_t const prev = ((*u & mask) != 0u) ? 1u : 0u;
    *u |= mask;
    return prev;
}

inline std::uint16_t _byteswap_ushort(std::uint16_t val) noexcept
{
    return std::byteswap(val);
}

inline std::uint32_t _byteswap_ulong(std::uint32_t val) noexcept
{
    return std::byteswap(val);
}

inline std::uint64_t _byteswap_uint64(std::uint64_t val) noexcept
{
    return std::byteswap(val);
}

// Portable __m128 / XMVECTOR lane helpers (avoiding MSVC-only .m128_f32 / .m128_i32 union members)
inline float SimdGetF32(__m128 v, int lane) noexcept
{
    alignas(16) float lanes[4];
    _mm_store_ps(lanes, v);
    return lanes[lane];
}

inline void SimdSetF32(__m128 &v, int lane, float value) noexcept
{
    alignas(16) float lanes[4];
    _mm_store_ps(lanes, v);
    lanes[lane] = value;
    v = _mm_load_ps(lanes);
}

inline std::int32_t SimdGetI32(__m128 v, int lane) noexcept
{
    alignas(16) std::int32_t lanes[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(lanes), _mm_castps_si128(v));
    return lanes[lane];
}

inline void SimdSetI32(__m128 &v, int lane, std::int32_t value) noexcept
{
    alignas(16) std::int32_t lanes[4];
    _mm_store_si128(reinterpret_cast<__m128i *>(lanes), _mm_castps_si128(v));
    lanes[lane] = value;
    v = _mm_castsi128_ps(_mm_load_si128(reinterpret_cast<__m128i const *>(lanes)));
}
