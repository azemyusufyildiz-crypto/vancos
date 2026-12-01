#ifndef VANCOS_ARM64_FB_CONSOLE_H
#define VANCOS_ARM64_FB_CONSOLE_H
void fb_console_init(void);
void cmd_fbclear(void);
void cmd_fbtext(const char *args);
#endif
