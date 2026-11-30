int fmul64(void) { double a=1.5,b=2.25; return (int)(a*b); }
int faddsub64(void) { double a=5.5,b=2.0; return (int)(a+b-b); }
int fdiv64(void) { double a=9.0,b=2.0; return (int)(a/b); }
int fcmp64(void) { double a=3.0,b=2.0; return a>b; }
int fmul32(void) { float a=1.5f,b=2.0f; return (int)(a*b); }
int fneg64(void) { double a=2.5; return (int)(-a); }
int ifloat64(void) { int i=3; double a=(double)i; return (int)(a*2); }
int ufloat64(void) { unsigned i=3; double a=(double)i; return (int)(a+1); }
double fwiden(void) { float f=1.5f; return (double)f; }
int fnarrow(void) { double d=2.5; float f=(float)d; return (int)f; }
