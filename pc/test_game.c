#include "../src/game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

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
static void test_world_generation(void) {
    static Game a, b;
    game_init(&a, 12345u);
    game_init(&b, 12345u);
    assert(count_block(&a, BLK_CORE) == 9);
    assert(count_floor(&a, FLOOR_COPPER) > 0);
    assert(count_floor(&a, FLOOR_LEAD) > 0);
    assert(count_floor(&a, FLOOR_SAND) > 0);
    assert(a.cx >= 0 && a.cx < MAP_W && a.cy >= 0 && a.cy < MAP_H);
    assert(memcmp(a.t, b.t, sizeof a.t) == 0); /* same seed => same map */
}
static void test_cursor_limits(void) {
    static Game g;
    game_init(&g, 9u);
    Input in = {0};
    in.dx = -1; in.dy = -1;
    for (int i = 0; i < 400; ++i) game_update(&g, &in);
    assert(g.cx == 0 && g.cy == 0);
    in.dx = 1; in.dy = 1;
    for (int i = 0; i < 600; ++i) game_update(&g, &in);
    assert(g.cx == MAP_W - 1 && g.cy == MAP_H - 1);
    assert(g.cam_y >= 0 && g.cam_y <= MAP_H - VIEW_H);
}
static void test_build_remove_and_selection(void) {
    static Game g;
    game_init(&g, 12345u);
    Input in = {0};
    g.cx = 2; g.cy = 2; g.cam_y = 0; g.selected = BLK_WALL;
    int start_copper = g.copper;
    in.a = 1; game_update(&g, &in);
    assert(g.t[2][2].block == BLK_WALL);
    assert(g.copper == start_copper - 1);
    in.a = 0; in.b = 1; game_update(&g, &in);
    assert(g.t[2][2].block == BLK_NONE);
    assert(g.copper == start_copper); /* refund on dismantle */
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
    int before_mining = g.copper;
    in.a = 1; game_update(&g, &in);
    assert(g.t[ry][rx].block == BLK_DRILL);
    assert(g.copper == before_mining - 3);
    in.a = 0;
    for (int i = 0; i < 30; ++i) game_update(&g, &in);
    assert(g.copper == before_mining - 2); /* one ore mined */
    in.b = 1; game_update(&g, &in);
    assert(g.t[ry][rx].block == BLK_NONE);
    in.b = 0;
    assert(g.copper == before_mining); /* dismantling refunds drill cost */
}
static void test_renderer_bounds(void) {
    static Game g;
    game_init(&g, 42u);
    game_render(&g, test_pixel);
    assert(rendered_pixels > 0);
    /* A full redraw should cover the visible map and HUD, not just cursor. */
    assert(rendered_pixels >= MAP_W * VIEW_H * TILE * TILE);
}
int main(void) {
    test_world_generation();
    test_cursor_limits();
    test_build_remove_and_selection();
    test_renderer_bounds();
    puts("Mindustry360 PC logic tests: PASS");
    return 0;
}
