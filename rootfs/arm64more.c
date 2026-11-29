long add3(long a,long b,long c) { return a+b+c; }
long fib(long n) { long a=0,b=1; while(n>0){ long t=a+b; a=b; b=t; n=n-1; } return a; }
long mixed(long x) { long q=x/3, r=x%3; if (x>10) return q+r; else return q-r; }
