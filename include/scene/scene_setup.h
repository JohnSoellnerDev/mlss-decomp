#ifndef GUARD_SCENE_SCENE_SETUP_H
#define GUARD_SCENE_SCENE_SETUP_H

#include "global.h"
#include "struct/dialog_window.h"

struct CartGame;
struct CartLight;
struct Task;
struct TileRing;
struct CartObj;
struct CartSpawn;
#include "struct/vec.h"

/* The start of the minigames, and the mine cart game: its setup, light, objects and the two brothers. */

/* The minigames (minigame_start, Room.minigame) */
enum Minigame
{
    MINIGAME_CART,
    MINIGAME_STACK,
    MINIGAME_JUMP_ROPE,
    MINIGAME_SLOT_PUZZLE,
    MINIGAME_RINGS,
};

/* Sounds of the mine cart game */
#define SOUND_CART_HIT 0x46
#define SOUND_CART_BATTERY 0x49
#define SOUND_CART_LANDING 0x38
#define SOUND_CART_JUMP 0x69
#define SOUND_CART_WINDOW 0x6F

/* Variables of the mine cart game: game variables (game_var_read) and script variables (read_var) */
#define CART_VAR_RESULT_LEVEL 0x1C /* the level that was played last */
#define CART_VAR_WON 0x1D          /* 1: the level was cleared */
#define CART_VAR_MODE 0x1E         /* 0: the tutorial, else the game goes on at the level reached */
#define VAR_CART_LEVEL 0x1CD9      /* the level reached, 1-6 */
#define VAR_CART_DIAMONDS 0x1CDA
#define VAR_CART_LEVEL_RECORD 0x1CDF
#define VAR_CART_DIAMOND_RECORD 0x1CE0

/* Mario turns with his light. */
#define MARIO_FACE_LIGHT(game)                                         \
    {                                                                  \
        s32 lightX = (game)->light->offset.x >> 8;                     \
                                                                       \
        if (lightX > 10)                                               \
            cart_obj_set_anim((game)->mario, CART_ANIM_AIM_FAR_RIGHT); \
        else if (lightX > 4)                                           \
            cart_obj_set_anim((game)->mario, CART_ANIM_AIM_RIGHT);     \
        else if (lightX > -5)                                          \
            cart_obj_set_anim((game)->mario, CART_ANIM_AIM_UP);        \
        else                                                           \
            cart_obj_set_anim((game)->mario, CART_ANIM_AIM_LEFT);      \
    }

/* CartObj.state of a dropper */
enum DropperState
{
    DROP_STATE_IDLE,    /* not near the screen */
    DROP_STATE_ARMED,   /* waits for its brother */
    DROP_STATE_SHAKING,
    DROP_STATE_LANDED,  /* its dust shows */
    DROP_STATE_DONE,
};

static inline void window_set_sound(struct DialogWindow *window, u16 sound)
{
    window->soundId = sound;
}

/* The HBlank interrupt is off while its handler is exchanged. */
static inline void hblank_irq_off(void)
{
    REG_IME = 0;
    REG_BUF_DISPSTAT &= ~DISPSTAT_HBLANK_IRQ;
    REG_IE &= ~IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
}

static inline void hblank_irq_on(void)
{
    REG_IME = 0;
    REG_BUF_DISPSTAT |= DISPSTAT_HBLANK_IRQ;
    REG_IE |= IRQ_HBLANK;
    REG_IF |= IRQ_HBLANK;
    REG_IME = 1;
}

void minigame_start(s32 minigame);
void save_set_minigame_byte(s32 index, u8 value);
u8 game_var_read(s32 index);
void game_var_write(s32 index, u8 value);
void minigame_free_sprites(void);
struct CartLight *cart_light_init(struct CartLight *light);
void cart_light_update(struct CartLight *light, u32 unused);
void cart_light_follow_mario(struct CartLight *light, struct Vec2 *mario);
void cart_light_build_rows(struct CartLight *light, struct Vec2 *mario);
void cart_light_allow_change(struct CartLight *light, s32 on);
void cart_light_set_radius(struct CartLight *light, s32 radius);
s32 cart_light_get_scale(struct CartLight *light);
void cart_light_grow_to(struct CartLight *light, s32 scale);
void cart_light_build_rows_at_origin(struct CartLight *light);
void cart_light_turn_off(struct CartLight *light);
void cart_light_turn_on(struct CartLight *light);
void cart_light_start_wobble(struct CartLight *light, s32 speedY);
u32 cart_light_hits(struct CartLight *light, struct Vec2 *point, struct Vec2 *mario);
void cart_light_set(struct CartLight *light, struct Vec2 *centre, struct Vec2 *mario, s32 radius);
struct Vec2 *cart_light_get_offset(struct CartLight *light);
void cart_light_move_by_keys(struct CartLight *light);
void cart_light_destroy(struct CartLight *light, u32 flags);
void cart_save_results(void);
void cart_irq_hblank_bars(void);
u32 cart_obj_overlap(struct CartObj *a, struct CartObj *b);
struct CartGame *cart_game_init(struct CartGame *game, u8 kind, const u8 *tag);
void cart_game_destroy(struct CartGame *game, u32 flags);
void cart_game_load_level(struct CartGame *game);
void cart_game_free_level(struct CartGame *game);
s32 cart_game_update_objects(struct CartGame *game);
void cart_game_move_light(struct CartGame *game);
void cart_game_center_camera(struct CartGame *game);
struct CartObj *cart_obj_create(void *unused, const struct CartSpawn *spawn);
void cart_game_set_stopped(struct CartGame *game, u32 stopped);
void cart_draw_task_update(struct Task *task);
u32 cart_hero_update(struct CartObj *hero, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg);
u32 cart_hero_move(struct CartObj *hero, struct TileRing *ground, s16 gravity, struct Vec2 *scroll);
u32 cart_mario_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                              u8 msg);
u32 cart_luigi_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                              u8 msg);

#endif /* GUARD_SCENE_SCENE_SETUP_H */
