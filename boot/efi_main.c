/*
 * boot/efi_main.c -- UEFI uygulamasi + ELF64 yukleyici (A ve B ortak).
 *
 * Harici header kullanilmaz; UEFI 2.x tablo/protokol ofsetleri elle
 * tanimlanir ve derleme aninda dogrulanir. Hedef:
 *   aarch64 / x86_64-unknown-windows-msvc (ikisi de Win64 arama kurali).
 *
 * Akis: ConOut -> SimpleFileSystem -> UCA_BOOT_FILE (uzantisiz ET_EXEC) ->
 *       AllocatePool + PT_LOAD kopyasi -> ExitBootServices -> entry'a dalis.
 * A: \bios (EM_AARCH64), B: \kernel (EM_X86_64).
 */

#include "elf64.h"

/* x64 gerçek çekirdeği -fno-pie ET_EXEC ve 1 MB'daki fiziksel adresine
   bağlıdır; UEFI havuzuna rastgele taşınamaz. A payload'u (-fPIE) ise
   UCA_BOOT_FIXED_VADDR tanımlı değil ve eski havuz yolunu kullanır. */
#ifndef UCA_BOOT_FIXED_VADDR
#define UCA_BOOT_FIXED_VADDR 0
#endif

/* ESP'den yüklenecek uzantısız ELF adı. x64 sürümü bunu \kernel yapar. */
#ifndef UCA_BOOT_FILE
#define UCA_BOOT_FILE u"\\bios"
#endif

typedef unsigned char      UINT8;
typedef unsigned short     UINT16;
typedef unsigned int       UINT32;
typedef unsigned long long UINT64;
typedef unsigned long long UINTN;
typedef long long          INTN;
typedef void              *EFI_HANDLE;

typedef UINTN EFI_STATUS;
#define EFIAPI __attribute__((ms_abi))

/* UEFI Status degerlerinin bit 63'i hata bitidir. EDK2 EFI_ERROR(n)
   tam olarak bu sekilde tanimlar; eksik high bit butun kontrolleri bozar. */
#define EFI_ERRBIT             ((EFI_STATUS)0x8000000000000000ULL)
#define EFI_SUCCESS            ((EFI_STATUS)0)
#define EFI_LOAD_ERROR         (EFI_ERRBIT | (EFI_STATUS)1)
#define EFI_INVALID_PARAMETER  (EFI_ERRBIT | (EFI_STATUS)2)
#define EFI_UNSUPPORTED        (EFI_ERRBIT | (EFI_STATUS)3)
#define EFI_BUFFER_TOO_SMALL   (EFI_ERRBIT | (EFI_STATUS)5)
#define EFI_NOT_FOUND          (EFI_ERRBIT | (EFI_STATUS)14)

#define EFI_FILE_MODE_READ   0x0000000000000001ULL

typedef struct {
    UINT32 Data1;
    UINT16 Data2;
    UINT16 Data3;
    UINT8  Data4[8];
} EFI_GUID;

/* EDK2 MdePkg/Include/Protocol/SimpleFileSystem.h:
   EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID = 964e5b22-6459-11d2-8e39-00a0c969723b.
   onceki yanlis GUID (0964e5b2-...) OVMF'de hici bir handle'da bulunmuyordu. */
static const EFI_GUID fs_guid = {
    0x964e5b22U, 0x6459, 0x11d2,
    {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}
};
static const EFI_GUID fileinfo_guid = {
    0x09576e92U, 0x6d3f, 0x11d2,
    {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}
};

/* freestanding: clang'in uretebilecegi memcpy/memset cagirilarini yerel
   tanimlariz (/nodefaultlib ile dis sembol yok). */
void *memcpy(void *dst, const void *src, unsigned long n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    unsigned long i;
    for (i = 0; i < n; i++) { d[i] = s[i]; }
    return dst;
}

void *memset(void *dst, int c, unsigned long n)
{
    unsigned char *d = (unsigned char *)dst;
    unsigned long i;
    for (i = 0; i < n; i++) { d[i] = (unsigned char)c; }
    return dst;
}

/* --- UEFI tablari ------------------------------------------------------- */

typedef struct {
    UINT64 Signature;
    UINT32 Revision;
    UINT32 HeaderSize;
    UINT32 CRC32;
    UINT32 Reserved;
} EFI_TABLE_HEADER;

typedef struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL;
typedef struct _EFI_FILE_PROTOCOL EFI_FILE_PROTOCOL;

typedef EFI_STATUS (EFIAPI *EFI_TEXT_STRING)(
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This, UINT16 *String);

struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL {
    void            *Reset;
    EFI_TEXT_STRING  OutputString;
    void            *TestString;
    void            *QueryMode;
    void            *SetMode;
    void            *SetAttribute;
    void            *ClearScreen;
    void            *SetCursorPosition;
    void            *EnableCursor;
    void            *Mode;
};

typedef struct {
    EFI_TABLE_HEADER                 Hdr;
    UINT16                          *FirmwareVendor;
    UINT32                           FirmwareRevision;
    EFI_HANDLE                       ConsoleInHandle;
    void                            *ConIn;
    EFI_HANDLE                       ConsoleOutHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *ConOut;
    EFI_HANDLE                       StdErrHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *StdErr;
    void                            *RuntimeServices;
    void                            *BootServices;
    UINTN                            NumberOfTables;
    void                            *ConfigurationTable;
} EFI_SYSTEM_TABLE;

typedef struct {
    EFI_TABLE_HEADER Hdr;                                        /* 0x00 */
    void            *RaiseTPL;                                   /* 0x18 */
    void            *RestoreTPL;                                 /* 0x20 */
    void            *AllocatePages;                              /* 0x28 */
    void            *FreePages;                                  /* 0x30 */
    EFI_STATUS (EFIAPI *GetMemoryMap)(UINTN *, void *, UINTN *,
                                      UINTN *, UINTN *);          /* 0x38 */
    EFI_STATUS (EFIAPI *AllocatePool)(UINT32, UINTN, void **);    /* 0x40 */
    EFI_STATUS (EFIAPI *FreePool)(void *);                       /* 0x48 */
    void            *CreateEvent;                                /* 0x50 */
    void            *SetTimer;                                   /* 0x58 */
    void            *WaitForEvent;                               /* 0x60 */
    void            *SignalEvent;                                /* 0x68 */
    void            *CloseEvent;                                 /* 0x70 */
    void            *CheckEvent;                                 /* 0x78 */
    void            *InstallProtocolInterface;                   /* 0x80 */
    void            *ReinstallProtocolInterface;                 /* 0x88 */
    void            *UninstallProtocolInterface;                 /* 0x90 */
    EFI_STATUS (EFIAPI *HandleProtocol)(EFI_HANDLE, EFI_GUID *,
                                        void **);                /* 0x98 */
    void            *Reserved;                                   /* 0xA0 */
    void            *RegisterProtocolNotify;                     /* 0xA8 */
    EFI_STATUS (EFIAPI *LocateHandle)(UINTN, EFI_GUID *, void *,
                                      UINTN *, EFI_HANDLE *);     /* 0xB0 */
    void            *LocateDevicePath;                           /* 0xB8 */
    void            *InstallConfigurationTable;                  /* 0xC0 */
    void            *LoadImage;                                  /* 0xC8 */
    void            *StartImage;                                 /* 0xD0 */
    void            *Exit;                                       /* 0xD8 */
    void            *UnloadImage;                                /* 0xE0 */
    EFI_STATUS (EFIAPI *ExitBootServices)(EFI_HANDLE, UINTN);     /* 0xE8 */
} EFI_BOOT_SERVICES;

struct _EFI_FILE_PROTOCOL {
    UINT64 Revision;                                             /* 0x00 */
    EFI_STATUS (EFIAPI *Open)(EFI_FILE_PROTOCOL *, EFI_FILE_PROTOCOL **,
                              UINT16 *, UINT64, UINT64);           /* 0x08 */
    EFI_STATUS (EFIAPI *Close)(EFI_FILE_PROTOCOL *);              /* 0x10 */
    EFI_STATUS (EFIAPI *Delete)(EFI_FILE_PROTOCOL *);             /* 0x18 */
    EFI_STATUS (EFIAPI *Read)(EFI_FILE_PROTOCOL *, UINTN *,
                              void *);                            /* 0x20 */
    EFI_STATUS (EFIAPI *Write)(EFI_FILE_PROTOCOL *, UINTN *,
                               void *);                           /* 0x28 */
    EFI_STATUS (EFIAPI *GetPosition)(EFI_FILE_PROTOCOL *,
                                     UINT64 *);                   /* 0x30 */
    EFI_STATUS (EFIAPI *SetPosition)(EFI_FILE_PROTOCOL *,
                                     UINT64);                     /* 0x38 */
    EFI_STATUS (EFIAPI *GetInfo)(EFI_FILE_PROTOCOL *, EFI_GUID *,
                                 UINTN *, void *);                /* 0x40 */
    EFI_STATUS (EFIAPI *SetInfo)(EFI_FILE_PROTOCOL *, EFI_GUID *,
                                 UINTN *, void *);                /* 0x48 */
    EFI_STATUS (EFIAPI *Flush)(EFI_FILE_PROTOCOL *);              /* 0x50 */
};

typedef struct {
    UINT64 Revision;                                             /* 0x00 */
    EFI_STATUS (EFIAPI *OpenVolume)(void *, EFI_FILE_PROTOCOL **); /* 0x08 */
} EFI_SIMPLE_FILE_SYSTEM_PROTOCOL;

typedef struct {
    UINTN  Size;                                                 /* 0x00 */
    UINT64 FileSize;                                             /* 0x08 */
    UINT64 PhysicalSize;                                         /* 0x10 */
    UINT32 Attributes;                                           /* 0x18 */
    /* geri kalan alanlar kullanilmiyor */
} EFI_FILE_INFO;

_Static_assert(sizeof(UINTN) == 8, "UINTN 64 bit olmali");
_Static_assert(__builtin_offsetof(EFI_TABLE_HEADER, CRC32) == 0x10,
               "EFI_TABLE_HEADER duzeni");
_Static_assert(__builtin_offsetof(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL,
                                  OutputString) == 0x08, "ConOut duzeni");
_Static_assert(__builtin_offsetof(EFI_SYSTEM_TABLE, ConOut) == 0x40,
               "ConOut offseti");
_Static_assert(__builtin_offsetof(EFI_SYSTEM_TABLE, BootServices) == 0x60,
               "BootServices offseti");
_Static_assert(__builtin_offsetof(EFI_BOOT_SERVICES, AllocatePool) == 0x40,
               "AllocatePool offseti");
_Static_assert(__builtin_offsetof(EFI_BOOT_SERVICES, FreePool) == 0x48,
               "FreePool offseti");
_Static_assert(__builtin_offsetof(EFI_BOOT_SERVICES, HandleProtocol) == 0x98,
               "HandleProtocol offseti");
_Static_assert(__builtin_offsetof(EFI_BOOT_SERVICES, LocateHandle) == 0xB0,
               "LocateHandle offseti");
_Static_assert(__builtin_offsetof(EFI_BOOT_SERVICES, ExitBootServices) == 0xE8,
               "ExitBootServices offseti");
_Static_assert(__builtin_offsetof(EFI_FILE_PROTOCOL, Read) == 0x20,
               "EFI_FILE_PROTOCOL.Read offseti");
_Static_assert(__builtin_offsetof(EFI_FILE_PROTOCOL, GetInfo) == 0x40,
               "EFI_FILE_PROTOCOL.GetInfo offseti");
_Static_assert(sizeof(EFI_GUID) == 16, "EFI_GUID 16 bayt olmali");

#if UCA_BOOT_FIXED_VADDR != 0
/* x64 çekirdeği UEFI GOP'dan gelen gerçek framebuffer'ı kullanır.Arm64
   payload'u bu yolu hiç derlemez. */
#define UCA_FB_MAGIC 0x55434246U      /* 'UCBF' */

struct uca_fbinfo
{
    UINT32 magic;
    UINT32 version;
    UINT64 base;
    UINT64 size;
    UINT32 pitch;
    UINT32 width;
    UINT32 height;
    UINT32 bpp;
    UINT32 format;
    UINT32 reserved;
};

static struct uca_fbinfo uca_fbinfo;

static void say(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *con, UINT16 *s);

/* EDK2 MdePkg/Include/Protocol/GraphicsOutput.h:
   EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID = 9042a9de-23dc-4a38-96fb-7aded080516a. */
static const EFI_GUID gop_guid = {
    0x9042a9deU, 0x23dc, 0x4a38,
    {0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a}
};

typedef struct {
    UINT32 Version;
    UINT32 HorizontalResolution;
    UINT32 VerticalResolution;
    UINT32 PixelFormat;
    UINT32 PixelInformation;
    UINT32 PixelsPerScanLine;
} EFI_GRAPHICS_OUTPUT_MODE_INFORMATION;

typedef struct {
    UINTN MaxMode;
    UINTN Mode;
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info;
    UINTN SizeOfInfo;
    UINT64 FrameBufferBase;
    UINT64 FrameBufferSize;
} EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE;

typedef struct {
    EFI_STATUS (EFIAPI *QueryMode)(void *, UINTN, UINTN *,
                                   EFI_GRAPHICS_OUTPUT_MODE_INFORMATION **);
    EFI_STATUS (EFIAPI *SetMode)(void *, UINTN);
    void *Blt;
    EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE *Mode;
} EFI_GRAPHICS_OUTPUT_PROTOCOL;

_Static_assert(__builtin_offsetof(EFI_GRAPHICS_OUTPUT_PROTOCOL, SetMode) == 8,
               "GOP SetMode ofseti");
_Static_assert(__builtin_offsetof(EFI_GRAPHICS_OUTPUT_PROTOCOL, Mode) == 24,
               "GOP Mode ofseti");
_Static_assert(__builtin_offsetof(EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE,
                                  FrameBufferBase) == 32,
               "GOP FrameBufferBase ofseti");

static void uca_gop_setup(EFI_BOOT_SERVICES *bs,
                          EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *con)
{
    EFI_HANDLE *handles = 0;
    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = 0;
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *info = 0;
    UINTN count = 0, i, sz = 0, want = 0;

    uca_fbinfo.magic = 0;
    if (bs->LocateHandle(2 /* ByProtocol */, (EFI_GUID *)&gop_guid, 0,
                         &count, 0) != EFI_BUFFER_TOO_SMALL || count == 0)
    {
        say(con, (UINT16 *)u"GOP: handle yok\r\n");
        return;
    }
    if (bs->AllocatePool(1U, count, (void **)&handles) != EFI_SUCCESS)
    {
        say(con, (UINT16 *)u"GOP: pool hatasi\r\n");
        return;
    }
    if (bs->LocateHandle(2, (EFI_GUID *)&gop_guid, 0, &count, handles) !=
            EFI_SUCCESS || bs->HandleProtocol(handles[0],
                (EFI_GUID *)&gop_guid, (void **)&gop) != EFI_SUCCESS ||
        gop == 0 || gop->Mode == 0)
    {
        say(con, (UINT16 *)u"GOP: protokol hatasi\r\n");
        bs->FreePool(handles);
        return;
    }
    bs->FreePool(handles);

    for (i = 0; i < gop->Mode->MaxMode; i++)
    {
        if (gop->QueryMode(gop, i, &sz, &info) != EFI_SUCCESS || info == 0)
        {
            continue;
        }
        if (info->HorizontalResolution == 1024U &&
            info->VerticalResolution == 768U)
        {
            want = i;
            break;
        }
        if (info->HorizontalResolution == 800U &&
            info->VerticalResolution == 600U && want == 0)
        {
            want = i;
        }
    }
    if (gop->SetMode(gop, want) != EFI_SUCCESS)
    {
        say(con, (UINT16 *)u"GOP: SetMode hatasi\r\n");
        return;
    }
    sz = 0;
    info = 0;
    if (gop->QueryMode(gop, want, &sz, &info) != EFI_SUCCESS || info == 0 ||
        gop->Mode->FrameBufferBase == 0 || gop->Mode->FrameBufferSize == 0)
    {
        return;
    }
    uca_fbinfo.magic = UCA_FB_MAGIC;
    uca_fbinfo.version = 1;
    uca_fbinfo.base = gop->Mode->FrameBufferBase;
    uca_fbinfo.size = gop->Mode->FrameBufferSize;
    /* Bazı OVMF/QEMU kombinasyonları PixelsPerScanLine=0 döndürüyor;
       32-bpp modda satır aralığı genişlik * 4'tür. */
    uca_fbinfo.pitch = (info->PixelsPerScanLine != 0U
                        ? info->PixelsPerScanLine : info->HorizontalResolution)
                       * 4U;
    uca_fbinfo.width = info->HorizontalResolution;
    uca_fbinfo.height = info->VerticalResolution;
    uca_fbinfo.bpp = 32;
    uca_fbinfo.format = info->PixelFormat;
}
#endif

extern void EFIAPI uefi_jump_to_elf(void *entry, void *base, void *fb);

/* --- yardimcilar -------------------------------------------------------- */

static EFI_BOOT_SERVICES *g_bs;

static void *boot_alloc(unsigned long size, unsigned long align)
{
    void *p = 0;
    (void)align;
    if (g_bs == 0 || g_bs->AllocatePool == 0)
    {
        return 0;
    }
    return (g_bs->AllocatePool(1U, (UINTN)size, &p) == EFI_SUCCESS) ? p : 0;
}

static void boot_free(void *p)
{
    if (p != 0 && g_bs != 0 && g_bs->FreePool != 0)
    {
        (void)g_bs->FreePool(p);
    }
}

static void say(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *con, UINT16 *s)
{
    if (con != 0 && con->OutputString != 0)
    {
        (void)con->OutputString(con, s);
    }
}

struct file_ctx
{
    EFI_FILE_PROTOCOL *file;
};

static int file_read_at(void *ctx, unsigned long long off, void *buf,
                        unsigned long len)
{
    struct file_ctx *f = (struct file_ctx *)ctx;
    UINTN n = (UINTN)len;

    if (f->file->SetPosition(f->file, off) != EFI_SUCCESS)
    {
        return -1;
    }
    if (f->file->Read(f->file, &n, buf) != EFI_SUCCESS || n != (UINTN)len)
    {
        return -1;
    }
    return 0;
}

/* --- giris noktasi ------------------------------------------------------ */

EFI_STATUS EFIAPI efi_main(EFI_HANDLE image_handle, EFI_SYSTEM_TABLE *st)
{
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *con;
    EFI_BOOT_SERVICES *bs;
    EFI_HANDLE *handles = 0;
    EFI_FILE_PROTOCOL *root = 0, *file = 0;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs = 0;
    EFI_FILE_INFO *info = 0;
    struct file_ctx ctx;
    struct uca_elf_io io;
    struct uca_elf_image img;
    unsigned char *filedata = 0;
    UINTN count = 0, i, mapsz = 0, keysz = 0;
    UINTN mapkey = 0, desc = 0, ver = 0;
    EFI_STATUS rc;

    if (st == 0)
    {
        return EFI_INVALID_PARAMETER;
    }
    con = st->ConOut;
    say(con, (UINT16 *)u"VancOs UEFI ELF loader: start\r\n");

    bs = (EFI_BOOT_SERVICES *)st->BootServices;
#if UCA_BOOT_FIXED_VADDR != 0
    uca_gop_setup(bs, con);
    say(con, uca_fbinfo.magic == UCA_FB_MAGIC
            ? (UINT16 *)u"VancOs: GOP framebuffer hazir\r\n"
            : (UINT16 *)u"VancOs: GOP framebuffer yok\r\n");
#endif
    if (bs == 0 || bs->AllocatePool == 0 || bs->FreePool == 0 ||
        bs->LocateHandle == 0 || bs->HandleProtocol == 0 ||
        bs->GetMemoryMap == 0 || bs->ExitBootServices == 0)
    {
        say(con, (UINT16 *)u"VancOs: gerekli BootServices yok\r\n");
        return EFI_UNSUPPORTED;
    }

    /* ESP'yi bul: tum handle'lar arasinda SimpleFileSystemProtokol ara. */
    rc = bs->LocateHandle(0, 0, 0, &count, 0);
    if (rc != EFI_BUFFER_TOO_SMALL || count == 0)
    {
        say(con, (UINT16 *)u"VancOs: filesystem handle listesi alinamadi\r\n");
        return EFI_NOT_FOUND;
    }
    rc = bs->AllocatePool(1U /* EfiLoaderData */, count, (void **)&handles);
    if (rc != EFI_SUCCESS)
    {
        return EFI_LOAD_ERROR;
    }
    rc = bs->LocateHandle(0, 0, 0, &count, handles);
    if (rc != EFI_SUCCESS)
    {
        bs->FreePool(handles);
        return EFI_NOT_FOUND;
    }
    for (i = 0; i < count / sizeof(EFI_HANDLE); i++)
    {
        rc = bs->HandleProtocol(handles[i], (EFI_GUID *)&fs_guid,
                                (void **)&fs);
        if (rc == EFI_SUCCESS && fs != 0)
        {
            break;
        }
        fs = 0;
    }
    bs->FreePool(handles);
    if (fs == 0 || fs->OpenVolume == 0)
    {
        say(con, (UINT16 *)u"VancOs: SimpleFileSystem bulunamadi\r\n");
        return EFI_NOT_FOUND;
    }

    if (fs->OpenVolume(fs, &root) != EFI_SUCCESS || root == 0 ||
        root->Open == 0)
    {
        say(con, (UINT16 *)u"VancOs: ESP root acilamadi\r\n");
        return EFI_NOT_FOUND;
    }
    if (root->Open(root, &file, (UINT16 *)UCA_BOOT_FILE, EFI_FILE_MODE_READ,
                   0) != EFI_SUCCESS || file == 0)
    {
        say(con, (UINT16 *)u"VancOs: ELF dosyasi bulunamadi\r\n");
        return EFI_NOT_FOUND;
    }

    /* Dosya boyutunu FileInfo ile ogren. */
    rc = file->GetInfo(file, (EFI_GUID *)&fileinfo_guid, &keysz, 0);
    if (rc != EFI_BUFFER_TOO_SMALL || keysz == 0)
    {
        file->Close(file);
        return EFI_LOAD_ERROR;
    }
    rc = bs->AllocatePool(1U, keysz, (void **)&info);
    if (rc != EFI_SUCCESS)
    {
        file->Close(file);
        return EFI_LOAD_ERROR;
    }
    if (file->GetInfo(file, (EFI_GUID *)&fileinfo_guid, &keysz, info) !=
        EFI_SUCCESS || info->FileSize == 0 || info->FileSize > 0x4000000ULL)
    {
        bs->FreePool(info);
        file->Close(file);
        return EFI_LOAD_ERROR;
    }
    keysz = (UINTN)info->FileSize;
    bs->FreePool(info);

    rc = bs->AllocatePool(1U, keysz, (void **)&filedata);
    if (rc != EFI_SUCCESS)
    {
        file->Close(file);
        return EFI_LOAD_ERROR;
    }
    ctx.file = file;
    if (file->SetPosition == 0 ||
        file->SetPosition(file, 0) != EFI_SUCCESS)
    {
        bs->FreePool(filedata);
        file->Close(file);
        return EFI_LOAD_ERROR;
    }

    /* elf64.c yalnizca io.alloc/io.free kullanir; bunlar g_bs üzerinden
       BootServices AllocatePool/FreePool'a gider. */
    g_bs = bs;
    io.read_at = file_read_at;
    io.ctx = &ctx;
    io.alloc = boot_alloc;
    io.free = boot_free;

#if UCA_BOOT_FIXED_VADDR != 0
    rc = (EFI_STATUS)uca_elf64_load_fixed(
        &io, &img, (void *)(unsigned long long)UCA_BOOT_FIXED_VADDR);
#else
    rc = (EFI_STATUS)uca_elf64_load(&io, &img);
#endif
    if (rc != 0)
    {
        say(con, (UINT16 *)u"VancOs: ELF64 yuklenemedi\r\n");
        boot_free(filedata);
        file->Close(file);
        return EFI_LOAD_ERROR;
    }
    say(con, (UINT16 *)u"VancOs: ELF64 yuklendi, ExitBootServices\r\n");

    file->Close(file);
    boot_free(filedata);

    /* ExitBootServices can fail if map key changed; retry with fresh map. */
    {
        int tries;
        for(tries = 0; tries < 5; tries++) {
            mapsz = 0; mapkey = 0; desc = 0; ver = 0;
            rc = bs->GetMemoryMap(&mapsz, 0, &mapkey, &desc, &ver);
            if (rc != EFI_BUFFER_TOO_SMALL || mapsz == 0) return EFI_LOAD_ERROR;
            mapsz += 4096 * 2;
            if (bs->AllocatePool(1U, mapsz, (void **)&filedata) != EFI_SUCCESS) return EFI_LOAD_ERROR;
            rc = bs->GetMemoryMap(&mapsz, filedata, &mapkey, &desc, &ver);
            if (rc != EFI_SUCCESS) { bs->FreePool(filedata); return EFI_LOAD_ERROR; }
            rc = bs->ExitBootServices(image_handle, mapkey);
            if (rc == EFI_SUCCESS) { filedata = 0; break; }
            bs->FreePool(filedata); filedata = 0;
        }
        if (tries >= 5) return EFI_LOAD_ERROR;
    }

#if UCA_BOOT_FIXED_VADDR != 0
    uefi_jump_to_elf(img.entry, img.base, &uca_fbinfo);
#else
    uefi_jump_to_elf(img.entry, img.base, 0);
#endif
    say(con, (UINT16 *)u"VancOs: ELF geri dondu (beklenmedik)\r\n");
    return EFI_LOAD_ERROR;
}
