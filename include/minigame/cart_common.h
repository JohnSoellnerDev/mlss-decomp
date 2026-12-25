#ifndef GUARD_MINIGAME_CART_COMMON_H
#define GUARD_MINIGAME_CART_COMMON_H

#include "global.h"
#include "minigame/cart_obj.h"
#include "minigame/tile_ring.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/vec.h"

/* What the mine cart game and its older version have inline: small methods of the objects and brothers, the
 * HBlank interrupt and the black screen. */

static inline s32 obj_is_near(struct CartObj *obj)
{
    return obj->flags & CART_OBJ_NEAR_SCREEN;
}

static inline void obj_set_near(struct CartObj *obj)
{
    obj->flags |= CART_OBJ_NEAR_SCREEN;
}

static inline void obj_clear_near(struct CartObj *obj)
{
    obj->flags &= ~CART_OBJ_NEAR_SCREEN;
}

/* Whether an object is on the screen or close to it */
static inline bool obj_in_view(struct Vec2 *scroll, struct CartObj *obj)
{
    if (obj->pos.x >= scroll->x - PIXELS(32) && obj->pos.x <= scroll->x + PIXELS(SCREEN_WIDTH + 32))
        return true;
    return false;
}

/* Destroys an object of the level and frees its place */
#define REMOVE_OBJ(i)                           \
    {                                           \
        struct CartObj *obj = game->objects[i]; \
                                                \
        if (obj != NULL)                        \
            OBJ_CALL(obj, destroy, 3);          \
        game->objects[i] = NULL;                \
    }

/* A frame of an object that stands on the ground of level `ground`, or the message it gets there */
#define UPDATE_OBJ(obj, ground, msg) \
    OBJ_CALL(obj, update, &game->tileBufs[ground], game->gravity, &game->scroll.pos, msg)

static inline void hero_set_pos(struct CartObj *hero, struct Vec2 *pos)
{
    hero->pos = *pos;
    hero->prev = *pos;
}

static inline bool hero_in_air(struct CartObj *hero)
{
    s32 y = hero->pos.y;
    s32 floorY = hero->u.hero.floorY;

    return y < floorY;
}

static inline void hero_reset(struct CartObj *hero)
{
    hero->sprite->rotation = 0;
    hero->sprite->flags.hidden = 0;
    hero->u.hero.flags &= ALL_BUT(HERO_FLAG_HURT);
    hero->speedX = 0;
}

static inline void hero_move_by_speed(struct CartObj *hero, s32 gravity)
{
    cart_obj_move_by_speed(hero, gravity);
}

static inline void hero_keep_above_ground(struct CartObj *hero, struct TileRing *ground)
{
    s32 y = PIXELS(tile_ring_ground_y(ground, hero->pos.x));

    hero->u.hero.floorY = y;

    if (hero->pos.y > y)
    {
        hero->pos.y = y;
        hero->speedX = hero->pos.x - hero->prev.x;
        hero->speedY = y - hero->prev.y;
        hero->prev.x = hero->pos.x;
        hero->prev.y = y;
    }
    else
    {
        cart_obj_update_speed(hero);
    }
}

static inline void hero_show_won(struct CartObj *hero)
{
    if (hero->kind == CART_OBJ_MARIO)
        cart_obj_set_anim(hero, CART_ANIM_MARIO_WON);
    else
        cart_obj_set_anim(hero, CART_ANIM_LUIGI_WON);
}

static inline void hero_show_lost(struct CartObj *hero)
{
    if (hero->kind == CART_OBJ_MARIO)
        cart_obj_set_anim(hero, CART_ANIM_MARIO_LOST);
    else
        cart_obj_set_anim(hero, CART_ANIM_LUIGI_LOST);
}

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

/* While a level ends, the brothers go on falling to the ground. */
#define MOVE_BROS(game)                                                     \
    hero_move_by_speed((game)->mario, (game)->gravity);                     \
    hero_move_by_speed((game)->luigi, (game)->gravity);                     \
    hero_keep_above_ground((game)->mario, &(game)->tileBufs[MARIO_GROUND]); \
    hero_keep_above_ground((game)->luigi, &(game)->tileBufs[LUIGI_GROUND]); \
    OBJ_CALL((game)->mario, placeSprite, &(game)->scroll.pos);              \
    OBJ_CALL((game)->luigi, placeSprite, &(game)->scroll.pos)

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

/* The black bars that close the picture: 8.8 heights */
#define BARS_CLOSED PIXELS(SCREEN_HEIGHT / 2) /* they meet in the middle */
#define BARS_SPEED  PIXELS(2)

#define BLDCNT_DARKEN_ALL (BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN)
#define BLDY_BLACK        0x1F

/* Makes the screen black at once. */
static inline void black_out(void)
{
    REG_BUF_BLDCNT = BLDCNT_DARKEN_ALL;
    REG_BLDCNT = REG_BUF_BLDCNT;
    REG_BUF_BLDY = BLDY_BLACK;
    REG_BLDY = REG_BUF_BLDY;
    BG_PALETTE(0)[0] = 0;
}

extern const u8 gCartTilesPack[];

#define CART_BG_TILES (gCartTilesPack + 0x81F4) /* packed: the tiles of the mine, 0x8000 bytes */

extern const u8 gCartLevel0MapA[]; /* packed map of the first level: Mario's ground */
extern const u8 gCartLevel0MapB[]; /* Luigi's ground */
extern const u16 gCartPalette[];
extern const u8 gCartDarknessMap[];
extern const u8 gHeapTagWindowObj[];
extern const u8 gCartDrawTaskClass[];

#endif /* GUARD_MINIGAME_CART_COMMON_H */
