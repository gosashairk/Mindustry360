/* Headless PC test: simulate game and save a PPM frame */
#include "../src/game.h"
#include <stdio.h>
#include <stdlib.h>
#define FH (SCREEN_H + 16)
static uint8_t fb[SCREEN_W * FH * 3];
static void px(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    if (x < 0 || y < 0 || x >= SCREEN_W || y >= FH) { fprintf(stderr, "pixel out of range %d,%d\n", x, y); exit(1); }
    uint8_t *p = fb + (y * SCREEN_W + x) * 3; p[0] = r; p[1] = g; p[2] = b;
}
static void save(const char *name) {
    FILE *f = fopen(name, "wb"); fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, FH); fwrite(fb, 1, sizeof fb, f); fclose(f);
}
int main(void) {
    static Game g; game_init(&g, 12345); game_render(&g, px); save("frame0.ppm");
    Input in = {0}; in.dy = 1;
    for (int i = 0; i < 200; i++) { game_update(&g, &in); game_render(&g, px); }
    in.dy = 0; in.a = 1; game_update(&g, &in); game_render(&g, px);
    in.a = 0; in.rb = 1; game_update(&g, &in); in.rb = 0; game_update(&g, &in);
    in.dx = 1;
    for (int i = 0; i < 12; i++) { game_update(&g, &in); in.a = 1; game_update(&g, &in); in.a = 0; game_render(&g, px); }
    printf("cursor=%d,%d cam_y=%d selected=%d\n", g.cx, g.cy, g.cam_y, g.selected);
    save("frame1.ppm"); return 0;
}
