/* The Lakipea, which throws an egg that turns into a Sharpea, and the Sharpea's own attack; at the top the end
 * of Luigi's part in the Thunder Bros. */

#include "global.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/battle_sound.h"
#include "actor/actor_motion.h"
#include "actor/owner_moves.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_objects.h"
#include "hero/object_states.h"
#include "hero/pair_tracked.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "effect/particle_points.h"
#include "globals.h"
#include "actor/actor_inline.h"
#include "actor/actor_shot.h"

void thunder_adv_luigi_lands(struct Actor *obj)
{
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *body = &luigiPart->body;

    path_jump_step(body);
    body->child->posX = body->posX;
    body->child->posY = body->posY;
    body->child->posZ = body->posZ;
    if (luigiPart->body.flags.motion.done)
    {
        obj->state = thunder_adv_wait_mario;
    }
}

void thunder_bros_luigi_back(struct Actor *obj)
{
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    path_step(luigi);
    if (luigi->flags.motion.done)
    {
        if (ACTOR_ACTIVE(luigi))
        {
            sprite_set_action(luigi, 0, -1, 0);
            luigi->sprite->oam.bits.flipX = 0;
            luigi->sprite->flags.bits.mode = ANIM_LOOP;
        }
        obj->state = thunder_bros_wait_mario;
    }
}

void sharpea_dash_hopping(struct Actor *obj)
{
    obj->u.dx = obj->u.dx * 0x104 / 0x100;
    obj->dy = obj->dy * 0x104 / 0x100;
    obj->dh += obj->dhStep;
    apply_velocity(obj);
    if (obj->posZ <= obj->part->homeZ)
    {
        obj->posZ = obj->part->homeZ;
        PLAY_THEN(obj, 3, obj->work.args.delay, sharpea_dash_run);
    }
}

void sharpea_dash_run(struct Actor *obj)
{
    play_sound(SE_ENEMY_RUN, -1);
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->target->part->homeZ;
    obj->targetZ = obj->baseZ;
    START_MOVE(obj, 0x200);
    PLAY_LOOP(obj, 4);
    obj->timer = 0x10;
    obj->state = sharpea_dash_back_off;
}

void sharpea_dash_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        play_sound(SE_ENEMY_RUN, -1);
        MOVE_TO(obj, obj->baseX + 0x2800, obj->baseY, obj->baseZ, 0x400);
        sprite_set_action(obj, 5, 0, 0);
        obj->state = sharpea_dash_stop;
    }
}

void sharpea_dash_stop(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* The argument: how long it takes aim after its hop, in frames. */
u32 sharpea_dash(struct Actor *obj)
{
    obj->state = sharpea_dash_approach;
    return 1;
}

void sharpea_dash_approach(struct Actor *obj)
{
    play_sound(SE_ENEMY_RUN, -1);
    MOVE_TO(obj, obj->target->part->homeX + 0x2800, obj->target->part->homeY, obj->target->part->homeZ,
            0x200);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = sharpea_dash_hop;
}

void sharpea_dash_hop(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_RUN);
        play_sound(0x30, -1);
        obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, 0, 0, 0, 0x1400, 0x4CC, 0x104, NULL);
        sprite_set_action(obj, 3, 0, 0);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = sharpea_dash_touch;
        obj->handlers[CONTACT_HAMMER] = sharpea_dash_hit_by_hammer;
        obj->state = sharpea_dash_hopping;
    }
}

s32 sharpea_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_hit_by_hammer(obj, partner, kind);
}

s32 sharpea_dash_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    sound_stop_song(SE_ENEMY_RUN);
    return enemy_attack_hit(obj, partner, kind);
}

/* Throws an egg that hops three times on its way to the hero; the first one ends at groundH. */
#define LAKIPEA_THROW_EGG(obj, eggState, groundH, endState)                                                \
    {                                                                                                      \
        struct Actor *child;                                                                               \
        struct ActorPart *ownerPart;                                                                       \
        s16 *dxp;                                                                                          \
        s16 *dyp;                                                                                          \
        s16 *dhp;                                                                                          \
        s32 *limitp;                                                                                       \
        s32 thirdX;                                                                                        \
        s32 thirdY;                                                                                        \
                                                                                                           \
        if (obj->sprite->flags.bits.animDone)                                                              \
        {                                                                                                  \
            child = actor_spawn(obj->part, 0x4070, obj->baseX / 0x100, obj->baseY / 0x100,                 \
                                obj->baseZ / 0x100 + 0xC, obj->sprite->oam.bits.flipX, 1);                 \
            obj->child = child;                                                                            \
            obj_child_flags(obj, child, 1);                                                                \
            child->state = eggState;                                                                       \
            SEND_SHOT(child, obj);                                                                         \
            child->handlers[CONTACT_HAMMER] = lakipea_egg_hit_by_hammer;                                   \
            pass_work(child, obj);                                                                         \
            child->drawGroup = 0xFF;                                                                       \
            sprite_set_action(child, 2, 0, 0);                                                             \
            limitp = &child->ground;                                                                       \
            ownerPart = obj->target->part;                                                                 \
            *limitp = ownerPart->homeZ;                                                                    \
            dxp = &child->u.dx;                                                                            \
            dyp = &child->dy;                                                                              \
            dhp = &child->dh;                                                                              \
            thirdX = (ownerPart->homeX - child->baseX) / 3;                                                \
            thirdY = (ownerPart->homeY - child->baseY) / 3;                                                \
            child->dhStep = jump_velocity(dxp, dyp, dhp, thirdX, thirdY, (groundH) - child->baseZ, 0x3C00, \
                                          0x4CC, 0xFD, NULL);                                              \
            obj->attack = NULL;                                                                            \
            PLAY_ONCE(obj, (obj->target->part->id == PART_ID_MARIO) ? 5 : 9);                              \
            obj->state = endState;                                                                         \
        }                                                                                                  \
    }

void lakipea_throw_hatching_release(struct Actor *obj)
{
    LAKIPEA_THROW_EGG(obj, hatching_egg_first_hop, *limitp, lakipea_throw_hatching_end);
}

/* An egg lands and hops on, half of the way to the hero. */
#define EGG_HOP_ON(obj, rise)                                                                 \
    {                                                                                         \
        struct ActorPart *ownerPart;                                                          \
        s32 halfX;                                                                            \
        s32 halfY;                                                                            \
                                                                                              \
        (obj)->posZ = (obj)->ground;                                                          \
        play_sound(0x65, -1);                                                                 \
        ownerPart = (obj)->target->part;                                                      \
        (obj)->ground = ownerPart->homeZ;                                                     \
        halfX = (ownerPart->homeX - (obj)->baseX) / 2;                                        \
        halfY = (ownerPart->homeY - (obj)->baseY) / 2;                                        \
        (obj)->dhStep = jump_velocity(&(obj)->u.dx, &(obj)->dy, &(obj)->dh, halfX, halfY,     \
                                      (obj)->ground - (obj)->baseZ, rise, 0x4CC, 0xFD, NULL); \
    }

void hatching_egg_first_hop(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    apply_velocity(obj);
    if (obj->posZ <= obj->ground)
    {
        EGG_HOP_ON(obj, 0x1400);
        obj->state = hatching_egg_second_hop;
    }
}

void hatching_egg_second_hop(struct Actor *obj)
{
    struct ActorPart *spawned;

    obj->dh += obj->dhStep;
    apply_velocity(obj);
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        spawned = place_part_by_layout(obj->work.egg.slot, 0x16, 1);
        enemy_start_attack(&spawned->body, obj->target, 0);
        spawned->attackFlags.bits.hadTurn = 1;
        sprite_set_action(&spawned->body, 0, -1, 0);
        spawned->body.posX = obj->posX;
        spawned->body.posY = obj->posY;
        spawned->body.posZ = obj->posZ;
        spawned->body.state = hatched_sharpea_uncurl;
        obj->part->body.work.egg.done = 1;
        actor_release(obj);
    }
}

void hatched_sharpea_hopping(struct Actor *obj)
{
    obj->u.dx = obj->u.dx * 0x104 / 0x100;
    obj->dy = obj->dy * 0x104 / 0x100;
    obj->dh += obj->dhStep;
    apply_velocity(obj);
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        PLAY_THEN(obj, 3, obj->work.args.delay, hatched_sharpea_run);
    }
}

void hatched_sharpea_run(struct Actor *obj)
{
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->target->part->homeZ;
    obj->targetZ = obj->baseZ;
    START_MOVE(obj, 0x200);
    sprite_set_action(obj, 4, 0, 0);
    obj->timer = 0x10;
    obj->state = hatched_sharpea_back_off;
}

void hatched_sharpea_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        MOVE_TO(obj, obj->baseX + 0x2800, obj->baseY, obj->baseZ, 0x400);
        sprite_set_action(obj, 5, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void lakipea_throw_plain_release(struct Actor *obj)
{
    LAKIPEA_THROW_EGG(obj, plain_egg_first_hop, obj->ground, lakipea_throw_plain_end);
}

void plain_egg_first_hop(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    apply_velocity(obj);
    if (obj->posZ <= obj->ground)
    {
        EGG_HOP_ON(obj, 0x2800);
        obj->part->body.work.egg.done = 1;
        obj->state = plain_egg_second_hop;
    }
}

void plain_egg_second_hop(struct Actor *obj)
{
    struct ActorPart *target;
    s32 targetH;

    obj->dh += obj->dhStep;
    apply_velocity(obj);
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        target = obj->target->part;
        obj->ground = targetH = target->homeZ;
        obj->dhStep =
            jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, target->homeX - obj->baseX,
                          target->homeY - obj->baseY, targetH - obj->baseZ, 0x1400, 0x4CC, 0xFD, NULL);
        obj->state = plain_egg_third_hop;
    }
}

void plain_egg_third_hop(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posX = obj->baseX + obj->u.dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;
    if (obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        effect_spawn_at(0xC6E, BASE_PX(obj), obj->target);
        play_sound(SE_SHOT_BURST, -1);
        actor_release(obj);
    }
}

void lakipea_throw_plain_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_end_attack(obj);
    }
}

void hatched_sharpea_uncurl(struct Actor *obj)
{
    contact_list_add_enemy(obj);
    PLAY_ONCE(obj, 6);
    obj->state = hatched_sharpea_hop;
}

void lakipea_throw_hatching_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_end_attack(obj);
    }
}

s32 lakipea_egg_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = hammer_contact_check(obj, partner, kind);

    if (result == 0)
    {
        KNOCK_BACK_SHOT(obj, lakipea_egg_fall);
    }
    return result;
}

u32 lakipea_throw_plain_start(struct Actor *obj)
{
    obj->state = lakipea_throw_plain;
    return 1;
}

u32 lakipea_throw_hatching_start(struct Actor *obj)
{
    obj->state = lakipea_throw_hatching;
    return 1;
}

/* If there is room for another enemy, a Sharpea hatches where the egg lands; else the egg flies on at the hero. */
u32 lakipea_throw_egg(struct Actor *obj)
{
    obj->work.egg.slot = find_enemy_slot(0x16);
    if (obj->work.egg.slot >= 0)
    {
        obj->state = lakipea_throw_hatching;
    }
    else
    {
        obj->state = lakipea_throw_plain;
    }
    return 1;
}

void lakipea_throw_plain(struct Actor *obj)
{
    if (!is_unpacking())
    {
        obj->state = lakipea_throw_plain_look;
    }
}

void hatched_sharpea_hop(struct Actor *obj)
{
    s32 targetH;

    if (obj->sprite->flags.bits.animDone)
    {
        obj->ground = targetH = obj->part->homeZ;
        obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, 0, 0, targetH - obj->baseZ, 0x1400, 0x4CC,
                                    0x104, NULL);
        sprite_set_action(obj, 3, 0, 0);
        obj->state = hatched_sharpea_hopping;
    }
}

void lakipea_throw_hatching(struct Actor *obj)
{
    if (!is_unpacking())
    {
        obj->state = lakipea_throw_hatching_look;
    }
}

void lakipea_egg_fall(struct Actor *obj)
{
    knocked_shot_fall(obj);
}

void lakipea_throw_plain_look(struct Actor *obj)
{
    sprite_set_action(obj, obj->target->part->id == PART_ID_MARIO ? 2 : 6, 0, 0);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->state = lakipea_throw_plain_raise;
}

void lakipea_throw_hatching_look(struct Actor *obj)
{
    sprite_set_action(obj, obj->target->part->id == PART_ID_MARIO ? 2 : 6, 0, 0);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->state = lakipea_throw_hatching_raise;
}

void lakipea_throw_plain_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, obj->target->part->id == PART_ID_MARIO ? 3 : 7, 0, 0);
        obj->timer = 0x18;
        obj->state = lakipea_throw_plain_swing;
    }
}

void lakipea_throw_hatching_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, obj->target->part->id == PART_ID_MARIO ? 3 : 7, 0, 0);
        obj->timer = 0x18;
        obj->state = lakipea_throw_hatching_swing;
    }
}

void lakipea_throw_plain_swing(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, obj->target->part->id == PART_ID_MARIO ? 4 : 8, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = lakipea_throw_plain_release;
    }
}

void lakipea_throw_hatching_swing(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, obj->target->part->id == PART_ID_MARIO ? 4 : 8, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = lakipea_throw_hatching_release;
    }
}
