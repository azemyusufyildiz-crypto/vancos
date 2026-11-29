/*
 * boot/efi_main.c -- AArch64 UEFI uygulama iskeleti.
 *
 * Harici header (gnu-efi vb.) kullanilmaz. UEFI 2.x tablolarinin yalnizca
 * gereken alanlari, UEFI ABI duzeni birebir korunarak elle tanimlanmistir.
 * Hedef: aarch64-unknown-windows-msvc
 *        (UEFI AArch64, Windows ARM64 / Win64 arama kuralini kullanir).
 *
 * Su an: UEFI konsoluna bir satir yazar ve EFI_SUCCESS dondurur.
 * Gelecek: BootServices->LoadImage()/StartImage() ile extensionless ELF64
 *          AArch64 "bios" imajini yuklemek (bkz. README.md).
 */

typedef unsigned char      UINT8;
typedef unsigned short     UINT16;
typedef unsigned int       UINT32;
typedef unsigned long long UINT64;
typedef unsigned long long UINTN;   /* Windows LLP64'te pointer 64 bit */
typedef long long          INTN;
typedef void              *EFI_HANDLE;

typedef UINTN EFI_STATUS;

/* UEFI AArch64 = Microsoft arama kurali. Hedef zaten bu kurali varsayar;
   acikca yazmak function pointer'larin da ayni kurali kullanmasini saglar. */
#define EFIAPI __attribute__((ms_abi))

#define EFI_SUCCESS             ((EFI_STATUS)0)
#define EFI_INVALID_PARAMETER   ((EFI_STATUS)2)

typedef struct {
    UINT64 Signature;   /* 0x00 */
    UINT32 Revision;    /* 0x08 */
    UINT32 HeaderSize;  /* 0x0C */
    UINT32 CRC32;       /* 0x10 */
    UINT32 Reserved;    /* 0x14 */
} EFI_TABLE_HEADER;     /* 24 bayt */

typedef struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL;

typedef EFI_STATUS (EFIAPI *EFI_TEXT_STRING)(
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This,
    UINT16                         *String);

/* EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL: OutputStringOffset = 0x08 olmali. */
struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL {
    void            *Reset;              /* 0x00 */
    EFI_TEXT_STRING  OutputString;       /* 0x08 */
    void            *TestString;         /* 0x10 */
    void            *QueryMode;          /* 0x18 */
    void            *SetMode;            /* 0x20 */
    void            *SetAttribute;       /* 0x28 */
    void            *ClearScreen;        /* 0x30 */
    void            *SetCursorPosition;  /* 0x38 */
    void            *EnableCursor;       /* 0x40 */
    void            *Mode;               /* 0x48 */
};

/* EFI_SYSTEM_TABLE: ConOut offseti 64-bit ABI'de 0x40'tir (0x24'te 4 bayt
   dogal hizalama boslugu vardir). */
typedef struct {
    EFI_TABLE_HEADER                 Hdr;                /* 0x00 */
    UINT16                          *FirmwareVendor;     /* 0x18 */
    UINT32                           FirmwareRevision;   /* 0x20 */
    /* 0x24: 4 bayt hizalama boslugu (derleyici ekler) */
    EFI_HANDLE                       ConsoleInHandle;    /* 0x28 */
    void                            *ConIn;              /* 0x30 */
    EFI_HANDLE                       ConsoleOutHandle;   /* 0x38 */
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *ConOut;             /* 0x40 */
    EFI_HANDLE                       StdErrHandle;       /* 0x48 */
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *StdErr;             /* 0x50 */
    void                            *RuntimeServices;    /* 0x58 */
    void                            *BootServices;       /* 0x60 */
    UINTN                            NumberOfTables;     /* 0x68 */
    void                            *ConfigurationTable; /* 0x70 */
} EFI_SYSTEM_TABLE;

/* ABI yanlisligini derleme aninda yakala. */
_Static_assert(sizeof(UINTN) == 8, "UINTN 64 bit olmali");
_Static_assert(sizeof(EFI_TABLE_HEADER) == 24, "EFI_TABLE_HEADER 24 bayt olmali");
_Static_assert(__builtin_offsetof(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL, OutputString) == 0x08,
               "OutputString offseti 0x08 olmali");
_Static_assert(__builtin_offsetof(EFI_SYSTEM_TABLE, ConOut) == 0x40,
               "ConOut offseti 0x40 olmali");
_Static_assert(__builtin_offsetof(EFI_SYSTEM_TABLE, BootServices) == 0x60,
               "BootServices offseti 0x60 olmali");

/*
 * UEFI giris noktasi: EFI_STATUS efi_main(EFI_HANDLE, EFI_SYSTEM_TABLE *).
 * PE/COFF giris sembolu lld-link /entry:efi_main ile bu fonksiyona baglanir.
 */
EFI_STATUS EFIAPI efi_main(EFI_HANDLE image_handle, EFI_SYSTEM_TABLE *system_table)
{
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *conout;

    (void)image_handle;  /* su an kullanilmiyor */

    if (system_table == (EFI_SYSTEM_TABLE *)0) {
        return EFI_INVALID_PARAMETER;
    }

    conout = system_table->ConOut;
    if (conout == (EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *)0 ||
        conout->OutputString == (EFI_TEXT_STRING)0) {
        return EFI_INVALID_PARAMETER;
    }

    conout->OutputString(conout,
        (UINT16 *)u"UCA64 bootaa64.efi (ARM64): UEFI console OK; ELF loader yok\r\n");

    return EFI_SUCCESS;
}
