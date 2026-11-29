void int86x(unsigned short int);

struct rminfo
{
    long EDI;
    long ESI;
    long EBP;
    long reserved;
    long EBX;
    long EDX;
    long ECX;
    long EAX;
    short flags;
    short ES, DS, FS, GS, IP, CS, SP, SS;
};
