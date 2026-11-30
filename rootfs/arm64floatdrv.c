#include <stdio.h>
extern int fmul64(void), faddsub64(void), fdiv64(void), fcmp64(void), fmul32(void);
extern int fneg64(void), ifloat64(void), ufloat64(void);
extern double fwiden(void);
extern int fnarrow(void);
int main(void)
{
    int a=fmul64(), b=faddsub64(), c=fdiv64(), d=fcmp64(), e=fmul32();
    int f=fneg64(), g=ifloat64(), h=ufloat64(), i=fnarrow();
    double w=fwiden();
    printf("fmul64=%d faddsub64=%d fdiv64=%d fcmp64=%d fmul32=%d "
           "fneg64=%d ifloat64=%d ufloat64=%d fwiden=%f fnarrow=%d\n",
           a,b,c,d,e,f,g,h,w,i);
    return !(a==3 && b==5 && c==4 && d==1 && e==3 && f==-2 && g==6 &&
             h==4 && w==1.5 && i==2);
}
