/* Public domain implementation of stdint.h,
   originally contributed by Simon Kissane */

#ifndef _STDINT_INCLUDED
#define _STDINT_INCLUDED

/* Yerel LP64 (Linux/Android) derlemede cc64'nin kendi 32-bit long
   varsayan tipleri PE/COFF yapilarini bozuyordu: uint32_t, unsigned
   long oldugu icin 8 byte yer kapladi. Host LP64 derlemesinde tipler
   dogru genislikte tanimlanir; hedef uretilen programlar icin eski
   32-bit varsayim korunur. */
#if defined(__LP64__) && defined(__gnu_linux__)

typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;
typedef unsigned long long uint64_t;
typedef unsigned long long uintmax_t;
typedef unsigned long uintptr_t;

typedef char int8_t;
typedef short int16_t;
typedef int int32_t;
typedef long long int64_t;
typedef long long intmax_t;
typedef long intptr_t;

#define INT8_MIN (-128)
#define INT16_MIN (-32768)
#define INT32_MIN (-2147483647-1)
#define INT64_MIN (-9223372036854775807LL-1)
#define INT8_MAX 127
#define INT16_MAX 32767
#define INT32_MAX 2147483647
#define INT64_MAX 9223372036854775807LL
#define UINT8_MAX 0xffU
#define UINT16_MAX 0xffffU
#define UINT32_MAX 0xffffffffU
#define UINT64_MAX 18446744073709551615ULL
#define UINTMAX_MAX UINT64_MAX
#define INTPTR_MIN (-9223372036854775807L-1)
#define INTPTR_MAX 9223372036854775807L
#define UINTPTR_MAX 18446744073709551615UL

#else

#define INT8_MIN -128
#define INT16_MIN -32768
#define INT32_MIN -2147483648
#define INT8_MAX 127
#define INT16_MAX 32767
#define INT32_MAX 2147483647
#define UINT8_MAX 0xff
#define UINT16_MAX 0xffff
#define UINT32_MAX 0xffffffff

typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned long uint32_t;
typedef unsigned long long uint64_t;
typedef unsigned long uintmax_t;
typedef unsigned long uintptr_t;

typedef long intptr_t;

#ifndef __NOCWINTTYPES
typedef char int8_t;
typedef short int16_t;
typedef int int32_t;
typedef long long int64_t;
typedef long intmax_t;
#endif

#define INTMAX_MIN INT32_MIN
#define INTMAX_MAX INT32_MAX
#define UINTMAX_MAX UINT32_MAX
#define INTPTR_MIN INT32_MIN
#define INTPTR_MAX INT32_MAX
#define UINTPTR_MAX UINT32_MAX

#endif /* LP64/Linux or legacy 32-bit */

#endif
