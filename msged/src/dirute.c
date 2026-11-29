/*
 *  DIRUTE.C
 *
 *  Written on 30-Jul-90 by jim nutt and released to the public domain.
 */

#include <string.h>
#include <stdlib.h>
#include <errno.h>

#include "dirute.h"


#if defined(ARM)

#include <pos.h>

static DTA *mydta;

int dir_findfirst(char *filename, int attribute, struct _dta *dta)
{
    int done;

    mydta = PosGetDTA();
    if (mydta == NULL)
    {
        return -1;
    }

    done = PosFindFirst(filename, attribute);

    if (done == 0)
    {
        if (mydta->lfn[0] != '\0')
        {
            strcpy(dta->name, mydta->lfn);
        }
        else
        {
            strcpy(dta->name, mydta->file_name);
        }
        /*The msged will use the dta->size to compare with 
         the size of the MFIDO struct (at line 530 in fido.c).
         However, to keep the simple behavior of BIOS code, we don't
         support getting the file size from the DTA struct in the system,
         We will assign this variable to 200 to ensure it meets
         the condition at line 530 in fido.c.
         */
        dta->size = 200;
        return 0;
    }
    return -1;
}

int dir_findnext(struct _dta *dta)
{
    if (PosFindNext() == 0)
    {
        if (mydta->lfn[0] != '\0')
        {
            strcpy(dta->name, mydta->lfn);
        }
        else
        {
            strcpy(dta->name, mydta->file_name);
        }
        /*The msged will use the dta->size to compare with 
         the size of the MFIDO struct (at line 530 in fido.c).
         However, to keep the simple behavior of BIOS code, we don't
         support getting the file size from the DTA struct in the system,
         We will assign this variable to 200 to ensure it meets
         the condition at line 530 in fido.c.
         */
        dta->size = 200;
        return 0;
    }
    return -1;
}

#elif defined(OS216)
#include <dos.h>
#include <sys\types.h>
#define INCL_DOSPROCESS
#include <os2.h>
#include <sys\stat.h>
#include <ctype.h>
#include <string.h>
#include <io.h>
#include <fcntl.h>
#include <time.h>

union
{
    FDATE a;
    unsigned int b;
}
dc;

union
{
    FTIME a;
    unsigned int b;
}
tc;

static struct _FILEFINDBUF InfoBuf;

HDIR hDir;
USHORT cSearch;
USHORT usAttrib;

#define FILENAMELEN 255

int dir_findfirst(char *filename, int attribute, struct _dta *dta)
{
    hDir = 0x0001;
    usAttrib = attribute;
    cSearch = 1;

    if (DosFindFirst2(filename
                      ,&hDir
                      ,usAttrib
                      ,&InfoBuf
                      ,(USHORT) (sizeof(InfoBuf) * cSearch)
                      ,&cSearch
                      ,FIL_STANDARD
                      ,(ULONG) NULL) != 0)
    {
        DosFindClose(hDir);
        errno = ENOENT;
        return (-1);
    }
    else
    {
        dta->attrib = (char)InfoBuf.attrFile;
        dta->size = InfoBuf.cbFile;
        dc.a = InfoBuf.fdateLastWrite;
        tc.a = InfoBuf.ftimeLastWrite;
        dta->wr_time = tc.b;
        dta->wr_date = dc.b;
        strcpy(dta->name, InfoBuf.achName);
        errno = 0;
        return (0);
    }
}

int dir_findnext(struct _dta *dta)
{

    if ((DosFindNext(hDir
                     ,&InfoBuf
                     ,(USHORT) (FILENAMELEN + 23)
                     ,&cSearch)
        ) || (cSearch != 1))
    {
        DosFindClose(hDir);
        errno = ENOENT;
        return (-1);
    }
    else
    {
        dta->attrib = (char)InfoBuf.attrFile;
        dta->size = InfoBuf.cbFile;
        dc.a = InfoBuf.fdateLastWrite;
        tc.a = InfoBuf.ftimeLastWrite;
        dta->wr_time = tc.b;
        dta->wr_date = dc.b;
        strcpy(dta->name, InfoBuf.achName);
        errno = 0;
        return (0);
    }
}

#elif defined(OS2)
#define INCL_DOSPROCESS
#include <os2.h>

#include <string.h>
#include <errno.h>

union
{
    FDATE a;
    unsigned int b;
}
dc;

union
{
    FTIME a;
    unsigned int b;
}
tc;

static FILEFINDBUF3 InfoBuf;

HDIR hDir;
ULONG cSearch;
ULONG usAttrib;

#define FILENAMELEN 255

int dir_findfirst(char *filename, int attribute, struct _dta *dta)
{
    hDir = 0x0001;
    usAttrib = attribute;
    cSearch = 1;

    if (DosFindFirst(filename, &hDir, usAttrib, &InfoBuf, sizeof InfoBuf,
                     &cSearch, FIL_STANDARD) != 0)
    {
        DosFindClose(hDir);
        errno = DIRUTE_NONE;
        return (-1);
    }
    else
    {
        dta->attrib = (char)InfoBuf.attrFile;
        dta->size = InfoBuf.cbFile;
        dc.a = InfoBuf.fdateLastWrite;
        tc.a = InfoBuf.ftimeLastWrite;
        dta->wr_time = tc.b;
        dta->wr_date = dc.b;
        strcpy(dta->name, InfoBuf.achName);
        errno = 0;
        return (0);
    }
}

int dir_findnext(struct _dta *dta)
{

    if ((DosFindNext(hDir, &InfoBuf, (USHORT) (FILENAMELEN + 23), &cSearch)) || (cSearch != 1))
    {
        DosFindClose(hDir);
        errno = DIRUTE_NONE;
        return (-1);
    }
    else
    {
        dta->attrib = (char)InfoBuf.attrFile;
        dta->size = InfoBuf.cbFile;
        dc.a = InfoBuf.fdateLastWrite;
        tc.a = InfoBuf.ftimeLastWrite;
        dta->wr_time = tc.b;
        dta->wr_date = dc.b;
        strcpy(dta->name, InfoBuf.achName);
        errno = 0;
        return (0);
    }
}

#elif defined(__TURBOC__)

#include <dos.h>
#include <dir.h>
#include <string.h>

static struct ffblk ffblk;

int dir_findfirst(char *filename, int attribute, struct _dta *dta)
{
    int done;

    done = findfirst(filename, &ffblk, attribute);

    if (!done)
    {
        strcpy(dta->name, ffblk.ff_name);
        dta->wr_time = ffblk.ff_fdate;
        dta->wr_date = ffblk.ff_ftime;
        dta->size = ffblk.ff_fsize;
        dta->attrib = ffblk.ff_attrib;
        return 0;
    }
    return -1;
}

int dir_findnext(struct _dta *dta)
{
    if (!findnext(&ffblk))
    {
        strcpy(dta->name, ffblk.ff_name);
        dta->wr_time = ffblk.ff_fdate;
        dta->wr_date = ffblk.ff_ftime;
        dta->size = ffblk.ff_fsize;
        dta->attrib = ffblk.ff_attrib;
        return 0;
    }
    return -1;
}

#elif defined(PACIFIC)

#include "rfind1st.h"

static struct DSTRUCT dstr;

int dir_findfirst(char *filename, int attribute, struct _dta *dta)
{
    if (rfind_1st(filename, attribute, &dstr) != NULL)
    {
        strcpy(dta->name, dstr.NAME);
        dta->wr_time = dstr.DATE;
        dta->wr_date = dstr.TIME;
        dta->size = dstr.FSIZE;
        dta->attrib = dstr.ATTRIBUTE;
        return 0;
    }
    return -1;
}

int dir_findnext(struct _dta *dta)
{
    if (rfind_nxt(&dstr) != NULL)
    {
        strcpy(dta->name, dstr.NAME);
        dta->wr_time = dstr.DATE;
        dta->wr_date = dstr.TIME;
        dta->size = dstr.FSIZE;
        dta->attrib = dstr.ATTRIBUTE;
        return 0;
    }
    return -1;
}

#elif defined(SASC)
#include <dos.h>

extern int __msflag;
static struct FileInfoBlock info;
static int error;
static int oldmsf;

int dir_findfirst(char *filename, int attribute, struct _dta *dta)
{
    oldmsf = __msflag;
    __msflag = 1;
    error = dfind(&info, filename, 0);
    __msflag = oldmsf;
    if (error == 0)
    {
        strcpy(dta->name, info.fib_FileName);
        return (0);
    }
    return (-1);
}

int dir_findnext(struct _dta *dta)
{
    oldmsf = __msflag;
    __msflag = 1;
    error = dnext(&info);
    __msflag = oldmsf;
    if (error == 0)
    {
        strcpy(dta->name, info.fib_FileName);
        return (0);
    }
    return (-1);
}

#elif defined(WIN32)
#include <windows.h>

static HANDLE h;
static WIN32_FIND_DATA finddata;

int dir_findfirst(char *filename, int attribute, struct _dta *dta)
{
    h = FindFirstFile(filename, &finddata);
    if (h == INVALID_HANDLE_VALUE) return (-1);
    strcpy(dta->name, finddata.cFileName);
    dta->size = finddata.nFileSizeLow;
    return (0);
}

int dir_findnext(struct _dta *dta)
{
    BOOL retval;

    retval = FindNextFile(h, &finddata);
    if (!retval)
    {
        FindClose(h);
        return (-1);
    }
    strcpy(dta->name, finddata.cFileName);
    dta->size = finddata.nFileSizeLow;
    return (0);
}

#elif defined(UNIX)

/*
   **  support for unix goes here - use the svr3 (posix?) routines:
   **    opendir, scandir, readdir, etc.
 */

#include <unistd.h>
#include <sys/types.h>
#include <dirent.h>
#include <stdio.h>
#include "patmat.h"

static DIR *dir;
static struct dirent *de;
static char firstbit[FILENAME_MAX];
static char lastbit[FILENAME_MAX];

int dir_findfirst(char *filename, int attribute, struct _dta *dta)
{
    char *p;
    int fin = 0;

    p = strrchr(filename, '/');
    if (p == NULL)
    {
        strcpy(firstbit, ".");
        strcpy(lastbit, filename);
    }
    else
    {
        memcpy(firstbit, filename, p - filename);
        firstbit[p - filename] = '\0';
        strcpy(lastbit, p + 1);
    }
    dir = opendir(firstbit);
    if (dir == NULL)
    {
        return (-1);
    }
    while (!fin)
    {
        de = readdir(dir);
        if (de == NULL)
        {
            closedir(dir);
            return (-1);
        }
        if (patmat(de->d_name, lastbit))
        {
            fin = 1;
        }
    }
    strcpy(dta->name, de->d_name);
    dta->size = 200;
    return (0);
}

int dir_findnext(struct _dta *dta)
{
    int fin = 0;

    while (!fin)
    {
        de = readdir(dir);
        if (de == NULL)
        {
            closedir(dir);
            return (-1);
        }
        if (patmat(de->d_name, lastbit))
        {
            fin = 1;
        }
    }
    strcpy(dta->name, de->d_name);
    dta->size = 200;
    return (0);
}

#else                           /* MSC version of these routines */

#include <dos.h>

struct find_t ffblk;

int dir_findfirst(char *filename, int attribute, struct _dta *dta)
{
    int done;

    done = _dos_findfirst(filename, attribute, &ffblk);

    if (!done)
    {
        strcpy(dta->name, ffblk.name);
        dta->wr_time = ffblk.wr_date;
        dta->wr_date = ffblk.wr_time;
        dta->size = ffblk.size;
        dta->attrib = ffblk.attrib;
        return 0;
    }
    return -1;
}

int dir_findnext(struct _dta *dta)
{
    if (!_dos_findnext(&ffblk))
    {
        strcpy(dta->name, ffblk.name);
        dta->wr_time = ffblk.wr_date;
        dta->wr_date = ffblk.wr_time;
        dta->size = ffblk.size;
        dta->attrib = ffblk.attrib;
        return 0;
    }
    return -1;
}

#endif
