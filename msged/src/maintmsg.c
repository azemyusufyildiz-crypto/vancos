/*
 *  MAINTMSG.C
 *
 *  Written on 30-Jul-90 by jim nutt.  Changes on 10-Jul-94 by John Dennis.
 *  Released to the public domain.
 *
 *  Handles message maintenance.
 */

#define TEXTLEN 256

#include "msged.h"
#include "date.h"
#include "main.h"
#include "keys.h"
#include "menu.h"
#include "makemsgn.h"
#include "template.h"
#include "strextra.h"
#include "nshow.h"
#include "memextra.h"

static char *formenu[] =
{
    "Move Message",
    "Copy Message",
    "Redirect Message",
    "Forward Message",
    NULL
};

/*
   **
   ** Deletes the current message
   **
 */

void deletemsg(void)
{
    unsigned long n = CurArea.current;
    msg *from;
    msg *to;
    int i;

    if (message == NULL)
    {
        if ((message = readmsg(CurArea.current)) == NULL)
            return;
    }
    if (!confirm("Erase Message?"))
        return;                 /* patch up reply links */

    for (i = 0; i < 10; i++)
    {
        if (message->replies[i] != 0)
        {
            from = MsgReadHeader(message->replies[i], RD_HEADER);
            if (from)
            {
                from->replyto = 0;
                MsgWriteHeader(from, WR_HEADER);
                dispose(from);
            }
        }
    }
    to = MsgReadHeader(message->replyto, RD_HEADER);
    if (to)
    {
        for (i = 0; i < 10; i++)
        {
            if (to->replies[i] == n)
            {
                to->replies[i] = 0;
            }
        }
        MsgWriteHeader(to, WR_HEADER);
        dispose(to);
    }
    MsgDelete(message->msgnum); /* we re-scan the area to be safe */
    MsgAreaClose();
    message = KillMsg(message);
    CurArea.messages = MsgAreaOpen(&CurArea);
    CurArea.current = min(max(1, n), CurArea.messages);
}

/*
   **
   ** Forwards the current message
   **
 */

void forward_msg(void)
{
    msg *m;
    msg *oldm;
    int fr_area = SW->area;
    time_t now = time(NULL);
    int to_area;

    to_area = selectarea("Forward To Area");

    if (msgederr)
        return;

    /* Save the current message and make the global pointer equal * to
       null * (forcing a re-read). */

    oldm = duplicatemsg(message);
    m = message;
    message = NULL;

    set_area(to_area);

    if (!CurArea.status)
    {
        dispose(oldm);
        dispose(m);
        set_area(fr_area);
        return;
    }
    if ((m->reply && (fr_area != to_area)) || CurArea.netmail)
        release(m->reply);

    release(m->msgid);
    release(m->isfrom);
    release(m->isto);
    release(m->from.domain);
    release(m->to.domain);

    m->from = CurArea.addr;

    if (CurArea.addr.domain)
    {
        m->from.domain = xstrdup(CurArea.addr.domain);
    }

    clear_attributes(&m->attrib);
    memset(m->replies, 0, sizeof(m->replies));

    CurArea.new = 1;
    m->isfrom = xstrdup(ST->username);
    m->new = 1;
    m->msgnum = MsgnToUid(CurArea.messages) + 1;
    m->attrib.local = 1;
    m->attrib.sent = 0;
    m->timestamp = now;
    m->scanned = 0;
    m->replyto = 0;
    m->attrib.priv = CurArea.priv;

    if ((EditHeader(m) == Key_Esc) && confirm("Cancel?"))
        set_area(fr_area);
    else
    {
        MakeTemplateMsg(m, oldm, fr_area, MT_FOR);
        save(m);
        set_area(fr_area);
    }
    dispose(oldm);
    dispose(m);
}

/*
   **
   ** Redirects the current message
   **
 */

void redirect_msg(void)
{
    msg *m;
    msg *oldm;
    int fr_area = SW->area;
    int to_area;

    to_area = selectarea("Redirect To Area");

    if (msgederr)
        return;

    oldm = duplicatemsg(message);
    m = message;
    message = NULL;
    set_area(to_area);

    if (!CurArea.status)
    {
        dispose(oldm);
        dispose(m);
        set_area(fr_area);
        return;
    }
    memset(m->replies, 0, sizeof(m->replies));

    if ((m->reply && (fr_area != to_area)) || CurArea.netmail)
        release(m->reply);

    release(m->msgid);
    release(m->isto);
    clear_attributes(&m->attrib);

    CurArea.new = 1;
    m->new = 1;
    m->attrib.local = 1;
    m->attrib.sent = 0;
    m->msgnum = MsgnToUid(CurArea.messages) + 1;
    m->scanned = 0;
    m->replyto = 0;
    m->attrib.priv = CurArea.priv;

    if ((EditHeader(m) == Key_Esc) && confirm("Cancel?"))
        set_area(fr_area);
    else
    {
        MakeTemplateMsg(m, oldm, fr_area, MT_RED);
        save(m);
        set_area(fr_area);
    }
    dispose(oldm);
    dispose(m);
}

/*
   **
   ** Copies the current message
   **
 */

void copy_msg(void)
{
    msg *m;
    int fr_area = SW->area;
    int to_area;

    to_area = selectarea("Copy To Area");

    if (msgederr)
        return;

    m = message;
    message = NULL;

    set_area(to_area);
    if (!CurArea.status)
    {
        dispose(m);
        set_area(fr_area);
        return;
    }
    clear_attributes(&m->attrib);
    CurArea.new = 1;
    release(m->from.domain);
    m->from = CurArea.addr;
    if (CurArea.addr.domain != NULL)
    {
        m->from.domain = xstrdup(CurArea.addr.domain);
    }
    m->msgnum = MsgnToUid(CurArea.messages) + 1;
    m->new = 1;
    m->attrib.sent = 0;
    m->attrib.local = 1;
    m->scanned = 0;
    m->attrib.priv = CurArea.priv;

    memset(m->replies, 0, sizeof(m->replies));
    m->replyto = 0;

    writemsg(m);
    set_area(fr_area);
    dispose(m);
}

/*
   **
   ** Moves the current message
   **
 */

void move_msg(void)
{
    msg *m;
    int fr_area = SW->area;
    int t = SW->confirmations;
    int to_area;
    int status;

    to_area = selectarea("Move To Area");

    if (msgederr)
        return;

    m = message;                /* save the msg so we can write it */
    message = NULL;

    set_area(to_area);
    if (!CurArea.status)
    {
        set_area(fr_area);
        dispose(m);
        return;
    }
    clear_attributes(&m->attrib);
    CurArea.new = 1;
    release(m->from.domain);
    m->from = CurArea.addr;
    if (CurArea.addr.domain != NULL)
    {
        m->from.domain = xstrdup(CurArea.addr.domain);
    }
    m->msgnum = MsgnToUid(CurArea.messages) + 1;
    m->new = 1;
    m->attrib.sent = 0;
    m->attrib.local = 1;
    m->scanned = 0;
    m->attrib.priv = CurArea.priv;

    memset(m->replies, 0, sizeof(m->replies));
    m->replyto = 0;

    status = writemsg(m);
    dispose(m);
    set_area(fr_area);

    if (status == TRUE)
    {
        SW->confirmations = 0;  /* allows unconditional deletion of msg */
        deletemsg();
        SW->confirmations = t;  /* resets conditionality?? */
    }
}

/*
   **
   ** Allows forwarding, redirecting, moving and copying of msgs.
   **
   **
 */

void movemsg(void)
{
    int rc;

    rc = DoMenu((maxx / 2) - 8, (maxy / 2) - 1, (maxx / 2) + 8, (maxy / 2) + 2, formenu, 0, SELBOX_MOVEMSG, "");

    switch (rc)
    {
    case 0:                    /* Move */
        move_msg();
        break;
    case 1:                    /* Copy */
        copy_msg();
        break;
    case 2:                    /* Redirect */
        redirect_msg();
        break;
    case 3:                    /* Forward */
        forward_msg();
        break;
    case -1:                   /* Escape */
        return;
    }

    ShowNewArea();
}
