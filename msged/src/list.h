/*
 *  LIST.H
 *
 *  Written on 10-Jul-94 by John Dennis and released to the public domain.
 */

#ifndef LIST_H_INCLUDED
#define LIST_H_INCLUDED

typedef struct _mlhead
{
    int sel;
    unsigned long msgnum;
    unsigned long umsgid;
    char to_name[37];
    int to_net;
    int to_node;
    char fr_name[37];
    int fr_net;
    int fr_node;
    char subj[73];
}
MLHEAD;

/* A circular list of the slected messages. */

typedef struct _msglist
{
    unsigned long uid;
    struct _msglist *next;
}
MLIST;

/* prototypes */

static void update(MLHEAD * headers, unsigned long n, int y);
static void showit(MLHEAD * h, int y, int sel);
static void getheader(unsigned long n, MLHEAD * h);

#endif
