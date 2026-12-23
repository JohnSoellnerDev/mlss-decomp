/* Attacks of the Piranha Bean: it spits a ball or a boomerang. At the top an attack that nothing uses. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/piranha_bean.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "system/sound.h"

u32 unused_dash(struct Actor *obj)
{
    obj->state = unused_dash_approach;
    return 1;
}

void unused_dash_approach(struct Actor *obj)
{
    path_set_end(obj, TO_PIXELS(obj->target->baseX) + 0x28, TO_PIXELS(obj->target->baseY), 0, 0x100);
    path_set_speed(obj, 0x280);
    obj->state = unused_dash_arrive;
}

void unused_dash_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        path_set_frames(obj, 0xA);
        obj->state = unused_dash_run;
    }
}

void unused_dash_run(struct Actor *obj)
{
    if (!path_advance(obj))
    {
        path_set_end(obj, TO_PIXELS(obj->target->baseX), TO_PIXELS(obj->target->baseY), 0, 0x100);
        path_set_speed(obj, 0x300);
        contact_list_add_enemy(obj);
        obj->state = unused_dash_go_home;
    }
}

void unused_dash_go_home(struct Actor *part)
{
    if (path_step(part) == 0)
    {
        path_set_end(part, HOME_PX(part->part), 0x100);
        path_set_speed(part, 0x380);
        contact_list_remove(part);
        part->state = unused_dash_end;
    }
}

void unused_dash_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}

/* No jump and no hammer stops the shot. (u.dx, dy, dh) is where its way starts. */
#define BEAN_SHOT_START(shot)           \
    {                                   \
        s32 i;                          \
                                        \
        for (i = 1; i < 4; i++)         \
            shot->handlers[i] = NULL;   \
        shot->drawGroup = 3;            \
                                        \
        shot->u.dx = shot->baseX / 256; \
        shot->dy = shot->baseY / 256;   \
        shot->dh = shot->baseZ / 256;   \
    }

void piranha_bean_spit_release(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 7, 0, 0);
        play_sound(SE_ENEMY_SHOOT, -1);
        effect_spawn_at(0x2177, obj->baseX / 256, obj->baseY / 256 + 2, obj->baseZ / 256, obj);
        shot = actor_spawn(obj->part, 0x4103, obj->baseX / 256 - 0x11, obj->baseY / 256 + 5,
                           obj->baseZ / 256 + 0x17, obj->sprite->oam.flipX, 1);
        obj->child = shot;
        shot->showFlags.shadow = 1;
        pass_hit_flags(shot, obj);
        shot->onEnd = actor_end_attack;
        shot->attack = obj->attack;
        shot->target = obj->target;
        shot->target->mode.hurt = 0;
        contact_list_add_enemy(shot);
        BEAN_SHOT_START(shot);
        shot->targetX = obj->target->part->homeX - PIXELS(shot->u.dx - 4);
        shot->targetY = obj->target->part->homeY - PIXELS(shot->dy);
        shot->targetZ = PIXELS(6) - PIXELS(shot->dh);
        shot->state = bean_ball_fly;
        obj->state = piranha_bean_spit_end;
    }
}

void piranha_bean_boomerang_release(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        play_sound(SE_LIFT_OFF, -1);
        effect_spawn_at(0x217F, obj->baseX / 256, obj->baseY / 256 + 2, obj->baseZ / 256, obj);
        shot = actor_spawn(obj->part, 0x4104, obj->baseX / 256 - 0x18, obj->baseY / 256 + 5,
                           obj->baseZ / 256 + 0x1D, obj->sprite->oam.flipX, 1);
        obj->child = shot;
        shot->showFlags.shadow = 1;
        pass_hit_flags(shot, obj);
        SEND_SHOT(shot, obj);
        BEAN_SHOT_START(shot);
        shot->targetX = obj->target->part->homeX - PIXELS(shot->u.dx);
        shot->targetY = obj->target->part->homeY - PIXELS(shot->dy);
        shot->targetZ = PIXELS(6) - PIXELS(shot->dh);
        shot->state = bean_boomerang_fly;
        obj->state = piranha_bean_boomerang_wait;
    }
}

void bean_ball_fly(struct Actor *shot)
{
    shot->sprite->rotation += 0x1200;
    shot->posX -= PIXELS(4);
    shot->posY = ((shot->posX - PIXELS(shot->u.dx)) * shot->targetY) / shot->targetX + PIXELS(shot->dy);
    shot->posZ = ((shot->posX - PIXELS(shot->u.dx)) * shot->targetZ) / shot->targetX + PIXELS(shot->dh);
    if (shot->posX < PIXELS(shot->u.dx) + shot->targetX)
    {
        play_sound(SE_SHOT_BURST, -1);
        shot->dhStep =
            jump_velocity(&shot->u.dx, &shot->dy, &shot->dh, -PIXELS(200),
                          -(shot->targetY * 0xC800) / shot->targetX, 0, PIXELS(48), 0x400, 0x100, NULL);
        shot->state = bean_ball_bounce;
    }
}

void bean_boomerang_fly(struct Actor *shot)
{
    shot->sprite->rotation += 0x1000;
    shot->posX -= 0x280;
    shot->posY = ((shot->posX - PIXELS(shot->u.dx)) * shot->targetY) / shot->targetX + PIXELS(shot->dy);
    shot->posZ = ((shot->posX - PIXELS(shot->u.dx)) * shot->targetZ) / shot->targetX + PIXELS(shot->dh);
    if (shot->posZ <= 0x5FF)
    {
        shot->dhStep =
            jump_velocity(&shot->u.dx, &shot->dy, &shot->dh, -PIXELS(160),
                          -(shot->targetY * 0xA000) / shot->targetX, 0, PIXELS(56), 0x280, 0x100, NULL);
        shot->state = bean_boomerang_bounce;
    }
}

/* Once it has left the screen on the left it comes back from the right to the Piranha Bean. */
void bean_boomerang_bounce(struct Actor *shot)
{
    shot->sprite->rotation += 0x1000;
    shot->dh += shot->dhStep;
    add_velocity(shot);
    if (shot->posX < -PIXELS(16))
    {
        play_sound(SE_LIFT_OFF, -1);
        shot->posX = PIXELS(256);
        shot->posY = shot->part->body.baseY;
        shot->posZ = shot->part->body.baseZ;
        shot->dhStep = jump_velocity(&shot->u.dx, &shot->dy, &shot->dh, shot->part->body.baseX - PIXELS(233),
                                     PIXELS(5), PIXELS(35), PIXELS(64), 0x280, 0x100, NULL);
        contact_list_remove(shot);
        shot->state = bean_boomerang_return;
    }
}

void bean_boomerang_return(struct Actor *part)
{
    part->sprite->rotation += 0x1000;
    part->dh += part->dhStep;
    add_velocity(part);
    if (part->posX <= part->part->body.baseX + PIXELS(23))
    {
        play_sound(SE_TAKE_HOLD, -1);
        sprite_set_action(&part->part->body, 0xD, 0, 0);
        part->part->body.sprite->oam.flipX = 0;
        part->part->body.state = piranha_bean_boomerang_catch;
        actor_release(part);
    }
}

void bean_ball_bounce(struct Actor *obj)
{
    obj->sprite->rotation += 0x1200;
    obj->dh += obj->dhStep;
    add_velocity(obj);
    if (obj->posX < -4096)
        actor_release(obj);
}

void piranha_bean_boomerang_catch(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void piranha_bean_boomerang_wait(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void piranha_bean_spit_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* It spits something that flies all round the screen. */
u32 piranha_bean_boomerang(struct Actor *obj)
{
    obj->state = piranha_bean_boomerang_start;
    return 1;
}

/* The argument: how long it takes aim, in frames. */
u32 piranha_bean_spit(struct Actor *obj)
{
    obj->state = piranha_bean_spit_start;
    return 1;
}

void piranha_bean_boomerang_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = piranha_bean_boomerang_chew;
    }
}

void piranha_bean_spit_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = piranha_bean_spit_aim;
    }
}

void piranha_bean_boomerang_chew(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->timer = 0x3C;
        obj->state = piranha_bean_boomerang_chewing;
    }
}

void piranha_bean_spit_aim(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->timer = obj->work.args.delay;
        play_sound(SE_SEED, -1);
        obj->state = piranha_bean_spit_aiming;
    }
}

void piranha_bean_boomerang_chewing(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        play_sound(SE_ITEM_CAUGHT, -1);
        obj->state = piranha_bean_boomerang_release;
    }
}

void piranha_bean_spit_aiming(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->state = piranha_bean_spit_release;
    }
}
