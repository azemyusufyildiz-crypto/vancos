#ifndef VANCOS_ARM64_SMP_H
#define VANCOS_ARM64_SMP_H
void smp_init(void);
int smp_start_secondary(unsigned int cpu);
void cmd_smpstart(void);
void cmd_smpinfo(void);
#endif
