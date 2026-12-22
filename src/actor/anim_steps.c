/* The attacks of the Sworm, the Hammer Bro, the Parabeanie, the Super Fly, the Pestnut, the Spiny and the
 * flight of the Gold Beanie. The `..._random` routines, which nothing uses, were to pick one of the attacks,
 * but rand_below(1, ...) is always 0. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/actor.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/anim_steps.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_inline.h"
#include "battle/partner_contact.h"
#include "script/slot_values.h"
#include "system/ram_routines.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

/* A mound of earth creeps to the hero. */
void sworm_ambush_tunnel(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, 0x100);
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = sworm_ambush_burst_out;
    }
}

void sworm_ambush_burst_out(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0 && --obj->timer < 0)
    {
        obj->work.sworm.noSecondHit = 0;
        sprite_set_action(obj, 9, 0, 0);
        actor_spawn_hitbox(obj, 0x138A);
        play_sound(0xAF, -1);
        obj->handlers[1] = sworm_hit_by_jump;
        obj->handler54 = (void(*))index;
        obj->timer = 0;
        obj->state = sworm_ambush_hang;
    }
}

s32 sworm_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *link = &obj->part->body;
    u32 found = enemy_hit_by_jump(link, partner, kind);

    if (found == 0)
    {
        sworm_retreat(link);
    }
    return found;
}

/* It digs itself in and shoots out of the ground under the hero. */
u32 sworm_ambush(struct Actor *obj)
{
    obj->state = sworm_ambush_dig;
    return 1;
}

/* It comes up in front of the hero and bites. */
u32 sworm_bite(struct Actor *obj)
{
    obj->state = sworm_bite_dig;
    return 1;
}

u32 sworm_random(struct Actor *obj)
{
    obj->state = sworm_bite_dig;
    if (rand_below(2, mt19937_next()) != 0)
    {
        obj->state = sworm_ambush_dig;
    }
    return 1;
}

void sworm_ambush_hang(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        obj->state = sworm_ambush_fall;
    }
}

void sworm_ambush_dig(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    play_sound(0x38, -1);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->state = sworm_ambush_go_under;
}

void sworm_bite_dig(struct Actor *obj)
{
    obj->timer = 0;
    sprite_set_action(obj, 2, 0, 0);
    play_sound(0x38, -1);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->state = sworm_bite_go_under;
}

void sworm_retreat(struct Actor *obj)
{
    if (obj->part->hp != 0)
    {
        obj->state = sworm_retreat_when_calm;
    }
}

void sworm_ambush_fall(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        s32 flag = obj->work.sworm.noSecondHit;

        if (flag != 0)
        {
            sprite_set_action(obj, 0xA, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xB, 0, 0);
            actor_spawn_hitbox(obj, 0x13CA);
            obj->handlers[1] = sworm_hit_by_jump;
            obj->handler54 = (void(*))flag;
        }
        obj->timer = 0x18;
        obj->state = sworm_dig_home;
    }
}

void sworm_ambush_go_under(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_hide(obj->sprite);
        MOVE_TO(obj, obj->target->part->homeX + 0x2000, obj->target->part->homeY, obj->target->part->homeZ,
                0x200);
        obj->state = sworm_ambush_surface;
    }
}

void sworm_bite_go_under(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_hide(obj->sprite);
        MOVE_TO(obj, obj->target->part->homeX + 0x2000, obj->target->part->homeY, obj->target->part->homeZ,
                0x200);
        obj->state = sworm_bite_surface;
    }
}

void sworm_dig_home(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        play_sound(0x38, -1);
        PLAY_ONCE(obj, 2);
        obj->state = sworm_home_go_under;
    }
}

void sworm_retreat_when_calm(struct Actor *obj)
{
    if (obj->sprite->anim == 0)
    {
        obj->timer = 0;
        obj->state = sworm_dig_home;
    }
}

void sworm_ambush_surface(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        PLAY_ONCE(obj, 3);
        obj->timer = 8;
        obj->state = sworm_ambush_surfaced;
    }
}

void sworm_bite_surface(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        PLAY_ONCE(obj, 3);
        obj->timer = 0x20;
        obj->state = sworm_bite_surfaced;
    }
}

void sworm_home_go_under(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_hide(obj->sprite);
        MOVE_HOME(obj, 0x400);
        obj->state = sworm_home_surface;
    }
}

void sworm_ambush_surfaced(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = sworm_ambush_tunnel;
    }
}

void sworm_bite_surfaced(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = sworm_bite_rise;
    }
}

void sworm_home_surface(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(0xAF, -1);
        PLAY_ONCE(obj, 3);
        obj->state = sworm_home_rise;
    }
}

void sworm_bite_rise(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[1] = sworm_hit_by_jump;
        obj->handlers[2] = sworm_hit_by_hammer;
        obj->handlers[3] = sworm_hit_by_hammer;
        sprite_set_action(obj, 5, 0, 0);
        play_sound(0x38, -1);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = sworm_bite_risen;
    }
}

void sworm_home_rise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(obj, 5);
        obj->state = sworm_home_stand;
    }
}

s32 sworm_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *link = &obj->part->body;
    u32 result = enemy_hit_by_hammer(link, partner, kind);

    if (result == 0)
    {
        sworm_retreat(link);
    }
    return result;
}

void sworm_bite_risen(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = sworm_bite_stand;
    }
}

void sworm_home_stand(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        actor_end_attack(obj);
    }
}

void sworm_bite_stand(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->timer = 0;
        obj->state = sworm_bite_rear_up;
    }
}

void sworm_bite_rear_up(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        PLAY_ONCE(obj, 7);
        obj->timer = 0;
        obj->state = sworm_bite_reared_up;
    }
}

void sworm_bite_reared_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->state = sworm_bite_snap;
    }
}

void sworm_bite_snap(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        play_sound(0x83, -1);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        actor_spawn_hitbox(obj, 0x1349);
        obj->handlers[2] = sworm_hit_by_hammer;
        obj->handler54 = NULL;
        obj->state = sworm_bite_snapped;
    }
}

void sworm_bite_snapped(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->timer = 0;
        obj->state = sworm_bite_end;
    }
}

void sworm_bite_end(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_remove(obj);
        sprite_set_action(obj, 6, 0, 0);
        obj->timer = 8;
        obj->state = sworm_dig_home;
    }
}

/* Lets go of a hammer that flies to the target. The caller has the locals child and target. */
#define THROW_HAMMER(obj, flyState)                                                                       \
    child = actor_spawn((obj)->part, 0x4138, (obj)->baseX / 0x100 - 0x14, (obj)->baseY / 0x100 - 1,       \
                        (obj)->baseZ / 0x100 + 0x14, (obj)->sprite->oam.bits.flipX, 1);                   \
    (obj)->child = child;                                                                                 \
    obj_child_flags(obj, child, 1);                                                                       \
    child->state = flyState;                                                                              \
    child->handler68 = actor_end_attack;                                                                  \
    share_attack(child, obj);                                                                             \
    contact_list_add_enemy(child);                                                                        \
    child->handlers[2] = hammer_hit_by_hammer;                                                            \
    pass_work(child, obj);                                                                                \
    child->drawGroup = 0xFF;                                                                              \
    sprite_set_action(child, 0, 0, 0);                                                                    \
    child->ground = (obj)->target->part->homeZ;                                                           \
    target = (obj)->target->part;                                                                         \
    child->dhStep = jump_velocity(&child->u.dx, &child->dy, &child->dh,                                   \
                                  target->homeX - (child->baseX - aimXOfs), target->homeY - child->baseY, \
                                  child->ground - (child->baseZ - aimHOfs), 0x5C00, 0x466, 0x100, NULL);  \
    (obj)->attack = NULL

void hammer_bro_throw_release(struct Actor *obj)
{
    s32 aimHOfs = 4;
    s32 aimXOfs = 0xA;
    struct Actor *child;
    struct ActorPart *target;

    if (obj->sprite->flags.bits.animDone)
    {
        THROW_HAMMER(obj, hammer_fly);
        PLAY_ONCE(obj, 3);
        play_sound(0x117, -1);
        obj->state = hammer_bro_throw_end;
    }
}

void hammer_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0x100);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        actor_release(obj);
    }
}

/* At the top of the jump. */
void hammer_bro_jump_throw_release(struct Actor *obj)
{
    s32 aimHOfs = 4;
    s32 aimXOfs = 0xA;
    struct Actor *child;
    struct ActorPart *target;

    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0)
    {
        THROW_HAMMER(obj, jump_hammer_fly);
        PLAY_ONCE(obj, 5);
        play_sound(0x117, -1);
        obj->state = hammer_bro_jump_throw_fall;
    }
}

void hammer_bro_jump_throw_fall(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0 && obj->posZ <= obj->part->homeZ)
    {
        obj->posZ = obj->part->homeZ;
        obj->state = hammer_bro_jump_throw_end;
    }
}

void jump_hammer_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0x100);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        actor_release(obj);
    }
}

void hammer_bro_jump_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_end_attack(obj);
    }
}

void hammer_bro_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_end_attack(obj);
    }
}

s32 hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = hammer_contact_check(obj, partner, kind);

    if (result == 0)
    {
        obj->u.dx = -obj->u.dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        obj->state = hammer_deflected;
        sprite_set_action(obj, -1, 0, 0);
    }
    return result;
}

u32 hammer_bro_jump_throw(struct Actor *obj)
{
    obj->state = hammer_bro_jump_throw_crouch;
    return 1;
}

u32 hammer_bro_throw(struct Actor *obj)
{
    obj->state = hammer_bro_throw_wind_up;
    return 1;
}

u32 hammer_bro_random(struct Actor *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
    {
        obj->state = hammer_bro_throw_wind_up;
    }
    else
    {
        obj->state = hammer_bro_jump_throw_crouch;
    }
    return 1;
}

void hammer_bro_jump_throw_crouch(struct Actor *obj)
{
    obj->timer = 0x30;
    actor_play_timed(obj, 4, 0x1B);
    obj->savedState = hammer_bro_jump_throw_jump;
}

void hammer_bro_throw_wind_up(struct Actor *obj)
{
    obj->timer = 0x30;
    actor_play_timed(obj, 2, 0x1B);
    obj->savedState = hammer_bro_throw_swing;
}

void hammer_deflected(struct Actor *obj)
{
    s32 pos[3];

    obj->posX = obj->baseX + obj->u.dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= 0x5E;
    get_screen_pos(obj, pos);
    if (pos[0] < -16 || pos[1] > 272)
    {
        actor_release(obj);
    }
}

void hammer_bro_jump_throw_jump(struct Actor *obj)
{
    obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, 0, 0, 0, 0x1400, 0x499, 0xFD, NULL);
    play_sound(0x69, -1);
    PLAY_ONCE(obj, 4);
    obj->state = hammer_bro_jump_throw_release;
}

void hammer_bro_throw_swing(struct Actor *obj)
{
    PLAY_ONCE(obj, 2);
    obj->state = hammer_bro_throw_release;
}

void parabeanie_swoop_dive(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ + 0x800,
                0x200);
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = parabeanie_swoop_pull_up;
    }
}

void parabeanie_swoop_pull_up(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer < 0)
    {
        MOVE_TO(obj, obj->target->part->homeX + 0x2800, obj->target->part->homeY, obj->part->homeZ, 0x400);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = parabeanie_swoop_go_home;
    }
}

void parabeanie_dash_run(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, 0x200);
        sprite_set_action(obj, 8, 0, 0);
        play_sound(0x81, -1);
        obj->timer = 0x18;
        obj->state = parabeanie_dash_back_off;
    }
}

void parabeanie_dash_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer < 0)
    {
        sound_stop_song(0x81);
        MOVE_TO(obj, obj->target->part->homeX + 0x2800, obj->target->part->homeY, obj->target->part->homeZ,
                0x400);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = parabeanie_dash_go_home;
    }
}

void parabeanie_dash_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_remove(obj);
        MOVE_HOME(obj, 0x600);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = parabeanie_dash_end;
    }
}

void parabeanie_swoop_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_remove(obj);
        MOVE_HOME(obj, 0x600);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = parabeanie_swoop_end;
    }
}

/* It lands in front of the hero and runs at them. */
u32 parabeanie_dash(struct Actor *obj)
{
    obj->state = parabeanie_dash_start;
    return 1;
}

/* It dives at the hero from the air. */
u32 parabeanie_swoop(struct Actor *obj)
{
    obj->state = parabeanie_swoop_start;
    return 1;
}

u32 parabeanie_random(struct Actor *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
    {
        obj->state = parabeanie_swoop_start;
    }
    else
    {
        obj->state = parabeanie_dash_start;
    }
    return 1;
}

void parabeanie_dash_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        actor_end_attack(obj);
    }
}

void parabeanie_dash_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        play_sound(0x8D, -1);
        obj->state = parabeanie_dash_approach;
    }
}

void parabeanie_swoop_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        actor_end_attack(obj);
    }
}

void parabeanie_swoop_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        play_sound(0x8D, -1);
        obj->state = parabeanie_swoop_approach;
    }
}

void parabeanie_dash_approach(struct Actor *obj)
{
    MOVE_TO(obj, obj->target->part->homeX + 0x2800, obj->target->part->homeY, obj->part->homeZ, 0x500);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = parabeanie_dash_descend;
}

void parabeanie_swoop_approach(struct Actor *obj)
{
    MOVE_TO(obj, obj->target->part->homeX + 0x2800, obj->target->part->homeY, obj->part->homeZ, 0x200);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = parabeanie_swoop_aim;
}

void parabeanie_dash_descend(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(0x8D, -1);
        MOVE_TO(obj, obj->target->part->homeX + 0x2800, obj->target->part->homeY, obj->target->part->homeZ,
                0x500);
        sprite_set_action(obj, 6, 0, 0);
        obj->state = parabeanie_dash_land;
    }
}

void parabeanie_swoop_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->timer = 0x18;
        obj->state = parabeanie_swoop_dive;
    }
}

void parabeanie_dash_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(0x2E, -1);
        contact_list_add_enemy(obj);
        obj->handlers[0] = parabeanie_dash_touch;
        obj->handlers[1] = parabeanie_dash_hit_by_jump;
        obj->handlers[2] = parabeanie_dash_hit_by_hammer;
        sprite_set_action(obj, 7, 0, 0);
        obj->timer = 0x10;
        obj->state = parabeanie_dash_run;
    }
}

s32 parabeanie_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x81);
    return enemy_hit_by_hammer(obj, partner, kind);
}

s32 parabeanie_dash_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x81);
    return enemy_hit_by_jump(obj, partner, kind);
}

s32 parabeanie_dash_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(0x81);
    return partner_link_update(obj, partner, kind);
}

void super_fly_hop_approach(struct Actor *obj)
{
    s32 groundH;

    HOP_TO(obj, obj->target->part->homeX + 0x3400, obj->target->part->homeY, obj->target->part->homeZ, 0x400,
           0x400);
    play_sound(0x8D, -1);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = super_fly_hop_approach_fly;
}

void super_fly_hop_approach_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, 4, 0, 0);
        obj->work.hops.left = rand_below(3, mt19937_next());
        obj->timer = 8;
        obj->state = super_fly_hop_next;
    }
}

/* It hops on the spot up to twice before it comes nearer. */
void super_fly_hop_next(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        s32 groundH;

        if (--obj->work.hops.left >= 0)
        {
            obj->state = super_fly_hop_in_place;
        }
        else
        {
            contact_list_add_enemy(obj);
            obj->targetX = obj->target->part->homeX;
            obj->targetY = obj->target->part->homeY;
            obj->targetZ = groundH = obj->target->part->homeZ;
            obj->ground = groundH;
            obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, (obj->targetX - obj->baseX) / 2,
                                        (obj->targetY - obj->baseY) / 2, (groundH - obj->baseZ) / 2, 0x800,
                                        0x200, 0xFD, NULL);
            play_sound(0x8D, -1);
            sprite_set_action(obj, 3, 0, 0);
            obj->state = super_fly_hop_halfway_fly;
        }
    }
}

void super_fly_hop_halfway_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = super_fly_hop_onto_hero;
    }
}

void super_fly_hop_onto_hero(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        s32 groundH;

        HOP_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, 0x800,
               0x200);
        play_sound(0x8D, -1);
        sprite_set_action(obj, 3, 0, 0);
        obj->state = super_fly_hop_onto_hero_fly;
    }
}

void super_fly_hop_onto_hero_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 0x10;
        obj->state = super_fly_hop_home;
    }
}

void super_fly_hop_home(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        s32 groundH;

        contact_list_remove(obj);
        HOP_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x400, 0x400);
        play_sound(0x8D, -1);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = super_fly_hop_home_fly;
    }
}

void super_fly_hop_home_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        actor_end_attack(obj);
    }
}

void super_fly_hop_in_place_fly(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->timer = 8;
        obj->state = super_fly_hop_next;
    }
}

void super_fly_hop_in_place(struct Actor *obj)
{
    s32 groundH;

    HOP_TO(obj, obj->baseX, obj->baseY, obj->baseZ, 0xC00, 0x200);
    play_sound(0x8D, -1);
    sprite_set_action(obj, 3, 0, 0);
    obj->state = super_fly_hop_in_place_fly;
}

u32 super_fly_hop(struct Actor *obj)
{
    obj->state = super_fly_hop_start;
    return 1;
}

void super_fly_hop_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        obj->state = super_fly_hop_approach;
    }
}

void pestnut_roll_approach(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        MOVE_TO(obj, obj->target->part->homeX + 0x2C00, obj->target->part->homeY, obj->target->part->homeZ,
                0x400);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = pestnut_roll_aim;
    }
}

void pestnut_roll_run(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ,
                obj->work.pestnutRoll.speed << 8);
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 8;
        obj->state = pestnut_roll_go_home;
    }
}

void pestnut_roll_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        MOVE_HOME(obj, 0x600);
        sprite_set_action(obj, 5, 0, 0);
        obj->state = pestnut_roll_end;
    }
}

void pestnut_sneak_hopping(struct Actor *obj)
{
    HOP_FRAME(obj, 0xFD);
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        sprite_set_action(obj, 2, 0, 0);
        obj->sprite->oam.flip.x ^= 1;
        play_sound(0x11A, -1);
        obj->timer = 32;
        obj->state = pestnut_sneak_leave;
    }
}

void pestnut_sneak_leave(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        obj->targetX = obj->target->part->homeX + (obj->work.pestnutSneak.unused << 8);
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->targetX = 0x11000;
        START_MOVE(obj, obj->work.pestnutSneak.speed << 8);
        obj->timer = 0x14;
        obj->state = pestnut_sneak_run;
    }
}

void pestnut_sneak_run(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        struct ActorPart *data;

        if (--obj->timer < 0)
        {
            contact_list_add_enemy(obj);
            obj->handlers[1] = pestnut_sneak_hit_by_jump;
            data = obj->target->part;
            obj->baseX = data->homeX + (obj->work.pestnutSneak.fromX << 8);
            obj->posX = obj->baseX;
            obj->baseY = data->homeY;
            obj->posY = obj->baseY;
            obj->baseZ = data->homeZ;
            obj->posZ = obj->baseZ;
            obj->targetX = data->homeX + 0x400;
            obj->targetY = data->homeY;
            obj->targetZ = data->homeZ;
            START_MOVE(obj, obj->work.pestnutSneak.speed << 8);
            sprite_set_action(obj, 4, 0, 0);
            obj->state = pestnut_sneak_go_home;
        }
    }
}

void pestnut_sneak_go_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        contact_list_remove(obj);
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;
        START_MOVE(obj, 0x400);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = pestnut_sneak_end;
    }
}

s32 pestnut_sneak_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result;

    obj->handler54 = obj->state;
    result = enemy_hit_by_jump(obj, partner, kind);
    if (result == 0)
    {
        obj->state = pestnut_sneak_resume;
    }
    return result;
}

void pestnut_sneak_resume(struct Actor *obj)
{
    if (obj->sprite->anim == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = obj->handler54;
    }
}

void pestnut_roll_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x11A);
        actor_end_attack(obj);
    }
}

void pestnut_roll_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->timer = obj->work.pestnutRoll.aimTime;
        obj->state = pestnut_roll_run;
    }
}

/* It leaves the screen on the right and comes back at the hero from a given side. The arguments: unused, where
 * it comes back, in pixels from the hero, and its speed. */
u32 pestnut_sneak(struct Actor *obj)
{
    obj->state = pestnut_sneak_start;
    return 1;
}

/* The arguments: its speed and how long it takes aim. */
u32 pestnut_roll(struct Actor *obj)
{
    obj->state = pestnut_roll_start;
    return 1;
}

u32 pestnut_random(struct Actor *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
    {
        obj->state = pestnut_roll_start;
    }
    else
    {
        obj->state = pestnut_sneak_start;
    }
    return 1;
}

void pestnut_sneak_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x11A);
        obj->sprite->oam.flip.x ^= 1;
        actor_end_attack(obj);
    }
}

void pestnut_sneak_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        obj->state = pestnut_sneak_hop;
    }
}

void pestnut_roll_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        obj->state = pestnut_roll_curl_up;
    }
}

void pestnut_sneak_hop(struct Actor *obj)
{
    s32 ground_h;

    obj->ground = ground_h = obj->part->homeZ;
    obj->dhStep =
        jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, 0, 0, ground_h - obj->baseZ, 0x1400, 0x4CC, 0xFD, NULL);
    play_sound(0x30, -1);
    obj->state = pestnut_sneak_hopping;
}

void pestnut_roll_curl_up(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    play_sound(0x11A, -1);
    obj->timer = 0x30;
    obj->state = pestnut_roll_approach;
}

void gold_beanie_flee_run(struct Actor *obj)
{
    struct ActorPart *data;
    s32 screenX;
    s32 screenY;
    s32 screenH;
    s32 dist;

    set_world_flag0(0);
    sprite_set_action(obj, 2, 0, 0);
    obj->sprite->oam.flip.x ^= 1;
    play_sound(0x82, -1);
    if ((rand_below(1, mt19937_next())) != 0)
    {
        obj->state = gold_beanie_flee_part_way;
    }
    else
    {
        data = obj->part;
        screenX = data->homeX / 0x100;
        screenY = data->homeY / 0x100;
        screenH = data->homeZ / 0x100;
        world_to_screen(&screenX, &screenY, &screenH, 0);
        dist = 0x110 - screenX;
        MOVE_TO(obj, obj->part->homeX + dist * 0x100, obj->part->homeY, obj->part->homeZ, 0x400);
        obj->state = gold_beanie_flee_gone;
    }
}

void gold_beanie_flee_part_way(struct Actor *obj)
{
    struct ActorPart *data;
    s32 screenX;
    s32 screenY;
    s32 screenH;

    data = obj->part;
    screenX = data->homeX / 0x100;
    screenY = data->homeY / 0x100;
    screenH = data->homeZ / 0x100;
    world_to_screen(&screenX, &screenY, &screenH, 0);
    MOVE_TO(obj, obj->part->homeX + rand_below(0xf0 - screenX, mt19937_next()) * 0x100, obj->part->homeY,
            obj->part->homeZ, 0x400);
    obj->state = gold_beanie_flee_taunt;
}

void gold_beanie_flee_on(struct Actor *obj)
{
    struct ActorPart *data;
    s32 screenX;
    s32 screenY;
    s32 screenH;
    s32 dist;

    if (--obj->timer < 0)
    {
        data = obj->part;
        screenX = data->homeX / 0x100;
        screenY = data->homeY / 0x100;
        screenH = data->homeZ / 0x100;
        world_to_screen(&screenX, &screenY, &screenH, 0);
        dist = 0x110 - screenX;
        MOVE_TO(obj, obj->part->homeX + dist * 0x100, obj->part->homeY, obj->part->homeZ, 0x400);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = gold_beanie_flee_gone;
    }
}

void gold_beanie_flee_taunt(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        play_sound(0x84, -1);
        obj->timer = 0x20;
        obj->state = gold_beanie_flee_on;
    }
}

void gold_beanie_flee_gone(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        part_remove(obj->part);
        actor_end_attack(obj);
    }
}

/* It runs off the screen and is out of the battle. */
u32 gold_beanie_flee(struct Actor *obj)
{
    obj->state = gold_beanie_flee_run;
    return 1;
}

/* It is thrown like a ball that comes to a halt and rolls back: the speed falls from 0x200 to -0x200, just so
 * that the distance is a little more than that to the hero. */
void spiny_roll_run(struct Actor *obj)
{
    struct ActorPart *ownerData;
    s32 quarterX;
    s32 quarterY;
    s32 quarterH;
    s32 quarterDist;
    s32 span;

    if (--obj->timer < 0)
    {
        obj->targetX = obj->baseX;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;
        ownerData = obj->target->part;
        quarterX = (ownerData->homeX - obj->baseX) / 4;
        quarterY = (ownerData->homeY - obj->baseY) / 4;
        quarterH = (ownerData->homeZ - obj->baseZ) / 4;
        quarterDist = SQRT(quarterX * quarterX + quarterY * quarterY + quarterH * quarterH);
        span = (quarterDist << 3) + (obj->u.dx = 0x200);
        obj->dy = DIV((span >> 1) - 0x40000, span);
        obj->handler54 = spiny_roll_bounce_back;
        sprite_set_action(obj, 5, 0, 0);
        obj->state = spiny_roll_running;
    }
}

void spiny_roll_running(struct Actor *obj)
{
    s16 x;
    s16 y;
    s16 h;

    obj->u.dx += obj->dy;
    set_velocity_3d(&x, &y, &h, obj->target->part->homeX - obj->targetX,
                    obj->target->part->homeY - obj->targetY, obj->target->part->homeZ - obj->targetZ,
                    obj->u.dx);
    obj->posX = obj->baseX + x;
    obj->posY = obj->baseY + y;
    obj->posZ = obj->baseZ + h;
    if (obj->u.dx <= -0x200)
    {
        PLAY_ONCE(obj, 6);
        obj->state = spiny_roll_go_home;
    }
}

void spiny_charge_run(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        contact_list_add_enemy(obj);
        obj->handlers[0] = spiny_charge_touch;
        MOVE_TO(obj, obj->target->part->homeX, obj->target->part->homeY, obj->target->part->homeZ, 0x200);
        sprite_set_action(obj, 9, 0, 0);
        play_sound(0x81, -1);
        obj->timer = 2;
        obj->state = spiny_charge_back_off;
    }
}

void spiny_charge_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer < 0)
    {
        contact_list_remove(obj);
        sound_stop_song(0x81);
        MOVE_TO(obj, obj->target->part->homeX + 0x3400, obj->target->part->homeY, obj->target->part->homeZ,
                0x600);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = spiny_charge_end;
    }
}

void spiny_charge_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = enemy_go_home_when_there;
    }
}

s32 spiny_charge_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = partner_link_update(obj, partner, kind);
    sound_stop_song(0x81);
    return result;
}

void spiny_roll_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        contact_list_remove(obj);
        MOVE_HOME(obj, 0x600);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = spiny_roll_end;
    }
}

void spiny_roll_bounce_back(struct Actor *obj)
{
    obj->u.dx = 0xFF9C;
    obj->state = spiny_roll_running;
}

u32 spiny_charge(struct Actor *obj)
{
    obj->state = spiny_charge_start;
    return 1;
}

u32 spiny_roll(struct Actor *obj)
{
    obj->state = spiny_roll_start;
    return 1;
}

u32 spiny_random(struct Actor *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
    {
        obj->state = spiny_roll_start;
    }
    else
    {
        obj->state = spiny_charge_start;
    }
    return 1;
}

void spiny_charge_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        obj->state = spiny_charge_approach;
    }
}

void spiny_roll_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        actor_end_attack(obj);
    }
}

void spiny_roll_start(struct Actor *obj)
{
    if (is_unpacking() == 0)
    {
        obj->state = spiny_roll_approach;
    }
}

void spiny_charge_approach(struct Actor *obj)
{
    MOVE_TO(obj, obj->target->part->homeX + 0x3400, obj->target->part->homeY, obj->target->part->homeZ,
            0x400);
    obj->state = spiny_charge_aim;
}

void spiny_roll_approach(struct Actor *obj)
{
    MOVE_TO(obj, obj->target->part->homeX + 0x2000, obj->target->part->homeY, obj->target->part->homeZ,
            0x400);
    play_sound(0x81, -1);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = spiny_roll_stop;
}

void spiny_charge_aim(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->timer = 0x20;
        obj->state = spiny_charge_get_set;
    }
}

void spiny_roll_stop(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        PLAY_ONCE(obj, 3);
        contact_list_add_enemy(obj);
        obj->state = spiny_roll_curl_up;
    }
}

void spiny_charge_get_set(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = spiny_charge_run;
    }
}

void spiny_roll_curl_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        play_sound(0x62, -1);
        obj->timer = 0x20;
        obj->state = spiny_roll_run;
    }
}

/* An unused shot that gets faster until it leaves the screen. */
void unused_shot_fly(struct Actor *obj)
{
    s32 screen[3];

    obj->u.dx += 4;
    if (obj->sprite->oam.bits.flipX)
    {
        obj->posX = obj->baseX - obj->u.dx;
    }
    else
    {
        obj->posX = obj->baseX + obj->u.dx;
    }
    get_screen_pos(obj, screen);
    if (screen[0] <= -0x10)
    {
        actor_release(obj);
    }
}
