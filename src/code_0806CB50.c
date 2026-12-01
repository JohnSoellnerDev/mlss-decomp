#include "global.h"
#include "ram_routines.h"

struct ActorPose
{
    u8 filler0[0x11];
    u8 unk11;
    u8 flags;
    u8 filler13[0x20 - 0x13];
    u8 cmd;
};

/* pose->flags: the current animation has finished */
#define POSE_ANIM_DONE 8

struct Flags79Bits
{
    u8 low5 : 5;
    u8 bit5 : 1;
    u8 high : 2;
};

struct Flags77Bits
{
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 high : 1;
};

struct ActorPart
{
    u8 filler0[0xD8];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler1[0xEC - 0xE4];
    s16 slot;
    u8 filler2[0xF6 - 0xEE];
    s16 unkF6;
};

struct ActorWorld
{
    u8 filler0[0x58];
    u8 *partners[8];
};

extern struct ActorWorld *gWorld;

struct ActorObj
{
    u8 filler0[0x08];
    struct ActorPose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x28 - 0x1C];
    struct ActorPart *part;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActorObj *);
    u8 filler50[0x58 - 0x50];
    void (*handler58)(struct ActorObj *);
    void (*handler5C)(struct ActorObj *);
    void (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*handler68)(struct ActorObj *);
    u32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 counter;
    u8 filler76[0x77 - 0x76];
    u8 flags77;
    u8 flags78;
    u8 flags79;
    s16 motionStart;
    s16 motionSpeed;
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x9C - 0x90];
    s32 param9C;
    s32 paramA0;
    s32 paramA4;
    s32 paramA8;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void set_slot_value(u32 id, s32 value);
void sound_stop_song(u32 song);
void obj_release(struct ActorObj *obj);
u32 lookup_slot(struct ActorObj *obj, u32 slot);
u32 partner_link_update(struct ActorObj *obj, u32 partner, u32 mode);
void start_motion(struct ActorObj *obj);
void obj_index_zero_action4_exit(struct ActorObj *obj);
void obj_list_push_default(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void on_arrive(struct ActorObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
u32 mt19937_next(void);
void resolve_contact_action(struct ActorObj *owner, struct ActorObj *obj, u32 a, u32 b, u32 code);
u32 query_contact(struct ActorObj *obj, struct ActorObj *other, u32 arg);
extern u32 gUnk_03000E3C;
u32 effect_from_table_obj(struct ActorObj *obj, u32 id);

u32 actor_start_action2_then_move_high(struct ActorObj *obj);
u32 actor_init_side_mode(struct ActorObj *obj);
u32 actor_default_speed(struct ActorObj *obj);
void actor_action2_then_move_high(struct ActorObj *obj);
void actor_release_when_free(struct ActorObj *obj);
void actor_action_from_a4_notify(struct ActorObj *obj);
void actor_stop_when_pose_active(struct ActorObj *obj);
void actor_action5_then_spawn_child(struct ActorObj *obj);
void actor_side_action_when_active(struct ActorObj *obj);
void actor_side_action_timer8_child(struct ActorObj *obj);
void actor_spawn_motion_child(struct ActorObj *obj);
void actor_retarget_to_owner_part(struct ActorObj *obj);
void actor_plan_arc_path(struct ActorObj *obj);
void actor_arc_move_step(struct ActorObj *obj);
void actor_effect_then_wait_index(struct ActorObj *obj);
void actor_spawn_counted_child(struct ActorObj *obj);
void actor_finish_with_child_effect(struct ActorObj *obj);
void actor_finish_child_effect_b(struct ActorObj *obj);
void actor_countdown_release_child(struct ActorObj *obj);
void actor_start_motion_to_part(struct ActorObj *obj);
u32 actor_link_partner_then_step(struct ActorObj *obj, struct ActorObj *other);
void actor_effect_then_clear_index(struct ActorObj *obj);
void actor_action_a_or_12_child(struct ActorObj *obj);
void actor_action8_or_10_timer(struct ActorObj *obj);
u32 actor_wait_for_slot(struct ActorObj *obj, u32 slot);
u32 actor_unlink_partners_and_release(struct ActorObj *obj);
void actor_countdown_release_partners(struct ActorObj *obj);
void actor_release_when_free_b(struct ActorObj *obj);
void actor_wait_index_then_timer(struct ActorObj *obj);
void actor_idle_when_pose_active(struct ActorObj *obj);
u32 actor_set_home_side1(struct ActorObj *obj);
u32 actor_set_home_side0(struct ActorObj *obj);
u32 actor_start_action2_then_action3(struct ActorObj *obj);
void actor_set_home_and_motion(struct ActorObj *obj);
void actor_action2_then_action3(struct ActorObj *obj);
void actor_action3_spawn_effect(struct ActorObj *obj);
void actor_wait_then_side_action(struct ActorObj *obj);
void actor_spawn_effect_set_cmd(struct ActorObj *obj);
void actor_spawn_lift_child(struct ActorObj *obj);
void actor_random_partner_link(struct ActorObj *obj);
void actor_linear_wave_step(struct ActorObj *obj);
u32 actor_vanish_if_slot_missing(struct ActorObj *obj, u32 slot);
u32 actor_link_and_release(struct ActorObj *obj, u32 other);
void actor_countdown_then_timer(struct ActorObj *obj);
u32 actor_link_contact_partner(struct ActorObj *obj, struct ActorObj *other, u32 arg);
u32 actor_set_speed_link(struct ActorObj *obj, u32 other);
void obj_start_effect_by_side(struct ActorObj *obj);
void obj_flip_side_walk(struct ActorObj *obj);
void obj_side_action_timer(struct ActorObj *obj);
u32 obj_pick_random_count(struct ActorObj *obj);
u32 obj_start_count_side1(struct ActorObj *obj);
u32 obj_start_count_side0(struct ActorObj *obj);
void obj_timer_action15(struct ActorObj *obj);
void obj_place_sprite_at_base(struct ActorObj *obj);
void obj_stop_clear_state(struct ActorObj *obj);
void obj_walk_by_side(struct ActorObj *obj);
void obj_pose_action15(struct ActorObj *obj);
void obj_fall_and_launch(struct ActorObj *obj);

/* Counts the timer down once per finished animation. When it runs out: stops the sound started in
   obj_side_action_timer (0x7C), then either turns to the other side (paramA4 set: action 9, or 0xF
   on side 1, then obj_flip_side_walk) or winds up the attack (action 0x1E / 0x1F, three more
   animations, then actor_spawn_effect_set_cmd). paramA8 is the side the actor is on. */
void actor_wait_then_side_action(struct ActorObj *obj)
{
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            sound_stop_song(0x7C);
            if (obj->paramA4 != 0)
            {
                if (obj->paramA8 == 0)
                {
                    sprite_set_action(obj, 9, 0, 0);
                }
                else
                {
                    sprite_set_action(obj, 0xF, 0, 0);
                }
                obj->state = obj_flip_side_walk;
            }
            else
            {
                if (obj->paramA8 == 0)
                {
                    sprite_set_action(obj, 0x1E, 0, 0);
                }
                else
                {
                    sprite_set_action(obj, 0x1F, 0, 0);
                }
                obj->timer = 3;
                obj->state = actor_spawn_effect_set_cmd;
            }
        }
    }
}

// Counts the timer down once per finished animation. When it runs out: plays sound slot 0x44,
// clears param9C, starts the side's attack action (0xA / effect 0x163A, or 0x10 / effect 0x16BC
// when paramA8 is set), installs the link/contact handlers, passes paramA0 on as the pose
// command and hands over to obj_start_effect_by_side.
void actor_spawn_effect_set_cmd(struct ActorObj *obj)
{
    u32 effectId;

    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        s32 timer = obj->timer;

        timer--;
        obj->timer = timer;
        if ((timer << 16) <= 0)
        {
            set_slot_value(0x44, -1);
            obj->param9C = 0;
            if (obj->paramA8 == 0)
            {
                sprite_set_action(obj, 0xA, 0, 0);
                effectId = 0x163A;
            }
            else
            {
                sprite_set_action(obj, 0x10, 0, 0);
                effectId = 0x16BC;
            }
            gUnk_03000E3C = effect_from_table_obj(obj, effectId);
            ((struct Flags77Bits *)&obj->flags77)->bit6 = 1;
            obj->handler58 = (void (*)(struct ActorObj *))actor_set_speed_link;
            obj->handler5C = (void (*)(struct ActorObj *))actor_link_contact_partner;
            obj->pose->cmd = obj->paramA0;
            obj->state = obj_start_effect_by_side;
        }
    }
}

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

/* gWorld->partners[6] and [7] are the two heroes; their mode bits (bits 1-2) sit at this offset */
#define HERO_SLOT_A 6
#define HERO_SLOT_B 7
#define HERO_MODE_OFFSET 0x7E
struct HeroModeBits
{
    u8 low : 1;
    u8 mode : 2;
    u8 high : 5;
};
#define HERO_MODE_ON_FIELD 1 /* standing in battle, can be targeted */

#define EFFECT_SHOT_FIRE 0x1DF0
#define SPRITE_WAVE_SHOT 0x4101
#define SLOT_SHOT_FIRED 0x12B

/*
 * Once the wind-up animation ends: if either hero is on the field, fire a wavy shot at them
 * (it picks its target in actor_random_partner_link) and count it off in
 * actor_countdown_then_timer; with no hero left to hit, go idle.
 */
void actor_spawn_lift_child(struct ActorObj *obj)
{
    struct ActorWorld *world;
    u8 *heroA;
    u8 *heroB;
    struct ActorObj *shot;
    void (*next)(struct ActorObj *);

    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        world = gWorld;
        heroA = world->partners[HERO_SLOT_A];
        heroB = world->partners[HERO_SLOT_B];
        if (!(((struct HeroModeBits *)(heroB + HERO_MODE_OFFSET))->mode == HERO_MODE_ON_FIELD
              || ((struct HeroModeBits *)(heroA + HERO_MODE_OFFSET))->mode == HERO_MODE_ON_FIELD))
        {
            sprite_set_action(obj, 0, 0, 0);
            next = NULL;
        }
        else
        {
            sprite_set_action(obj, 0x16, 0, 0);
            effect_spawn_at(EFFECT_SHOT_FIRE, obj->baseX / 256, obj->baseY / 256, obj->baseH / 256, obj);
            /* the shot leaves from the actor's mouth, facing the way the pose faces */
            shot = obj_spawn(obj->part, SPRITE_WAVE_SHOT, obj->baseX / 256 - 26, obj->baseY / 256 + 2,
                             obj->baseH / 256 + 11, ((u32)obj->pose->unk11 << 25) >> 31, 1);
            obj->child = shot;
            ((struct Flags78Bits *)&shot->flags78)->kind = 2;
            ((struct ObjFlags77 *)shot)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
            ((struct ObjFlags77 *)shot)->bit5 = 0;
            shot->handler68 = on_arrive;
            shot->unk6C = obj->unk6C;
            shot->owner = obj->owner;
            shot->tag = obj->tag;
            obj_list_push_default(shot);
            shot->handler58 = (void (*)(struct ActorObj *))actor_link_and_release;        /* on hit */
            shot->handler60 = (void (*)(struct ActorObj *))actor_vanish_if_slot_missing;
            shot->state = actor_random_partner_link;
            shot->param9C = obj->paramA0; /* the shot's speed */
            sprite_set_action(shot, 1, 0, 0);
            shot->dh = 0;
            set_slot_value(SLOT_SHOT_FIRED, -1);
            next = actor_countdown_then_timer;
        }
        obj->state = next;
    }
}

/* Picks one of the two heroes at random (coin 0: hero A, else hero B) to link this
 * object to, retrying until the chosen hero or the other one is on the field. If
 * neither hero is on the field the object releases itself. The object then targets
 * that hero's part and starts actor_linear_wave_step. */
void actor_random_partner_link(struct ActorObj *obj)
{
    s32 anyOnField;
    s32 pick;
    struct HeroModeBits *modeA;
    u8 *heroA;
    u8 *heroB;
    struct ActorObj *baseA;
    struct ActorObj *baseB;

    heroA = gWorld->partners[HERO_SLOT_A];
    baseA = (struct ActorObj *)(heroA + 8);
    heroB = gWorld->partners[HERO_SLOT_B];
    baseB = (struct ActorObj *)(heroB + 8);
    anyOnField = 0;
    modeA = (struct HeroModeBits *)(heroA + HERO_MODE_OFFSET);
    do
    {
        pick = mt19937_next() & 1;
        if (pick == 0)
        {
            if (modeA->mode == HERO_MODE_ON_FIELD)
                anyOnField = 1;
        }
        else
        {
            if (((struct HeroModeBits *)((u8 *)baseB + 0x76))->mode == HERO_MODE_ON_FIELD)
                anyOnField = 1;
        }
        if (((struct HeroModeBits *)((u8 *)baseB + 0x76))->mode != HERO_MODE_ON_FIELD
            && modeA->mode != HERO_MODE_ON_FIELD)
        {
            obj_release(obj);
            return;
        }
    } while (anyOnField == 0);
    if (pick == 0)
    {
        obj->targetX = baseA->part->targetX - obj->baseX;
        obj->targetY = baseA->part->targetY - obj->baseY;
    }
    else
    {
        obj->targetX = baseB->part->targetX - obj->baseX;
        obj->targetY = baseB->part->targetY - obj->baseY;
    }
    obj->dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->targetH = obj->baseH;
    obj->paramA0 = 0;
    obj->state = actor_linear_wave_step;
}

/* Per-frame step of the wave shot: moves left by its speed (param9C) along the line from its
 * start (dx, dy, in pixels) towards the target (slope targetY / targetX), bobs its height
 * around targetH by sine(paramA0) / 8 with a random phase step of 0..7, switches to action 0
 * once its first animation ends (dh marks that), and is released 32 pixels past the left edge. */
void actor_linear_wave_step(struct ActorObj *obj)
{
    s32 travelX;
    s32 offsetY;
    s32 sine;
    u16 switched;
    s32 *baseH;
    s32 *phase;

    obj->posX = obj->posX - obj->param9C;
    travelX = obj->posX - (obj->dx << 8);
    offsetY = (travelX * obj->targetY) / obj->targetX;
    obj->posY = offsetY + (obj->dy << 8);
    baseH = &obj->targetH;
    sine = gSineTable[(u8)obj->paramA0];
    phase = &obj->paramA0;
    if (sine < 0)
    {
        sine += 0x3F;
    }
    obj->posH = *baseH + ((sine >> 6) << 3);
    *phase += mt19937_next() & 7;
    if (obj->pose->flags & POSE_ANIM_DONE)
    {
        switched = obj->dh;
        if (obj->dh == 0)
        {
            obj->dh = switched + 1;
            sprite_set_action(obj, 0, 0, 0);
        }
    }
    if (obj->posX / 0x100 <= -0x20)
    {
        obj_release(obj);
    }
}

/* Looks up the object against its partner. If there is no match, the object vanishes: effect 0x1DF8 is
 * spawned at its base point, the object is released and 0 is returned. Otherwise the lookup result
 * is returned. */
u32 actor_vanish_if_slot_missing(struct ActorObj *obj, u32 slot)
{
    u32 status = lookup_slot(obj, slot);
    if (status == 0)
    {
        effect_spawn_at(0x1DF8, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
        obj_release(obj);
        return 0;
    }
    return status;
}

/* Spawns effect 0x1E01 at the actor's base position, links it to the other entry
   (with link byte 0xFF), then releases the actor. Returns 0. */
u32 actor_link_and_release(struct ActorObj *obj, u32 other)
{
    effect_spawn_at(0x1E01, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    partner_link_update(obj, other, 0xFF);
    obj_release(obj);
    return 0;
}

/* When the pose reports flag 8: sprite action 0, then one count down of param9C. While counts
   are left it waits paramA4 frames in obj_timer_action15; when none are left the object's
   state is cleared, which ends its sequence. */
void actor_countdown_then_timer(struct ActorObj *obj)
{
    void (*nextState)(struct ActorObj *);

    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->param9C--;
        if (obj->param9C <= 0)
        {
            nextState = 0;
        }
        else
        {
            obj->timer = obj->paramA4;
            nextState = obj_timer_action15;
        }
        obj->state = nextState;
    }
}

/* Returns query_contact's result if there was contact. Otherwise `other` reacts to the party
   partner picked by obj->paramA8 (gWorld->partners[2], or [1]): action 0x11 when `other` has a
   part slot, else 0x10. Returns 0. */
u32 actor_link_contact_partner(struct ActorObj *obj, struct ActorObj *other, u32 arg)
{
    u8 *entry;
    struct ActorObj *partner;
    u32 result;

    result = query_contact(obj, other, arg);
    if (result != 0)
    {
        return result;
    }
    if (obj->paramA8 == 0)
    {
        entry = gWorld->partners[2];
    }
    else
    {
        entry = gWorld->partners[1];
    }
    partner = (struct ActorObj *)(entry + 8);
    resolve_contact_action(other, partner, partner->posX / 0x100, partner->posH / 0x100,
                           other->part->slot != -1 ? 0x11 : 0x10);
    return 0;
}

/* Links the object to the partner it was handed (partner_link_update with mode 0xFF, no effect)
   and sets param9C; returns 0. */
u32 actor_set_speed_link(struct ActorObj *obj, u32 other)
{
    obj->param9C = 1;
    partner_link_update(obj, other, 0xFF);
    return 0;
}

// Starts the effect for the object's side (paramA8): side 0 plays action 0xC with effect
// 0x1660, the other side plays action 0x12 with effect 0x16E2. The effect's object is kept
// in gUnk_03000E3C; the object then uses the speed and contact handlers and waits to stop.
void obj_start_effect_by_side(struct ActorObj *obj)
{
    u32 effectId;

    if (obj->pose->flags & 8)
    {
        obj->pose->cmd = 0x10;
        if (obj->paramA8 == 0)
        {
            sprite_set_action(obj, 0xC, 0, 0);
            effectId = 0x1660;
        }
        else
        {
            sprite_set_action(obj, 0x12, 0, 0);
            effectId = 0x16E2;
        }
        gUnk_03000E3C = effect_from_table_obj(obj, effectId);
        obj->handler58 = (void (*)(struct ActorObj *))actor_set_speed_link;
        obj->handler5C = (void (*)(struct ActorObj *))actor_link_contact_partner;
        obj->state = obj_stop_clear_state;
    }
}

/*
 * When the pose flag 8 is set, flips the object to its other side (paramA8 toggles between 0 and
 * 1), clears its walk offsets (param9C, paramA4), plays the walk for that side (action 7 or 0xD),
 * and waits in obj_side_action_timer.
 */
void obj_flip_side_walk(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        obj->paramA8 = (obj->paramA8 + 1) & 1;
        obj->param9C = 0;
        obj->paramA4 = 0;
        if (obj->paramA8 == 0)
        {
            sprite_set_action(obj, 7, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xD, 0, 0);
        }
        obj->state = obj_side_action_timer;
    }
}

/* Once the pose flag 8 is set: plays action 8 (paramA8 == 0) or 0xE, loads the wait timer from
 * param9C, sets slot 0x7C and moves on to actor_wait_then_side_action. */
void obj_side_action_timer(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        if (obj->paramA8 == 0)
        {
            sprite_set_action(obj, 8, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xE, 0, 0);
        }
        obj->timer = obj->param9C;
        set_slot_value(0x7C, -1);
        obj->state = actor_wait_then_side_action;
    }
}

/* When param9C is still 0, picks a random count from 0 to 4 for it, sets paramA0 to 0x100 and keeps the
   old count (0) in paramA4. Then the actor moves on to obj_place_sprite_at_base. */
u32 obj_pick_random_count(struct ActorObj *obj)
{
    s32 prevCount = obj->param9C;

    if (obj->param9C == 0)
    {
        obj->param9C = mt19937_next() % 5;
        obj->paramA0 = 0x100;
        obj->paramA4 = prevCount;
    }
    obj->state = obj_place_sprite_at_base;
    return 1;
}

/* Starts the walk on side 1 (paramA8 = 1). When the count and both of its position counters are still
   clear, it first seeds them (param9C = 8, paramA0 = 0x10), then hands over to obj_walk_by_side. */
u32 obj_start_count_side1(struct ActorObj *obj)
{
    if (obj->param9C == 0 && obj->paramA0 == 0 && obj->paramA4 == 0)
    {
        obj->param9C = 8;
        obj->paramA0 = 0x10;
        obj->paramA4 = 0;
    }
    obj->paramA8 = 1;
    obj->state = obj_walk_by_side;
    return 1;
}

/* Starts the walk on side 0 (paramA8 = 0). If no walk is running (param9C, paramA0 and paramA4 are all
   0), it sets up a new count of 8 steps; then the object goes to obj_walk_by_side. Returns 1. */
u32 obj_start_count_side0(struct ActorObj *obj)
{
    if (obj->param9C == 0 && obj->paramA0 == 0 && obj->paramA4 == 0)
    {
        obj->param9C = 8;
        obj->paramA0 = 0x10;
        obj->paramA4 = 0;
    }
    obj->paramA8 = 0;
    obj->state = obj_walk_by_side;
    return 1;
}

/* Counts obj->timer down one frame. When it runs out, obj plays action 0x15 and goes on to
 * actor_spawn_lift_child. */
void obj_timer_action15(struct ActorObj *obj)
{
    s32 timer = obj->timer;

    timer--;
    obj->timer = timer;
    if ((timer << 16) <= 0)
    {
        sprite_set_action(obj, 0x15, 0, 0);
        obj->state = actor_spawn_lift_child;
    }
}

/* Plays sprite action 0x14, spawns effect 0x1DE6 at the object's base position (8.8 fixed point, so the
 * whole-unit coordinates are /0x100), and moves on to obj_pose_action15. */
void obj_place_sprite_at_base(struct ActorObj *obj)
{
    sprite_set_action(obj, 0x14, 0, 0);
    effect_spawn_at(0x1DE6, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, obj);
    obj->state = obj_pose_action15;
}

/* Once the pose's flag 8 is set, stops the object: sprite action 0, pose command 0x10, and no state handler. */
void obj_stop_clear_state(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->pose->cmd = 0x10;
        obj->state = 0;
    }
}

/* Starts the walk for the object's current side (paramA8: 0 plays action 7, 1 plays action 0xD),
 * then waits in obj_side_action_timer for the pose to finish. */
void obj_walk_by_side(struct ActorObj *obj)
{
    if (obj->paramA8 == 0)
    {
        sprite_set_action(obj, 7, 0, 0);
    }
    else
    {
        sprite_set_action(obj, 0xD, 0, 0);
    }
    obj->state = obj_side_action_timer;
}

/* When the pose's flag bit 3 is set, switches the sprite to action 0x15 and starts actor_spawn_lift_child. */
void obj_pose_action15(struct ActorObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action(obj, 0x15, 0, 0);
        obj->state = actor_spawn_lift_child;
    }
}

/*
 * State: falls, with targetX as the height's speed and targetH as gravity. On landing plays
 * action 3 and moves (speed 0x200, at base height) to (0x78, 0x6C) px with dx = 1 when either
 * hero's part has a slot (>= 0), else to (0x58, 0x6C) with dx = 0. Plays sound 0x81 and goes on
 * to obj_index_zero_action4_exit.
 */
void obj_fall_and_launch(struct ActorObj *obj)
{
    struct ActorObj *heroA;
    struct ActorPart *heroBPart;

    obj->posH += obj->targetX;
    obj->targetX -= obj->targetH;
    if (obj->posH <= 0)
    {
        obj->posH = 0;
        sprite_set_action(obj, 3, 0, 0);
        heroA = (struct ActorObj *)(gWorld->partners[HERO_SLOT_A] + 8);
        heroBPart = *(struct ActorPart **)(gWorld->partners[HERO_SLOT_B] + 0x30);
        if (heroBPart->slot >= 0 || heroA->part->slot >= 0)
        {
            obj->dx = 1;
            obj->targetX = 0x7800;
            obj->targetY = 0x6C00;
            obj->targetH = obj->baseH;
            obj->motionSpeed = 0x200;
            ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
            obj->motionStart = 0;
            start_motion(obj);
        }
        else
        {
            obj->dx = 0;
            obj->targetX = 0x5800;
            obj->targetY = 0x6C00;
            obj->targetH = obj->baseH;
            obj->motionSpeed = 0x200;
            ((struct Flags79Bits *)&obj->flags79)->bit5 = 1;
            obj->motionStart = 0;
            start_motion(obj);
        }
        obj->state = obj_index_zero_action4_exit;
        set_slot_value(0x81, -1);
    }
}
