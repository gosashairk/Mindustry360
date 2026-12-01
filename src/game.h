#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#define MAP_W 64
#define MAP_H 64
#define TILE 16
#define VIEW_W 64
#define VIEW_H 44
#define SCREEN_W (VIEW_W*TILE)
#define SCREEN_H (VIEW_H*TILE)
enum { FLOOR_STONE, FLOOR_COPPER, FLOOR_LEAD, FLOOR_SAND };
enum { BLK_NONE, BLK_WALL, BLK_CORE, BLK_DRILL, BLK_CONVEYOR, BLK_COUNT };
typedef struct { uint8_t floor, block, dirty; } Tile;
typedef struct {
    int dx, dy;
    int a, b, lb, rb;
} Input;
typedef struct {
    Tile t[MAP_H][MAP_W];
    int cx, cy;
    int cam_y;
    int selected;
    int full_redraw;
    int move_cd, prev_a, prev_b, prev_lb, prev_rb;
    int old_cx, old_cy;
    uint32_t seed;
    int copper, lead;
    int mine_tick;
} Game;
typedef void (*PixelFn)(int x, int y, uint8_t r, uint8_t g, uint8_t b);
void game_init(Game *g, uint32_t seed);
void game_update(Game *g, const Input *in);
void game_render(Game *g, PixelFn px);
#endif
