/* Attacks of Cackletta in her first battle: lightning on one hero after the other or on both, bats that fly
 * in rows, and dark holes that wander about until a hero falls in. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/bros/hero_inline.h"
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

/* From the side, one hand raised: she throws the holes. The pictures hardly differ. */
enum CacklettaSideAction
{
    CACKLETTA_SIDE_STANDS = 0,
    CACKLETTA_SIDE_DRAWS_BACK = 2,
    CACKLETTA_SIDE_WINDS_UP = 3,
    CACKLETTA_SIDE_THROWS = 4,
    CACKLETTA_SIDE_RECOVERS = 5
};

/* From the front: thunder and bats */
enum CacklettaAction
{
    CACKLETTA_STANDS = 0,
    CACKLETTA_WINDS_UP_MARIO = 2,  /* laughs */
    CACKLETTA_POINTS_AT_MARIO = 3, /* one arm stretched out */
    CACKLETTA_LOWERS_ARM_MARIO = 4,

    CACKLETTA_WINDS_UP_LUIGI = 5,
    CACKLETTA_POINTS_AT_LUIGI = 6, /* the other arm */
    CACKLETTA_LOWERS_ARM_LUIGI = 7,

    CACKLETTA_WINDS_UP_BOTH = 8,
    CACKLETTA_POINTS_AT_BOTH = 9,
    CACKLETTA_LOWERS_ARMS_BOTH = 10,
    CACKLETTA_WRAPS_UP = 11,
    CACKLETTA_DISSOLVES = 12 /* into bats */
};

enum HoleAction
{
    HOLE_OPENS = 0,
    HOLE_IS_OPEN = 1,
    HOLE_CLOSES = 2
};

enum CacklettaThunderAction
{
    THUNDER_COMES_DOWN = 1,
    THUNDER_STRIKES = 2,
    THUNDER_FADES = 3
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

/* Counts progress up to PATH_END in the given number of frames (path_advance_flagged). */
#define START_WAIT(obj, frames)                   \
    if ((obj)->part->hp != 0)                     \
    {                                             \
        (obj)->motionStart = PATH_END / (frames); \
        (obj)->progress = 0;                      \
        (obj)->flags.arrived = 0;                 \
    }

/* Sends a bat to a place on the screen. */
#define BAT_FLY_TO(obj, map, x, y, z, speed)                                                      \
    if ((obj)->part->hp != 0)                                                                     \
    {                                                                                             \
        path_set_end(obj, battle_map_camera_x(map) + (x), battle_map_camera_y(map) + (y), z, -1); \
        path_set_speed(obj, speed);                                                               \
    }

/* The state of a bat that is on its way: once there it flies on, and that is the state `next`. */
#define BAT_FLY_ON(obj, x, y, z, speed, next)                     \
    {                                                             \
        struct World **world = &gWorld;                           \
                                                                  \
        path_step(obj);                                           \
        if ((obj)->flags.arrived)                                 \
        {                                                         \
            BAT_FLY_TO(obj, world_focus(*world), x, y, z, speed); \
            (obj)->state = next;                                  \
        }                                                         \
    }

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

/* ==========================================================================
 * The dark holes
 * ========================================================================== */

void cackletta_holes_create(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_ONCE(obj, CACKLETTA_SIDE_RECOVERS, SPRITE_CACKLETTA_SIDE);

        child = actor_spawn_child(obj, SPRITE_HOLE, NULL);
        child->flags.noShadow = 1;
        child->flags.ownDepth = 1;
        child->state = hole_open;
        hole_open(child);
        child->link.holeSpot = gHoleSpots[0][0];
        child->vz = 0;

        child = actor_spawn_child(obj, SPRITE_HOLE, NULL);
        child->flags.noShadow = 1;
        child->flags.ownDepth = 1;
        child->state = hole_open;
        hole_open(child);
        child->link.holeSpot = gHoleSpots[1][0];
        child->vz = 1;

        play_sound(SE_THUNDER_HOLE, -1);
        effect_spawn_at(EFFECT_HOLES, POS_PX(obj), obj);
        obj->state = cackletta_holes_laugh;
    }
}

/* A hole with a hero in it is drawn in two halves, one behind and one in front of them; the other hole keeps
 * out of the way. */
void cackletta_holes_watch(struct Actor *obj)
{
    struct Actor *hole;
    struct Actor *other;
    struct Sprite *back;
    s32 soundTimer;
    s32 heroIn;

    if (obj->child == NULL)
    {
        obj->state = NULL;
        return;
    }

    soundTimer = obj->u.timing - 1;
    obj->u.timing = soundTimer;

    if ((soundTimer << 16) < 0)
    {
        play_sound(SE_THUNDER_HOLE, -1);
        obj->u.timing = RANDOM(40) + 30;
    }

    if (--obj->work.holes.effectTimer < 0)
    {
        effect_spawn_at(EFFECT_HOLES, POS_PX(obj), obj);
        obj->work.holes.effectTimer = RANDOM(10) + 50;
    }

    /* bit 0: a hero is in the first hole, bit 1: one is in the second */
    heroIn = 0;
    hole = obj->child;

    back = hole->work.hole.back;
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
    if (other != NULL && other->work.hole.back != NULL)
    {
        struct Sprite *otherBack = other->work.hole.back;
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
            if (obj->child->posY < obj->child->child->posY)
                obj->child->child->sprite->depth = obj->child->sprite->depth - 3;
            else
                obj->child->child->sprite->depth = obj->child->sprite->depth + 1;
        }
        break;

    case 2:
        if (obj->child->child->posY < obj->child->posY)
            obj->child->sprite->depth = obj->child->child->sprite->depth - 3;
        else
            obj->child->sprite->depth = obj->child->child->sprite->depth + 1;
        break;
    }
}

void hole_open(struct Actor *obj)
{
    obj->target = NULL;
    obj->work.hole.back = NULL;
    PLAY_SPRITE_ONCE(obj, HOLE_OPENS, SPRITE_HOLE);
    obj->vx = RANDOM(0) + 20; /* flights to go */
    obj->vy = 0;
    obj->drawGroup = 127;

    obj->state = hole_ready;
}

/* Takes the first hero on the ground who is close enough (an ellipse of 10 by 5 pixels); else it goes on to
 * one of the spots the last one leads to, 20 times (vx). vz tells which of the two holes it is. */
void hole_wander(struct Actor *obj)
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

        if (hero->mode.side != SIDE_HERO)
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
        obj->work.hole.back = back;
        back->oam.objMode = OBJ_MODE_BLEND;
        back->x = obj->sprite->x;
        back->y = obj->sprite->y;
        back->depth = hero->sprite->depth - 1;

        REG_BUF_BLDALPHA = BLDALPHA_BLEND(0, 16);
        obj->target = hero;
        hero->target = obj;
        hero->motionSpeed = obj->motionSpeed;

        if (ACTOR_ACTIVE(hero))
            hero->state = hero_fall_into_hole;
        break;
    }

    if (obj->flags.arrived)
    {
        if (obj->vx != 0)
        {
            const u8 *spot = obj->link.holeSpot;
            s32 i;
            u32 count;

            for (i = HOLE_NEXT, count = 1; spot[i] != HOLE_NEXT_END; i++, count++)
            {
                if (RANDOM(count) == 0)
                    obj->link.holeSpot = gHoleSpots[obj->vz][spot[i]];
            }

            obj->vx--;
            obj->vy = 0;
            if (ACTOR_ACTIVE(obj))
                obj->state = hole_next_spot;
        }
        else
        {
            PLAY_SPRITE_ONCE(obj, HOLE_CLOSES, SPRITE_HOLE);
            obj->state = hole_close;
        }
    }
}

void hero_fall_into_hole(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *hole = obj->target;

    obj->posZ += obj->dh;
    obj->dh -= FIXED(0.2);

    if (obj->sprite->y >= hole->sprite->y + 32)
    {
        sprite_hide(obj->sprite);

        if (gWorld->brosFlags.carrying)
        {
            struct Actor *otherHero = luigi;

            if (obj != mario)
                otherHero = mario;
            sprite_hide(otherHero->sprite);
        }

        hidden_sprite_release(hole->work.hole.back);
        hole->work.hole.back = NULL;
        obj->target = &hole->part->body;
        hole->target = NULL;

        obj->state = hero_drop_from_hole;
    }
}

void hero_drop_from_hole(struct Actor *obj)
{
    struct World *world = gWorld;

    if (obj->target->child == NULL)
    {
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, 8);
        PLAY_SPRITE(obj, ONLY_ACTION,
                    gHeroPoseSprites[world->brosFlags.carrying][0][HURT_BACKWARDS] + ~obj->part->id);
        obj->sprite->flags.hold = 1;
        obj->baseZ = obj->posZ = PIXELS(battle_map_camera_y(gWorld->battleMap)) + obj->part->homeY;

        if (obj->part->hp != 0)
        {
            path_set_end(obj, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), 0, -1);
            path_set_accel(obj, 0, FIXED(0.4));
        }

        obj->state = hero_land_from_hole;
    }
}

void hero_land_from_hole(struct Actor *obj)
{
    struct Actor *hole = obj->target;

    path_accel_step(obj);
    if (obj->flags.arrived)
    {
        enemy_attack_hit(hole, obj, FACE_UNKNOWN);
        obj->state = hero_out_of_hole;
    }
}

void hole_close(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_release(obj);
}

void hole_next_spot(struct Actor *obj)
{
    struct World *world = gWorld;
    const u8 *spot = obj->link.holeSpot;

    if (obj->part->hp != 0)
    {
        u8 offX = spot[HOLE_X];
        u8 offY = spot[HOLE_Y];

        path_set_end(obj, battle_map_camera_x(world->battleMap) + offX,
                     battle_map_camera_y(battle_map()) + offY, 0, -1);
        path_set_speed(obj, 0);
    }

    path_set_speed(obj, spot[HOLE_SPEED] << 2);
    obj->state = hole_wander;
}

void hole_ready(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_LOOP(obj, HOLE_IS_OPEN, SPRITE_HOLE);
        play_sound(SE_QUAKE, -1);
        REG_BUF_WINOUT = 0xC0FF;
        obj->state = hole_next_spot;
    }
}

void cackletta_holes_laugh(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_LOOP(obj, CACKLETTA_SIDE_STANDS, SPRITE_CACKLETTA_SIDE);
        obj->u.timing = RANDOM(40) + 30;
        obj->work.holes.effectTimer = RANDOM(10) + 50;
        obj->state = cackletta_holes_watch;
    }
}

u32 cackletta_holes(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_holes_start;
    obj->motionSpeed = FIXED(1);

    return 1;
}

void hero_out_of_hole(struct Actor *obj)
{
    obj->state = NULL;
}

void cackletta_holes_start(struct Actor *obj)
{
    PLAY_SPRITE_ONCE(obj, CACKLETTA_SIDE_DRAWS_BACK, SPRITE_CACKLETTA_SIDE);
    obj->state = cackletta_holes_charge;
}

void cackletta_holes_charge(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_ONCE(obj, CACKLETTA_SIDE_WINDS_UP, SPRITE_CACKLETTA_SIDE);
        obj->state = cackletta_holes_throw;
    }
}

void cackletta_holes_throw(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_ONCE(obj, CACKLETTA_SIDE_THROWS, SPRITE_CACKLETTA_SIDE);
        effect_spawn_at(EFFECT_HOLES_THROWN, POS_PX(obj), obj);
        obj->state = cackletta_holes_create;
    }
}

/* ==========================================================================
 * The lightning
 * ========================================================================== */

void cackletta_thunder_start(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *hero = obj->target;

    if (obj->work.thunder.windUp != 0)
    {
        if (hero == mario)
        {
            PLAY_SPRITE_ONCE(obj, CACKLETTA_WINDS_UP_MARIO, SPRITE_CACKLETTA_FRONT);
        }
        else
        {
            PLAY_SPRITE_ONCE(obj, CACKLETTA_WINDS_UP_LUIGI, SPRITE_CACKLETTA_FRONT);
        }
    }

    effect_spawn_at(EFFECT_THUNDER_POINT, POS_PX(obj), obj);
    obj->state = cackletta_thunder_point;
}

void cackletta_thunder_lower(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *hero = obj->target;

    if (obj->sprite->flags.animDone)
    {
        if (hero == mario)
        {
            PLAY_SPRITE_ONCE(obj, CACKLETTA_LOWERS_ARM_MARIO, SPRITE_CACKLETTA_FRONT);
        }
        else
        {
            PLAY_SPRITE_ONCE(obj, CACKLETTA_LOWERS_ARM_LUIGI, SPRITE_CACKLETTA_FRONT);
        }

        START_WAIT(obj, 1);
        obj->state = cackletta_thunder_flash;
    }
}

void cackletta_thunder_flash(struct Actor *obj)
{
    path_advance_flagged(obj);
    if (obj->flags.arrived)
    {
        effect_spawn_at(EFFECT_THUNDER_FLASH, POS_PX(obj), obj);
        if (obj->part->hp != 0)
        {
            obj->motionStart = UDIV(PATH_END, 40);
            obj->progress = 0;
            obj->flags.arrived = 0;
        }

        obj->state = cackletta_thunder_strike;
    }
}

void cackletta_thunder_other_hero(struct Actor *obj)
{
    u8 unused[4];
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = obj->target;

    path_advance_flagged(obj);
    if (obj->sprite->anim != CACKLETTA_STANDS && obj->sprite->flags.animDone)
        PLAY(obj, CACKLETTA_STANDS);
    if (obj->flags.arrived)
    {
        if (target == mario && luigi->mode.side == SIDE_HERO)
            target = luigi;
        else if (target == luigi && mario->mode.side == SIDE_HERO)
            target = mario;
        else
            target = NULL;

        if (target != NULL)
        {
            struct Actor *child;

            obj->target = target;
            child = actor_spawn_child(obj, SPRITE_THUNDER, target);
            child->state = thunder_second_start;
            thunder_second_start(child);
        }

        obj->state = cackletta_thunder_end;
    }
}

void thunder_second_start(struct Actor *obj)
{
    obj->posY += ONE_PIXEL;
    obj->posZ = PIXELS(38);

    if (obj->part->hp != 0)
    {
        obj->motionStart = UDIV(PATH_END, 24);
        obj->progress = 0;
        obj->flags.arrived = 0;
    }

    obj->state = thunder_second_appear;
}

void cackletta_thunder_end(struct Actor *obj)
{
    if (obj->sprite->anim != CACKLETTA_STANDS)
    {
        if (!obj->sprite->flags.animDone)
            return;
        PLAY(obj, CACKLETTA_STANDS);
    }

    if (obj->child == NULL)
        obj->state = NULL;
}

void cackletta_thunder_strike(struct Actor *obj)
{
    struct Actor *hero = obj->target;

    path_advance_flagged(obj);
    if (obj->flags.arrived)
    {
        struct Actor *child = actor_spawn_child(obj, SPRITE_THUNDER, hero);

        child->state = thunder_first_appear;
        child->state(child);
        START_WAIT(obj, 1);
        obj->state = cackletta_thunder_other_hero;
    }
}

void cackletta_thunder_point(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *hero = obj->target;

    if (obj->work.thunder.windUp == 0 || obj->sprite->flags.animDone)
    {
        play_sound(SE_LANDING, -1);

        if (hero == mario)
        {
            PLAY_SPRITE_ONCE(obj, CACKLETTA_POINTS_AT_MARIO, SPRITE_CACKLETTA_FRONT);
            obj->state = cackletta_thunder_lower;
        }
        else
        {
            PLAY_SPRITE_ONCE(obj, CACKLETTA_POINTS_AT_LUIGI, SPRITE_CACKLETTA_FRONT);
            obj->state = cackletta_thunder_lower;
        }
    }
}

/* The argument: whether she raises her arm first. */
u32 cackletta_thunder(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_thunder_start;
    obj->motionSpeed = FIXED(1);

    return 1;
}

void thunder_second_appear(struct Actor *obj)
{
    path_advance_flagged(obj);
    if (obj->flags.arrived)
    {
        PLAY_SPRITE_ONCE(obj, THUNDER_COMES_DOWN, SPRITE_THUNDER);
        play_sound(SE_THUNDER_HOLE, -1);
        obj->state = thunder_second_strike;
    }
}

void thunder_first_appear(struct Actor *obj)
{
    obj->posY += ONE_PIXEL;
    obj->posZ = PIXELS(38);
    PLAY_SPRITE_ONCE(obj, THUNDER_COMES_DOWN, SPRITE_THUNDER);
    play_sound(SE_THUNDER_HOLE, -1);

    obj->state = thunder_first_strike;
}

void thunder_second_strike(struct Actor *obj)
{
    struct Actor *hero = obj->target;

    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_ONCE(obj, THUNDER_STRIKES, SPRITE_THUNDER);
        effect_spawn_at(EFFECT_THUNDER_STRIKES, TO_PIXELS(hero->posX), TO_PIXELS(hero->posY), 0, hero);
        obj->state = thunder_second_burn;
    }
}

void thunder_first_strike(struct Actor *obj)
{
    struct Actor *hero = obj->target;

    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_ONCE(obj, THUNDER_STRIKES, SPRITE_THUNDER);
        effect_spawn_at(EFFECT_THUNDER_STRIKES, TO_PIXELS(hero->posX), TO_PIXELS(hero->posY), 0, hero);
        obj->state = thunder_first_burn;
    }
}

void thunder_second_burn(struct Actor *obj)
{
    struct Actor *hero = obj->target;

    if (hero->baseZ == 0 && (hero->mode.side == SIDE_HERO && hero->mode.hold == 0))
        enemy_attack_hit(obj, hero, FACE_UNKNOWN);
    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_ONCE(obj, THUNDER_FADES, SPRITE_THUNDER);
        obj->state = thunder_second_vanish;
    }
}

void thunder_first_burn(struct Actor *obj)
{
    struct Actor *hero = obj->target;

    if (hero->baseZ == 0 && (hero->mode.side == SIDE_HERO && hero->mode.hold == 0))
        enemy_attack_hit(obj, hero, FACE_UNKNOWN);
    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_ONCE(obj, THUNDER_FADES, SPRITE_THUNDER);
        obj->state = thunder_first_vanish;
    }
}

void thunder_second_vanish(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_release(obj);
}

void thunder_first_vanish(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_release(obj);
}

void cackletta_thunder_both_lower(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_ONCE(obj, CACKLETTA_LOWERS_ARMS_BOTH, SPRITE_CACKLETTA_FRONT);
        START_WAIT(obj, 1);
        obj->state = cackletta_thunder_both_strike;
    }
}

void cackletta_thunder_both_strike(struct Actor *obj)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *mario = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *luigi = &luigiPart->body;
    struct Actor *strike;

    path_advance_flagged(obj);
    if (obj->flags.arrived)
    {
        effect_spawn_at(EFFECT_THUNDER_FLASH, POS_PX(obj), obj);

        if (marioPart->body.mode.side == SIDE_HERO)
        {
            obj->target = mario;
            strike = actor_spawn_child(obj, SPRITE_THUNDER, mario);
            strike->state = thunder_both_start;
            strike->state(strike);
        }

        if (luigiPart->body.mode.side == SIDE_HERO)
        {
            obj->target = luigi;
            strike = actor_spawn_child(obj, SPRITE_THUNDER, luigi);
            strike->state = thunder_both_start;
            strike->state(strike);
        }

        obj->state = cackletta_thunder_both_end;
    }
}

void thunder_both_strike(struct Actor *obj)
{
    struct Actor *hero = obj->target;

    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_ONCE(obj, THUNDER_STRIKES, SPRITE_THUNDER);
        effect_spawn_at(EFFECT_THUNDER_STRIKES, TO_PIXELS(hero->posX), TO_PIXELS(hero->posY), 0, hero);
        if (hero->baseZ == 0 && (hero->mode.side == SIDE_HERO && hero->mode.hold == 0))
            enemy_attack_hit(obj, hero, FACE_UNKNOWN);
        obj->state = thunder_both_burn;
    }
}

void thunder_both_burn(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_ONCE(obj, THUNDER_FADES, SPRITE_THUNDER);
        obj->state = thunder_both_vanish;
    }
}

void thunder_both_start(struct Actor *obj)
{
    obj->posY += ONE_PIXEL;
    obj->posZ = PIXELS(38);

    if (obj->part->hp != 0)
    {
        obj->motionStart = UDIV(PATH_END, 40);
        obj->progress = 0;
        obj->flags.arrived = 0;
    }

    obj->state = thunder_both_appear;
}

void cackletta_thunder_both_end(struct Actor *obj)
{
    if (obj->sprite->anim != CACKLETTA_STANDS)
    {
        if (!obj->sprite->flags.animDone)
            return;
        PLAY_SPRITE_LOOP(obj, CACKLETTA_STANDS, SPRITE_CACKLETTA_FRONT);
    }

    if (obj->child == NULL)
        obj->state = NULL;
}

/* The argument: whether she raises her arms first. */
u32 cackletta_thunder_both(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_thunder_both_start;
    obj->motionSpeed = FIXED(1);

    return 1;
}

void thunder_both_vanish(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_release(obj);
}

void thunder_both_appear(struct Actor *obj)
{
    path_advance_flagged(obj);
    if (obj->flags.arrived)
    {
        PLAY_SPRITE_ONCE(obj, THUNDER_COMES_DOWN, SPRITE_THUNDER);
        play_sound(SE_THUNDER_HOLE, -1);
        obj->state = thunder_both_strike;
    }
}

void cackletta_thunder_both_start(struct Actor *obj)
{
    if (obj->work.thunder.windUp != 0)
    {
        PLAY_SPRITE_ONCE(obj, CACKLETTA_WINDS_UP_BOTH, SPRITE_CACKLETTA_FRONT);
    }

    effect_spawn_at(EFFECT_THUNDER_POINT, POS_PX(obj), obj);
    obj->state = cackletta_thunder_both_point;
}

void cackletta_thunder_both_point(struct Actor *obj)
{
    if (obj->work.thunder.windUp == 0 || obj->sprite->flags.animDone)
    {
        play_sound(SE_LANDING, -1);
        PLAY_SPRITE_ONCE(obj, CACKLETTA_POINTS_AT_BOTH, SPRITE_CACKLETTA_FRONT);
        obj->state = cackletta_thunder_both_lower;
    }
}

/* ==========================================================================
 * The bats
 * ========================================================================== */

/* vx counts for the bats that fly at Mario, vy for those at Luigi: bats left << 8 | frames to the next. vz is
 * the time to the next bat that flies between them. */
void cackletta_bats_prepare(struct Actor *obj)
{
    s32 period;
    s32 phase;
    s32 half;
    s32 phaseB;

    if (obj->sprite->flags.animDone)
    {
        sprite_hide(obj->sprite);
        if (obj->part->hp != 0)
        {
            obj->motionStart = UDIV(PATH_END, 32);
            obj->progress = 0;
            obj->flags.arrived = 0;
        }

        period = RANDOM(20) + 70;
        phase = RANDOM(period);
        obj->vx = ((RANDOM(1) + 3) << 8) | (period - phase);
        half = period / 2;
        phaseB = phase - half;

        if (phase < half)
            phaseB = phase + half;
        phase = phaseB;
        obj->vy = ((RANDOM(1) + 3) << 8) | (period - phase);
        obj->vz = RANDOM(15) + 35;

        obj->state = cackletta_bats_send;
    }
}

void cackletta_bats_send(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *shot;
    s32 delay;

    path_advance_flagged(obj);
    if (obj->flags.arrived)
    {
        if ((u8)obj->vx != 0)
        {
            obj->vx--;
        }
        else if (obj->vx & 0xFF00)
        {
            obj->vx -= FIXED(1);

            delay = RANDOM(20) + 70;
            obj->vx = delay + obj->vx;
            delay = RANDOM(15) + 35;
            obj->vz = delay + obj->vz;
            obj->target = mario;
            shot = actor_spawn_child(obj, FX_SPRITE_BAT, NULL);
            shot->state = bat_mario_start;
            shot->state(shot);
        }

        if ((u8)obj->vy != 0)
        {
            obj->vy--;
        }
        else if (obj->vy & 0xFF00)
        {
            obj->vy -= FIXED(1);
            delay = RANDOM(20) + 70;
            obj->vy = delay + obj->vy;
            delay = RANDOM(15) + 35;
            obj->vz = delay + obj->vz;
            obj->target = luigi;
            shot = actor_spawn_child(obj, FX_SPRITE_BAT, NULL);
            shot->state = bat_luigi_start;
            shot->state(shot);
        }

        if (obj->vz != 0)
        {
            obj->vz -= 1;
        }
        else if (obj->vx != 0 && obj->vy != 0)
        {
            delay = RANDOM(15) + 35;
            obj->vz = delay + obj->vz;
            obj->target = NULL;
            shot = actor_spawn_child(obj, FX_SPRITE_BAT, NULL);
            shot->state = bat_middle_start;
            shot->state(shot);
        }

        if ((obj->vx | obj->vy | obj->vz) == 0)
            obj->state = cackletta_bats_end;
    }
}

void bat_mario_start(struct Actor *obj)
{
    obj->posX = PIXELS(battle_map_camera_x(gWorld->battleMap)) + PIXELS(256);
    obj->baseX = obj->posX;
    obj->posZ = PIXELS(120);
    obj->baseZ = PIXELS(120);
    obj->showFlags.shadow = 1;
    BAT_FLY_TO(obj, gWorld->battleMap, 224, 92, 60, FIXED(1.25));
    play_sound(SE_WIND_UP, -1);
    play_sound(SE_ENEMY_FLAP, -1);

    obj->state = bat_mario_hover;
}

/* Down at the hero it is meant for; without one it only passes. */
#define BAT_DIVE(obj, toX, toY, nextState)                                   \
    {                                                                        \
        struct World **world = &gWorld;                                      \
        struct Actor *partner = obj->target;                                 \
                                                                             \
        path_step(obj);                                                      \
        if (obj->flags.arrived)                                              \
        {                                                                    \
            if (partner != NULL)                                             \
            {                                                                \
                contact_list_add(obj, NULL);                                 \
            }                                                                \
                                                                             \
            BAT_FLY_TO(obj, world_focus(*world), toX, toY, 10, FIXED(2.75)); \
            obj->state = nextState;                                          \
        }                                                                    \
    }

void bat_mario_dive(struct Actor *obj)
{
    BAT_DIVE(obj, BRO_PLACE_X(true), BRO_PLACE_Y(true), bat_mario_leave);
}

void bat_luigi_start(struct Actor *obj)
{
    obj->posX = PIXELS(battle_map_camera_x(gWorld->battleMap)) + PIXELS(256);
    obj->baseX = obj->posX;
    obj->posZ = PIXELS(120);
    obj->baseZ = PIXELS(120);
    BAT_FLY_TO(obj, gWorld->battleMap, 210, 124, 60, FIXED(1.25));
    play_sound(SE_WIND_UP, -1);
    play_sound(SE_ENEMY_FLAP, -1);

    obj->state = bat_luigi_hover;
}

void bat_luigi_dive(struct Actor *obj)
{
    BAT_DIVE(obj, BRO_PLACE_X(false), BRO_PLACE_Y(false), bat_luigi_leave);
}

void bat_middle_start(struct Actor *obj)
{
    obj->posX = PIXELS(battle_map_camera_x(gWorld->battleMap)) + PIXELS(256);
    obj->baseX = obj->posX;
    obj->posZ = PIXELS(120);
    obj->baseZ = PIXELS(120);
    BAT_FLY_TO(obj, gWorld->battleMap, 217, 108, 60, FIXED(0.75));
    play_sound(SE_WIND_UP, -1);
    play_sound(SE_ENEMY_FLAP, -1);

    obj->state = bat_middle_hover;
}

void bat_middle_hover(struct Actor *obj)
{
    BAT_FLY_ON(obj, 177, 108, 24, FIXED(1), bat_middle_near);
}

void bat_luigi_leave(struct Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
        actor_release(obj);
}

void bat_luigi_hover(struct Actor *obj)
{
    BAT_FLY_ON(obj, 170, 124, 24, FIXED(1.5), bat_luigi_near);
}

void bat_mario_leave(struct Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
        actor_release(obj);
}

void bat_mario_hover(struct Actor *obj)
{
    BAT_FLY_ON(obj, 184, 92, 24, FIXED(1.5), bat_mario_near);
}

/* She does not come back. */
void cackletta_bats_end(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        part_release(obj->part);
        part_leave_ring(obj->part);
    }
}

u32 cackletta_bats(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_bats_start;
    obj->motionSpeed = FIXED(1);

    return 1;
}

void bat_middle_near(struct Actor *obj)
{
    BAT_FLY_ON(obj, 137, 108, 10, FIXED(1.25), bat_middle_dive);
}

void bat_luigi_near(struct Actor *obj)
{
    BAT_FLY_ON(obj, 130, 124, 10, FIXED(2), bat_luigi_dive);
}

void bat_mario_near(struct Actor *obj)
{
    BAT_FLY_ON(obj, 144, 92, 10, FIXED(2), bat_mario_dive);
}

void cackletta_bats_start(struct Actor *obj)
{
    PLAY_SPRITE_ONCE(obj, CACKLETTA_WRAPS_UP, SPRITE_CACKLETTA_FRONT);
    obj->state = cackletta_bats_dissolve;
}

void bat_middle_dive(struct Actor *obj)
{
    BAT_FLY_ON(obj, 47, 108, 10, FIXED(1.3), bat_middle_leave);
}

void cackletta_bats_dissolve(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY_SPRITE_ONCE(obj, CACKLETTA_DISSOLVES, SPRITE_CACKLETTA_FRONT);
        play_sound(SE_APPARITION, -1);
        effect_spawn_at(EFFECT_BATS_SWIRL_UP, POS_PX(obj), obj);
        obj->state = cackletta_bats_prepare;
    }
}

void bat_middle_leave(struct Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
        actor_release(obj);
}
