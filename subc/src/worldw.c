#include <stdio.h>

#include <windows.h>

int main(void)
{
    char cwd[200];
    int rc;

    printf("about to get current directory\n");
    rc = GetCurrentDirectory(200, cwd);
    printf("rc is %d\n", rc);
    printf("got %s\n", cwd);
    return (0);
}
