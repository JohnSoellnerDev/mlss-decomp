/* Attacks of the Fuzzbush (throws burrs that bounce past the heroes), the Blue, Red and Yellow Virus (jump into
 * the hero) and the Ice Snifit (a block of ice that slides at the hero, or a volley of shots). */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/arc_flight.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "struct/actor_part.h"
#include "actor/actor_inline.h"
#include "struct/world.h"
#include "system/mt19937.h"
#include "globals.h"

extern const s32 gHeroHomeX[];
extern const s32 gHeroHomeY[];

/* Aims 40 pixels in front of a hero who is still up. */
void fuzzbush_throw_release(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *a;
    struct ActorPart *bPart;
    struct ActorPart *part;
    s32 dx;
    s32 dy;
    s32 duration;
    s32 half;
    s32 curve;
    u32 one;

    if (!obj->sprite->flags.bits.animDone)
        return;
    sprite_set_action(obj, 8, 0, 0);
    effect_spawn_at(0xCFA, BASE_PX(obj), obj);
    child = obj_spawn(obj->part, 0x407F, obj->posX / 0x100 - 6, obj->posY / 0x100, obj->posZ / 0x100 + 0xC,
                      obj->sprite->oam.bits.flipX, one = 1);
    if (obj->child != NULL)
    {
        obj_child_flags(obj, child, 1);
    }
    else
    {
        obj_child_flags(obj, child, 1);
    }
    child->handler68 = actor_end_attack;
    do
    {
        share_attack(child, obj);
    } while (0);
    obj_list_push_default(child);
    child->drawGroup = obj->drawGroup;
    child->handlers[0] = burr_touch;
    child->handlers[1] = NULL;
    child->handlers[2] = NULL;
    ARC_FROM_BASE(child);
    a = &gWorld->slots[SLOT_MARIO]->body;
    bPart = gWorld->slots[SLOT_LUIGI]->body.part;
    if (bPart->id >= 0 || a->part->id >= 0)
    {
        part = a->part;
        if (part->id < 0)
        {
            dx = part->homeX + 0x2800 - (child->u.dx << 8);
            dy = part->homeY - (child->dy << 8);
        }
        else
        {
            dx = bPart->homeX + 0x2800 - (child->u.dx << 8);
            dy = bPart->homeY - (child->dy << 8);
        }
    }
    else
    {
        dx = gHeroHomeX[obj->work.volley.next & one] - (child->u.dx << 8);
        dy = gHeroHomeY[obj->work.volley.next & one] - (child->dy << 8);
    }
    duration = SQRT(dx * dx + dy * dy) / 0x1CC;
    half = duration / 2;
    curve = 0x800 / (half * half);
    if (curve == 1)
        curve = 2;
    child->work.arc.curve = -curve;
    child->work.arc.frames = duration;
    child->work.arc.dx = dx;
    child->work.arc.dy = dy;
    child->timer = 0;
    child->targetZ = 8;
    child->state = burr_fly;
    obj->state = fuzzbush_throw_recover;
    play_sound(0x128, -1);
}

/* Every bounce after the first is a small hop of 8 pixels to the left. */
void burr_fly(struct Actor *obj)
{
    s32 frames;
    s32 halfFrames;
    s32 curve;

    FLY_ARC_TO(obj, obj->targetZ << 8);
    if (obj->posZ < 0)
    {
        obj->posZ = 0;
        play_sound(0x7C, -1);
        if (obj->posX / 0x100 < -0x20)
        {
            obj_release(obj);
        }
        else
        {
            obj->u.dx = obj->baseX / 0x100;
            obj->dy = obj->baseY / 0x100;
            obj->dh = 0;
            obj->targetZ = 2;
            frames = SQRT(0x400000) / 0x299;
            halfFrames = frames / 2;
            curve = (obj->targetZ << 8) / (halfFrames * halfFrames);
            if (curve == 1)
            {
                curve = 2;
            }
            obj->work.arc.curve = -curve;
            obj->work.arc.frames = frames;
            obj->work.arc.dx = -0x800;
            obj->work.arc.dy = 0;
            obj->timer = 0;
        }
    }
}

s32 burr_touch(struct Actor *obj, struct Actor *other, s32 kind)
{
    partner_link_update(obj, other, 0xFF);
    effect_spawn_at(0xD0C, BASE_PX(obj), obj);
    obj_release(obj);
    return 0;
}

void fuzzbush_throw_recover(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->timer = 2;
        obj->state = fuzzbush_throw_next;
    }
}

u32 fuzzbush_throw_other_first(struct Actor *obj)
{
    obj->work.volley.first = 1;
    obj->state = fuzzbush_throw_start;
    return 1;
}

u32 fuzzbush_throw(struct Actor *obj)
{
    obj->work.volley.first = 0;
    obj->state = fuzzbush_throw_start;
    return 1;
}

void fuzzbush_throw_next(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            obj->work.volley.next++;
            if (--obj->work.volley.left > 0)
            {
                sprite_set_action(obj, 7, 0, 0);
                obj->state = fuzzbush_throw_release;
            }
            else
            {
                sprite_set_action(obj, 0xA, 0, 0);
                obj->state = fuzzbush_throw_end;
            }
        }
    }
}

void fuzzbush_throw_start(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = fuzzbush_throw_walk;
    }
}

void fuzzbush_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void fuzzbush_throw_walk(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        MOVE_TO(obj, 0x7800, 0x6800, obj->baseZ, 0x180);
        sprite_set_action(obj, 3, 0, 0);
        obj->state = fuzzbush_throw_arrive;
    }
}

void fuzzbush_throw_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.volley.first == 0)
        {
            sprite_set_action(obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 5, 0, 0);
        }
        obj->timer = 4;
        obj->state = fuzzbush_throw_shake;
        play_sound(0xD5, -1);
    }
}

/* Three or four burrs. */
void fuzzbush_throw_shake(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            sprite_set_action(obj, 6, 0, 0);
            obj->work.volley.next = obj->work.volley.first;
            obj->work.volley.left = (mt19937_next() & 1) + 3;
            obj->state = fuzzbush_throw_raise;
        }
    }
}

void fuzzbush_throw_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = fuzzbush_throw_release;
    }
}

void virus_infect_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        MOVE_TO(obj, obj->target->part->homeX + 0x3800, obj->target->part->homeY, obj->baseZ, 0x200);
        sprite_set_action(obj, 3, 0, 0);
        obj->state = virus_infect_arrive;
        play_sound(0x11C, -1);
    }
}

/* Goes back and forth one to four times before it jumps, so that the hero cannot know when. */
void virus_infect_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x11C);
        sprite_set_action(obj, 4, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + 0x1600, obj->target->part->homeY, obj->baseZ, 0x200);
        obj_list_push_default(obj);
        obj->handlers[0] = virus_ignore_touch;
        obj->handlers[2] = virus_hit_by_hammer;
        obj->timer = (mt19937_next() & 3) + 1;
        obj->state = virus_infect_step;
    }
}

/* targetX and targetZ keep the kind of virus and the hero, as the arc takes their place in work. */
void virus_infect_step(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (--obj->timer < 0)
        {
            s32 toTargetX;
            s32 toTargetY;
            s32 frames;
            s32 curve;

            sprite_set_action(obj, 5, 0, 0);
            obj->targetZ = obj->work.aim.hero;
            obj->targetX = obj->target->part->homeX;
            obj->targetY = obj->target->part->homeY;
            ARC_FROM_BASE(obj);
            toTargetX = obj->targetX - (obj->u.dx << 8);
            toTargetY = obj->targetY - (obj->dy << 8);
            frames = SQRT(toTargetX * toTargetX + toTargetY * toTargetY) / 0x100;
            curve = 0x3000 / ((frames / 2) * (frames / 2));
            if (curve == 1)
            {
                curve = 2;
            }
            obj->work.arc.curve = -curve;
            obj->targetX = obj->work.aim.variant;
            obj->work.arc.frames = frames;
            obj->work.arc.dx = toTargetX;
            obj->work.arc.dy = toTargetY;
            obj->timer = 0;
            obj->state = virus_infect_enter;
        }
        else
        {
            MOVE_TO(obj, obj->target->part->homeX + 0x2600 + ((mt19937_next() & 0x1D) << 8),
                    obj->target->part->homeY, obj->baseZ, 0x200);
            obj->state = virus_infect_step_back;
        }
    }
}

static inline struct Actor *virus_spawn_effect(struct Actor *obj, struct ActorPart *target, u32 kind, s32 sp8)
{
    struct ActorPart *part = obj->part;
    return obj_spawn(part, kind, HOME_PX(target), obj->sprite->oam.bits.flipX, sp8);
}

static inline void virus_spawn_sparks(struct Actor *obj, struct Actor *child, u32 id)
{
    s32 x = child->baseX / 0x100;
    s32 y = child->baseY / 0x100;
    s32 h = child->baseZ / 0x100;
    effect_spawn_at(id, x, y, h, obj);
}

/* Takes the hero's place for 30 frames: one picture for every virus, hero and state of health. */
void virus_infect_enter(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *target;
    struct ActorPart *targetPart;
    s32 variant;
    s32 poisoned;

    FLY_ARC(obj, 0x3000);
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0x1000)
    {
        if (obj->target->handler68 != NULL)
        {
            obj->target->handler68(obj->target);
        }
        target = obj->target;
        target->state = virus_host_wait;
        targetPart = target->part;
        poisoned = (targetPart->status & STATUS_POISONED) != 0;
        variant = obj->targetX;
        switch (variant)
        {
        case 0:
            if (obj->targetZ == 0)
            {
                if (poisoned == 0)
                {
                    child = virus_spawn_effect(obj, targetPart, 0x4096, 1);
                }
                else
                {
                    child = virus_spawn_effect(obj, targetPart, 0x4098, 1);
                }
                virus_spawn_sparks(obj, child, 0x114F);
            }
            else
            {
                if (poisoned == 0)
                {
                    child = virus_spawn_effect(obj, targetPart, 0x4097, 1);
                }
                else
                {
                    child = virus_spawn_effect(obj, targetPart, 0x4099, 1);
                }
                virus_spawn_sparks(obj, child, 0x115C);
            }
            break;
        case 1:
            if (obj->targetZ == 0)
            {
                if (poisoned == 0)
                {
                    child = virus_spawn_effect(obj, targetPart, 0x409A, variant);
                }
                else
                {
                    child = virus_spawn_effect(obj, targetPart, 0x409C, variant);
                }
                virus_spawn_sparks(obj, child, 0x1172);
            }
            else
            {
                if (poisoned == 0)
                {
                    child = virus_spawn_effect(obj, targetPart, 0x409B, variant);
                }
                else
                {
                    child = virus_spawn_effect(obj, targetPart, 0x409D, variant);
                }
                virus_spawn_sparks(obj, child, 0x117F);
            }
            break;
        case 2:
            if (obj->targetZ == 0)
            {
                if (poisoned == 0)
                {
                    child = virus_spawn_effect(obj, targetPart, 0x409E, 1);
                }
                else
                {
                    child = virus_spawn_effect(obj, targetPart, 0x40A0, 1);
                }
                virus_spawn_sparks(obj, child, 0x1195);
            }
            else
            {
                if (poisoned == 0)
                {
                    child = virus_spawn_effect(obj, targetPart, 0x409F, 1);
                }
                else
                {
                    child = virus_spawn_effect(obj, targetPart, 0x40A1, 1);
                }
                virus_spawn_sparks(obj, child, 0x11A2);
            }
            break;
        default:
            break;
        }

        obj->child = child;
        obj_child_flags(obj, child, 1);
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        child->drawGroup = obj->drawGroup;
        child->timer = 30;
        child->state = virus_effect_wait;
        obj_detach_active(obj->sprite);
        obj_detach_active(obj->target->sprite);
        obj->state = virus_infect_leave;
        play_sound(0x83, -1);
    }
}

/* The same arc backwards. */
void virus_infect_fly_back(struct Actor *obj)
{
    s32 fromPeak;
    s32 drop;
    s32 peakH;
    obj->posX = (obj->work.arc.dx * obj->timer) / obj->work.arc.frames + (obj->u.dx << 8);
    obj->posY = (obj->work.arc.dy * obj->timer) / obj->work.arc.frames + (obj->dy << 8);
    fromPeak = obj->timer - obj->work.arc.frames / 2;
    drop = fromPeak * fromPeak * obj->work.arc.curve;
    peakH = obj->dh << 8;
    peakH += 0x3000;
    obj->posZ = drop + peakH;
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 virus_ignore_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    return -1;
}

s32 virus_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 contact = enemy_hit_by_hammer(obj, partner, kind);

    if (contact != 0)
    {
        return contact;
    }
    sprite_set_action(obj, 1, 0, 0);
    obj->motionLeft = 0;
    obj->targetX = 0x14;
    obj->state = virus_hit_wait;
    return 0;
}

void virus_effect_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj_release(obj);
    }
}

void virus_infect_leave(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sound_stop_song(0x83);
        obj->target->state = NULL;
        sprite_entry_update(obj->sprite);
        sprite_entry_update(obj->target->sprite);
        sprite_set_action(obj, 6, 0, 0);
        obj->timer--;
        partner_link_update(obj, obj->target, 0xFF);
        obj->state = virus_infect_fly_back;
    }
}

/* State of the hero while the virus is in it. */
void virus_host_wait(struct Actor *obj)
{
}

void virus_infect_step_back(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        MOVE_TO(obj, obj->target->part->homeX + 0x1600, obj->target->part->homeY, obj->baseZ, 0x200);
        obj->state = virus_infect_step;
    }
}

u32 yellow_virus_infect(struct Actor *obj)
{
    obj->work.aim.variant = 2;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = virus_infect_start;
    return 1;
}

u32 red_virus_infect(struct Actor *obj)
{
    obj->work.aim.variant = 1;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = virus_infect_start;
    return 1;
}

u32 blue_virus_infect(struct Actor *obj)
{
    obj->work.aim.variant = 0;
    SET_ATTACKED_HERO(obj->work.aim.hero, obj);
    obj->state = virus_infect_start;
    return 1;
}

void virus_hit_wait(struct Actor *obj)
{
    if (--obj->targetX <= 0)
    {
        obj->targetZ = 0x300;
        obj->state = virus_knocked_back;
    }
}

void virus_infect_start(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = virus_infect_approach;
    }
}

void virus_knocked_back(struct Actor *obj)
{
    obj->posX += 0x200;
    obj->posZ -= obj->targetZ;
    obj->targetZ += 0x66;
    if (obj->posZ <= 0)
    {
        obj->posZ = 0;
        obj->state = enemy_go_home_when_there;
    }
}

void ice_snifit_toss_throw(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        effect_spawn_at(0x1092, BASE_PX(obj), obj);
        child = obj_spawn(obj->part, 0x4106, obj->baseX / 0x100 - 0x12, obj->baseY / 0x100,
                          obj->baseZ / 0x100 + 0x10, obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 1);
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        obj_list_push_default(child);
        child->handlers[2] = ice_block_hit_by_hammer;
        child->drawGroup = obj->drawGroup;
        child->timer = 0;
        child->targetX = obj->target->part->homeX + 0x3600;
        child->targetY = obj->target->part->homeY;
        child->targetZ = child->baseZ;
        ARC_FROM_BASE(child);
        START_ARC(child, 0x3000, 0x200);
        child->timer = 0;
        child->state = ice_block_fly;
        child->targetZ = obj->work.vars[0];
        play_sound(0x57, -1);
        obj->state = ice_snifit_toss_end;
    }
}

/* targetZ is the attack's argument, targetX the speed of the slide. */
void ice_block_fly(struct Actor *obj)
{
    obj->sprite->rotation += obj->targetZ;
    FLY_ARC(obj, 0x3000);
    if (obj->posZ / 0x100 <= 8)
    {
        obj->posZ = 8;
        obj->posY = obj->target->part->homeY + 2;
        effect_spawn_at(0x10A5, BASE_PX(obj), obj);
        sprite_set_action(obj, 1, 0, 0);
        obj->flags.bits.noShadow = 1;
        switch (obj->targetZ)
        {
        case 0:
            obj->targetX = 0x99;
            break;
        case 1:
            obj->targetX = 0x180;
            break;
        default:
            obj->targetX = 0x300;
            break;
        }
        obj->state = ice_block_slide;
        play_sound(0x3B, -1);
    }
}

void ice_snifit_shoot_approach(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        MOVE_TO(obj, obj->target->part->homeX + 0x3800, obj->target->part->homeY, obj->baseZ, 0x200);
        obj->timer = obj->work.burst.shots;
        play_sound(0x81, -1);
        obj->state = ice_snifit_shoot_arrive;
    }
}

void ice_snifit_shoot_fire(struct Actor *obj)
{
    struct Actor *spawned;
    struct Actor *tail;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 8, 0, 0);
        effect_spawn_at(0x10B5, BASE_PX(obj), obj);
        spawned = obj_spawn(obj->part, 0x4107, obj->baseX / 0x100 - 0x12, obj->baseY / 0x100,
                            obj->baseZ / 0x100 + 4, obj->sprite->oam.bits.flipX, 1);
        /* the walk always ends at NULL: a bug of the original, the store goes to address 0x30 */
        tail = obj->child;
        while (tail != NULL)
        {
            tail = tail->child;
        }
        tail->child = spawned;
        obj_child_flags(obj, spawned, 1);
        spawned->handler68 = actor_end_attack;
        share_attack(spawned, obj);
        obj_list_push_default(spawned);
        spawned->handlers[0] = ice_shot_touch;
        spawned->handlers[1] = ice_shot_hit_by_jump;
        spawned->drawGroup = obj->drawGroup;
        spawned->state = ice_shot_fly;
        obj->u.dx = obj->work.burst.pause;
        play_sound(0x85, -1);
        obj->state = ice_snifit_shoot_next;
    }
}

void ice_snifit_shoot_next(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->timer == 0)
        {
            sprite_set_action(obj, 9, 0, 0);
            obj->state = enemy_go_home_when_there;
            return;
        }
        sprite_set_action(obj, 6, 0, 0);
    }
    if (--obj->u.dx > 0)
        return;
    if (--obj->timer > 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = ice_snifit_shoot_fire;
    }
    else
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

s32 ice_shot_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = jump_contact_check(obj, partner, kind);

    if (result != 0)
    {
        return result;
    }
    obj->state = ice_shot_fall;
    effect_spawn_at(0x10C6, BASE_PX(obj), obj);
    return 0;
}

s32 ice_shot_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    partner_link_update(obj, obj->target, 0xFF);
    obj->state = ice_shot_burst;
    return 0;
}

void ice_shot_fly(struct Actor *obj)
{
    obj->posX -= 0x133;
    if (obj->posX / 0x100 <= -0x20)
    {
        obj_release(obj);
    }
}

void ice_snifit_shoot_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->u.dx = obj->work.burst.shots;
        obj->state = ice_snifit_shoot_charge;
    }
}

s32 ice_block_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind)
{
    if (other != other->part->body.child)
    {
        return 1;
    }
    effect_spawn_at(0x10AD, BASE_PX(obj), obj);
    obj->state = ice_block_remove;
    return 0;
}

void ice_block_slide(struct Actor *obj)
{
    obj->posX -= obj->targetX;
    if (obj->posX / 0x100 < -0x20)
    {
        obj_release(obj);
    }
}

void ice_snifit_toss_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = enemy_go_home_when_there;
    }
}

/* The arguments: how many shots (0: 2) and the frames between them. */
u32 ice_snifit_shoot(struct Actor *obj)
{
    if (obj->work.burst.shots == 0)
    {
        obj->work.burst.shots = 2;
        obj->work.burst.pause = 1;
    }
    obj->state = ice_snifit_shoot_approach;
    return 1;
}

u32 ice_snifit_toss(struct Actor *obj)
{
    obj->state = ice_snifit_toss_start;
    return 1;
}

void ice_shot_fall(struct Actor *obj)
{
    obj->posX -= 0x133;
    obj->posZ -= 0x200;
    if (obj->posX / 0x100 <= -0x20 || obj->posZ / 0x100 <= 0)
    {
        obj_release(obj);
    }
}

void ice_shot_burst(struct Actor *obj)
{
    effect_spawn_at(0x10BE, BASE_PX(obj), obj);
    obj_release(obj);
}

void ice_snifit_shoot_charge(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->u.dx <= 0)
        {
            sprite_set_action(obj, 7, 0, 0);
            obj->state = ice_snifit_shoot_fire;
        }
    }
}

void ice_block_remove(struct Actor *obj)
{
    obj_release(obj);
}

void ice_snifit_toss_start(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = ice_snifit_toss_raise;
    }
}

void ice_snifit_toss_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->state = ice_snifit_toss_throw;
    }
}
