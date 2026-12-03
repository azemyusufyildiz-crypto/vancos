#ifndef VANCOS_ARM64_PROBE_H
#define VANCOS_ARM64_PROBE_H
#include "trap.h"

/* Fault-tolerant physical read used during early boot RAM discovery. */
extern volatile int probe_active;
extern volatile int probe_faulted;
extern volatile unsigned long probe_resume;

int probe_data_abort(trap_frame_t *tf);
unsigned long probe_ram_end(unsigned long base, unsigned long max_end);

#endif
