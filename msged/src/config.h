/*
 *  CONFIG.H
 *
 *  Written on 30-Jul-90 by jim nutt.  Changes on 10-Jul-94 by John Dennis.
 *  Released to the public domain.
 *
 *  Finds & reads configuration files, initializes everything.
 */

#ifndef CONFIG_H_INCLUDED
#define CONFIG_H_INCLUDED

struct colorverb
{
    char *name;
    int color;
};

char *striplwhite(char *str);
char *striptwhite(char *str);
char *skip_to_blank(char *str);
void kill_trail_slash(char *str);

#endif
