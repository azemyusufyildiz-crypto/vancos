/* suppress warning about unused parameter */
/* written by Paul Edwards and released to the public domain */

#ifndef unused
#if defined(PACIFIC)
#define unused(x)
#else
#define unused(x) ((void)(x))
#endif
#endif
