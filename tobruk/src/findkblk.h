/* written by Paul Edwards and released to the public domain */

#include <stddef.h>

int findkblk(unsigned char *top, 
             unsigned char *bottom, 
             unsigned char **st, 
             unsigned char **en, 
             int *num,
             unsigned char *srch,
             size_t lens);
