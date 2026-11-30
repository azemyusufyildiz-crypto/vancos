#ifndef VANCOS_X64_SMP_H
#define VANCOS_X64_SMP_H

/* SMP: BSP LAPIC INIT/SIPI ile AP'yi ayağa kaldırır. AP kendi GDT/TSS/IDT
   ve syscall yoluyla ring3 kullanıcı kodunu çalıştırır; BSP'nin global
   zamanlayıcı durumu AP tarafından kullanılmaz. */

void smp_init(void);
int smp_wait_ap(void);       /* 1 = AP cevap verdi, 0 = timeout */
void ap_main(void);
void ap_lapic_init(void);
void ap_lapic_timer_start(unsigned int vector, unsigned int count);
void ap_lapic_eoi(void);
void ap_lapic_timer_rearm(unsigned int count);
void apic_send_ipi(unsigned int vector);

extern volatile int ap_alive;
extern volatile int ap_user_ready;
extern volatile unsigned long ap_ticks;

#endif
