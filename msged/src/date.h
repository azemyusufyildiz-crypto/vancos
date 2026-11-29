/*
 *  DATE.H
 *
 *  Written on 30-Jul-90 by jim nutt.  Changes on 10-Jul-94 by John Dennis.
 *  Released to the public domain.
 *
 *  Parse various string date formats into a UNIX-style timestamp.
 */

#ifndef DATE_H_INCLUDED
#define DATE_H_INCLUDED

time_t parsedate(char *ds);
char *itime(time_t now);
char *atime(time_t now);
char *mtime(time_t now);
char *qtime(time_t now);

#endif
