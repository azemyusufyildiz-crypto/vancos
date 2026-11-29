#include <stdio.h>
extern long add3(long,long,long), fib(long), mixed(long);
int main(void){ long a=add3(1,2,3), b=fib(10), c=mixed(14), d=mixed(8);
 printf("add3=%ld fib=%ld mixed14=%ld mixed8=%ld\n",a,b,c,d);
 return !(a==6 && b==55 && c==6 && d==0); }
