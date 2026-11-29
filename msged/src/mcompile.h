/*
 *  MCOMPILE.H
 *
 *  Written on 30-Jul-90 by jim nutt.  Changes on 10-Jul-94 by John Dennis.
 *  Released to the public domain.
 *
 *  Miscellaneous macro definitions.
 */

#ifndef MCOMPILE_H_INCLUDED
#define MCOMPILE_H_INCLUDED

#ifndef max
#define max(a,b)  (((a) > (b)) ? (a) : (b))
#endif

#ifndef min
#define min(a,b)  (((a) < (b)) ? (a) : (b))
#endif

#ifndef FALSE
#define FALSE  0
#endif
#ifndef TRUE
#define TRUE   1
#endif

#ifdef PATHLEN
#undef PATHLEN
#endif

#endif
