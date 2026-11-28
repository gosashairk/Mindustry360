/* Mindustry-lite for Xbox 360 (libxenon), milestone 1 */
#include <stdio.h>
#include <xenos/xenos.h>
#include <console/console.h>
#include <input/input.h>
#include <usb/usbmain.h>
#include <time/time.h>
#include <xenon_smc/xenon_smc.h>
#include "game.h"
static void px(int x, int y, uint8_t r, uint8_t g, uint8_t b) { console_pset(x, y, r, g, b); }
int main(void) {
    xenos_init(VIDEO_MODE_AUTO); console_init(); usb_init(); usb_do_poll();
    static Game game; game_init(&game, 12345);
    for (;;) {
        usb_do_poll(); struct controller_data_s c; Input in = {0};
        if (get_controller_data(&c, 0)) {
            int dz = 12000;
            if (c.s1_x > dz || c.right) in.dx = 1;
            if (c.s1_x < -dz || c.left) in.dx = -1;
            if (c.s1_y > dz || c.up) in.dy = -1;
            if (c.s1_y < -dz || c.down) in.dy = 1;
            in.a = c.a; in.b = c.b; in.lb = c.lb; in.rb = c.rb;
        }
        game_update(&game, &in); game_render(&game, px); udelay(33000);
    }
    return 0;
}
