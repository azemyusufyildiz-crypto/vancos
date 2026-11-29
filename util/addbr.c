/*********************************************************************/
/*                                                                   */
/*  This Program Written By Paul Edwards.                            */
/*  Released to the public domain.                                   */
/*                                                                   */
/*********************************************************************/
/*********************************************************************/
/*                                                                   */
/*  addbr - add <br> to all line endings for use by HTML             */
/*                                                                   */
/*********************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char buf[2000];

int main(int argc, char **argv)
{
    FILE *fp;
    FILE *fq;
    char *p;

    if (argc <= 2)
    {
        printf("usage: addbr <infile> <outfile>\n");
        return (EXIT_FAILURE);
    }

    fp = fopen(argv[1], "r");
    if (fp == NULL)
    {
        printf("failed to open %s for reading\n", argv[1]);
        return (EXIT_FAILURE);
    }

    fq = fopen(argv[2], "w");
    if (fq == NULL)
    {
        printf("failed to open %s for writing\n", argv[2]);
        return (EXIT_FAILURE);
    }
    while (fgets(buf, sizeof buf, fp) != NULL)
    {
        p = strchr(buf, '\n');
        if (p == NULL)
        {
            fputs(buf, fq);
        }
        else
        {
            fwrite(buf, 1, p - buf, fq);
            fprintf(fq, "<br>\n");
        }
    }
    return (0);
}
