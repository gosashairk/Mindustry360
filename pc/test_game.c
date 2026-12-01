#include "../src/game.h"
#include <assert.h>
#include <stdio.h>
static int rendered_pixels;
static void test_pixel(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    (void)r; (void)g; (void)b;
    assert(x >= 0 && x < SCREEN_W);
    assert(y >= 0 && y < SCREEN_H);
    rendered_pixels++;
}
static int count_floor(const Game *g, int floor) {
    int count = 0;
    for (int y = 0; y < MAP_H; ++y)
        for (int x = 0; x < MAP_W; ++x)
            count += g->t[y][x].floor == floor;
    return count;
}
static int count_block(const Game *g, int block) {
    int count = 0;
    for (int y = 0; y < MAP_H; ++y)
        for (int x = 0; x < MAP_W; ++x)
            count += g->t[y][x].block == block;
    return count;
}
int main(void) {
    static Game g;
    game_init(&g, 12345u);
    assert(count_block(&g, BLK_CORE) == 9);
    assert(count_floor(&g, FLOOR_COPPER) > 0);
    assert(count_floor(&g, FLOOR_LEAD) > 0);
    assert(g.cx >= 0 && g.cx < MAP_W && g.cy >= 0 && g.cy < MAP_H);

    Input in = {0};
    in.dx = 1;
    for (int i = 0; i < 16; ++i) game_update(&g, &in);
    assert(g.cx > MAP_W / 2);
    in.dx = 0;
    for (int i = 0; i < 300; ++i) { in.dx = 1; game_update(&g, &in); }
    assert(g.cx == MAP_W - 1);
    in.dx = 0;
    for (int i = 0; i < 300; ++i) { in.dy = 1; game_update(&g, &in); }
    assert(g.cy == MAP_H - 1);
    in.dy = 0;

    g.cx = 2; g.cy = 2; g.cam_y = 0; g.selected = BLK_WALL;
    in.a = 1; game_update(&g, &in);
    assert(g.t[2][2].block == BLK_WALL);
    in.a = 0; in.b = 1; game_update(&g, &in);
    assert(g.t[2][2].block == BLK_NONE);
    in.b = 0;

    in.rb = 1; game_update(&g, &in);
    assert(g.selected == BLK_DRILL);
    in.rb = 0; game_update(&g, &in);
    int rx = -1, ry = -1;
    for (int y = 0; y < MAP_H && ry < 0; ++y)
        for (int x = 0; x < MAP_W; ++x)
            if (g.t[y][x].floor == FLOOR_COPPER) { rx = x; ry = y; break; }
    assert(rx >= 0 && ry >= 0);
    g.cx = rx; g.cy = ry;
    in.a = 1; game_update(&g, &in);
    assert(g.t[ry][rx].block == BLK_DRILL);

    game_render(&g, test_pixel);
    assert(rendered_pixels > 0);
    puts("Mindustry360 PC logic tests: PASS");
    return 0;
}
