/* Attack of Mecha-Blooper: it launches the five Bullet Bills it has in place of arms. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/goomba_and_others.h"
#include "battle/enemies/mecha_blooper.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

enum MechaBlooperAction
{
    MECHA_BLOOPER_STANDS = 0,
    MECHA_BLOOPER_BLINKS = 2, /* the light of its eyes goes off twice */
    MECHA_BLOOPER_LAUNCHES = 3,
    MECHA_BLOOPER_REBUILDS = 4
};

#define BULLET_BILL_UPRIGHT 0 /* action; it turns upside down when it is hit */

enum MechaBlooperSprite
{
    SPRITE_MECHA_BLOOPER_BULLETS = 0x40EA, /* the five that are its arms; they have the same actions as it */
    SPRITE_LAUNCHED_BULLET_BILL = 0x40EF
};

enum MechaBlooperEffect
{
    EFFECT_BULLET_BILL_LAUNCHED = 0xE82, /* smoke all around */
    EFFECT_BULLET_BILL_SMOKE = 0xE89 /* trails behind it */
};

#define SE_MECHA_BLOOPER_REBUILDS 0x122

extern const s8 gMechaBlooperPartOffsets[][3];

/* Adds one of the five Bullet Bills; each is drawn in front of the one before. */
#define ADD_PART(obj, sprite, order)             \
    part = actor_spawn_child(obj, sprite, NULL); \
    part->flags.noShadow = 1;                    \
    part->flags.attached = 1;                    \
    part->drawDepth = (obj)->drawDepth - (order);

void mecha_blooper_add_parts(struct Actor *obj)
{
    struct Actor *part;

    ADD_PART(obj, SPRITE_MECHA_BLOOPER_BULLETS, 1);
    ADD_PART(obj, SPRITE_MECHA_BLOOPER_BULLETS + 1, 2);
    ADD_PART(obj, SPRITE_MECHA_BLOOPER_BULLETS + 2, 3);
    ADD_PART(obj, SPRITE_MECHA_BLOOPER_BULLETS + 3, 4);
    ADD_PART(obj, SPRITE_MECHA_BLOOPER_BULLETS + 4, 5);
}

/* Takes the last part that is still in place. */
void mecha_blooper_launch_part(struct Actor *obj)
{
    struct Actor *bullet;
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        if (obj->child == NULL)
        {
            obj->state = mecha_blooper_rebuild_start;
        }
        else
        {
            sprite_set_action(obj, MECHA_BLOOPER_LAUNCHES, -1, 0);
            obj->sprite->flags.mode = ANIM_HOLD_LAST;
            sprite_copy_pose_to_ring(obj);
            i = 0;
            for (bullet = obj->child; true; bullet = bullet->child)
            {
                if (bullet->child == NULL || bullet->child->state != NULL)
                {
                    s32 x = gMechaBlooperPartOffsets[i][0];
                    s32 y = gMechaBlooperPartOffsets[i][1];
                    s32 z = gMechaBlooperPartOffsets[i][2];

                    bullet->posX += PIXELS(x);
                    bullet->posY += PIXELS(y);
                    bullet->posZ += PIXELS(z);
                    effect_spawn_at(EFFECT_BULLET_BILL_LAUNCHED, POS_PX(bullet), bullet);
                    play_sound(SE_ENEMY_FIRE, -1);
                    bullet->flags.attached = 0;
                    sprite_set_action(bullet, BULLET_BILL_UPRIGHT, SPRITE_LAUNCHED_BULLET_BILL, 0);
                    bullet->sprite->flags.mode = ANIM_LOOP;
                    bullet->target = obj->target;
                    bullet->work.args.delay = obj->work.args.delay;
                    bullet->work.args.speed = obj->work.args.speed;
                    bullet->work.args.x = obj->work.args.x;
                    bullet->attack = obj->attack;
                    bullet->flags.noShadow = 0;
                    bullet->showFlags.shadow = 2;
                    bullet->savedState = NULL;
                    bullet->state = bullet_bill_rise;
                    bullet->motionSpeed = 0x100;
                    obj->state = mecha_blooper_launch_end;
                    break;
                }
                i++;
            }
        }
    }
}

void bullet_bill_get_ready(struct Actor *obj)
{
    path_step(obj);
    if (obj->work.bullet.smokeTimer++ > 5)
    {
        obj->work.bullet.smokeTimer = 0;
        effect_spawn_at(EFFECT_BULLET_BILL_SMOKE, POS_PX(obj), obj);
    }
    if (obj->flags.arrived)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_JUMP] = bullet_bill_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = bullet_bill_hit_by_hammer;
        obj->u.dx = -PIXELS(2); /* the speed it falls with once it is hit */
        if (obj->part->hp != 0)
        {
            s32 toFocus = (battle_map_camera_x(world_focus(gWorld))) - TO_PIXELS(obj->baseX);

            path_set_end(obj, TO_PIXELS(obj->baseX) + toFocus, TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ),
                         -1);
            path_set_accel(obj, 0x100, 0xC);
        }
        obj->state = bullet_bill_launched;
    }
}

/* The last one ends the attack. */
void bullet_bill_launched(struct Actor *obj)
{
    struct Actor *member;

    path_accel_step(obj);
    if (obj->work.bullet.smokeTimer++ > 5)
    {
        obj->work.bullet.smokeTimer = 0;
        effect_spawn_at(EFFECT_BULLET_BILL_SMOKE, POS_PX(obj), obj);
    }
    if (obj->flags.arrived)
    {
        for (member = obj->part->body.child;; member = member->child)
        {
            if (member == NULL)
            {
                sprite_set_action(&obj->part->body, MECHA_BLOOPER_STANDS, 0, 0);
                break;
            }
            if (member != obj && member->state != NULL)
                break;
        }
        actor_release(obj);
    }
}

void mecha_blooper_rebuild_start(struct Actor *obj)
{
    obj->state = mecha_blooper_grow_parts;
}

/* Only when all parts are gone. */
u32 mecha_blooper_rebuild(struct Actor *obj)
{
    if (obj->child != NULL)
        return 0;
    obj->state = mecha_blooper_rebuild_start;
    return 1;
}

void bullet_bill_rise(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    if (obj->part->hp != 0)
    {
        path_set_end(obj, TO_PIXELS(partner->baseX) + 0x48, TO_PIXELS(partner->baseY), 0x14, -1);
        path_set_speed(obj, 0x200);
    }
    obj->work.bullet.smokeTimer = 0;
    obj->state = bullet_bill_get_ready;
}

void mecha_blooper_launch_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        obj->state = NULL;
}

/* The arguments go to the Bullet Bill, which does not read them. */
u32 mecha_blooper_launch(struct Actor *obj)
{
    obj->state = mecha_blooper_launch_start;
    return 1;
}

u32 bullet_bill_launch(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = bullet_bill_rise;
    obj->motionSpeed = 0x100;
    return 1;
}

void mecha_blooper_init(struct Actor *obj)
{
    obj->onHit = mecha_blooper_set_up;
}

void mecha_blooper_grow_parts(struct Actor *obj)
{
    mecha_blooper_add_parts(obj);
    sprite_set_action(obj, MECHA_BLOOPER_REBUILDS, -1, 0);
    obj->sprite->flags.mode = ANIM_HOLD_LAST;
    sprite_copy_pose_to_ring(obj);
    play_sound(SE_MECHA_BLOOPER_REBUILDS, -1);
    obj->state = mecha_blooper_rebuild_end;
}

void mecha_blooper_launch_start(struct Actor *obj)
{
    sprite_set_action(obj, MECHA_BLOOPER_BLINKS, -1, 0);
    obj->sprite->flags.mode = ANIM_HOLD_LAST;
    obj->state = mecha_blooper_launch_part;
}

void mecha_blooper_set_up(struct Actor *obj)
{
    obj->drawDepth += 5;
    mecha_blooper_add_parts(obj);
    sprite_set_action(obj, MECHA_BLOOPER_STANDS, 0, 0);
    obj->state = NULL;
}

void mecha_blooper_rebuild_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, MECHA_BLOOPER_STANDS, 0, 0);
        obj->state = NULL;
    }
}
