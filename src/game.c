#include "game.h"
#include <string.h>
static uint32_t rnd(Game *g) { g->seed = g->seed * 1664525u + 1013904223u; return g->seed >> 8; }
static void blob(Game *g, int floor, int n, int rmax) {
    for (int i = 0; i < n; i++) {
        int cx = 4 + rnd(g) % (MAP_W - 8), cy = 4 + rnd(g) % (MAP_H - 8);
        int r = 2 + rnd(g) % (rmax - 1);
        for (int y = cy - r; y <= cy + r; y++)
            for (int x = cx - r; x <= cx + r; x++)
                if (x >= 0 && y >= 0 && x < MAP_W && y < MAP_H &&
                    (x-cx)*(x-cx) + (y-cy)*(y-cy) <= r*r) g->t[y][x].floor = floor;
    }
}
void game_init(Game *g, uint32_t seed) {
    memset(g, 0, sizeof *g); g->seed = seed;
    blob(g, FLOOR_SAND, 6, 5); blob(g, FLOOR_COPPER, 7, 3); blob(g, FLOOR_LEAD, 6, 3);
    for (int y = MAP_H/2 - 1; y <= MAP_H/2 + 1; y++)
        for (int x = MAP_W/2 - 1; x <= MAP_W/2 + 1; x++) g->t[y][x].block = BLK_CORE;
    g->cx = MAP_W/2 + 3; g->cy = MAP_H/2; g->old_cx = g->cx; g->old_cy = g->cy;
    g->cam_y = MAP_H/2 - VIEW_H/2; g->selected = BLK_WALL; g->full_redraw = 1;
    g->copper = 20; g->lead = 10; /* starter stock */
}
static void mark(Game *g, int x, int y) { if (x >= 0 && y >= 0 && x < MAP_W && y < MAP_H) g->t[y][x].dirty = 1; }
void game_update(Game *g, const Input *in) {
    g->old_cx = g->cx; g->old_cy = g->cy;
    if (in->dx || in->dy) {
        if (g->move_cd <= 0) {
            g->cx += in->dx; g->cy += in->dy;
            if (g->cx < 0) g->cx = 0;
            if (g->cy < 0) g->cy = 0;
            if (g->cx >= MAP_W) g->cx = MAP_W - 1;
            if (g->cy >= MAP_H) g->cy = MAP_H - 1;
            g->move_cd = 3;
        } else g->move_cd--;
    } else g->move_cd = 0;
    mark(g, g->old_cx, g->old_cy); mark(g, g->cx, g->cy);
    int ncam = g->cam_y;
    if (g->cy < ncam + 3) ncam = g->cy - 3;
    if (g->cy > ncam + VIEW_H - 4) ncam = g->cy - (VIEW_H - 4);
    if (ncam < 0) ncam = 0;
    if (ncam > MAP_H - VIEW_H) ncam = MAP_H - VIEW_H;
    if (ncam != g->cam_y) { g->cam_y = ncam; g->full_redraw = 1; }
    if (in->rb && !g->prev_rb) { g->selected = g->selected % (BLK_COUNT-1) + 1; if (g->selected == BLK_CORE) g->selected = BLK_DRILL; }
    if (in->lb && !g->prev_lb) { g->selected--; if (g->selected == BLK_CORE) g->selected = BLK_WALL; if (g->selected < 1) g->selected = BLK_CONVEYOR; }
    g->prev_lb = in->lb; g->prev_rb = in->rb;
    Tile *t = &g->t[g->cy][g->cx];
    if (in->a && !g->prev_a && t->block == BLK_NONE) {
        int cost_copper = g->selected == BLK_DRILL ? 3 : 1;
        if ((g->selected == BLK_WALL || g->selected == BLK_CONVEYOR) && g->copper >= cost_copper) {
            g->copper -= cost_copper; t->block = g->selected; t->dirty = 1;
        } else if (g->selected == BLK_DRILL && (t->floor == FLOOR_COPPER || t->floor == FLOOR_LEAD) && g->copper >= cost_copper) {
            g->copper -= cost_copper; t->block = BLK_DRILL; t->dirty = 1;
        }
    }
    if (in->b && !g->prev_b && t->block != BLK_NONE && t->block != BLK_CORE) {
        if (t->block == BLK_DRILL) g->copper += 2; else g->copper += 1;
        t->block = BLK_NONE; t->dirty = 1;
    }
    /* Drills mine the ore below them into the core's shared inventory. */
    if (++g->mine_tick >= 30) {
        g->mine_tick = 0;
        for (int y = 0; y < MAP_H; ++y) for (int x = 0; x < MAP_W; ++x) {
            Tile *d = &g->t[y][x];
            if (d->block == BLK_DRILL) {
                if (d->floor == FLOOR_COPPER && g->copper < 999) ++g->copper;
                else if (d->floor == FLOOR_LEAD && g->lead < 999) ++g->lead;
            }
        }
    }
    g->prev_a = in->a; g->prev_b = in->b;
}
static void fill(PixelFn px, int x0, int y0, int w, int h, uint8_t r, uint8_t g, uint8_t b) {
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px(x0 + x, y0 + y, r, g, b);
}
static void draw_tile(Game *g, PixelFn px, int tx, int ty) {
    Tile *t = &g->t[ty][tx]; int sx = tx * TILE, sy = (ty - g->cam_y) * TILE;
    uint8_t r, gg, b;
    switch (t->floor) {
        case FLOOR_COPPER: r = 150; gg = 95; b = 60; break;
        case FLOOR_LEAD: r = 110; gg = 100; b = 140; break;
        case FLOOR_SAND: r = 170; gg = 150; b = 100; break;
        default: r = 60; gg = 60; b = 66; break;
    }
    if (((tx + ty) & 1) == 0) { r += 6; gg += 6; b += 6; }
    fill(px, sx, sy, TILE, TILE, r, gg, b);
    if (t->floor == FLOOR_COPPER || t->floor == FLOOR_LEAD) {
        uint8_t cr = t->floor == FLOOR_COPPER ? 230 : 190, cg = t->floor == FLOOR_COPPER ? 140 : 190, cb = t->floor == FLOOR_COPPER ? 70 : 240;
        fill(px, sx + 3, sy + 3, 3, 3, cr, cg, cb); fill(px, sx + 9, sy + 8, 3, 3, cr, cg, cb);
    }
    switch (t->block) {
        case BLK_WALL: fill(px, sx+1, sy+1, TILE-2, TILE-2, 120, 120, 130); fill(px, sx+3, sy+3, TILE-6, TILE-6, 90, 90, 100); break;
        case BLK_CORE: fill(px, sx, sy, TILE, TILE, 70, 160, 90); fill(px, sx+4, sy+4, TILE-8, TILE-8, 120, 220, 140); break;
        case BLK_DRILL: fill(px, sx+1, sy+1, TILE-2, TILE-2, 200, 170, 60); fill(px, sx+5, sy+5, 6, 6, 60, 50, 20); break;
        case BLK_CONVEYOR: fill(px, sx, sy+4, TILE, 8, 80, 80, 90); fill(px, sx+2, sy+7, TILE-4, 2, 220, 220, 120); break;
    }
    t->dirty = 0;
}
static void draw_cursor(Game *g, PixelFn px) {
    int sx = g->cx * TILE, sy = (g->cy - g->cam_y) * TILE;
    for (int i = 0; i < TILE; i++) {
        px(sx + i, sy, 255, 255, 255); px(sx + i, sy + TILE - 1, 255, 255, 255);
        px(sx, sy + i, 255, 255, 255); px(sx + TILE - 1, sy + i, 255, 255, 255);
    }
}
static void draw_hud(Game *g, PixelFn px) {
    int y0 = SCREEN_H - 16; fill(px, 0, y0, SCREEN_W, 16, 20, 20, 24);
    for (int b = 1; b < BLK_COUNT; b++) {
        if (b == BLK_CORE) continue;
        int x = 8 + (b > BLK_CORE ? b - 2 : b - 1) * 28;
        fill(px, x, y0 + 1, 24, 14, b == g->selected ? 255 : 70, b == g->selected ? 255 : 70, b == g->selected ? 255 : 70);
        fill(px, x + 2, y0 + 3, 20, 10, b==BLK_WALL?110:b==BLK_DRILL?200:90, b==BLK_WALL?110:b==BLK_DRILL?170:90, b==BLK_WALL?120:b==BLK_DRILL?60:100);
    }
}
void game_render(Game *g, PixelFn px) {
    int full = g->full_redraw;
    for (int vy = 0; vy < VIEW_H; vy++) {
        int ty = g->cam_y + vy;
        for (int tx = 0; tx < MAP_W; tx++) if (full || g->t[ty][tx].dirty) draw_tile(g, px, tx, ty);
    }
    draw_cursor(g, px); draw_hud(g, px); g->full_redraw = 0;
}
