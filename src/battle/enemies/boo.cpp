/* Attacks of the Boos: a swoop, and an ambush. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/boo.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* a Boo, and one of its afterimages */
enum SwoopWork
{
    SWOOP_CURVE = 3 /* of its height, never negative */
};

enum AfterimageWork
{
    AFTERIMAGE_ENDS = 3 /* a bro has jumped on the Boo: it does not go on */
};

enum BooAction
{
    BOO_IS_HIT = 1,
    BOO_GETS_READY = 2,
    BOO_FLIES = 3,
    BOO_AIMS_AT_MARIO = 4, /* grins at him */
    BOO_SWOOPS = 5,        /* its tongue out */

    BOO_VANISHES_MARIO = 14,
    BOO_VANISHES_LUIGI = 15,
    BOO_APPEARS = 16,

    BOO_THREATENS = 17, /* bigger than before */
    BOO_BITES = 18,
    BOO_AIMS_AT_LUIGI = 21
};

enum BooSprite
{
    SPRITE_BOO_CARRYING = 0x4136, /* with the command block it has taken from a bro */
    SPRITE_BOO_AFTERIMAGE = 0x4137
};

/* Actions of SPRITE_BOO_CARRYING: four each, for the block of jump, hammer, hand and items (in the order of
 * STATUS_NO_*) */
enum BooCarryingAction
{
    BOO_CARRIES_BLOCK = 0,
    BOO_SHOWS_BLOCK = 4 /* at home, until it disappears */
};

/* Actions of SPRITE_BOO_AFTERIMAGE */
enum BooAfterimageAction
{
    BOO_IMAGE_SWOOPS = 0,
    BOO_IMAGE_CARRIES_BLOCK = 2 /* four */
};

/* The map shakes. */
#define EFFECT_BOO_APPEARS 0x219E

#define SE_BOO_SWOOP        0x8A
#define AFTERIMAGE_INTERVAL 3 /* frames */

static void boo_swoop_rise(struct Actor *obj);
static void boo_swoop_hover(struct Actor *obj);
static void boo_swoop_fly(struct Actor *obj);
static void boo_swoop_return(struct Actor *obj);
static void boo_swoop_fly_home(struct Actor *obj);
static void boo_afterimage_step(struct Actor *obj);
static s32 boo_swoop_on_bro(struct Actor *obj, struct Actor *partner, s32 face);
static void boo_swoop_prepare(struct Actor *obj);
static void boo_swoop_end(struct Actor *obj);
static s32 boo_swoop_on_jump(struct Actor *obj, struct Actor *partner, s32 face);
static void boo_fall(struct Actor *obj);
static void boo_ambush_vanish(struct Actor *obj);
static void boo_ambush_hide(struct Actor *obj);
static void boo_ambush_appear(struct Actor *obj);
static void boo_ambush_wind_up(struct Actor *obj);
static void boo_ambush_dash(struct Actor *obj);
static void boo_ambush_come_back(struct Actor *obj);
static void boo_ambush_end(struct Actor *obj);
static s32 boo_ambush_on_hammer(struct Actor *obj, struct Actor *partner, s32 face);

/* Works the flight to (120, 108) at height 64 out: work[SWOOP_CURVE] is the curve of its height, dh the
 * frames it takes. */
static void boo_swoop_fly_up(struct Actor *obj)
{
    s32 dx;
    s32 dy;
    s32 dz;
    s32 steps;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOO_FLIES, SAME_SPRITE, 0);
        obj->targetX = 120 * ONE_PIXEL;
        obj->targetY = 108 * ONE_PIXEL;
        obj->targetZ = 64 * ONE_PIXEL;

        dx = obj->targetX - obj->baseX;
        dy = obj->targetY - obj->baseY;
        dz = obj->targetZ - obj->baseZ;
        steps = gSqrt(dx * dx + dy * dy + dz * dz) / 0x200;

        /* Sets how fast the height grows on a parabola: made positive, at least 2 */
        s32 curve = dz / (steps * steps);

        obj->work[SWOOP_CURVE] = curve > 1 ? curve : curve < 0 ? -curve : 2;

        obj->dx = dx / ONE_PIXEL;
        obj->dy = dy / ONE_PIXEL;
        obj->dh = steps;
        obj->timer = 0;
        play_sound(SE_BOO_SWOOP, -1);

        obj->state = boo_swoop_rise;
    }
}

static void boo_swoop_rise(struct Actor *obj)
{
    s32 hero; /* 1 Mario, 2 Luigi */
    s32 action;

    obj->pos.x = obj->dx * obj->timer * ONE_PIXEL / obj->dh + obj->part->homeX;
    obj->pos.y = obj->dy * obj->timer * ONE_PIXEL / obj->dh + obj->part->homeY;
    obj->pos.z = (obj->timer * obj->timer) * obj->work[SWOOP_CURVE] + obj->part->homeZ;

    if (++obj->timer > obj->dh)
    {
        hero = -obj->target->part->id;
        action = BOO_AIMS_AT_MARIO;
        if (hero != -PART_ID_MARIO)
            action = BOO_AIMS_AT_LUIGI;
        sprite_set_action(obj, action, SAME_SPRITE, 0);

        obj->pos.x = obj->targetX;
        obj->pos.y = obj->targetY;
        obj->pos.z = obj->targetZ;
        obj->timer = 64; /* hover frames */
        sound_stop_song(SE_BOO_SWOOP);
        play_sound(SE_WIND_UP, -1);

        obj->state = boo_swoop_hover;
    }
}

/* Bobs for 64 frames, then aims at the bro and swoops. */
static void boo_swoop_hover(struct Actor *obj)
{
    struct ActorPart *dest;
    s32 dx;
    s32 dy;
    s32 steps;

    obj->baseZ += gSineTable[(obj->timer * 4) & 0xFF] / 256;
    obj->pos.z = obj->baseZ;

    if (--obj->timer == 0)
    {
        dest = obj->target->part;
        obj->targetX = dest->homeX;
        obj->targetY = dest->homeY;
        obj->targetZ = dest->homeZ;
        obj->pos.vx = obj->baseX;
        obj->pos.vy = obj->baseY;

        dx = obj->targetX - obj->baseX;
        dy = obj->targetY - obj->baseY;
        steps = gSqrt(dx * dx + dy * dy) / 256;

        /* Sets how fast the obj->baseZ grows on a parabola: made positive, at least 2 */
        s32 curve = obj->baseZ / (steps * steps);

        obj->work[SWOOP_CURVE] = curve > 1 ? curve : curve < 0 ? -curve : 2;

        obj->dx = dx / ONE_PIXEL;
        obj->dy = dy / ONE_PIXEL;
        obj->dh = steps;
        obj->dhStep = 0;

        obj->timer = 256;
        sprite_set_action(obj, BOO_SWOOPS, SAME_SPRITE, 0);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = boo_swoop_on_bro;
        obj->handlers[CONTACT_JUMP] = boo_swoop_on_jump;
        obj->arcHeight = AFTERIMAGE_INTERVAL; /* frames to the next afterimage */
        obj->ground = 4;
        obj->state = boo_swoop_fly;
        sound_stop_song(SE_WIND_UP);
        play_sound(SE_WHIRR, -1);
    }
}

/* Flies past the bro and up again, faster and faster, and leaves afterimages behind. From twice the way to
 * the bro on it comes back over the right edge. */
static void boo_swoop_fly(struct Actor *obj)
{
    struct Actor *trail;
    struct Sprite *sprite;
    s32 dist;
    s32 fromBro;
    s32 anim;

    if (obj->ground != 0)
    {
        if (--obj->arcHeight == 0)
        {
            trail = actor_spawn_child(obj, SPRITE_BOO_AFTERIMAGE, NULL);
            trail->noShadow = 1;
            trail->work[AFTERIMAGE_ENDS] = 0;
            trail->drawDepth = obj->drawDepth + 1;

            /* the afterimage copies the pose the flyer is showing */
            sprite = obj->sprite;
            if ((sprite->spriteId | ((sprite->bank + 1) << 12)) == SPRITE_BOO_CARRYING)
                anim = sprite->anim + BOO_IMAGE_CARRIES_BLOCK;
            else
                anim = BOO_IMAGE_SWOOPS;

            sprite_set_action(trail, anim, SAME_SPRITE, 0);
            trail->sprite->frame = obj->sprite->frame;
            trail->sprite->hold = 1;
            trail->state = boo_afterimage_step;
            path_set_frames(trail, 12);
            obj->arcHeight = AFTERIMAGE_INTERVAL;
            obj->ground--;
        }
    }

    /* x and y move evenly; the height is swoop.curve * (progress - frames)^2, 0 at the bro */
    obj->pos.x = (obj->dx * obj->dhStep) / obj->dh + obj->pos.vx;
    obj->pos.y = (obj->dy * obj->dhStep) / obj->dh + obj->pos.vy;
    fromBro = obj->dhStep / 256 - obj->dh;
    dist = fromBro * fromBro;
    obj->pos.z = obj->work[SWOOP_CURVE] * dist;
    obj->timer += 20;
    obj->dhStep += obj->timer;

    dist = obj->dhStep / 256;
    if (dist > obj->dh * 2)
    {
        obj->pos.x = obj->targetX = 256 * ONE_PIXEL;
        obj->pos.y = obj->targetY = obj->part->homeY;
        obj->pos.z = 300 * ONE_PIXEL;
        sound_stop_song(SE_WHIRR);

        obj->state = boo_swoop_return;
    }
}

/* Waits until the last afterimage is gone. */
static void boo_swoop_return(struct Actor *obj)
{
    struct ActorPart *part;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 steps;

    if (obj->child == NULL)
    {
        part = obj->part;
        dx = part->homeX - obj->pos.x;
        dy = part->homeY - obj->pos.y;
        dz = part->homeZ - obj->pos.z;
        steps = gSqrt(dx * dx + dy * dy) / 0x300;

        /* Sets how fast the height grows on a parabola: made positive, at least 2 */
        s32 curve = dz / (steps * steps);

        obj->work[SWOOP_CURVE] = curve > 1 ? curve : curve < 0 ? -curve : 2;

        obj->dx = dx / ONE_PIXEL;
        obj->dy = dy / ONE_PIXEL;
        obj->dh = steps;
        obj->timer = 0;
        contact_list_remove(obj);

        obj->state = boo_swoop_fly_home;
    }
}

static void boo_swoop_fly_home(struct Actor *obj)
{
    struct ActorPart *part;

    obj->pos.x = obj->dx * obj->timer * ONE_PIXEL / obj->dh + obj->targetX;
    obj->pos.y = obj->dy * obj->timer * ONE_PIXEL / obj->dh + obj->targetY;
    obj->pos.z =
        ((obj->timer - obj->dh) * (obj->timer - obj->dh)) * obj->work[SWOOP_CURVE] + obj->part->homeZ;

    if (++obj->timer > obj->dh)
    {
        part = obj->part;
        obj->pos.x = obj->baseX = part->homeX;
        obj->pos.y = obj->baseY = part->homeY;
        obj->pos.z = obj->baseZ = part->homeZ;

        if (part->enemyState != 0)
        {
            sprite_set_action(obj, obj->sprite->anim + BOO_SHOWS_BLOCK, SAME_SPRITE, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;

            obj->state = boo_swoop_end;
            sound_stop_song(SE_COMES_DOWN);
        }
        else
        {
            sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
            obj->state = NULL;
        }
    }
}

/* An afterimage jumps back to the Boo when its time is up, until the Boo is past its own place or has been
 * jumped on. */
static void boo_afterimage_step(struct Actor *obj)
{
    struct Actor *flyer;
    s32 anim;

    if (!path_advance(obj))
    {
        flyer = &obj->part->body;
        if (obj->work[AFTERIMAGE_ENDS] == 0 && flyer->pos.x < flyer->part->homeX)
        {
            obj->pos.x = obj->baseX = flyer->pos.x;
            obj->pos.y = obj->baseY = flyer->pos.y;
            obj->pos.z = obj->baseZ = flyer->pos.z;
            obj->drawDepth = obj->part->body.drawDepth + 1;

            /* copy the pose the flyer is showing */
            if ((flyer->sprite->spriteId | ((flyer->sprite->bank + 1) << 12)) == SPRITE_BOO_CARRYING)
                anim = flyer->sprite->anim + BOO_IMAGE_CARRIES_BLOCK;
            else
                anim = BOO_IMAGE_SWOOPS;

            sprite_set_action(obj, anim, SAME_SPRITE, 0);
            obj->sprite->frame = flyer->sprite->frame;
            obj->sprite->hold = 1;
            path_set_frames(obj, 12);
        }
        else
        {
            actor_release(obj);
        }
    }
}

/* Contact with the bro: when the hit has sealed something that was free before, the Boo carries it (action
 * 0-3: jump, hammer, hand, items). */
static s32 boo_swoop_on_bro(struct Actor *obj, struct Actor *partner, s32 face)
{
    struct Actor *target = obj->target;
    u16 *status = &target->part->status;
    u16 newSeals = ~(*status & STATUS_SEALED);
    s16 action;

    enemy_attack_hit(obj, target, FACE_UNKNOWN);
    obj->state = boo_swoop_fly;

    newSeals &= *status & STATUS_SEALED;
    if (newSeals != 0)
    {
        newSeals >>= STATUS_SEALED_SHIFT;
        action = 0;
        while (!(newSeals & (1 << action)))
            action++;

        sprite_set_action(obj, action, SPRITE_BOO_CARRYING, 0);
        obj->part->enemyState = 1;
        play_sound(SE_COMES_DOWN, -1);
    }

    return 0;
}

/* The Boo flies up to the middle of the screen, hovers and swoops down on the bro along a parabola; it can be
 * jumped on. A hit can seal one of the bro's attacks or his items, and then the Boo flies home with it. */
u32 boo_swoop_start(struct Actor *obj)
{
    obj->state = boo_swoop_prepare;
    return 1;
}

static void boo_swoop_prepare(struct Actor *obj)
{
    sprite_set_action(obj, BOO_GETS_READY, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->part->enemyState = 0;
    obj->state = boo_swoop_fly_up;
}

/* The Boo vanishes, appears behind the bro and rams him from there; it can be hit with the hammer. */
u32 boo_ambush_start(struct Actor *obj)
{
    obj->state = boo_ambush_vanish;
    return 1;
}

static void boo_swoop_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}

/* A bro has jumped on it: the afterimages end and it falls. */
static s32 boo_swoop_on_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    struct Actor *node;
    u32 result;

    result = enemy_hit_by_jump(obj, partner, face);
    if (result == 0)
    {
        for (node = obj->child; node != NULL; node = node->child)
            node->work[AFTERIMAGE_ENDS] = 1;

        obj->state = boo_fall;
        sound_stop_song(SE_WHIRR);
        result = 0;
    }

    return result;
}

static void boo_fall(struct Actor *obj)
{
    s32 remaining = obj->pos.z - 2 * ONE_PIXEL;

    obj->pos.z = remaining;
    if (remaining <= 0)
    {
        obj->pos.z = 0;
        obj->state = enemy_go_home_when_there;
    }
}

static void boo_ambush_vanish(struct Actor *obj)
{
    sprite_set_action(obj, -obj->target->part->id + (BOO_VANISHES_MARIO + PART_ID_MARIO), SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    play_sound(SE_VANISH, -1);
    obj->state = boo_ambush_hide;
}

static void boo_ambush_hide(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        path_set_frames(obj, 32);
        obj->pos.x = obj->target->part->homeX + 32 * ONE_PIXEL;
        obj->baseX = obj->pos.x;
        obj->pos.y = obj->target->part->homeY;
        obj->baseY = obj->pos.y;
        obj->pos.z = obj->target->part->homeZ + 8 * ONE_PIXEL;
        obj->baseZ = obj->pos.z;

        sprite_hide(obj->sprite);
        sound_stop_song(SE_VANISH);

        obj->state = boo_ambush_appear;
    }
}

static void boo_ambush_appear(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        sprite_set_action(obj, BOO_APPEARS, SAME_SPRITE, 0);
        sprite_show(obj->sprite);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        effect_spawn_at(EFFECT_BOO_APPEARS, 0, 0, 0, NULL);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = boo_ambush_on_hammer;
        play_sound(SE_APPARITION, -1);

        obj->state = boo_ambush_wind_up;
    }
}

static void boo_ambush_wind_up(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOO_THREATENS, SAME_SPRITE, 0);
        path_set_frames(obj, 16);
        obj->drawDepth = obj->target->drawDepth + 1;
        sound_stop_song(SE_APPARITION);

        obj->state = boo_ambush_dash;
    }
}

static void boo_ambush_dash(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        path_set_end(obj, -32, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, 0x100);
        path_set_speed(obj, 0x200);
        sprite_set_action(obj, BOO_BITES, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        play_sound(SE_ENEMY_STRIKE, -1);

        obj->state = boo_ambush_come_back;
    }
}

static void boo_ambush_come_back(struct Actor *obj)
{
    struct ActorPart *part;

    if (path_step(obj) == 0)
    {
        contact_list_remove(obj);
        part = obj->part;
        obj->pos.x = 256 * ONE_PIXEL;
        obj->baseX = 256 * ONE_PIXEL;
        obj->baseY = obj->pos.y = part->homeY;
        obj->baseZ = obj->pos.z = part->homeZ;

        sprite_set_action(obj, BOO_FLIES, SAME_SPRITE, 0);
        path_set_end(obj, part->homeX / ONE_PIXEL, part->homeY / ONE_PIXEL, part->homeZ / ONE_PIXEL, 0x100);
        path_set_speed(obj, 0x300);
        sound_stop_song(SE_ENEMY_STRIKE);

        obj->state = boo_ambush_end;
    }
}

static void boo_ambush_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 boo_ambush_on_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = enemy_hit_by_hammer(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    path_set_speed(obj, 0x300);
    sprite_set_action(obj, BOO_IS_HIT, SAME_SPRITE, 0);
    obj->motionLeft = 0;

    return CONTACT_PARRIED;
}
