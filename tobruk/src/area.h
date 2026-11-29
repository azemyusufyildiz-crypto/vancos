/* area - area definitions */
/* Originally written by Paul Edwards */
/* Released to the Public Domain */

#ifndef AREA_INCLUDED
#define AREA_INCLUDED

#include <stdio.h>

#ifdef USE_MSGAPI
#include <msgapi.h>
#endif

#include "faddr.h"

typedef struct {
    fidoAddress fa;
    int process;
    int corresponding;
} mailprocOutNode;

typedef struct { 
        char areaName[75]; 
        char messageBase[FILENAME_MAX];
        int  numNodes;
        int  currNode;
        int  passThrough;
        int  mbType;
        fidoAddress primary;
        mailprocOutNode *outList;
#ifdef USE_MSGAPI        
        MSG *mh;
#endif        
} AREADEFN;

#endif
