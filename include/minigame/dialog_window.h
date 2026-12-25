#ifndef GUARD_MINIGAME_DIALOG_WINDOW_H
#define GUARD_MINIGAME_DIALOG_WINDOW_H

#include "global.h"
#include "struct/stack_arg.h"

struct DialogWindow;
struct TileCanvas;

#define TEXT_GAME_OVER 0x11C1BC /* said in both games */

extern u8 tile_canvas_routines[];
extern u8 tile_canvas_routines_end[];

#define CANVAS_SPANS_SIZE (128 * 2 * sizeof(u32)) /* first and last column of each row */
#define CANVAS_SIZE       (16 * 16 * 32)

struct TileCanvas *tile_canvas_init(struct TileCanvas *canvas, u16 layer, u16 charBlock, u16 screenBlock,
                                    u16 palette, s32 heap, BoolArg hasSpans);

struct DialogWindow *dialog_init(struct DialogWindow *win, u16 layer, u16 charBlock, u16 screenBlock,
                                 u16 palette);
void dialog_build_frame_tiles(struct DialogWindow *win, u32 (*gfx)[8]);
void dialog_open_plain(struct DialogWindow *win, u8 *text, s32 x, s32 y);
void dialog_open(struct DialogWindow *win, u8 *text, s32 x, s32 y);
void dialog_say(struct DialogWindow *win, u8 *text, s32 x, s32 y, u32 flags);

u32 dialog_step(struct DialogWindow *win);
bool dialog_slide_step(struct DialogWindow *win);
void dialog_slide_to(struct DialogWindow *win, s32 x, s32 y, s32 frames);
s32 dialog_update(struct DialogWindow *win);

void dialog_clear(struct DialogWindow *win);
void dialog_close(struct DialogWindow *win, u8 flush);
void dialog_upload_tiles(struct DialogWindow *win);
s32 dialog_text_height(struct DialogWindow *win, u8 *text);
s32 dialog_text_width(struct DialogWindow *win, u8 *text);
void dialog_destroy(struct DialogWindow *win, u32 flags);

#endif /* GUARD_MINIGAME_DIALOG_WINDOW_H */
