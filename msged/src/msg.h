/*
 *  MSG.H
 *
 *  Released to the public domain.
 *
 *  Squish MSGAPI routines for Squish messagebases only.
 */

#ifndef MSG_H_INCLUDED
#define MSG_H_INCLUDED

int SquishMsgDelete(unsigned long n);
int SquishAreaSetLast(AREA * a);
int SquishMsgAreaClose(void);
int SquishMsgClose(void);
int SquishMsgWriteText(char *text, unsigned long msgn, unsigned long mlen);
int SquishMsgWriteHeader(msg * m, int type);
char *SquishMsgReadText(unsigned long n);
msg *SquishMsgReadHeader(unsigned long n, int type);
long SquishMsgAreaOpen(AREA * a);
unsigned long SquishUidToMsgn(unsigned long n);
unsigned long SquishMsgnToUid(unsigned long n);
void SquishInit(void);
void SquishTerm(void);

#endif
