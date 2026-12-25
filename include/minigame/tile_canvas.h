#ifndef GUARD_MINIGAME_TILE_CANVAS_H
#define GUARD_MINIGAME_TILE_CANVAS_H

#include "global.h"

struct TileCanvas;
struct Vec2;

void tile_canvas_fill_spans(struct TileCanvas *canvas, u16 color);
void tile_canvas_add_triangle(struct TileCanvas *canvas, const struct Vec2 *corners);
void tile_canvas_clear_spans(struct TileCanvas *canvas);

void tile_canvas_set_color(struct TileCanvas *canvas, u32 index, u16 red, u16 green, u16 blue);
void tile_canvas_ramp_palette(struct TileCanvas *canvas, u16 red, u16 green, u16 blue);

void tile_canvas_draw_line(struct TileCanvas *canvas, const struct Vec2 *line, u16 color);
void tile_canvas_draw_thick_line(struct TileCanvas *canvas, const struct Vec2 *line, u16 color);
void tile_canvas_draw_dot2(struct TileCanvas *canvas, u32 x, u32 y, u16 color);
void tile_canvas_draw_pixel(struct TileCanvas *canvas, u32 x, u32 y, u16 color);
void tile_canvas_draw_dot3(struct TileCanvas *canvas, u32 x, u32 y, u16 color);

void tile_canvas_fill_rect(struct TileCanvas *canvas, const s32 *rect, u16 color);
void tile_canvas_clear(struct TileCanvas *canvas);
void tile_canvas_upload(struct TileCanvas *canvas);
void tile_canvas_scroll(struct TileCanvas *canvas, s32 scrollX, s32 scrollY);
void tile_canvas_destroy(struct TileCanvas *canvas, u32 flag);

#endif /* GUARD_MINIGAME_TILE_CANVAS_H */
