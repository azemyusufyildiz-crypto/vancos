/* date split */
/* Written by Benjamin Lin, Romane Takkenberg and Paul Edwards */
/* Released to the Public Domain */


#ifndef DTSPLIT
#define DTSPLIT

#define GOOD_DATE 0 /* the date is Fido or Seadog                       */
#define UNRECOGNIZED_DATE 1 /* the date is not Fido or Seadog           */

#include "error.h" 
#define DTSPLIT_BAD_DATE "DTS001 Bad date: %s\n"

int dt_split (const unsigned char *dt, int *year, int *month, int *day, 
              int *hour, int *minute, int *sec);

#endif
