/*********************************************************************/
/*                                                                   */
/*  This Program Written by Paul Edwards.                            */
/*  Released to the Public Domain                                    */
/*                                                                   */
/*********************************************************************/
/*********************************************************************/
/*                                                                   */
/*  pcomm - command processor                                        */
/*                                                                   */
/*********************************************************************/

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>

#include <pos.h>

static char buf[400];

/* Komut gecmisi. Termux "cooked" modda ok tuslari Enter'a kadar
   gelmedigi icin Ctrl-P / Ctrl-N de desteklenir. */
#define HISTMAX 32
#define HISTLEN 400
static char hist[HISTMAX][HISTLEN];
static int histcount = 0;
static int histpos = 0;

static void dofill(char *p);
static void dofzap(char *p);

static void hist_add(const char *line)
{
    int slot;

    if ((line == NULL) || (*line == '\0')) return;
    if ((histcount > 0) && (strcmp(hist[histcount - 1], line) == 0))
    {
        histpos = histcount;
        return;
    }
    if (histcount < HISTMAX)
    {
        slot = histcount++;
    }
    else
    {
        slot = 0;
        /* en eski kaydi uezerine yaz: bir kaydirmalik ucuz yontem */
        for (histcount = 1; histcount < HISTMAX; histcount++)
        {
            strcpy(hist[histcount - 1], hist[histcount]);
        }
        slot = HISTMAX - 1;
    }
    strncpy(hist[slot], line, HISTLEN - 1);
    hist[slot][HISTLEN - 1] = '\0';
    histpos = histcount;
}

static void hist_recall(int delta)
{
    int p;

    if (histcount == 0) return;
    p = histpos + delta;
    if (p < 0) p = 0;
    if (p >= histcount) p = histcount - 1;
    histpos = p;
    strncpy(buf, hist[p], sizeof buf - 1);
    buf[sizeof buf - 1] = '\0';
    printf("%s\n", buf);
}

static void read_command(void)
{
    char *p;

    for (;;)
    {
        buf[0] = '\0';
        if (fgets(buf, sizeof buf, stdin) == NULL)
        {
            strcpy(buf, "exit");
            return;
        }
        p = strchr(buf, '\n');
        if (p != NULL) *p = '\0';
        p = strchr(buf, '\r');
        if (p != NULL) *p = '\0';

        if ((strcmp(buf, "\020") == 0) || (strcmp(buf, "\033[A") == 0))
        {
            hist_recall(-1);
            continue;
        }
        if ((strcmp(buf, "\016") == 0) || (strcmp(buf, "\033[B") == 0))
        {
            hist_recall(1);
            continue;
        }
        if (strcmp(buf, "!!") == 0)
        {
            if (histcount > 0)
            {
                hist_recall(-1);
                histpos++;
                return;
            }
        }
        if ((buf[0] == '!') && (buf[1] >= '0') && (buf[1] <= '9'))
        {
            int n = (int)strtol(buf + 1, NULL, 10);
            if ((n >= 1) && (n <= histcount))
            {
                strncpy(buf, hist[n - 1], sizeof buf - 1);
                buf[sizeof buf - 1] = '\0';
                printf("%s\n", buf);
                histpos = n;
                break;
            }
            printf("history: no such event\n");
            continue;
        }
        break;
    }
    hist_add(buf);
}

int main(int argc, char **argv)
{
    char *p;
    char *q;
    int ret = 0;

    if ((argc > 2) && (strcmp(argv[1], "/c") == 0))
    {
        p = PosGetCommandLine();
        q = strchr(p, ' ');
        if (q != NULL)
        {
            p = q + 1;
            q = strchr(p, ' ');
            if (q != NULL)
            {
                p = q + 1;
            }
        }
        strcpy(buf, p);
        /* should have a single copy of the below */
        /* ie split into a separate function with the other copy */
        /* but adding support of .bat files will affect that process */
        {
            POSEXEC_PARMBLOCK pb = { 0 };
            char progname[50];
            char cmdname[50];
            char fullname[FILENAME_MAX];

            strncpy(progname, buf, sizeof progname);
            progname[49] = '\0';
            p = strchr(progname, ' ');
            if (p != NULL)
            {
                *p = '\0';
            }
            strcpy(cmdname, progname);
            pb.cmdtail = (unsigned char *)buf;
            /* Dosya aramayi PosExec yapiyor (uzantisiz ad + dos/ yollari). */
            strcpy(fullname, progname);
            if (__os->XPosExec == NULL)
            {
                ret = -1;
                printf("unknown command: %s\n", cmdname);
            }
            else
            {
                ret = PosExec(fullname, &pb);
                if (ret == 0)
                {
                    ret = PosGetReturnCode();
                }
                else
                {
                    ret = -1;
                    printf("unknown command: %s\n", cmdname);
                }
            }
        }
        return (ret);
    }
    printf("welcome to pcomm\n");
    printf("type help for help\n");
    while (1)
    {
        printf("\nenter a command\n");
        read_command();
        if (strcmp(buf, "exit") == 0)
        {
            break;
        }
        else if (strcmp(buf, "help") == 0)
        {
            printf("PDOS-generic command processor\n");
            printf("\n");
            printf("  exit              leave the command processor\n");
            printf("  help              show this list\n");
            printf("  echo [text]       print text\n");
            printf("  x64 <program>     run x64 ELF via QEMU compatibility layer\n");
            printf("  x64boot           boot second (x64) kernel via QEMU\n");
            printf("  x64cc <src> [out] compile x64 ELF on ARM (cross compiler)\n");
            printf("  uefi              verify both UEFI images (AArch64 + x64)\n");
            printf("  bridge            test shared A<->B syscall ABI / frame protocol\n");
            printf("  history           show command history\n");
            printf("  !! / !n           repeat last / event n\n");
            printf("  Ctrl-P/Ctrl-N     previous/next history\n");
            printf("  cls               clear the screen\n");
            printf("  ver               show system version\n");
            printf("  type <file>       print a file\n");
            printf("  dir [pattern]     list files (* or *.*)\n");
            printf("  cd <dir>          change directory\n");
            printf("  md <dir>          make directory\n");
            printf("  rd <dir>          remove directory\n");
            printf("  del <file>        delete a file\n");
            printf("  copy <src> <dst>  copy a file\n");
            printf("  rename <a> <b>    rename a file\n");
            printf("  date / time       print current date and time\n");
            printf("  fill <file> [n]   make a zero-filled file\n");
            printf("  fzap <f> <o> <v>  write one byte at offset\n");
            printf("\n");
            printf("Any other command is loaded as a program.\n");
        }
        else if (strncmp(buf, "echo", 4) == 0
                 && (buf[4] == ' ' || buf[4] == '\0'))
        {
            printf("%s\n", (buf[4] == ' ') ? buf + 5 : "");
        }
        else if (strncmp(buf, "x64 ", 4) == 0)
        {
            char line[512];
            sprintf(line, "compat/x64run.sh %s", buf + 4);
            ret = system(line);
            if (ret != 0)
            {
                printf("x64: program calistirilamadi\n");
            }
        }
        else if (strcmp(buf, "x64boot") == 0)
        {
            ret = system("python3 compat/x64probe.py");
            if (ret != 0)
            {
                printf("x64boot: ikinci cekirdek acilamadi\n");
            }
        }
        else if (strncmp(buf, "x64cc ", 6) == 0)
        {
            char line[512];
            sprintf(line, "compat/x64cc %s", buf + 6);
            ret = system(line);
            if (ret != 0)
            {
                printf("x64cc: derleme basarisiz\n");
            }
        }
        else if (strcmp(buf, "uefi") == 0)
        {
            ret = system("compat/uefi.sh");
            if (ret != 0)
            {
                printf("uefi: goruntu dogrulanamadi\n");
            }
        }
        else if (strcmp(buf, "bridge") == 0)
        {
            ret = system("compat/ucabi.sh");
            if (ret != 0)
            {
                printf("bridge: paylasilan ABI testi basarisiz\n");
            }
        }
        else if (strcmp(buf, "history") == 0)
        {
            int i;
            for (i = 0; i < histcount; i++)
            {
                printf("%4d  %s\n", i + 1, hist[i]);
            }
        }
        else if (strcmp(buf, "cls") == 0)
        {
            printf("\033[2J\033[H");
        }
        else if (strcmp(buf, "ver") == 0)
        {
            printf("PDOS-generic UCA64 (AArch64, native ELF build)\n");
            printf("built " __DATE__ " " __TIME__ "\n");
        }
        else if (strncmp(buf, "type", 4) == 0)
        {
            p = strchr(buf, ' ');
            if (p != NULL)
            {
                FILE *fp;

                p++;
                fp = fopen(p, "r");
                if (fp != NULL)
                {
                    int c;

                    while ((c = fgetc(fp)) != EOF)
                    {
                        fputc(c, stdout);
                    }
                    fclose(fp);
                }
                else
                {
                    printf("file not found\n");
                }
            }
        }
        else if (strncmp(buf, "fill", 4) == 0)
        {
            dofill(buf + 4);
        }
        else if (strncmp(buf, "fzap", 4) == 0)
        {
            dofzap(buf + 4);
        }
        else if (strncmp(buf, "copy", 4) == 0)
        {
            p = strchr(buf, ' ');
            if (p != NULL)
            {
                FILE *fp;
                FILE *fq;

                p++;
                q = strchr(p, ' ');
                if (q == NULL)
                {
                    printf("two files needed\n");
                }
                else
                {
                    *q = '\0';
                    q++;
                    fp = fopen(p, "rb");
                    if (fp == NULL)
                    {
                        printf("failed to open input file\n");
                    }
                    else
                    {
                        fq = fopen(q, "wb");
                        if (fq == NULL)
                        {
                            printf("failed to open output file\n");
                        }
                        else
                        {
                            int c;

                            while ((c = fgetc(fp)) != EOF)
                            {
                                fputc(c, fq);
                            }
                            fclose(fq);
                        }
                        fclose(fp);
                    }
                }
            }
        }
#if HAVE_DIR
        else if (strncmp(buf, "dir", 3) == 0)
        {
            DTA *dta;
            int ret;

            dta = PosGetDTA();
            if (dta == NULL)
            {
                printf("dir unavailable\n");
                continue;
            }
            p = strchr(buf, ' ');
            if (p != NULL)
            {
                ret = PosFindFirst(p + 1, 0x10);
            }
            else
            {
                /**
                 * Default value is '*' to list all file and folder,
                 * list all files only, please use '*.*'
                 */
                ret = PosFindFirst("*", 0x10);
            }
            while (ret == 0)
            {
                if (dta->lfn[0] != '\0')
                {
                    printf("%s\n", dta->lfn);
                }
                else
                {
                    printf("%s\n", dta->file_name);
                }
                ret = PosFindNext();
            }
        }
#endif
        else if ((strncmp(buf, "date", 4) == 0)
                 || (strncmp(buf, "time", 4) == 0))
        {
            time_t timer;

            time(&timer);
            printf("%s", ctime(&timer));
        }
        else if (strncmp(buf, "cd", 2) == 0)
        {
            p = strchr(buf, ' ');
            if (p != NULL)
            {
                PosChangeDir(p + 1);
            }
        }
        else if (strncmp(buf, "md", 2) == 0)
        {
            p = strchr(buf, ' ');
            if (p != NULL)
            {
                PosMakeDir(p + 1);
            }
        }
        else if (strncmp(buf, "rd", 2) == 0)
        {
            p = strchr(buf, ' ');
            if (p != NULL)
            {
                PosRemoveDir(p + 1);
            }
        }
        else if (strncmp(buf, "del", 3) == 0)
        {
            int ret = 0;
            p = strchr(buf, ' ');
            if (p != NULL)
            {
                ret = remove(p + 1);
                if (ret != 0)
                {
                    printf("%s: file not found\n", p + 1);
                }
            }
        }
        else if (strncmp(buf, "rename", 6) == 0)
        {
            int ret = 0;
            p = strchr(buf, ' ');
            if (p != NULL)
            {
                p++;
                q = strchr(p, ' ');
                if (q == NULL)
                {
                    printf("two files needed\n");
                }
                else
                {
                    *q = '\0';
                    q++;
                    ret = rename(p, q);
                    if (ret != 0)
                    {
                        printf("%s: file not found\n", p);
                    }
                }
            }
        }
        else
        {
            POSEXEC_PARMBLOCK pb = { 0 };
            char progname[50];
            char cmdname[50];
            char fullname[FILENAME_MAX] = "";

            strncpy(progname, buf, sizeof progname);
            progname[49] = '\0';
            p = strchr(progname, ' ');
            if (p != NULL)
            {
                *p = '\0';
            }
            strcpy(cmdname, progname);
            pb.cmdtail = (unsigned char *)buf;
            /* Uzantisiz adi oldugu gibi gecir; PosExec ./dos, ../dos, ../ arar. */
            strcpy(fullname, progname);
            if (__os->XPosExec == NULL)
            {
                printf("unknown command: %s\n", cmdname);
            }
            else
            {
                ret = PosExec(fullname, &pb);
                if (ret != 0)
                {
                    printf("unknown command: %s\n", cmdname);
                }
            }
        }
    }
    return (ret);
}

static void dofill(char *p)
{
    FILE *fq;
    char *q;
    unsigned long max = 0;
    int infinite = 0;

    if (*p == '\0')
    {
        printf("enter filename and number of bytes to generate\n");
        printf("leave number of bytes blank or zero for infinity\n");
        return;
    }
    p++;
    q = strchr(p, ' ');
    if (q != NULL)
    {
        *q++ = '\0';
        max = strtoul(q, NULL, 0);
    }
    if (max == 0) infinite = 1;
    fq = fopen(p, "wb");
    if (fq == NULL)
    {
        printf("failed to open %s for output\n", p);
        return;
    }
    while ((max > 0) || infinite)
    {
        putc(0x00, fq);
        if (ferror(fq))
        {
            printf("write error\n");
            break;
        }
        max--;
    }
    fclose(fq);
    return;
}

static void dofzap(char *p)
{
    FILE *fu;
    long offs;
    int ok = 0;
    int val;
    char *fnm;

    if (*p != '\0')
    {
        p++;
        fnm = p;
        p = strchr(p, ' ');
        if (p != NULL)
        {
            *p = '\0';
            p++;
            offs = strtol(p, NULL, 0);
            p = strchr(p, ' ');
            if (p != NULL)
            {
                p++;
                val = (int)strtol(p, NULL, 0);
                ok = 1;
            }
        }
    }
    if (!ok)
    {
        printf("usage: fzap <fnm> <offs> <val>\n");
        return;
    }
    fu = fopen(fnm, "r+b");
    if (fu == NULL)
    {
        printf("unable to open file %s\n", fnm);
        return;
    }
    fseek(fu, offs, SEEK_SET);
    fputc(val, fu);
    fclose(fu);
    return;
}
