#ifndef GUARD_SCENE_SCENE_OVERLAY_H
#define GUARD_SCENE_SCENE_OVERLAY_H

#include "global.h"

struct GameOver;
struct Logos;
struct Task;
struct TitleRecord;
struct TitleScreen;

/* The Game Over screen, the logos at the start, the title screen, and the set-up of the serial link for
 * Mario Bros. */

struct GameOver *game_over_init(struct GameOver *screen, u8 kind, const u8 *tag, u8 style);
void game_over_update(struct GameOver *screen);
void game_over_draw_task_update(struct Task *task);
void game_over_destroy(struct GameOver *screen, u32 flags);
struct Task *game_over_draw_task_init(struct Task *obj, u8 kind, const u8 *tag);
struct Logos *logos_init(struct Logos *logos, u32 prio, const u8 *tag);
void logos_update(struct Logos *logos);
struct TitleScreen *title_init(struct TitleScreen *title, u32 prio, const u8 *tag, u32 mode);
void title_end_intro(struct TitleScreen *title);
void title_show_menu(struct TitleScreen *title, u32 entry);
void title_irq_vblank(void);
void title_update(struct TitleScreen *title);
void title_record_update(struct TitleRecord *record);
struct TitleRecord *title_record_init(struct TitleRecord *record, u8 kind, const u8 *tag, u32 score,
                                      u8 phase);
void title_destroy(struct TitleScreen *title, u32 flags);
void logos_draw_task_update(void);
void logos_destroy(struct Logos *logos, u32 flags);
struct Task *logos_draw_task_init(struct Task *obj, u8 prio, const u8 *tag);
void sio_irq_send_idle(void);
void sio_stop(void);
void sio_start_multi(void);
u32 save_mario_bros_record(void);

#endif /* GUARD_SCENE_SCENE_OVERLAY_H */
