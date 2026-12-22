/* Attacks of the Gunner Guy (fetches a cannon and fires it), the Chuck Guy (rams the hero or stabs it) and the
 * Bob-omb and Time Bob-omb. */

#include "global.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "actor/actor_candidates.h"
#include "actor/slide_drop.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_inline.h"
#include "actor/actor_motion.h"
#include "effect/particle_points.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"
#include "globals.h"

void gunner_guy_call_cannon(struct Actor *obj)
{
    struct Actor *child;

    if (is_state_busy() == 0)
    {
        child = obj_spawn(obj->part, 0x412B, 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100 + 2,
                          obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->flags.bits.noShadow = 1;
        pass_hit_flags(child, obj);
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        child->drawGroup = obj->drawGroup;
        child->targetX = obj->baseX + 0x2200;
        child->timer = 0;
        child->state = cannon_roll_in;
        if (obj->work.charge.variant == 0)
        {
            play_sound(0x81, -1);
        }
        else
        {
            play_sound(0x81, -1);
        }
        obj->state = gunner_guy_wait_cannon;
    }
}

/* The cannon goes off the screen: from here on it is part of the Gunner Guy's pictures. */
void gunner_guy_wait_cannon(struct Actor *obj)
{
    if (obj->child->timer != 0)
    {
        if (obj->work.charge.variant == 0)
            sound_stop_song(0x81);
        else
            sound_stop_song(0x81);
        sprite_set_action(obj, 2, 0, 0);
        obj->child->posX = 0x10000;
        obj->u.dx = obj->baseX / 0x100;
        obj->dy = obj->baseY / 0x100;
        MOVE_TO(obj, obj->target->part->homeX + (((mt19937_next() % 0x30) + 0x30) << 8),
                obj->target->part->homeY, obj->baseZ, 0x166);
        if (obj->work.charge.variant == 0)
            play_sound(0x11B, -1);
        else
            play_sound(0x11B, -1);
        obj->state = gunner_guy_arrive;
    }
}

void gunner_guy_mount(struct Actor *obj)
{
    obj->timer++;
    if (obj->work.charge.variant == 0)
    {
        if (obj->timer == 30)
            play_sound(0x63, -1);
    }
    else if (obj->timer == 10)
        play_sound(0x63, -1);
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.charge.variant == 0)
            sound_stop_song(0x11B);
        else
            sound_stop_song(0x11B);
        if (obj->work.charge.variant == 0)
        {
            sprite_set_action(obj, 3, 0, 0);
            obj->timer = 0;
        }
        else
        {
            sprite_set_action(obj, 6, 0, 0);
            obj->timer = 3;
        }
        obj->child->posX = obj->baseX + 0x2200;
        obj->child->posY = obj->baseY;
        obj->state = gunner_guy_aim;
    }
}

void gunner_guy_fire(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.charge.variant == 0)
        {
            sprite_set_action(obj, 5, 0, 0);
            effect_spawn_at(0x1C73, obj->baseX / 256, obj->baseY / 256 + 2, obj->baseZ / 256, obj);
            shot = obj_spawn(obj->part, 0x412C, obj->baseX / 256 - 0x17, obj->baseY / 256 + 1,
                             obj->baseZ / 256 + 0x10, obj->sprite->oam.bits.flipX, 1);
            obj->child->child = shot;
            obj_child_flags(obj, shot, 1);
            shot->handler68 = actor_end_attack;
            share_attack(shot, obj);
            shot->drawGroup = obj->drawGroup;
            obj_list_push_default(shot);
            shot->state = cannon_bullet_fly;
            play_sound(0x85, -1);
        }
        else
        {
            sprite_set_action(obj, 8, 0, 0);
            effect_spawn_at(0x1C7A, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
            shot = obj_spawn(obj->part, 0x412D, obj->baseX / 256 - 0x17, obj->baseY / 256 + 1,
                             obj->baseZ / 256 + 0x10, obj->sprite->oam.bits.flipX, 1);
            obj->child->child = shot;
            obj_child_flags(obj, shot, 1);
            shot->handler68 = actor_end_attack;
            share_attack(shot, obj);
            shot->drawGroup = obj->drawGroup;
            obj_list_push_default(shot);
            shot->state = cannon_ball_fly;
            play_sound(0x86, -1);
        }
        obj->state = gunner_guy_go_home;
    }
}

/* Falls to the ground and rolls on. */
void cannon_ball_fly(struct Actor *obj)
{
    obj->posX -= 0x133;
    if (obj->posZ > 0x800)
    {
        obj->posZ -= 0x100;
        if (obj->posZ <= 0x800)
        {
            obj->posZ = 0x800;
            sprite_set_action(obj, 1, 0, 0);
        }
    }
    if (obj->posX / 0x100 <= -0x20)
        obj_release(obj);
}

void cannon_bullet_fly(struct Actor *obj)
{
    obj->posX -= 0x233;
    if (obj->posX / 0x100 <= -0x20)
        obj_release(obj);
}

void cannon_roll_in(struct Actor *obj)
{
    if (obj->timer == 0)
    {
        obj->posX -= 0x200;
        if (obj->targetX >= obj->posX)
            obj->timer = 1;
    }
}

void gunner_guy_go_home(struct Actor *obj)
{
    if (obj->child->child == 0)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->child->posX = 0x10000;
        MOVE_TO(obj, obj->u.dx << 8, obj->dy << 8, obj->baseZ, 0x166);
        obj->state = gunner_guy_end;
    }
}

void gunner_guy_aim(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            if (obj->work.charge.variant == 0)
                sprite_set_action(obj, 4, 0, 0);
            else
                sprite_set_action(obj, 7, 0, 0);
            obj->state = gunner_guy_fire;
        }
    }
}

void gunner_guy_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.charge.variant == 0)
            sound_stop_song(0x11B);
        else
            sound_stop_song(0x11B);
        if (obj->work.charge.variant == 0)
            sprite_set_action(obj, 0xB, 0, 0);
        else
            sprite_set_action(obj, 0xE, 0, 0);
        obj->state = gunner_guy_load;
    }
}

u32 gunner_guy_fire_ball(struct Actor *obj)
{
    obj->work.charge.variant = 1;
    obj->state = gunner_guy_call_cannon;
    return 1;
}

u32 gunner_guy_fire_bullet(struct Actor *obj)
{
    obj->work.charge.variant = 0;
    if (obj->work.charge.delay == 0)
    {
        obj->work.charge.delay = 2;
        obj->work.charge.speed = 0x30;
    }
    obj->state = gunner_guy_call_cannon;
    return 1;
}

void gunner_guy_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->child->posX = obj->baseX + 0x2200;
        obj->child->posY = obj->baseY;
        obj->child->state = cannon_roll_out;
        obj->state = NULL;
    }
}

void gunner_guy_load(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.charge.variant == 0)
        {
            sprite_set_action(obj, 0xC, 0, 0);
            obj->timer = 1;
        }
        else
        {
            sprite_set_action(obj, 0xF, 0, 0);
            obj->timer = 1;
        }
        obj->state = gunner_guy_load_wait;
    }
}

void cannon_roll_out(struct Actor *obj)
{
    obj->posX += 0x200;
    if (obj->posX / 0x100 > 0xFF)
        obj_release(obj);
}

void gunner_guy_load_wait(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            if (obj->work.charge.variant == 0)
                sprite_set_action(obj, 0xD, 0, 0);
            else
                sprite_set_action(obj, 0x10, 0, 0);
            obj->state = gunner_guy_mount;
            obj->timer = 0;
        }
    }
}

/* Only the ramming Chuck Guy jumps down; the other one waits for the end of its picture. */
void chuck_guy_hop_down(struct Actor *obj)
{
    if (obj->work.charge.variant != 0)
    {
        if (!obj->sprite->flags.bits.animDone)
            return;
    }
    else
    {
        obj->posZ += obj->targetZ;
        obj->targetZ -= 0x80;
        if (obj->posZ > 0)
            return;
        obj->posZ = 0;
    }
    sprite_set_action(obj, 3, 0, 0);
    MOVE_TO(obj, obj->target->part->homeX + 0x4000, obj->target->part->homeY, obj->posZ, 0x199);
    obj->timer = 0;
    obj->state = chuck_guy_arrive;
    if (obj->work.charge.variant == 0)
        play_sound(0x81, -1);
    else
        play_sound(0x81, -1);
}

void chuck_guy_ram_run(struct Actor *obj)
{
    if ((++obj->timer) > 0x10)
    {
        effect_spawn_at(0x1C81, BASE_PX(obj), obj);
        obj->timer = 0;
    }
    obj->posX -= obj->work.charge.speed;
    if (obj->posX / 0x100 <= -0x30)
    {
        obj_list_remove(obj);
        obj->posX = 0x10000;
        obj->posY = obj->part->homeY;
        obj->state = chuck_guy_ram_return;
    }
}

/* In again from the right. */
void chuck_guy_ram_return(struct Actor *obj)
{
    if ((++obj->timer) > 0x10)
    {
        effect_spawn_at(0x1C81, BASE_PX(obj), obj);
        obj->timer = 0;
    }
    obj->posX -= obj->work.charge.speed;
    if (obj->posX <= obj->part->homeX)
    {
        sound_stop_song(0x11A);
        sprite_set_action(obj, 0xC, 0, 0);
        obj->state = chuck_guy_ram_end;
    }
}

void chuck_guy_ram_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void chuck_guy_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.charge.variant == 0)
        {
            sound_stop_song(0x81);
            sprite_set_action(obj, 4, 0, 0);
            obj->timer = obj->work.charge.delay;
            play_sound(0x88, -1);
        }
        else
        {
            sound_stop_song(0x81);
            sprite_set_action(obj, 7, 0, 0);
            obj->timer = obj->work.charge.delay;
            play_sound(0x88, -1);
        }
        obj->state = chuck_guy_wait;
    }
}

/* The arguments: frames until it attacks (0: 48 to 77 by chance) and the speed. */
u32 chuck_guy_stab(struct Actor *obj)
{
    obj->work.charge.variant = 1;
    if (obj->work.charge.delay == 0)
        obj->work.charge.delay = mt19937_next() % 30 + 0x30;
    obj->state = chuck_guy_attack_start;
    return 1;
}

u32 chuck_guy_ram(struct Actor *obj)
{
    obj->work.charge.variant = 0;
    if (obj->work.charge.delay == 0)
        obj->work.charge.delay = mt19937_next() % 30 + 0x30;
    obj->state = chuck_guy_attack_start;
    return 1;
}

void chuck_guy_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        if (obj->work.charge.variant == 0)
            sprite_set_action(obj, 5, 0, 0);
        else
            sprite_set_action(obj, 8, 0, 0);
        obj->state = chuck_guy_set_off;
    }
}

void chuck_guy_attack_start(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->targetZ = 0x300;
        obj->state = chuck_guy_hop_down;
    }
}

void chuck_guy_set_off(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.charge.variant == 0)
        {
            obj->timer = 0;
            sprite_set_action(obj, 6, 0, 0);
            obj->state = chuck_guy_ram_run;
            obj_list_push_default(obj);
            obj->handlers[0] = chuck_guy_touch;
            obj->handlers[1] = chuck_guy_hit_by_jump;
            play_sound(0x11A, -1);
        }
        else
        {
            sprite_set_action(obj, 9, 0, 0);
            obj->state = chuck_guy_stab_run;
        }
    }
}

s32 chuck_guy_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    partner_link_update(obj, obj->target, 0xFF);
    obj->state = chuck_guy_ram_run;
    return 0;
}

s32 chuck_guy_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 contact = enemy_hit_by_jump(obj, partner, kind);

    if (contact != 0)
        return contact;
    obj->state = chuck_guy_ram_stop;
    return 0;
}

void chuck_guy_stab_run(struct Actor *obj)
{
    s32 stopX;

    obj->posX -= obj->work.charge.speed;
    stopX = obj->target->part->homeX + 0x1600;
    if (stopX >= obj->posX)
    {
        obj->posX = stopX;
        sprite_set_action(obj, 0xA, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, 0x1608);
        play_sound(0xAF, -1);
        obj->state = chuck_guy_stab_end;
    }
}

void chuck_guy_ram_stop(struct Actor *obj)
{
    sound_stop_song(0x11A);
    obj->state = enemy_go_home_when_there;
}

void chuck_guy_stab_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void bob_omb_hop_down(struct Actor *obj)
{
    obj->posZ += obj->work.drop.fallSpeed;
    obj->work.drop.fallSpeed -= obj->work.drop.gravity;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        sprite_set_action(obj, 3, 0, 0);
        if (obj->u.dx == 0)
        {
            obj->targetX = obj->target->part->homeX + (obj->work.drop.distance << 8);
            obj->targetY = obj->target->part->homeY;
            obj->motionSpeed = 0x100;
        }
        else
        {
            obj->targetX = obj->work.drop.distance;
            obj->targetY = obj->work.drop.speed;
            obj->motionSpeed = 0x100;
        }
        obj->targetZ = obj->baseZ;
        obj->flags.bits.absTarget = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 20;
        obj->state = bob_omb_arrive;

        if (obj->u.dx == 0)
            play_sound(0x81, -1);
        else
            play_sound(0x81, -1);
    }
}

/* The Time Bob-omb runs to the middle between the heroes and hits both; no hammer stops it. */
void bob_omb_set_off(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            sprite_set_action(obj, 5, 0, 0);
            if (obj->u.dx == 0)
            {
                obj->targetX = obj->target->part->homeX;
                obj->targetY = obj->target->part->homeY;
                obj->motionSpeed = obj->work.drop.speed;
            }
            else
            {
                obj->targetX = 0x3000;
                obj->targetY = obj->baseY;
                obj->motionSpeed = 0x200;
            }
            obj->motionStart = 0;
            obj->targetZ = obj->baseZ;
            obj->flags.bits.absTarget = 1;
            start_motion(obj);
            obj_list_push_default(obj);
            obj->handlers[0] = NULL;
            obj->timer = 15;
            if (obj->u.dx == 0)
                obj->handlers[2] = bob_omb_hit_by_hammer;
            obj->state = bob_omb_run;
            if (obj->u.dx == 0)
                play_sound(0x81, -1);
            else
                play_sound(0x81, -1);
        }
    }
}

/* If the hero is out of reach by then, the Bob-omb stumbles instead. */
void bob_omb_run(struct Actor *obj)
{
    s16 aimMode = obj->u.dx;

    if (aimMode == 0 && obj->target->part->battleFlags.bits.locked)
    {
        obj->state = bob_omb_stumble;
        obj->work.drop.fallSpeed = 0x280;
        obj->work.drop.gravity = 0x66;
        obj->motionLeft = aimMode;
        sprite_set_action(obj, 7, 0, 0);
        sound_stop_song(0x81);
        return;
    }
    if (--obj->timer <= 0)
    {
        effect_spawn_at(0x1C9F, BASE_PX(obj), obj);
        obj->timer = 15;
    }
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_VANISH;
        obj->state = bob_omb_explode;
        if (obj->u.dx == 0)
        {
            sound_stop_song(0x81);
            play_sound(0x40, -1);
        }
        else
        {
            sound_stop_song(0x81);
            play_sound(0xCC, -1);
        }
    }
}

void bob_omb_explode(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->u.dx == 0)
        {
            partner_link_update(obj, obj->target, 0xFF);
        }
        else
        {
            struct Actor *heroA = &gWorld->slots[SLOT_MARIO]->body;
            struct Actor *heroB = &gWorld->slots[SLOT_LUIGI]->body;

            if (heroA->part->hp != 0)
                partner_link_update(obj, heroA, 0xFF);
            if (heroB->part->hp != 0)
                partner_link_update(obj, heroB, 0xFF);
        }
        if (obj->u.dx == 0)
            effect_spawn_at(0x1C8A, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        else
            effect_spawn_at(0x1CB1, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        obj->timer = 20;
        obj->state = bob_omb_gone;
    }
}

void bob_omb_stumble(struct Actor *obj)
{
    obj->posX -= 0x80;
    obj->posZ += obj->work.drop.fallSpeed;
    obj->work.drop.fallSpeed -= obj->work.drop.gravity;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        effect_spawn_at(0x1CA8, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        sprite_set_action(obj, 8, 0, 0);
        obj->state = bob_omb_stumble_end;
    }
}

s32 bob_omb_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 contact = hammer_contact_check(obj, partner, kind);

    if (contact != 0)
        return contact;
    if (obj->u.dx == 0)
        sound_stop_song(0x81);
    else
        sound_stop_song(0x81);
    obj->motionLeft = 0;
    obj->state = bob_omb_run;
    return 0;
}

void bob_omb_gone(struct Actor *obj)
{
    if (--obj->timer > 0)
        return;
    release_object(obj->part);
    task_list_remove(obj->part);
}

void bob_omb_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->u.dx == 0)
            sound_stop_song(0x81);
        else
            sound_stop_song(0x81);
        sprite_set_action(obj, 4, 0, 0);
        if (obj->u.dx == 0)
            obj->timer = 4;
        else
            obj->timer = 4;
        obj->state = bob_omb_set_off;
    }
}

/* u.dx tells the two apart. For the Time Bob-omb the arguments are the place it stops at first, for the Bob-omb
 * the distance from the hero and the speed. */
u32 time_bob_omb_run_and_explode(struct Actor *obj)
{
    obj->u.dx = 1;
    obj->state = bob_omb_hop_up;
    return 1;
}

u32 bob_omb_run_and_explode(struct Actor *obj)
{
    if (obj->work.drop.distance == 0)
    {
        obj->work.drop.distance = 0x48;
        obj->work.drop.speed = 0x200;
    }
    obj->u.dx = 0;
    obj->state = bob_omb_hop_up;
    return 1;
}

void bob_omb_stumble_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void bob_omb_hop_up(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->work.drop.fallSpeed = 0x300;
        obj->work.drop.gravity = 0x66;
        obj->state = bob_omb_hop_down;
    }
}
