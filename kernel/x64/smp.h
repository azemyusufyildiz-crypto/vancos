#ifndef VANCOS_X64_SMP_H
#define VANCOS_X64_SMP_H

/* Sınırlı SMP: BSP LAPIC INIT/SIPI ile AP'yi ayağa kaldırır; AP kendi
   çekirdek yığınında çalışır ve paylaşımlı sayaçları günceller. Kullanıcı
   zamanlayıcısı (round-robin) bu aşamada yalnızca BSP'de çalışır. */

void smp_init(void);
int smp_wait_ap(void);       /* 1 = AP cevap verdi, 0 = timeout */
void ap_main(void);

extern volatile int ap_alive;
extern volatile unsigned long ap_ticks;

#endif
