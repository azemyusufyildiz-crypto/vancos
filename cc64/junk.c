/* Windows API stub'lari: cc64'nin kendi host uygulamasi Linux/VancOs
   uzerinde calistigi icin gercek DLL yukleyemeyiz. -exe modunda PE
   import tablosunu uretebilmek icin bilinen DLL/API katalogunu taklit
   ediyoruz. Donen "handle" ve "proc address" degerleri yalnizca cc64
   icinde dogrulama amaclidir; uretilen .exe Windows'ta gercek DLL'e
   baglanir. */
/* released to the public domain by Paul Edwards; VancOs katkilari ekli. */

typedef unsigned char vbyte;

static int vlower(int c)
{
    if (c >= 'A' && c <= 'Z') return c + ('a' - 'A');
    return c;
}

static int veq(const char *a, const char *b)
{
    int i = 0;
    while (a[i] != 0 && b[i] != 0)
    {
        if (vlower((unsigned char)a[i]) != vlower((unsigned char)b[i])) return 0;
        ++i;
    }
    return a[i] == 0 && b[i] == 0;
}

static const char *vdlls[4] = {
    "msvcrt.dll", "gdi32.dll", "user32.dll", "kernel32.dll"
};

static const char *vprocs[4][44] = {
    { /* msvcrt */
        "printf", "fprintf", "sprintf", "puts", "putchar", "scanf",
        "malloc", "free", "realloc", "calloc", "exit", "abort",
        "memcpy", "memset", "memcmp", "strlen", "strcpy", "strcat",
        "strcmp", "strncmp", "strchr", "strrchr", "atoi", "atol",
        "atof", "rand", "srand", "qsort", "abs", "labs",
        "fopen", "fclose", "fread", "fwrite", "fputs", "fgets",
        "feof", "fseek", "ftell", "time", "clock", "system",
        "getchar", 0
    },
    { /* gdi32 */
        "GetStockObject", "SetTextColor", "SetBkColor", "SetBkMode",
        "CreateCompatibleDC", "DeleteDC", "SelectObject", "TextOutA",
        "CreateFontA", "CreateSolidBrush", "DeleteObject", "Rectangle",
        "MoveToEx", "LineTo", "Ellipse", "BitBlt", 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0
    },
    { /* user32 */
        "MessageBoxA", "GetMessageA", "TranslateMessage", "DispatchMessageA",
        "DefWindowProcA", "RegisterClassExA", "LoadCursorA",
        "PostQuitMessage", "PeekMessageA", "wsprintfA", "GetDlgItemTextA",
        "SetDlgItemTextA", "CreateWindowExA", "ShowWindow", "UpdateWindow",
        "DestroyWindow", "BeginPaint", "EndPaint", "GetClientRect",
        "FillRect", "DrawTextA", "GetSystemMetrics", "GetFocus",
        "SetFocus", "GetActiveWindow", "IsDialogMessageA", 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    },
    { /* kernel32 */
        "ExitProcess", "GetTickCount", "Sleep", "GetStdHandle",
        "WriteFile", "ReadFile", "CloseHandle", "GetLastError",
        "CreateFileA", "GetModuleFileNameA", "GetModuleHandleA",
        "QueryPerformanceCounter", "QueryPerformanceFrequency",
        "GetLocalTime", "GetSystemTime", "CreateProcessA",
        "WaitForSingleObject", "GetExitCodeProcess",
        "GetNumberOfConsoleInputEvents", "FlushConsoleInputBuffer",
        "SetConsoleMode", "SetConsoleCtrlHandler", "ReadConsoleInputA",
        "GetCommandLineA", "GetEnvironmentVariableA", "LoadLibraryA",
        "GetProcAddress", "lstrlenA", "lstrcpyA", "MultiByteToWideChar",
        "WideCharToMultiByte", "GetConsoleScreenBufferInfo",
        "SetConsoleTextAttribute", "AllocConsole", "FreeConsole",
        "GetCurrentProcessId", "GetCurrentThreadId", "GetFileTime",
        "GetFileSize", "SetFilePointer", "DeleteFileA",
        "GetCurrentDirectoryA", "SetCurrentDirectoryA", 0,
        0, 0
    }
};

void *LoadLibraryA(const char *name)
{
    int i;
    if (name == 0) return 0;
    for (i = 0; i < 4; ++i)
    {
        if (veq(name, vdlls[i])) return (void *)(unsigned long)(i + 1);
    }
    return 0;
}

void *GetProcAddress(void *handle, const char *name)
{
    unsigned long h = (unsigned long)handle;
    int i, j;
    if (h < 1 || h > 4 || name == 0) return 0;
    for (j = 0; vprocs[h - 1][j] != 0; ++j)
    {
        if (veq(name, vprocs[h - 1][j]))
        {
            return (void *)(unsigned long)(0x10000UL + h * 0x400UL +
                                           (unsigned long)j);
        };
    }
    return 0;
}

int PeekMessageA(void) { return (0); }
int MessageBoxA(void) { return (0); }
int GetFileTime(void) { return (0); }
int DefWindowProcA(void) { return (0); }
int RegisterClassExA(void) { return (0); }
int LoadCursorA(void) { return (0); }

#ifndef __STATIC__
int GetTickCount(void) { return (0); }
int QueryPerformanceFrequency(void) { return (0); }
int QueryPerformanceCounter(void) { return (0); }
int GetLocalTime(void) { return (0); }
int CreateFileA(void) { return (0); }
int GetModuleFileNameA(void) { return (0); }
int Sleep(void) { return (0); }
int ReadConsoleInputA(void) { return (0); }
int FlushConsoleInputBuffer(void) { return (0); }
int GetNumberOfConsoleInputEvents(void) { return (0); }
int CloseHandle(void) { return (0); }
int GetExitCodeProcess(void) { return (0); }
int WaitForSingleObject(void) { return (0); }
int GetLastError(void) { return (0); }
int CreateProcessA(void) { return (0); }
int SetConsoleMode(void) { return (0); }
int SetConsoleCtrlHandler(void) { return (0); }
int GetStdHandle(void) { return (0); }
#endif
