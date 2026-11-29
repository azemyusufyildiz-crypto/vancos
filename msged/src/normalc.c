/*
 *  NORMAL.C
 *
 *  Extracted from READMAIL.C by Paul Edwards and released to the public domain.
 */

#include "normal.h"
#include "msged.h"

void normalize(char *s)
{
    char *tmp = s;

    while (*s)
    {
        if (stripSoft && ((unsigned char)*s == 0x8d))
        {
            s++;
        }
        else if (*s == 0x0a)
        {
            s++;
        }
        else if (*s == 0x0d)
        {
            s++, *tmp++ = '\n';
        }
        else
        {
            *tmp++ = (char)DOROT13((int)*s);
            s++;
        }
    }
    *tmp = '\0';
}
