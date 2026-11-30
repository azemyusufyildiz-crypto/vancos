#ifndef VANCOS_X64_DRIVERS_H
#define VANCOS_X64_DRIVERS_H

/* Sürücü paketi: ekran, klavye, fare, hoparlör. */

void drivers_init(void);
int drivers_selftest(void);      /* 0 = hepsi OK */

#endif
