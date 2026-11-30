#ifndef VANCOS_X64_SPEAKER_H
#define VANCOS_X64_SPEAKER_H

/* PC speaker (PIT kanal 2) sürücüsü. Ses kartı değil, basit beep'tir. */

void speaker_init(void);
void speaker_beep(unsigned int freq_hz, unsigned int ms);
int speaker_selftest(void);      /* 0 = OK */

#endif
