/* Attack of Cackletta in her first battle: dark holes that wander about until a hero falls in. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "system/interwork_glue.h"
#include "battle/damage.h"
#include "battle/enemies/cackletta.h"
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "gfx/sprite.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/bros_attack.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* the dark holes of Cackletta; effectTimer is hers */
enum HoleWork
{
    HOLE_BACK = 3 /* struct Sprite *: the half behind the hero who has fallen in */
};

enum HolesWork
{
    HOLES_EFFECT_TIMER = 3
};

/* From the side, one hand raised: she throws the holes. The pictures hardly differ. */
enum CacklettaSideAction
{
    CACKLETTA_SIDE_STANDS = 0,
    CACKLETTA_SIDE_DRAWS_BACK = 2,
    CACKLETTA_SIDE_WINDS_UP = 3,
    CACKLETTA_SIDE_THROWS = 4,
    CACKLETTA_SIDE_RECOVERS = 5
};

enum HoleAction
{
    HOLE_OPENS = 0,
    HOLE_IS_OPEN = 1,
    HOLE_CLOSES = 2
};

/* The bats are FX_SPRITE_BAT. */
enum CacklettaSprite
{
    SPRITE_CACKLETTA_SIDE = 0x40BE,
    SPRITE_CACKLETTA_FRONT = 0x40BF,
    SPRITE_HOLE = 0x40C0,
    SPRITE_HOLE_BACK = 0x40C1, /* the half behind the hero who has fallen in */
    SPRITE_THUNDER = 0x40C2
};

enum CacklettaEffect
{
    EFFECT_HOLES_THROWN = 0x11B8,  /* the screen changes its colour, the map shakes */
    EFFECT_THUNDER_POINT = 0x11E6, /* it gets dark */
    EFFECT_THUNDER_FLASH = 0x11F0,
    EFFECT_THUNDER_STRIKES = 0x1202, /* sparks on the ground */
    EFFECT_BATS_SWIRL_UP = 0x1B78,
    EFFECT_HOLES = 0x2C7D /* blue lightning now and then, the map shakes */
};

#define SE_THUNDER_HOLE 0x15D

/* A sprite's depth: SPRITE_ORDER_DEFAULT unless placed against another. */
#define SPRITE_ORDER_DEFAULT 0x400

/* The bytes of a spot a hole flies to; at the end the indices of the spots it can go to from there and
 * HOLE_NEXT_END */
#define HOLE_NEXT_END 0xFF

enum HoleSpotByte
{
    HOLE_SPEED, /* 1/64 pixel per frame */
    HOLE_X,     /* on the screen */
    HOLE_Y,
    HOLE_NEXT,
};

extern const u8 *gHoleSpots[2][18];

static void hole_open(struct Actor *obj);
static void hero_fall_into_hole(struct Actor *obj);
static void hero_drop_from_hole(struct Actor *obj);
static void cackletta_holes_start(struct Actor *obj);
static void cackletta_holes_charge(struct Actor *obj);
static void cackletta_holes_throw(struct Actor *obj);
static void cackletta_holes_laugh(struct Actor *obj);
static void hole_ready(struct Actor *obj);
static void hole_next_spot(struct Actor *obj);
static void hole_close(struct Actor *obj);
static void hero_land_from_hole(struct Actor *obj);
static void hero_out_of_hole(struct Actor *obj);

static void cackletta_holes_create(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CACKLETTA_SIDE_RECOVERS, SPRITE_CACKLETTA_SIDE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        child = actor_spawn_child(obj, SPRITE_HOLE, NULL);
        child->noShadow = 1;
        child->ownDepth = 1;
        child->state = hole_open;
        child->state(child);
        child->holeSpot = gHoleSpots[0][0];
        child->pos.vz = 0;

        child = actor_spawn_child(obj, SPRITE_HOLE, NULL);
        child->noShadow = 1;
        child->ownDepth = 1;
        child->state = hole_open;
        child->state(child);
        child->holeSpot = gHoleSpots[1][0];
        child->pos.vz = 1;

        play_sound(SE_THUNDER_HOLE, -1);
        effect_spawn_at(EFFECT_HOLES, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                        obj);
        obj->state = cackletta_holes_laugh;
    }
}

/* A hole with a hero in it is drawn in two halves, one behind and one in front of them; the other hole keeps
 * out of the way. */
static void cackletta_holes_watch(struct Actor *obj)
{
    struct Actor *hole;
    struct Actor *other;
    struct Sprite *back;
    s32 heroIn;

    if (obj->child == NULL)
    {
        obj->state = NULL;
        return;
    }

    if ((--obj->timing << 16) < 0)
    {
        play_sound(SE_THUNDER_HOLE, -1);
        obj->timing = rand_below(40, mt19937_next()) + 30;
    }

    if (--obj->work[HOLES_EFFECT_TIMER] < 0)
    {
        effect_spawn_at(EFFECT_HOLES, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                        obj);
        obj->work[HOLES_EFFECT_TIMER] = rand_below(10, mt19937_next()) + 50;
    }

    /* bit 0: a hero is in the first hole, bit 1: one is in the second */
    heroIn = 0;
    hole = obj->child;

    back = (struct Sprite *)hole->work[HOLE_BACK];
    if (back != NULL)
    {
        u16 heroDepth = hole->target->sprite->depth;

        hole->sprite->depth = heroDepth + 1;
        back->depth = heroDepth - 1;
        back->x = hole->sprite->x;
        back->y = hole->sprite->y;
        heroIn = 1;
    }

    other = obj->child->child;
    if (other != NULL && other->work[HOLE_BACK] != 0)
    {
        struct Sprite *otherBack = (struct Sprite *)other->work[HOLE_BACK];
        u16 otherHeroDepth = other->target->sprite->depth;

        other->sprite->depth = otherHeroDepth + 1;
        otherBack->depth = otherHeroDepth - 1;
        otherBack->x = other->sprite->x;
        otherBack->y = other->sprite->y;
        heroIn |= 2;
    }

    switch (heroIn)
    {
    case 0:
        obj->child->sprite->depth = SPRITE_ORDER_DEFAULT;
        if (obj->child->child != NULL)
            obj->child->child->sprite->depth = SPRITE_ORDER_DEFAULT;
        break;

    case 1:
        if (obj->child->child != NULL)
        {
            if (obj->child->pos.y < obj->child->child->pos.y)
                obj->child->child->sprite->depth = obj->child->sprite->depth - 3;
            else
                obj->child->child->sprite->depth = obj->child->sprite->depth + 1;
        }
        break;

    case 2:
        if (obj->child->child->pos.y < obj->child->pos.y)
            obj->child->sprite->depth = obj->child->child->sprite->depth - 3;
        else
            obj->child->sprite->depth = obj->child->child->sprite->depth + 1;
        break;
    }
}

static void hole_open(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 hp = obj->part->hp;

    obj->target = NULL;
    obj->work[HOLE_BACK] = 0;
    sprite_set_action(obj, HOLE_OPENS, SPRITE_HOLE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->pos.vx = rand_below(0, mt19937_next()) + 20; /* flights to go */
    obj->pos.vy = 0;
    obj->drawGroup = 127;

    obj->state = hole_ready;
}

/* Takes the first hero on the ground who is close enough (an ellipse of 10 by 5 pixels); else it goes on to
 * one of the spots the last one leads to, 20 times (vx). vz tells which of the two holes it is. */
static void hole_wander(struct Actor *obj)
{
    s32 i;
    struct Sprite *back;
    u32 frame;

    if (obj->target != NULL)
        return;

    path_step(obj);

    for (i = 0; i < 2; i++)
    {
        s32 dx16;
        s32 dy8;
        struct Actor *hero = &gWorld->slots[SLOT_MARIO + i]->body;

        if (hero->side != SIDE_HERO)
            continue;
        if (hero->baseZ < 0)
            continue;

        dx16 = (obj->baseX - hero->baseX) / 16;
        dy8 = (obj->baseY - hero->baseY) / 8;
        if (dx16 * dx16 + dy8 * dy8 > 160 * 160 || hero->baseZ != 0)
            continue;

        if (hero->state == NULL || hero->dh > 0)
            hero->dh = 0;

        back = sprite_create(SPRITE_HOLE_BACK, 0, 2, 1);
        sprite_show(back);

        frame = obj->sprite->frame + 1;
        if (frame == obj->sprite->frameCount)
            frame = 0;
        sprite_set_anim(back, 0, frame, NULL, 0);
        obj->work[HOLE_BACK] = back;
        back->objMode = OBJ_MODE_BLEND;
        back->x = obj->sprite->x;
        back->y = obj->sprite->y;
        back->depth = hero->sprite->depth - 1;

        REG_BUF_BLDALPHA = BLDALPHA_BLEND(0, 16);
        obj->target = hero;
        hero->target = obj;
        hero->motionSpeed = obj->motionSpeed;

        if (hero->side == SIDE_HERO || hero->side == SIDE_ENEMY)
            hero->state = hero_fall_into_hole;
        break;
    }

    if (obj->arrived)
    {
        if (obj->pos.vx != 0)
        {
            const u8 *spot = obj->holeSpot;
            s32 i;
            u32 count;

            for (i = HOLE_NEXT, count = 1; spot[i] != HOLE_NEXT_END; i++, count++)
            {
                if (rand_below(count, mt19937_next()) == 0)
                    obj->holeSpot = gHoleSpots[obj->pos.vz][spot[i]];
            }

            obj->pos.vx--;
            obj->pos.vy = 0;
            if (obj->side == SIDE_HERO || obj->side == SIDE_ENEMY)
                obj->state = hole_next_spot;
        }
        else
        {
            sprite_set_action(obj, HOLE_CLOSES, SPRITE_HOLE, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;

            obj->state = hole_close;
        }
    }
}

static void hero_fall_into_hole(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *hole = obj->target;

    obj->pos.z += obj->dh;
    obj->dh -= 0x33;

    if (obj->sprite->y >= hole->sprite->y + 32)
    {
        sprite_hide(obj->sprite);

        if (gWorld->carrying)
        {
            struct Actor *otherHero = luigi;

            if (obj != mario)
                otherHero = mario;
            sprite_hide(otherHero->sprite);
        }

        hidden_sprite_release((struct Sprite *)hole->work[HOLE_BACK]);
        hole->work[HOLE_BACK] = 0;
        obj->target = &hole->part->body;
        hole->target = NULL;

        obj->state = hero_drop_from_hole;
    }
}

static void hero_drop_from_hole(struct Actor *obj)
{
    struct World *world = gWorld;

    if (obj->target->child == NULL)
    {
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, 8);
        sprite_set_action(obj, ONLY_ACTION,
                          gHeroPoseSprites[world->carrying][0][HURT_BACKWARDS] + ~obj->part->id, 0);
        obj->sprite->hold = 1;
        obj->baseZ = obj->pos.z = gWorld->battleMap->camera_y() * ONE_PIXEL + obj->part->homeY;

        if (obj->part->hp != 0)
        {
            path_set_end(obj, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, 0, -1);
            path_set_accel(obj, 0, 0x66);
        }

        obj->state = hero_land_from_hole;
    }
}

u32 cackletta_holes(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_holes_start;
    obj->motionSpeed = 0x100;

    return 1;
}

static void cackletta_holes_start(struct Actor *obj)
{
    sprite_set_action(obj, CACKLETTA_SIDE_DRAWS_BACK, SPRITE_CACKLETTA_SIDE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = cackletta_holes_charge;
}

static void cackletta_holes_charge(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CACKLETTA_SIDE_WINDS_UP, SPRITE_CACKLETTA_SIDE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = cackletta_holes_throw;
    }
}

static void cackletta_holes_throw(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CACKLETTA_SIDE_THROWS, SPRITE_CACKLETTA_SIDE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        effect_spawn_at(EFFECT_HOLES_THROWN, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL, obj);
        obj->state = cackletta_holes_create;
    }
}

static void cackletta_holes_laugh(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, CACKLETTA_SIDE_STANDS, SPRITE_CACKLETTA_SIDE, 0);
        obj->sprite->endMode = ANIM_LOOP;

        obj->timing = rand_below(40, mt19937_next()) + 30;
        obj->work[HOLES_EFFECT_TIMER] = rand_below(10, mt19937_next()) + 50;
        obj->state = cackletta_holes_watch;
    }
}

static void hole_ready(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, HOLE_IS_OPEN, SPRITE_HOLE, 0);
        obj->sprite->endMode = ANIM_LOOP;

        play_sound(SE_QUAKE, -1);
        REG_BUF_WINOUT = 0xC0FF;
        obj->state = hole_next_spot;
    }
}

static void hole_next_spot(struct Actor *obj)
{
    struct World *const world = gWorld; /* not used */
    const u8 *spot = obj->holeSpot;

    if (obj->part->hp != 0)
    {
        path_set_end_on_screen(obj, spot[HOLE_X], spot[HOLE_Y], 0);
        path_set_speed(obj, 0);
    }

    path_set_speed(obj, spot[HOLE_SPEED] << 2);
    obj->state = hole_wander;
}

static void hole_close(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_release(obj);
}

static void hero_land_from_hole(struct Actor *obj)
{
    struct Actor *hole = obj->target;

    path_accel_step(obj);
    if (obj->arrived)
    {
        enemy_attack_hit(hole, obj, FACE_UNKNOWN);
        obj->state = hero_out_of_hole;
    }
}

static void hero_out_of_hole(struct Actor *obj)
{
    obj->state = NULL;
}
