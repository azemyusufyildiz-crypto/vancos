/* VancOs (AArch64) uygulama sablonu.
   pcomm icinden: hello Merhaba dunya */
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    int i;

    printf("VancOs native uygulama\n");
    for (i = 0; i < argc; i++)
    {
        printf("argv[%d] = %s\n", i, argv[i]);
    }
    if (argc > 1)
    {
        printf("Merhaba %s\n", argv[1]);
    }
    return 0;
}
