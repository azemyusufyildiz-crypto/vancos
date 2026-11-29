/* route - routing functions */
/* Originally written by Paul Edwards */
/* Released to the Public Domain */

#ifndef ROUTE_INCLUDED
#define ROUTE_INCLUDED

#include "estdio.h"
#include "faddr.h"

typedef struct {
    EFILE fp;
} ROUTE;

void routeDefaults(ROUTE *route);
void routeInit(ROUTE *route, char *filename);
int routeMap(ROUTE *route, fidoAddress *in, fidoAddress *out);
void routeTerm(ROUTE *route);

#endif
