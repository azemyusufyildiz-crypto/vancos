#include <stdio.h>
extern long fact(long);
extern long twice(long);
int main(void) {
    long a = fact(5), b = twice(7);
    printf("fact=%ld twice=%ld\n", a, b);
    return !(a == 120 && b == 14);
}
