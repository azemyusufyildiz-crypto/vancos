#ifndef VANCOS_ARM64_SMP_H
#define VANCOS_ARM64_SMP_H

#define SMP_MAX 4

static inline unsigned int smp_cpu_id(void)
{
    unsigned long m;
    __asm__ volatile("mrs %0, mpidr_el1" : "=r"(m));
    return (unsigned int)(m & 0xFFu);
}

void smp_init(void);
int smp_start_secondary(unsigned int cpu);
void cmd_smpstart(void);
void cmd_smpinfo(void);
void smp_tlb_ipi_handle(void);
int smp_tlb_shootdown_all(void);
void smp_tlb_shootdown_async(void);
unsigned int smp_online_mask(void);
void secondary_main(void);

#endif
