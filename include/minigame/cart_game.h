#ifndef GUARD_MINIGAME_CART_GAME_H
#define GUARD_MINIGAME_CART_GAME_H

#include "global.h"
#include "struct/dialog_window.h"

struct CartGame;
struct CartObj;
struct CartSpawn;
struct Task;

/* Sounds of the mine cart game */
#define SOUND_CART_HIT     0x46
#define SOUND_CART_BATTERY 0x49
#define SOUND_CART_WINDOW  0x6F

/* Variables of the mine cart game: game variables (game_var_read) and script variables (read_var) */
#define CART_VAR_RESULT_LEVEL   0x1C /* the level that was played last */
#define CART_VAR_WON            0x1D /* 1: the level was cleared */
#define VAR_CART_DIAMONDS       0x1CDA
#define VAR_CART_LEVEL_RECORD   0x1CDF
#define VAR_CART_DIAMOND_RECORD 0x1CE0

static inline void window_set_sound(struct DialogWindow *window, u16 sound)
{
    window->soundId = sound;
}

void cart_save_results(void);
void cart_irq_hblank_bars(void);
u32 cart_obj_overlap(struct CartObj *a, struct CartObj *b);
struct CartGame *cart_game_init(struct CartGame *game, u8 prio, const u8 *tag);
void cart_game_destroy(struct CartGame *game, u32 flags);
void cart_game_load_level(struct CartGame *game);
void cart_game_free_level(struct CartGame *game);
s32 cart_game_update_objects(struct CartGame *game);
void cart_game_move_light(struct CartGame *game);
void cart_game_center_camera(struct CartGame *game);
struct CartObj *cart_obj_create(void *unused, const struct CartSpawn *spawn);
void cart_game_set_stopped(struct CartGame *game, u32 stopped);
void cart_draw_task_update(struct Task *task);

#endif /* GUARD_MINIGAME_CART_GAME_H */
