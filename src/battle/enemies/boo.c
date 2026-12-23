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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum BooAction
{
    BOO_IS_HIT = 1,
    BOO_GETS_READY = 2,
    BOO_FLIES = 3,
    BOO_AIMS_AT_MARIO = 4, /* grins at him */
    BOO_SWOOPS = 5, /* its tongue out */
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

#define SE_BOO_SWOOP 0x8A
#define AFTERIMAGE_INTERVAL 3 /* frames */

/* Sets how fast the height grows on a parabola: made positive, at least 2 */
#define SET_ARC_CURVE(obj, value)                 \
    {                                             \
        s32 curve = value;                        \
        s32 *arcCurve = &(obj)->work.swoop.curve; \
                                                  \
        if (curve <= 1)                           \
        {                                         \
            if (curve < 0)                        \
                curve = -curve;                   \
            else                                  \
                curve = 2;                        \
        }                                         \
        *arcCurve = curve;                        \
    }

/* Works the flight to (120, 108) at height 64 out: work.swoop.curve is the curve of its height, dh the
 * frames it takes. */
void boo_swoop_fly_up(struct Actor *obj)
{
    s32 dx;
    s32 dy;
    s32 dz;
    s32 steps;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOO_FLIES, 0, 0);
        obj->targetX = PIXELS(120);
        obj->targetY = PIXELS(108);
        obj->targetZ = PIXELS(64);
        dx = obj->targetX - obj->baseX;
        dy = obj->targetY - obj->baseY;
        dz = obj->targetZ - obj->baseZ;
        steps = SQRT(dx * dx + dy * dy + dz * dz) / 0x200;
        SET_ARC_CURVE(obj, dz / (steps * steps))
        obj->u.dx = TO_PIXELS(dx);
        obj->dy = TO_PIXELS(dy);
        obj->dh = steps;
        obj->timer = 0;
        play_sound(SE_BOO_SWOOP, -1);
        obj->state = boo_swoop_rise;
    }
}

void boo_swoop_rise(struct Actor *obj)
{
    s32 hero; /* 1 Mario, 2 Luigi */
    s32 action;

    obj->posX = PIXELS(obj->u.dx * obj->timer) / obj->dh + obj->part->homeX;
    obj->posY = PIXELS(obj->dy * obj->timer) / obj->dh + obj->part->homeY;
    obj->posZ = (obj->timer * obj->timer) * obj->work.swoop.curve + obj->part->homeZ;
    if (++obj->timer > obj->dh)
    {
        hero = -obj->target->part->id;
        action = BOO_AIMS_AT_MARIO;
        if (hero != -PART_ID_MARIO)
            action = BOO_AIMS_AT_LUIGI;
        sprite_set_action(obj, action, 0, 0);
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        obj->timer = 0x40; /* hover frames */
        sound_stop_song(SE_BOO_SWOOP);
        play_sound(SE_WIND_UP, -1);
        obj->state = boo_swoop_hover;
    }
}

/* Bobs for 0x40 frames, then aims at the bro and swoops. */
void boo_swoop_hover(struct Actor *obj)
{
    struct ActorPart *dest;
    s32 height;
    s32 dx;
    s32 dy;
    s32 steps;

    height = obj->baseZ + gSineTable[(obj->timer * 4) & 0xFF] / 0x100;
    obj->baseZ = height;
    obj->posZ = height;
    if (--obj->timer == 0)
    {
        dest = obj->target->part;
        obj->targetX = dest->homeX;
        obj->targetY = dest->homeY;
        obj->targetZ = dest->homeZ;
        obj->vx = obj->baseX;
        obj->vy = obj->baseY;
        dx = obj->targetX - obj->baseX;
        dy = obj->targetY - obj->baseY;
        steps = SQRT(dx * dx + dy * dy) / 0x100;
        SET_ARC_CURVE(obj, obj->baseZ / (steps * steps))
        obj->u.dx = TO_PIXELS(dx);
        obj->dy = TO_PIXELS(dy);
        obj->dh = steps;
        obj->dhStep = 0;
        obj->timer = 0x100;
        sprite_set_action(obj, BOO_SWOOPS, 0, 0);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = boo_swoop_on_bro;
        obj->handlers[CONTACT_JUMP] = boo_swoop_on_jump;
        obj->arcHeight = AFTERIMAGE_INTERVAL; /* frames to the next afterimage */
        obj->imagesLeft = 4;
        obj->state = boo_swoop_fly;
        sound_stop_song(SE_WIND_UP);
        play_sound(SE_WHIRR, -1);
    }
}

/* Flies past the bro and up again, faster and faster, and leaves afterimages behind. From twice the way to
 * the bro on it comes back over the right edge. */
void boo_swoop_fly(struct Actor *obj)
{
    struct Actor *trail;
    struct Sprite *sprite;
    s32 dist;
    s32 fromApex;
    s32 anim;
    s32 *progress;
    s16 *apex;

    if (obj->imagesLeft != 0)
    {
        if (--obj->arcHeight == 0)
        {
            trail = actor_spawn_child(obj, SPRITE_BOO_AFTERIMAGE, NULL);
            trail->flags.noShadow = 1;
            trail->work.afterimage.ends = 0;
            trail->drawDepth = obj->drawDepth + 1;
            /* the afterimage copies the pose the flyer is showing */
            sprite = obj->sprite;
            if (SPRITE_ID(sprite) == SPRITE_BOO_CARRYING)
                anim = sprite->anim + BOO_IMAGE_CARRIES_BLOCK;
            else
                anim = BOO_IMAGE_SWOOPS;
            sprite_set_action(trail, anim, 0, 0);
            trail->sprite->frame = obj->sprite->frame;
            trail->sprite->flags.hold = 1;
            trail->state = boo_afterimage_step;
            path_set_frames(trail, 0xC);
            obj->arcHeight = AFTERIMAGE_INTERVAL;
            obj->imagesLeft--;
        }
    }

    /* x, y move linearly with progress; height is level * (progress - apex)^2 */
    obj->posX = (obj->u.dx * *(progress = &obj->dhStep)) / *(apex = &obj->dh) + obj->vx;
    obj->posY = (obj->dy * *progress) / *apex + obj->vy;
    fromApex = *progress / 0x100 - *apex;
    dist = fromApex * fromApex;
    obj->posZ = obj->work.swoop.curve * dist;
    obj->timer += 20;
    *progress += obj->timer;
    dist = *progress / 0x100;
    if (dist > *apex * 2)
    {
        obj->posX = obj->targetX = PIXELS(256);
        obj->posY = obj->targetY = obj->part->homeY;
        obj->posZ = PIXELS(300);
        sound_stop_song(SE_WHIRR);
        obj->state = boo_swoop_return;
    }
}

/* Waits until the last afterimage is gone. */
void boo_swoop_return(struct Actor *obj)
{
    struct ActorPart *part;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 steps;

    if (obj->child == NULL)
    {
        part = obj->part;
        dx = part->homeX - obj->posX;
        dy = part->homeY - obj->posY;
        dz = part->homeZ - obj->posZ;
        steps = SQRT(dx * dx + dy * dy) / 0x300;
        SET_ARC_CURVE(obj, dz / (steps * steps))
        obj->u.dx = TO_PIXELS(dx);
        obj->dy = TO_PIXELS(dy);
        obj->dh = steps;
        obj->timer = 0;
        contact_list_remove(obj);
        obj->state = boo_swoop_fly_home;
    }
}

void boo_swoop_fly_home(struct Actor *obj)
{
    struct ActorPart *part;
    s32 x;
    s32 y;
    s32 z;

    obj->posX = PIXELS(obj->u.dx * obj->timer) / obj->dh + obj->targetX;
    obj->posY = PIXELS(obj->dy * obj->timer) / obj->dh + obj->targetY;
    obj->posZ = ((obj->timer - obj->dh) * (obj->timer - obj->dh)) * obj->work.swoop.curve + obj->part->homeZ;
    if (++obj->timer > obj->dh)
    {
        part = obj->part;
        x = part->homeX;
        obj->baseX = x;
        obj->posX = x;
        y = part->homeY;
        obj->baseY = y;
        obj->posY = y;
        z = part->homeZ;
        obj->baseZ = z;
        obj->posZ = z;
        if (part->enemyState != 0)
        {
            PLAY_ONCE(obj, obj->sprite->anim + BOO_SHOWS_BLOCK);
            obj->state = boo_swoop_end;
            sound_stop_song(SE_COMES_DOWN);
        }
        else
        {
            sprite_set_action(obj, -1, -1, 0);
            obj->state = NULL;
        }
    }
}

/* An afterimage jumps back to the Boo when its time is up, until the Boo is past its own place or has been
 * jumped on. */
void boo_afterimage_step(struct Actor *obj)
{
    struct Actor *flyer;
    s32 x;
    s32 y;
    s32 z;
    s32 anim;

    if (!path_advance(obj))
    {
        flyer = &obj->part->body;
        if (obj->work.afterimage.ends == 0 && flyer->posX < flyer->part->homeX)
        {
            x = flyer->posX;
            obj->baseX = x;
            obj->posX = x;
            y = flyer->posY;
            obj->baseY = y;
            obj->posY = y;
            z = flyer->posZ;
            obj->baseZ = z;
            obj->posZ = z;
            obj->drawDepth = obj->part->body.drawDepth + 1; /* the flyer's timer + 1 */
            /* copy the pose the flyer is showing */
            if (SPRITE_ID(flyer->sprite) == SPRITE_BOO_CARRYING)
                anim = flyer->sprite->anim + BOO_IMAGE_CARRIES_BLOCK;
            else
                anim = BOO_IMAGE_SWOOPS;
            sprite_set_action(obj, anim, 0, 0);
            obj->sprite->frame = flyer->sprite->frame;
            obj->sprite->flags.hold = 1;
            path_set_frames(obj, 0xC);
        }
        else
        {
            actor_release(obj);
        }
    }
}

/* Contact with the bro: when the hit has sealed something that was free before, the Boo carries it (action
 * 0-3: jump, hammer, hand, items). */
s32 boo_swoop_on_bro(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *target = obj->target;
    u16 *status = &target->part->status;
    u16 newSeals = ~(*status & STATUS_SEALED);
    s16 action;

    enemy_attack_hit(obj, target, 0xFF);
    obj->state = boo_swoop_fly;
    newSeals &= *status & STATUS_SEALED;
    if (newSeals != 0)
    {
        newSeals >>= STATUS_SEALED_SHIFT;
        action = 0;
        while (BIT_IS_CLEAR(newSeals, action))
            action++;
        sprite_set_action(obj, action, SPRITE_BOO_CARRYING, 0);
        obj->part->enemyState = 1;
        play_sound(SE_COMES_DOWN, -1);
    }
    return 0;
}

/* A bro has jumped on it: the afterimages end and it falls. */
s32 boo_swoop_on_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *node;
    u32 result;

    result = enemy_hit_by_jump(obj, partner, kind);
    if (result == 0)
    {
        for (node = obj->child; node != NULL; node = node->child)
            node->work.afterimage.ends = 1;
        obj->state = boo_fall;
        sound_stop_song(SE_WHIRR);
        result = 0;
    }
    return result;
}

void boo_swoop_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}

/* The Boo vanishes, appears behind the bro and rams him from there; it can be hit with the hammer. */
u32 boo_ambush_start(struct Actor *obj)
{
    obj->state = boo_ambush_vanish;
    return 1;
}

/* The Boo flies up to the middle of the screen, hovers and swoops down on the bro along a parabola; it can be
 * jumped on. A hit can seal one of the bro's attacks or his items, and then the Boo flies home with it. */
u32 boo_swoop_start(struct Actor *obj)
{
    obj->state = boo_swoop_prepare;
    return 1;
}

void boo_ambush_vanish(struct Actor *obj)
{
    PLAY_ONCE(obj, -obj->target->part->id + (BOO_VANISHES_MARIO + PART_ID_MARIO));
    play_sound(SE_VANISH, -1);
    obj->state = boo_ambush_hide;
}

void boo_fall(struct Actor *obj)
{
    s32 remaining = obj->posZ - PIXELS(2);

    obj->posZ = remaining;
    if (remaining <= 0)
    {
        obj->posZ = 0;
        obj->state = enemy_go_home_when_there;
    }
}

void boo_swoop_prepare(struct Actor *obj)
{
    PLAY_ONCE(obj, BOO_GETS_READY);
    obj->part->enemyState = 0;
    obj->state = boo_swoop_fly_up;
}

void boo_ambush_hide(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        path_set_frames(obj, 0x20);
        obj->posX = obj->target->part->homeX + PIXELS(32);
        obj->baseX = obj->posX;
        obj->posY = obj->target->part->homeY;
        obj->baseY = obj->posY;
        obj->posZ = obj->target->part->homeZ + PIXELS(8);
        obj->baseZ = obj->posZ;
        sprite_hide(obj->sprite);
        sound_stop_song(SE_VANISH);
        obj->state = boo_ambush_appear;
    }
}

void boo_ambush_appear(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        sprite_set_action(obj, BOO_APPEARS, 0, 0);
        sprite_show(obj->sprite);
        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        effect_spawn_at(EFFECT_BOO_APPEARS, 0, 0, 0, NULL);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_HAMMER] = boo_ambush_on_hammer;
        play_sound(SE_APPARITION, -1);
        obj->state = boo_ambush_wind_up;
    }
}

s32 boo_ambush_on_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 missed = enemy_hit_by_hammer(obj, partner, kind);

    if (missed != 0)
        return missed;
    path_set_speed(obj, 0x300);
    sprite_set_action(obj, BOO_IS_HIT, 0, 0);
    obj->motionLeft = missed;
    return 0;
}

void boo_ambush_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOO_THREATENS, 0, 0);
        path_set_frames(obj, 0x10);
        obj->drawDepth = obj->target->drawDepth + 1;
        sound_stop_song(SE_APPARITION);
        obj->state = boo_ambush_dash;
    }
}

void boo_ambush_dash(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        path_set_end(obj, -0x20, TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ), 0x100);
        path_set_speed(obj, 0x200);
        PLAY_ONCE(obj, BOO_BITES);
        play_sound(SE_ENEMY_STRIKE, -1);
        obj->state = boo_ambush_come_back;
    }
}

void boo_ambush_come_back(struct Actor *obj)
{
    struct ActorPart *part;
    s32 targetY;
    s32 targetZ;

    if (path_step(obj) == 0)
    {
        contact_list_remove(obj);
        part = obj->part;
        obj->posX = PIXELS(256);
        obj->baseX = PIXELS(256);
        targetY = part->homeY;
        obj->posY = targetY;
        obj->baseY = targetY;
        targetZ = part->homeZ;
        obj->posZ = targetZ;
        obj->baseZ = targetZ;
        sprite_set_action(obj, BOO_FLIES, 0, 0);
        path_set_end(obj, HOME_PX(part), 0x100);
        path_set_speed(obj, 0x300);
        sound_stop_song(SE_ENEMY_STRIKE);
        obj->state = boo_ambush_end;
    }
}

void boo_ambush_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}
