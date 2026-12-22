/* Attacks of the Malibut (bubbles to jump on or to burst, a ball in a high arc), the Boomerang Bro and the
 * Oucher Glass (one drops something from above, the other lets a spout rise under the hero). */

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/spline_path.h"
#include "struct/actor_touch_flags.h"
#include "system/ram_routines.h"
#include "actor/parts.h"
#include "effect/particle_points.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_objects.h"
#include "actor/actor_inline.h"
#include "system/link_window.h"
#include "actor/actor_motion.h"
#include "globals.h"

/* The small bubble can be jumped on, the big one has to be burst with the hammer. */
void malibut_bubble_blow(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(obj, 4);
        effect_spawn_at(0x1079, BASE_PX(obj), obj);
        if (obj->work.bubble.big == 0)
        {
            play_sound(0x113, -1);
            shot = obj_spawn(obj->part, 0x40F1, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                             obj->baseZ / 0x100 + 0xA, obj->sprite->oam.bits.flipX, 1);
            shot->sprite->scaleX = 0x80;
            shot->sprite->scaleY = 0x80;
            obj->child = shot;
            obj_child_flags(obj, shot, 1);
            shot->handler68 = actor_end_attack;
            share_attack(shot, obj);
            obj_list_push_default(shot);
            shot->handlers[1] = malibut_bubble_hit_by_jump;
        }
        else
        {
            play_sound(0x114, -1);
            shot = obj_spawn(obj->part, 0x40F1, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                             obj->baseZ / 0x100 + 0x10, obj->sprite->oam.bits.flipX, 1);
            shot->sprite->scaleX = 0x100;
            shot->sprite->scaleY = 0x100;
            obj->child = shot;
            obj_child_flags(obj, shot, 1);
            shot->handler68 = actor_end_attack;
            share_attack(shot, obj);
            obj_list_push_default(shot);
            shot->handlers[2] = malibut_bubble_hit_by_hammer;
        }
        shot->drawGroup = obj->drawGroup;
        shot->timer = 0;
        sprite_set_action(shot, 1, 0, 0);
        shot->u.dx = 1;
        shot->targetX = obj->target->part->homeX - shot->baseX;
        shot->targetY = obj->target->part->homeY - shot->baseY;
        shot->work.bubble.big = obj->work.bubble.big;
        shot->work.bubble.x = shot->baseX;
        shot->work.bubble.y = shot->baseY;
        shot->state = malibut_bubble_fly;
        obj->state = malibut_bubble_recover;
    }
}

/* On a line through the hero and off the screen. */
void malibut_bubble_fly(struct Actor *obj)
{
    s32 offsetX;
    if (obj->sprite->flags.bits.animDone && obj->u.dx != 0)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->u.dx = 0;
    }
    if (obj->work.bubble.big == 0)
        obj->posX += -0x219;
    else
        obj->posX += -0x133;
    offsetX = obj->baseX - obj->work.bubble.x;
    obj->posY = obj->work.bubble.y + offsetX * obj->targetY / obj->targetX;
    if (obj->posX / 0x100 < -0x20)
        obj_release(obj);
}

void malibut_toss_throw(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 7, 0, 0);
        shot = obj_spawn(obj->part, 0x40F2, obj->baseX / 0x100 - 9, obj->baseY / 0x100,
                         obj->baseZ / 0x100 + 0xF, obj->sprite->oam.bits.flipX, 1);
        obj->child = shot;
        obj_child_flags(obj, shot, 1);
        shot->handler68 = actor_end_attack;
        share_attack(shot, obj);
        obj_list_push_default(shot);
        shot->handlers[2] = malibut_ball_hit_by_hammer;
        shot->drawGroup = obj->drawGroup;

        shot->targetX = obj->target->part->homeX + 0x800;
        shot->targetY = obj->target->part->homeY;
        shot->targetZ = shot->baseZ;
        ARC_FROM_BASE(shot);
        START_ARC(shot, 0x4000, 0x100);
        shot->timer = 0;
        shot->state = malibut_ball_fly;
        play_sound(0x128, -1);
        obj->state = malibut_toss_end;
    }
}

void malibut_ball_fly(struct Actor *shot)
{
    shot->sprite->rotation += 0x400;
    FLY_ARC(shot, 0x4000);
    if (shot->posZ <= 0)
    {
        obj_release(shot);
    }
}

s32 malibut_ball_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = hammer_contact_check(obj, partner, kind);

    if (result != 0)
    {
        return result;
    }
    sprite_set_action(obj, 1, 0, 0);
    obj->state = malibut_ball_knocked_away;
    return 0;
}

void malibut_toss_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

s32 malibut_bubble_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = jump_contact_check(obj);

    if (result != 0)
    {
        return result;
    }
    obj->state = malibut_bubble_sink;
    return 0;
}

s32 malibut_bubble_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = hammer_contact_check(obj, partner, kind);

    if (result != 0)
    {
        return result;
    }
    obj->state = malibut_bubble_burst;
    return 0;
}

void malibut_bubble_recover(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = malibut_bubble_end;
    }
}

u32 malibut_gesture(struct Actor *obj)
{
    obj->state = malibut_gesture_start;
    return 1;
}

/* Only the start of the attack; the enemy's script goes on with malibut_bubble_small. */
u32 malibut_breathe_in(struct Actor *obj)
{
    obj->work.bubble.big = 0;
    obj->state = malibut_bubble_start;
    return 1;
}

u32 malibut_toss(struct Actor *obj)
{
    obj->state = malibut_toss_start;
    return 1;
}

u32 malibut_bubble_big(struct Actor *obj)
{
    obj->work.bubble.big = 1;
    obj->state = malibut_bubble_start;
    return 1;
}

u32 malibut_bubble_small(struct Actor *obj)
{
    obj->work.bubble.big = 0;
    obj->state = malibut_bubble_ready;
    return 1;
}

void malibut_ball_knocked_away(struct Actor *obj)
{
    obj->posX += 0x200;
    obj->posZ -= 0x380;
    if (obj->posZ <= 0)
    {
        obj_release(obj);
    }
}

void malibut_toss_start(struct Actor *obj)
{
    sprite_set_action(obj, 6, 0, 0);
    obj->state = malibut_toss_throw;
}

void malibut_gesture_start(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        PLAY_ONCE(obj, 5);
        effect_spawn_at(0x1089, BASE_PX(obj), obj);
        obj->timer = 0;
        obj->state = malibut_gesture_wait;
    }
}

void malibut_bubble_sink(struct Actor *obj)
{
    obj->posX -= 0x219;
    obj->posZ -= 0x100;
    if (obj->posX / 0x100 <= -0x20 || obj->posZ / 0x100 <= 0)
    {
        obj_release(obj);
    }
}

void malibut_bubble_burst(struct Actor *obj)
{
    effect_spawn_at(0x1081, BASE_PX(obj), obj);
    obj_release(obj);
}

void malibut_bubble_end(struct Actor *obj)
{
    obj->state = NULL;
}

void malibut_bubble_ready(struct Actor *obj)
{
    sprite_set_action(obj, 3, 0, 0);
    obj->state = malibut_bubble_blow;
}

void malibut_bubble_start(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        PLAY_ONCE(obj, 2);
        if (obj->work.bubble.big == 0)
        {
            obj->state = malibut_breathe_in_end;
        }
        else
        {
            play_sound(0xAF, -1);
            obj->state = malibut_bubble_breathe_out;
        }
    }
}

void malibut_gesture_wait(struct Actor *obj)
{
    if (++obj->timer == 0xF)
    {
        play_sound(0xB5, -1);
    }
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = NULL;
    }
}

void malibut_bubble_breathe_out(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->state = malibut_bubble_blow;
    }
}

void malibut_breathe_in_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = NULL;
    }
}

void boomerang_bro_throw_show_hero(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.aim.hero == 0)
        {
            sprite_set_action(obj, 3, 0, 0);
            effect_spawn_at(0x1284, BASE_PX(obj), obj);
        }
        else
        {
            sprite_set_action(obj, 4, 0, 0);
            effect_spawn_at(0x128D, BASE_PX(obj), obj);
        }
        if (obj->work.aim.variant == 0)
        {
            play_sound(0x28, -1);
        }
        else
        {
            play_sound(0x28, -1);
        }
        obj->state = boomerang_bro_throw_swing;
    }
}

/* u.dx and dy: the way of the boomerang in pixels. */
void boomerang_bro_throw_release(struct Actor *obj)
{
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.aim.variant == 0)
        {
            sprite_set_action(obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xA, 0, 0);
        }
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->timer = 0;
        shot = obj_spawn(obj->part, 0x40F6, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                         obj->baseZ / 0x100 + 0x20, obj->sprite->oam.bits.flipX, 1);
        obj->child = shot;
        obj_child_flags(obj, shot, 1);
        shot->handler68 = actor_end_attack;
        share_attack(shot, obj);
        obj_list_push_default(shot);
        shot->drawGroup = obj->drawGroup;
        if (obj->work.aim.variant == 0)
        {
            shot->u.dx = (shot->baseX - obj->target->part->homeX) / 0x100;
            shot->dy = (shot->baseY - obj->target->part->homeY) / 0x100;
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;
            shot->work.velocity.x = 0x500;
            shot->timer = 0;
            shot->work.velocity.y = 0x500;
            shot->state = boomerang_fly_straight;
            play_sound(0x117, -1);
        }
        else
        {
            sprite_set_action(shot, 1, 0, 0);
            shot->u.dx = (shot->baseX - 0x4000) / 0x100;
            shot->dy = (shot->baseY - obj->target->part->homeY) / 0x100;
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;
            shot->work.velocity.x = 0x480;
            shot->state = boomerang_fly_out;
            play_sound(0x117, -1);
        }
        obj->state = boomerang_bro_throw_wait;
    }
}

extern s16 gBoomerangPathPoints[][2];
extern const s16 gBoomerangPathOffsets[][2];
extern const u8 gHeapTagBoomerangPath[];

/* No attack uses the boomerang_loop states: a curve in x and height around the hero, then straight back. */
void boomerang_loop_start(struct Actor *obj)
{
    s32 i;

    gActorSplinePath = clear_anim_record(heap_alloc2(sizeof(struct SplinePath), 0, gHeapTagBoomerangPath, 0));
    gBoomerangPathPoints[0][0] = obj->baseX / 0x100;
    gBoomerangPathPoints[0][1] = obj->baseZ / 0x100;
    for (i = 1; i <= 4; i++)
    {
        gBoomerangPathPoints[i][0] = obj->target->part->homeX / 0x100 + gBoomerangPathOffsets[i - 1][0];
        gBoomerangPathPoints[i][1] = obj->target->part->homeZ / 0x100 + gBoomerangPathOffsets[i - 1][1];
    }
    init_anim_record(gActorSplinePath, gBoomerangPathPoints, 5, 0x300);
    obj->state = boomerang_loop_fly;
}

extern s32 gBoomerangPathX;
extern s32 gBoomerangPathZ;

void boomerang_loop_fly(struct Actor *obj)
{
    s32 pos[3];

    obj->sprite->rotation += 0x1000;
    if (poll_spline_path(gActorSplinePath, &gBoomerangPathX, &gBoomerangPathZ) == 1)
    {
        obj->posX = gBoomerangPathX;
        obj->posZ = gBoomerangPathZ;
        pos[0] = obj->posX / 0x100;
        pos[1] = obj->posY / 0x100;
        pos[2] = obj->posZ / 0x100 + 0x20;
        offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
    }
    else
    {
        heap_free_b(gActorSplinePath);
        obj->timer = 0;
        obj->state = boomerang_loop_turn;
    }
}

void boomerang_loop_turn(struct Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    if (--obj->timer <= 0)
    {
        MOVE_HOME(obj, 0x900);
        obj->state = boomerang_loop_return;
    }
}

/* Slows down in front of the hero until it flies back; body.timer tells the Bro that it is there. */
void boomerang_fly_straight(struct Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    if (obj->posZ <= 0x7FF && obj->timer != 0)
    {
        obj->timer--;
    }
    else
    {
        obj->posX -= obj->work.velocity.x;
        obj->posY = (obj->dy * ((obj->posX - obj->targetX) << 8)) / (obj->u.dx << 8) + obj->targetY;
        if (obj->posZ > 0x800)
        {
            obj->posZ += obj->work.velocity.y;
            obj->work.velocity.y -= 0x2C;
        }
        if (obj->posX - obj->target->part->homeX <= 0x5DFF)
        {
            obj->work.velocity.x -= 0x19;
        }
        if (obj->work.velocity.x < -0x280)
        {
            obj->work.velocity.x = -0x280;
        }
        if (obj->posX > obj->targetX)
        {
            obj->part->body.timer = 1;
            obj_release(obj);
        }
    }
}

void boomerang_fly_out(struct Actor *obj)
{
    s32 x;

    obj->sprite->rotation += 0x1000;
    x = obj->posX - obj->work.velocity.x;
    obj->posX = x;
    obj->posY = (obj->dy * ((x - obj->targetX) << 8)) / (obj->u.dx << 8) + obj->targetY;
    x -= obj->target->part->homeX;
    if (x <= 0x5DFF)
    {
        obj->work.velocity.x -= 0x11;
    }
    if (obj->posZ > 0x800)
    {
        obj->posZ -= 0xE6;
    }
    if (obj->posX <= 0x3FFF)
    {
        if (obj->posY > 0x6800)
        {
            obj->work.velocity.y = -0x60;
        }
        else
        {
            obj->work.velocity.y = 0x60;
        }
        obj->state = boomerang_turn;
    }
}

/* On the left it changes to the row of the other hero. */
void boomerang_turn(struct Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    obj->posX -= obj->work.velocity.x;
    obj->work.velocity.x -= 0x11;
    obj->posY += obj->work.velocity.y;
    if (obj->posX > 0x4000)
    {
        obj->u.dx = (obj->targetX - obj->baseX) / 0x100;
        obj->dy = (obj->targetY - obj->baseY) / 0x100;
        obj->state = boomerang_fly_back;
    }
}

void boomerang_fly_back(struct Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    obj->posX -= obj->work.velocity.x;
    obj->posY = (obj->dy * ((obj->posX - obj->targetX) << 8)) / (obj->u.dx << 8) + obj->targetY;
    obj->work.velocity.x -= 0x11;
    if (obj->posZ <= 0xFFF)
    {
        obj->posZ += 0xE6;
    }
    if (obj->posX > obj->targetX)
    {
        obj->part->body.timer = 1;
        obj_release(obj);
    }
}

void boomerang_loop_return(struct Actor *obj)
{
    obj->sprite->rotation += 0x1000;
    if (obj->motionLeft == 0)
    {
        obj->part->body.timer = 1;
        obj_release(obj);
    }
}

void boomerang_bro_throw_wait(struct Actor *obj)
{
    s16 frames = obj->timer;

    if (frames != 0)
    {
        if (frames == 1)
        {
            if (obj->work.aim.variant == 0)
            {
                sound_stop_song(0x117);
                sprite_set_action(obj, 7, 0, 0);
            }
            else
            {
                sound_stop_song(0x117);
                sprite_set_action(obj, 0xB, 0, 0);
            }
        }
        else if (obj->work.aim.variant == 0)
        {
            sprite_set_action(obj, 8, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xC, 0, 0);
        }
        obj->state = boomerang_bro_throw_catch;
    }
}

void boomerang_bro_throw_swing(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.aim.variant == 0)
        {
            sprite_set_action(obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 9, 0, 0);
        }
        obj->state = boomerang_bro_throw_release;
    }
}

u32 boomerang_bro_throw_straight(struct Actor *obj)
{
    obj->work.aim.variant = 0;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = boomerang_bro_throw_start;
    return 1;
}

u32 boomerang_bro_throw_wide(struct Actor *obj)
{
    obj->work.aim.variant = 1;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = boomerang_bro_throw_start;
    return 1;
}

void boomerang_bro_throw_catch(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void boomerang_bro_throw_start(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = boomerang_bro_throw_show_hero;
    }
}

void oucher_glass_drop_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        effect_spawn_at(0xEDB, BASE_PX(obj), obj);
        obj->timer = 0x4A;
        effect_spawn_at(0xEEA, obj->target->part->homeX / 0x100 + 0x30, obj->target->part->homeY / 0x100,
                        obj->baseZ / 0x100 + 0x48, obj);
        obj->timer = 0x4A;
        play_sound(0x10C, -1);
        obj->state = oucher_glass_drop_release;
    }
}

void oucher_glass_drop_release(struct Actor *obj)
{
    struct Actor *child;

    if (--obj->timer > 0)
        return;
    sprite_set_action(obj, 4, 0, 0);
    child =
        obj_spawn(obj->part, 0x40DC, obj->target->part->homeX / 256 + 0x30, obj->target->part->homeY / 256,
                  obj->baseZ / 256 + 0x48, obj->sprite->oam.bits.flipX, 1);
    obj->child = child;
    obj_child_flags(obj, child, 2);
    child->handler68 = actor_end_attack;
    share_attack(child, obj);
    obj_list_push_default(child);
    child->handlers[2] = glass_drop_hit_by_hammer;
    child->targetX = child->baseX;
    child->targetZ = child->baseZ;
    child->state = glass_drop_fall;
    play_sound(0x10F, -1);
    obj->state = oucher_glass_drop_wait;
}

void oucher_glass_spout_release(struct Actor *obj)
{
    struct Actor *child;

    if (--obj->timer > 0)
        return;
    child = obj_spawn(obj->part, 0x40DD, obj->target->part->homeX / 256, obj->target->part->homeY / 256 + 2,
                      obj->baseZ / 256, obj->sprite->oam.bits.flipX, 1);
    obj->child = child;
    obj_child_flags(obj, child, 1);
    child->handler68 = actor_end_attack;
    share_attack(child, obj);
    obj_list_push_default(child);
    child->timer = 8;
    child->state = glass_spout_rise;
    play_sound(0x8C, -1);
    obj->state = oucher_glass_spout_wait;
}

void glass_spout_rise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            sprite_set_action(obj, 1, 0, 0);
            gEffectFollower = actor_spawn_hitbox(obj, 0x14F2);
            obj->handlers[1] = glass_spout_jumped_low;
            effect_spawn_at(0xF16, BASE_PX(obj), obj);
            obj->state = glass_spout_grow;
        }
    }
}

s32 glass_spout_jumped_low(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 contact = jump_contact_check(obj);

    if (contact == 0)
    {
        effect_spawn_at(0xF24, BASE_PX(obj), obj);
        obj_release(obj);
        obj->state = glass_spout_end;
    }
    return contact;
}

void glass_spout_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj_release(obj);
    }
}

void glass_spout_grow(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 2, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, 0x1509);
        obj->handlers[1] = glass_spout_jumped_middle;
        obj->state = glass_spout_full;
    }
}

s32 glass_drop_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 slot = hammer_contact_check(obj, partner, kind);

    if (slot != 0)
    {
        return slot;
    }
    obj->state = glass_drop_burst;
    return 0;
}

/* The path is a parabola in x. */
void glass_drop_fall(struct Actor *obj)
{
    s32 dxPx;
    s32 height;
    s32 drop;

    obj->sprite->rotation += 0x200;
    obj->posX -= 0xE6;
    dxPx = (obj->posX - obj->targetX) / 0x100;
    drop = (dxPx * dxPx) * 17;
    height = obj->targetZ - drop;
    obj->posZ = height;
    if (height <= 2047)
    {
        effect_spawn_at(0xF08, BASE_PX(obj), obj);
        obj_release(obj);
    }
}

void oucher_glass_spout_wait(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void oucher_glass_drop_wait(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 oucher_glass_spout(struct Actor *obj)
{
    obj->state = oucher_glass_spout_start;
    return 1;
}

s32 oucher_glass_drop(struct Actor *obj)
{
    obj->state = oucher_glass_drop_start;
    return 1;
}

s32 glass_spout_jumped_middle(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 result = jump_contact_check(obj, partner, kind);
    if (result == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->state = glass_spout_end;
    }
    return result;
}

void glass_spout_full(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        gEffectFollower = actor_spawn_hitbox(obj, 0x151D);
        obj->handlers[1] = glass_spout_jumped_high;
        obj->state = glass_spout_end;
    }
}

void glass_drop_burst(struct Actor *obj)
{
    play_sound(0xAD, -1);
    effect_spawn_at(0xEFF, BASE_PX(obj), obj);
    obj_release(obj);
}

void oucher_glass_spout_start(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = oucher_glass_spout_raise;
    }
}

void oucher_glass_drop_start(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = oucher_glass_drop_raise;
    }
}

s32 glass_spout_jumped_high(struct Actor *obj, struct Actor *other, s32 kind)
{
    return jump_contact_check(obj, other, kind);
}

void oucher_glass_spout_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        effect_spawn_at(0x230A, BASE_PX(obj), obj);
        obj->timer = 0x4A;
        play_sound(0x119, -1);
        obj->state = oucher_glass_spout_release;
    }
}
