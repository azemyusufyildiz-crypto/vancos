/*********************************************************************/
/*                                                                   */
/*  This Program Written By Paul Edwards.                            */
/*  Released to the public domain.                                   */
/*                                                                   */
/*********************************************************************/
/*********************************************************************/
/*                                                                   */
/*  unixio - Unix I/O functions written in terms of standard C       */
/*  functions.                                                       */
/*                                                                   */
/*********************************************************************/

#include <stdio.h>
#include <time.h>
#include <string.h>

#ifdef fileno
#undef fileno
#endif

#include "unixio.h"

static FILE *files[FOPEN_MAX];
/*char *environ[] = { NULL };*/

int open(const char *fnm, int mode, ...)
{
    int x;
    char *modestr;

    for (x = 3; x < FOPEN_MAX; x++)
    {
        if (files[x] == NULL)
        {
            break;
        }
    }
    if (x == FOPEN_MAX)
    {
        return (-1);
    }
    /* not sure what the rules are, but we're getting
       called with 0 */
    if (mode == 0)
    /* if (mode == O_RDONLY) */
    {
        modestr = "r";
    }
    else if (mode == O_WRONLY)
    {
        modestr = "w";
    }
    else if (mode == O_RDWR)
    {
        modestr = "r+";
    }
    files[x] = fopen(fnm, modestr);
    if (files[x] == NULL)
    {
        return (-1);
    }
    return (x);
}

int read(int fno, void *buf, size_t bytes)
{
    size_t rb;

    if (fno < 3)
    {
        rb = fread(buf, 1, bytes, stdin);
    }
    else
    {
        rb = fread(buf, 1, bytes, files[fno]);
    }
    return ((int)rb);
}

int write(int fno, const void *buf, size_t bytes)
{
    size_t wb;

    if (fno == 1)
    {
        wb = fwrite(buf, 1, bytes, stdout);
    }
    else if (fno == 2)
    {
        wb = fwrite(buf, 1, bytes, stderr);
    }
    else if (fno > 2)
    {
        wb = fwrite(buf, 1, bytes, files[fno]);
    }
    return ((int)wb);
}

int close(int fno)
{
    if (fno >= 3)
    {
        fclose(files[fno]);
        files[fno] = NULL;
    }
    return (0);
}

long lseek(int fno, long offset, int whence)
{
    return (fseek(files[fno], offset, whence));
}

FILE *fdopen(int fno, const char *mode)
{
    static int doneinit = 0;

    if (!doneinit)
    {
        doneinit = 1;
        files[0] = stdin;
        files[1] = stdout;
        files[2] = stderr;
    }
    return (files[fno]);
}

char *getpwd()
{
    return "";
}

char *getcwd(char *buf, int len)
{
    if (len != 0)
    {
        *buf = '\0';
    }
    return (buf);
}

void unlink(char *f)
{
    remove(f);
    return;
}

int stat(char *f, struct stat *buf)
{
    FILE *fp;

    memset(buf, '\0', sizeof *buf);
    buf->st_mode = S_IFREG;
    fp = fopen(f, "rb");
    if (fp == NULL)
    {
        errno = ENOENT;
        return (-1);
    }
    fseek(fp, 0, SEEK_END);
    buf->st_size = ftell(fp);
    fclose(fp);
    return (0);
}

int fileno(FILE *fp)
{
    return (0);
}

int access(char *f, int n)
{
    return (1);
}

int fstat(int fh, struct stat *buf)
{
    memset(buf, '\0', sizeof *buf);
    return (0);
}

int pwait(int a, int *b, int c)
{
    return (0);
}

int putenv(const char *x)
{
    return (0);
}

char *mktemp(char *s)
{
    static long counter = 1;

    sprintf(s + strlen(s) - 6, "%06ld", counter);
    counter++;
    return (s);
}

int chdir(char *path)
{
    return (0);
}

int rmdir(char *path)
{
    return (0);
}

int mkdir(char *path, int permissions)
{
    return (0);
}

FILE *popen(const char *s, const char *t)
{
    return (NULL);
}

int pclose(FILE *f)
{
    return (0);
}

int kill(int a, int b)
{
    return (0);
}

int mkstemp(char *buf)
{
    return (open(tmpnam(buf), O_WRONLY));
}

DIR *opendir(const char *dirname)
{
    return (NULL);
}

struct dirent *readdir(DIR *dir)
{
    return (NULL);
}

int closedir(DIR *dir)
{
    return (0);
}

int execvp(const char *path, char **argv)
{
    return (0);
}

int chmod(char *x, int y)
{
    return (0);
}

int umask(int x)
{
    return (0);
}

int isatty(int x)
{
    return (0);
}

int pexecute()
{
    return (0);
}

int creat(const char *fnm, int perm)
{
    int x;
    char *modestr = "w";

    for (x = 3; x < FOPEN_MAX; x++)
    {
        if (files[x] == NULL)
        {
            break;
        }
    }
    if (x == FOPEN_MAX)
    {
        return (-1);
    }
    files[x] = fopen(fnm, modestr);
    if (files[x] == NULL)
    {
        return (-1);
    }
    return (x);
}
