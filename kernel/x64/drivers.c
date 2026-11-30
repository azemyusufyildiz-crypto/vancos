/* Sürücü başlatma ve self-test toplayıcısı. Ekran kernel_main başında
   screen_init() ile kurulur; burada giriş aygıtları ve PIC maskeleri kurulur. */

#include "drivers.h"
#include "i8042.h"
#include "keyboard.h"
#include "mouse.h"
#include "screen.h"
#include "speaker.h"

void drivers_init(void)
{
    i8042_init();
    keyboard_init();
    mouse_init();
    speaker_init();
    i8042_unmask_irqs();
}

int drivers_selftest(void)
{
    int ok = 0;

    ok |= screen_selftest();
    ok |= keyboard_selftest();
    ok |= mouse_selftest();
    ok |= speaker_selftest();
    return ok;
}
