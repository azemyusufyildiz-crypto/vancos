#ifndef VANCOS_ARM64_PSCI_H
#define VANCOS_ARM64_PSCI_H
void psci_poweroff(void);
void psci_reboot(void);
long psci_cpu_on(unsigned long mpidr, unsigned long entry, unsigned long context);
void cmd_poweroff(void);
void cmd_reboot(void);
#endif
