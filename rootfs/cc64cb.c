#include <stdlib.h>
#pragma $callback
int cmpint(const void *a, const void *b) { return *(const int*)a - *(const int*)b; }
int main(void) { int v[4]={4,1,3,2}; qsort(v,4,sizeof(int),cmpint); return v[0]==1 && v[3]==4; }
