// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

// Replaces the config.h that libsodium's configure script would write. Every generated wrapper includes it first.
// It tests compiler macros instead of Unreal platforms, because one Mac or Android build can target several CPUs.

#pragma once

#define NATIVE_LITTLE_ENDIAN 1

#if defined(_MSC_VER)

// For MSVC and clang-cl, libsodium's private/common.h detects the CPU features itself.
# ifndef _CRT_SECURE_NO_WARNINGS
#  define _CRT_SECURE_NO_WARNINGS 1
# endif
# if !defined(__clang__)
#  pragma warning(disable : 4146) // unary minus applied to an unsigned type
#  pragma warning(disable : 4197 4244 4245 4267) // implicit integer conversions
#  pragma warning(disable : 4310 4324 4334 4456 4457 4459 4668 4701 4702 4703)
# endif

#else

# define CONFIGURED 1
# define HAVE_C11_MEMORY_FENCES 1
# define HAVE_GCC_MEMORY_FENCES 1
# define HAVE_ATOMIC_OPS 1
# define HAVE_INLINE_ASM 1
# define HAVE_C_VARARRAYS 1
# define HAVE_WEAK_SYMBOLS 1
# define HAVE_PTHREAD 1
# define HAVE_RAISE 1
# define HAVE_GETPID 1
# define HAVE_NANOSLEEP 1
# define HAVE_SYSCONF 1
# define HAVE_POSIX_MEMALIGN 1
# define HAVE_SYS_MMAN_H 1
# define HAVE_SYS_PARAM_H 1
# define HAVE_MMAP 1
# define HAVE_MPROTECT 1
# define HAVE_MLOCK 1
# define HAVE_MADVISE 1

# if defined(__SIZEOF_INT128__)
#  define HAVE_TI_MODE 1
# endif

# if defined(__linux__) // includes Android
#  define HAVE_SYS_AUXV_H 1
#  define HAVE_GETAUXVAL 1
# endif

// The CPU is checked at run time before any of these code paths is used.
# if defined(__x86_64__)
#  define HAVE_CPUID 1
#  define HAVE_MMINTRIN_H 1
#  define HAVE_EMMINTRIN_H 1
#  define HAVE_PMMINTRIN_H 1
#  define HAVE_TMMINTRIN_H 1
#  define HAVE_SMMINTRIN_H 1
#  define HAVE_AVXINTRIN_H 1
#  define HAVE_AVX2INTRIN_H 1
#  define HAVE_AVX512FINTRIN_H 1
#  define HAVE_WMMINTRIN_H 1
#  define HAVE_SHAINTRIN_H 1
#  define HAVE_XGETBV_ASM 1
# elif defined(__aarch64__)
#  define HAVE_ARMCRYPTO 1
# endif

#endif
