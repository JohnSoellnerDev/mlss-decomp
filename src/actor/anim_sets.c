/* Animation-set actors: spawns of child actors and projectiles, phase animations, and countdown
 * steps for their sets. */

#include "global.h"
#include "struct/actor_cands.h"
#include "struct/actor.h"
#include "struct/actor_flags77.h"
#include "struct/actor_cand.h"
#include "struct/world.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/flag_bits.h"
#include "struct/flag_bits5.h"
#include "structs.h"
#include "actor/actor_candidates.h"
#include "actor/anim_sets.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"

extern struct World *gWorld;

/* ActorPose.flags: the current animation has finished. */
#define POSE_ANIM_DONE 0x08

/* Once the actor's animation is done: plays action 3 and spawns object 0x4047 0x28 above each bro's target
 * (gWorld->actors[6..7]), with action obj->timer and step_countdown_notify_or_place as its handler, linked into
 * obj's children, each with effect 0x24C2. Then sound 0x119 and set_anim_04_place_part. */
void spawn_actor_children(struct Actor *obj)
{
    struct Actor *children[2];
    struct ActorCand *bro;
    s32 i;

    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        for (i = 0; i < 2; i++)
        {
            bro = (struct ActorCand *)((struct ActorCands *)gWorld)->actors[i + 6];
            children[i] = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4047, bro->obj.part->targetX / 0x100,
                                    bro->obj.part->targetY / 0x100, bro->obj.part->targetH / 0x100 + 0x28, 0, 1);
            sprite_set_action((struct SpriteObj *)children[i], obj->param9C, 0, 0);
            children[i]->child = obj->child;
            obj->child = children[i];
            ((struct ActorFlags79 *)&children[i]->flags)->bit0 = 1;
            children[i]->flags77.bits.unk77_6 = 0;
            children[i]->flags77.bits.unk77_5 = 0;
            children[i]->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            children[i]->anim = (const u8 *)(s32)obj->anim;
            children[i]->owner = obj->owner;
            obj_list_push_default((struct SpriteObj *)children[i]);
            children[i]->handler58 = (void (*))(s32 (*)(struct Actor *, u32))step_countdown_notify_or_place;
            children[i]->timer = obj->param9C;
            children[i]->state = 0;
            effect_spawn_at(0x24C2, children[i]->posX / 0x100, children[i]->posY / 0x100,
                            children[i]->posZ / 0x100, children[i]);
        }
        set_slot_value(0x119, -1);
        obj->state = (void (*)(struct Actor *))set_anim_04_place_part;
    }
}

/* Object type of the number sprite that counts down once a second (its action is the digit shown). */
#define OBJ_COUNTDOWN_DIGIT 0x8031

/* Once the actor's animation is done: plays action 5 and spawns a countdown digit 0x40 above its part's
 * target, starting at obj->paramA0 and linked into obj's children; it counts down once a second
 * (step_timer_anim_then_remove). The actor then waits in step_countdown_place_then_wait until paramA4 is
 * cleared. */
void spawn_child_8031(struct Actor *obj)
{
    s32 digitType = OBJ_COUNTDOWN_DIGIT;
    struct ActorPart *part;
    struct Actor *digit;
    s32 x;
    s32 y;
    s32 h;

    if ((obj->sprite->flags.byte & POSE_ANIM_DONE) != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        part = obj->part;
        x = part->targetX / 0x100;
        y = part->targetY / 0x100;
        h = part->targetH / 0x100;
        digit = (struct Actor *)obj_spawn((struct PoolObj *)part, digitType, x, y, h + 0x40, 0, 1);
        sprite_set_action((struct SpriteObj *)digit, obj->paramA0, 0, 0);
        digit->child = obj->child;
        obj->child = digit;
        ((struct ActorFlags79 *)&digit->flags)->bit0 = 1;
        digit->flags77.bits.unk77_6 = 0;
        digit->flags77.bits.unk77_5 = 0;
        digit->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        digit->anim = (const u8 *)(s32)obj->anim;
        digit->owner = obj->owner;
        digit->timer = obj->paramA0;
        digit->param9C = 60;
        digit->state = (void (*)(struct Actor *))step_timer_anim_then_remove;
        obj->paramA4 = 1;
        obj->state = (void (*)(struct Actor *))step_countdown_place_then_wait;
        obj->paramA8 = 10;
    }
}

/* ActorPose.flags bit 3: the current animation has finished. */
#define ACTOR_POSE_ANIM_DONE 0x08

struct Bits77
{
    u8 low : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Hero
{
    u8 filler0[0x08];
    struct Actor body;
};
extern u8 *gMathRoutines;
extern const s32 gAimTargetX[];
extern const s32 gAimTargetY[];
extern const s32 gSpawnTargetX[];
extern const s32 gSpawnTargetY[];

u32 mt19937_next(void);
u32 arc_tan2(s32 x, s32 y);

// Spawns effect `id` at the object's base position (each axis divided by 0x100).
static inline void place_effect_at_base(struct Actor *obj, u32 id)
{
    effect_spawn_at(id, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
}


/* Actor state after set_anim_06_place_part: once the pose has finished (flag 8) it takes action 7,
   spawns effect 0x2503 5 px below its base and an object 0x4046 72 px left of (and 2 px below) its
   part's target, facing the way the actor faces (pose +0x11 bit 6). The new object goes first in the
   actor's child list with flags bit 0 set; sound 0x9D plays and step_start_child_anim takes over. */
void spawn_child_4046(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        effect_spawn_at(0x2503, obj->baseX / 0x100, obj->baseY / 0x100 + 5, obj->baseZ / 0x100, obj);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4046, obj->part->targetX / 0x100 - 72,
                          obj->part->targetY / 0x100 + 2, obj->part->targetH / 0x100,
                          ((u32)obj->sprite->mirror << 25) >> 31, 1);
        child->child = obj->child;
        obj->child = child;
        ((struct FlagBits *)&child->flags)->b0 = 1;
        set_slot_value(0x9D, -1);
        obj->state = (void (*)(struct Actor *))step_start_child_anim;
    }
}

/* Actor state after step_start_child_anim: for `wait` frames, hits each of the two heroes once
   (partner_link_update deals the damage) while it is alive and standing on the ground (height <= 0);
   phase and linkB remember which hero was already hit. When the time is up, the child takes action 2
   and step_remove_child_then_place takes over. */
void link_actors_when_ready(struct Actor *obj)
{
    struct Actor *hero;

    hero = &gWorld->slots[HERO_SLOT_A]->body;
    if (hero->part->hp != 0 && hero->posZ <= 0)
    {
        if (obj->dx == 0)
        {
            partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)hero, 0xFF);
            obj->dx = 1;
        }
    }
    hero = &gWorld->slots[HERO_SLOT_B]->body;
    if (hero->part->hp != 0 && hero->posZ <= 0)
    {
        if (obj->dy == 0)
        {
            partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)hero, 0xFF);
            obj->dy = 1;
        }
    }
    obj->timer--;
    if ((s16)obj->timer <= 0)
    {
        sprite_set_action((struct SpriteObj *)obj->child, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))step_remove_child_then_place;
    }
}

// Once the object's animation ends (pose flag 8): plays action 0xB with effect 0x2539, spawns child
// object 0x4048 just left of and above the object's part and sends it (speed 0x400, height 0x800) to
// aim spot param9C: the owner's target for spots 3 and 4, else gAimTargetX/Y. The child's sprite is
// turned towards that spot (paramA0, applied by update_pose_index) and it inherits param9C.
void spawn_child_4048_aim(struct Actor *obj)
{
    struct Actor *child;
    s32 aimDx;
    s32 aimDy;

    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        place_effect_at_base(obj, 0x2539);
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4048, obj->part->targetX / 0x100 - 0x10,
                          obj->part->targetY / 0x100 + 8, obj->part->targetH / 0x100 + 0x10,
                          ((u32)obj->sprite->mirror << 25) >> 31, 1);
        sprite_set_action((struct SpriteObj *)child, 2, 0, 0);
        child->child = obj->child;
        obj->child = child;
        child->flags78 = (child->flags78 & 0x1F) | 0x20;
        child->flags77.bits.unk77_6 = 0;
        child->flags77.bits.unk77_5 = 0;
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);
        child->state = (void (*)(struct Actor *))update_pose_index;

        /* spots 3 and 4: wherever the owner is headed */
        if ((u32)(obj->param9C - 3) <= 1)
        {
            child->targetX = (obj->owner)->part->targetX;
            child->targetY = (obj->owner)->part->targetY;
        }
        else
        {
            child->targetX = gAimTargetX[obj->param9C] << 8;
            child->targetY = gAimTargetY[obj->param9C] << 8;
        }
        child->targetZ = 0x800;
        child->motionSpeed = 0x400;
        ((struct FlagBits5 *)&child->flags)->bit5 = 1;
        child->motionStart = 0;
        start_motion((struct MotionObj *)child);
        child->param9C = obj->param9C;
        child->paramA0 = 0;

        /* sprite rotation: the angle from the spawn point to the aim spot */
        aimDx = gAimTargetX[obj->param9C] + 0x10;
        aimDx -= obj->part->targetX / 0x100;
        aimDy = -8 - obj->part->targetH / 0x100;
        child->paramA0 = (((u32)arc_tan2((s16)aimDx, (s16)aimDy) << 16) >> 24) + 0xFFFFC000;
        set_slot_value(0x86, -1);
        obj->state = (void (*)(struct Actor *))reset_anim_if_active_c;
    }
}

// State of the 0x4048 object thrown by spawn_child_4048_aim: keeps its sprite turned by paramA0 while
// the move runs. Once it has arrived (index, the frames left, is 0) the sprite turns back and sound
// 0x8B plays: at aim spots 3 and up it bursts (effect 0x254E) and is freed, else it lands on the
// ground (effect 0x2541, action 0) and stays there without a state.
void update_pose_index(struct Actor *obj)
{
    s32 framesLeft;

    obj->sprite->rotation = obj->paramA0;
    framesLeft = obj->motionLeft;
    if (framesLeft == 0)
    {
        obj->sprite->rotation = framesLeft;
        if (obj->param9C > 2)
        {
            place_effect_at_base(obj, 0x254E);
            obj_release((struct PoolObj *)obj);
            set_slot_value(0x8B, -1);
        }
        else
        {
            place_effect_at_base(obj, 0x2541);
            obj->state = (void (*)(struct Actor *))NULL;
            obj->posZ = 0;
            sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
            set_slot_value(0x8B, -1);
        }
    }
}

// Throws a random projectile from above the actor's home position: kind 0 (35%, type 0x404A),
// kind 1 (35%, type 0x404B) or kinds 2-7 (30%, type 0x404C), never kind 0 or 1 twice in a row.
// It flies to the kind's spot in gSpawnTargetX/Y and remembers the home position to be sent
// back to. Returns the kind thrown, for the next call's lastKindArg.
u32 anim_sets_spawn_random_child(struct Actor *obj, u32 lastKindArg)
{
    u8 kind;
    u8 roll;
    u16 lastKind;
    struct Actor *child;

    lastKind = lastKindArg;
    roll = mt19937_next() % 100;
    if (roll <= 34)
    {
        kind = 0;
    }
    else if (roll <= 69)
    {
        kind = 1;
    }
    else
    {
        kind = mt19937_next() % 6 + 2;
    }
    if (kind == (s16)lastKind && kind <= 1)
    {
        kind += 2;
    }

    /* Spawned 0x40 to the side of and 0xA0 above the home position, facing as the actor does. */
    switch (kind)
    {
    case 0:
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x404A, obj->part->targetX / 0x100 + 0x40,
                          obj->part->targetY / 0x100, obj->part->targetH / 0x100 + 0xA0,
                          ((u32)obj->sprite->mirror << 25) >> 31, 1);
        break;
    case 1:
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x404B, obj->part->targetX / 0x100 + 0x40,
                          obj->part->targetY / 0x100, obj->part->targetH / 0x100 + 0xA0,
                          ((u32)obj->sprite->mirror << 25) >> 31, kind);
        break;
    default:
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x404C, obj->part->targetX / 0x100 + 0x40,
                          obj->part->targetY / 0x100, obj->part->targetH / 0x100 + 0xA0,
                          ((u32)obj->sprite->mirror << 25) >> 31, 1);
        break;
    }
    child->child = obj->child;
    obj->child = child;

    child->targetX = gSpawnTargetX[kind] << 8;
    child->targetY = gSpawnTargetY[kind] << 8;
    child->targetZ = 0x1000;
    child->motionSpeed = 0xB3 << 2;
    ((struct FlagBits5 *)&child->flags)->bit5 = 1;
    child->motionStart = 0;
    start_motion((struct MotionObj *)child);
    child->flags77.bits.unk77_6 = 0;
    child->flags77.bits.unk77_5 = 0;
    child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
    child->anim = (const u8 *)(s32)obj->anim;
    child->owner = obj->owner;
    obj_list_push_default((struct SpriteObj *)child);

    /* Hitting a hero links and removes it; hit back, it flies to the home position. */
    child->handler58 = (void (*))link_place_and_remove;
    child->handler60 = (void (*))move_to_target_if_found;
    child->dx = obj->part->targetX / 0x100;
    child->dy = obj->part->targetY / 0x100;
    child->state = (void (*)(struct Actor *))place_and_remove_when_index_zero;
    return kind;
}

// handler60 of the thrown projectiles: once lookup_slot reports the hit (0), plays effect 0x25D5 and
// sends the projectile back to the home position saved in phase/linkB along a parabola. It flies at
// 4 px per frame (paramA0 frames, paramA4/paramA8 the whole move) and peaks 0x38 px above its start
// halfway there; param9C is the parabola's (negative) curvature. step_move_and_finish flies it.
u32 move_to_target_if_found(struct Actor *obj, struct Actor *partner)
{
    u32 result;
    s32 frames;
    s32 dx;
    s32 dy;
    s32 curve;

    result = lookup_slot(obj, partner);
    if (result != 0)
    {
        return result;
    }
    place_effect_at_base(obj, 0x25D5);
    sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);

    /* phase/linkB/linkH change from the home position to the start of the flight */
    obj->targetX = obj->dx << 8;
    obj->targetY = obj->dy << 8;
    obj->dx = obj->posX / 0x100;
    obj->dy = obj->posY / 0x100;
    obj->dh = obj->posZ / 0x100;
    dx = obj->targetX - (obj->dx << 8);
    dy = obj->targetY - (obj->dy << 8);

    /* gMathRoutines starts with the integer square root */
    frames = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy) / 0x400;
    curve = 0x3800 / ((frames / 2) * (frames / 2));
    if (curve == 1)
    {
        curve = 2;
    }
    obj->param9C = -curve;
    obj->paramA0 = frames;
    obj->paramA4 = dx;
    obj->paramA8 = dy;
    obj->timer = result;
    obj->state = (void (*)(struct Actor *))step_move_and_finish;
    obj->targetZ = result;
    return 0;
}

// One frame of a projectile's flight home (set up by move_to_target_if_found): frame `wait` of
// paramA0 moves it on a straight line in x/y from (phase, linkB) px by paramA4/paramA8, and on a
// parabola in height that peaks 0x38 px above linkH halfway; it spins (pose unkC, 0x800 a frame).
// At the end: effect 0x25C7, the projectile is released, part->unkB0 = 1 and sound 0xCC plays.
void step_move_and_finish(struct Actor *obj)
{
    s32 fromMiddle;
    s32 drop;
    s32 peak;

    obj->targetZ -= 0x800;
    obj->sprite->rotation = obj->targetZ;
    obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + (obj->dx << 8);
    obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + (obj->dy << 8);
    fromMiddle = (s16)obj->timer - obj->paramA0 / 2;
    drop = (fromMiddle * fromMiddle) * obj->param9C; // param9C < 0
    peak = (obj->dh << 8) + 0x3800;
    obj->posZ = drop + peak;
    obj->timer++;
    if ((s16)obj->timer >= obj->paramA0)
    {
        place_effect_at_base(obj, 0x25C7);
        obj_release((struct PoolObj *)obj);
        obj->part->sub8.paramA8 = 1;
        set_slot_value(0xCC, -1);
    }
}

// Throwing state (set up by set_anim_0e_save_timer): every 0x32 frames throws a random projectile
// (param9C counts down, linkH is the last kind thrown) until `wait` throws are done, then moves on
// to step_link_or_wait_b; every 0x14 frames (paramA0) plays effect 0x25A3. Once hit (paramA8 set),
// reacts to the contact and pauses 0x1E frames in step_countdown_then_select, which comes back here
// (paramA8 = 0x10).
void step_link_or_countdown_a(struct Actor *obj)
{
    if (obj->paramA8 != 0)
    {
        resolve_contact_action((struct PartnerObj *)obj->owner, (struct PartnerObj *)obj, obj->posX / 0x100, obj->posZ / 0x100,
                               (obj->owner)->part->slot != -1 ? 0x13 : 0x12);
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->dx = 0x1E;
        obj->state = (void (*)(struct Actor *))step_countdown_then_select;
        obj->paramA8 = 0x10;
    }
    else
    {
        obj->param9C--;
        if (obj->param9C <= 0)
        {
            obj->dh = anim_sets_spawn_random_child(obj, obj->dh);
            obj->param9C = 0x32;
            obj->timer--;
            if ((s16)obj->timer <= 0)
            {
                obj->state = (void (*)(struct Actor *))step_link_or_wait_b;
            }
            set_slot_value(0x8C, -1);
        }
        obj->paramA0--;
        if (obj->paramA0 <= 0)
        {
            place_effect_at_base(obj, 0x25A3);
            obj->paramA0 = 0x14;
        }
    }
}

/* While the step's paramA8 is set, resolves the contact action with the owner (a link when the owner's
 * part has a slot, otherwise the plain one) and starts the countdown. With no pending action and no child,
 * plays the idle animation and waits in reset_anim_if_active_b. */
void step_link_or_wait_b(struct Actor *obj)
{
    if (obj->paramA8 != 0)
    {
        resolve_contact_action((struct PartnerObj *)obj->owner, (struct PartnerObj *)obj, obj->posX / 0x100, obj->posZ / 0x100,
                               (obj->owner)->part->slot != -1 ? 0x13 : 0x12);
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->dx = 0x1E;
        obj->state = (void (*)(struct Actor *))step_countdown_then_select;
        obj->paramA8 = 0x11;
    }
    else if (obj->child == NULL)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xF, 0, 0);
        obj->state = (void (*)(struct Actor *))reset_anim_if_active_b;
    }
}

// Once the object's animation ends (pose flag 8): spawns child object 0x4049 at the object's
// part and throws it at its owner's target. The child bounces along repeated parabolas
// (step_arc_move) until it leaves the screen on the left. Without param9C (action 4) each hop
// covers the whole distance and peaks a third of it high; with it (action 6) a hop covers 2/3
// of the distance and peaks half of that high, at least 0x30. A hop lasts distance / 0x1B3 frames.
void spawn_child_4049_move(struct Actor *obj)
{
    struct Actor *child;
    s32 startX;
    s32 startY;
    s32 aimX;
    s32 aimY;
    s32 *hopX;
    s32 *hopY;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 duration;
    s32 half;
    s32 curve;

    if (obj->sprite->flags.byte & 8)
    {
        child = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x4049, obj->part->targetX / 0x100, obj->part->targetY / 0x100,
                          obj->part->targetH / 0x100, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        child->child = obj->child;
        obj->child = child;
        child->flags78 = (child->flags78 & 0x1F) | 0x20;
        child->flags77.bits.unk77_6 = 0;
        child->flags77.bits.unk77_5 = 0;
        child->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        child->anim = (const u8 *)(s32)obj->anim;
        child->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)child);

        // One hop's displacement (8.8 fixed point) and its peak height (whole units).
        startX = child->posX;
        startY = child->posY;
        aimX = (obj->owner)->part->targetX;
        aimY = (obj->owner)->part->targetY;
        hopX = &child->targetX;
        dx = aimX - startX;
        *hopX = dx;
        hopY = &child->targetY;
        dy = aimY - startY;
        *hopY = dy;
        if (obj->param9C == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
            dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy);
            child->targetZ = dist / 0x300;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
            child->targetX = dx * 2 / 3;
            child->targetY = dy * 2 / 3;
            dx = child->targetX;
            dy = child->targetY;
            dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy);
            child->targetZ = dist / 0x200;
            if (child->targetZ <= 0x2F)
            {
                child->targetZ = 0x30;
            }
        }

        // Start of the first hop (whole units); height = peak - curve * (wait - duration / 2)^2.
        child->dx = startX / 0x100;
        child->dy = startY / 0x100;
        child->dh = 0;
        duration = dist / 0x1B3;
        half = duration / 2;
        curve = (child->targetZ << 8) / (half * half);
        if (curve == 1)
        {
            curve = 2;
        }
        child->param9C = -curve;
        child->paramA0 = duration;
        child->paramA4 = dx;
        child->paramA8 = dy;
        child->timer = 0;
        child->state = (void (*)(struct Actor *))step_arc_move;
        set_slot_value(0x9C, -1);
        obj->state = (void (*)(struct Actor *))reset_anim_if_active_a;
    }
}

// State of the bouncing child that spawn_child_4049_move throws: spins its sprite, and flies the
// current hop from (phase, linkB) by (paramA4, paramA8) over paramA0 frames on the parabola
// height = peak (targetH) + curvature (param9C, negative) * (wait - paramA0 / 2)^2. Past the top,
// once it is down to 7 units it starts the next hop from where it is. It is released once it is
// 0x20 px off the left edge of the screen.
void step_arc_move(struct Actor *obj)
{
    s32 fromTop;

    if (obj->posX / 0x100 < -0x20)
    {
        obj_release((struct PoolObj *)obj);
    }
    else
    {
        obj->sprite->rotation += 0x600;
        obj->posX = (obj->paramA4 * (s16)obj->timer) / obj->paramA0 + (obj->dx << 8);
        obj->posY = (obj->paramA8 * (s16)obj->timer) / obj->paramA0 + (obj->dy << 8);
        fromTop = (s16)obj->timer - obj->paramA0 / 2;
        obj->posZ = (fromTop * fromTop) * obj->param9C + (obj->targetZ << 8) + (obj->dh << 8);
        obj->timer++;
        if ((s16)obj->timer > obj->paramA0 / 2)
        {
            if (obj->posZ / 0x100 <= 7)
            {
                /* landed: bounce from here */
                obj->posZ = 0x800;
                obj->dx = obj->posX / 0x100;
                obj->dy = obj->posY / 0x100;
                obj->timer = 0;
            }
        }
    }
}

/* Once the pose's flag 8 is set, plays sprite action 0 and clears the state so the actor stops acting. */
void reset_anim_if_active_a(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))NULL;
    }
}

/* Counts down obj->phase. When it runs out: if the actor's part has no hp left, the actor stops;
   otherwise it takes action 0xE and moves on to step_link_or_countdown_a (when paramA8 is 0x10)
   or step_link_or_wait_b, and clears paramA8. */
void step_countdown_then_select(struct Actor *obj)
{
    obj->dx--;
    if (obj->dx <= 0)
    {
        if (obj->part->hp == 0)
        {
            obj_stop(obj);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
            if (obj->paramA8 == 0x10)
            {
                obj->state = (void (*)(struct Actor *))step_link_or_countdown_a;
            }
            else
            {
                obj->state = (void (*)(struct Actor *))step_link_or_wait_b;
            }
            obj->paramA8 = 0;
        }
    }
}

/* Waits in the idle pose: once the pose's animation has ended (ACTOR_POSE_ANIM_DONE), goes back to action 0 and clears the state. */
void reset_anim_if_active_b(struct Actor *obj)
{
    if (obj->sprite->flags.byte & ACTOR_POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))NULL;
    }
}

/* Links the object with its partner (mode 0xFF), places effect 0x25B9 at its base position,
   then releases the object. Returns 0. */
u32 link_place_and_remove(struct Actor *obj, struct PartnerObj *partner)
{
    partner_link_update((struct PartnerObj *)obj, partner, 0xFF);
    place_effect_at_base(obj, 0x25B9);
    obj_release((struct PoolObj *)obj);
    return 0;
}

/* When the object's index reaches 0, places effect 0x25AB at its base, clears slot 0x76 (set to -1),
 * and releases the object. */
void place_and_remove_when_index_zero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        place_effect_at_base(obj, 0x25AB);
        set_slot_value(0x76, -1);
        obj_release((struct PoolObj *)obj);
    }
}

/* Once the pose's flag 8 is set, plays sprite action 0 and clears the state so the actor stops acting. */
void reset_anim_if_active_c(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        obj->state = (void (*)(struct Actor *))NULL;
    }
}

/* One tick of a countdown on obj->wait. While it is still above 0, sound 0x47 plays, the object
 * shows the countdown action, is set to rise 3 px (targetH 0x300, 8.8 units) and clears the other
 * object's linkH. When it reaches 0, sound 0x55 plays, effect 0x24CB appears at the object's base and
 * the object is released. Returns 0. */
u32 step_countdown_notify_or_place(struct Actor *obj, struct Actor *other)
{
    s16 *wait = &obj->timer;

    (*wait)--;
    if (*wait != 0)
    {
        set_slot_value(0x47, -1);
        sprite_set_action((struct SpriteObj *)obj, *wait, 0, 0);
        obj->targetZ = 0x300;
        obj->state = (void (*)(struct Actor *))step_rise_until_height;
        other->dh = 0;
    }
    else
    {
        set_slot_value(0x55, -1);
        place_effect_at_base(obj, 0x24CB);
        obj_release((struct PoolObj *)obj);
    }
    return 0;
}

/* Counts down param9C; every 60 frames it steps the remaining count (wait) down and plays that
   action. When wait reaches 0 it clears the part's unkAC, releases the object and sets slot 0x10A
   to -1; otherwise it sets slot 0xA8 to -1. */
void step_timer_anim_then_remove(struct Actor *obj)
{
    s16 wait;

    obj->param9C--;
    if (obj->param9C <= 0)
    {
        obj->param9C = 0x3C;
        obj->timer--;
        sprite_set_action((struct SpriteObj *)obj, (s16)obj->timer, 0, 0);
        wait = obj->timer;
        if (wait == 0)
        {
            obj->part->sub8.paramA4 = wait;
            obj_release((struct PoolObj *)obj);
            set_slot_value(0x10A, -1);
        }
        else
        {
            set_slot_value(0xA8, -1);
        }
    }
}

/* Once the child's pose has finished (flag 8), releases the child, sets action 8, spawns effect 0x2515 at the base
   and hands over to step_place_children_then_idle. */
void step_remove_child_then_place(struct Actor *obj)
{
    if ((obj->child)->sprite->flags.byte & 8)
    {
        obj_release((struct PoolObj *)obj->child);
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        place_effect_at_base(obj, 0x2515);
        obj->state = (void (*)(struct Actor *))step_place_children_then_idle;
    }
}

/* Once the child's pose has finished (pose flag 8), starts the child's action 1 and
   waits 0x14 frames before linking the actors (link_actors_when_ready). */
void step_start_child_anim(struct Actor *obj)
{
    if ((obj->child)->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj->child, 1, 0, 0);
        obj->timer = 0x14;
        obj->dy = 0;
        obj->dx = 0;
        obj->state = (void (*)(struct Actor *))link_actors_when_ready;
    }
}

/* Ticks the countdown in paramA8. Each time it reaches zero, spawns effect 0x24E9 at the base
 * and restarts it at 10 frames. Once paramA4 (the placement count) runs out, moves on to
 * set_anim_06_place_part. */
void step_countdown_place_then_wait(struct Actor *obj)
{
    obj->paramA8--;
    if (obj->paramA8 <= 0)
    {
        place_effect_at_base(obj, 0x24E9);
        obj->paramA8 = 0xA;
    }
    if (obj->paramA4 == 0)
    {
        obj->state = (void (*)(struct Actor *))set_anim_06_place_part;
    }
}

/*
 * When the pose flag 8 is set, plays action 4 and spawns effect 0x25F5 at the base position,
 * then moves on to spawn_child_8031 to create the part's child.
 */
void set_anim_04_place_part(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 4, 0, 0);
        place_effect_at_base(obj, 0x25F5);
        obj->state = (void (*)(struct Actor *))spawn_child_8031;
    }
}

/* Switches the object to the random-animation step (step_random_anim_3_or_5, which picks action 3 or 5); returns 1. */
s32 unknown_part_steps_08077c80(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))step_random_anim_3_or_5;
    return 1;
}

/* Arms the state that plays animation 0xD and places its effect (set_anim_0d_place_part); returns 1 (done). */
s32 sub_08077C8C(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))set_anim_0d_place_part;
    return 1;
}

/* Part step: hands the object to step_remove_children_then_idle (releases its children) and reports the step done (1). */
s32 sub_08077C98(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))step_remove_children_then_idle;
    return 1;
}

/* Moves the object on to set_anim_0a_next (which plays sprite action 0xA); returns 1. */
s32 sub_08077CA4(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))set_anim_0a_next;
    return 1;
}

/* Sets the step's default timers, param9C = 5 and paramA0 = 4, where they are still zero, then moves
 * the actor on to set_anim_02_place_part_24ba. */
s32 step_init_timers(struct Actor *obj)
{
    if (obj->param9C == 0)
    {
        obj->param9C = 5;
    }
    if (obj->paramA0 == 0)
    {
        obj->paramA0 = 4;
    }
    obj->state = (void (*)(struct Actor *))set_anim_02_place_part_24ba;
    return 1;
}

/* Picks one of two sprite actions at random: action 3 or action 5, the choice (0 or 1) kept in
   param9C. Then the object moves on to spawn_child_4049_move. */
void step_random_anim_3_or_5(struct Actor *obj)
{
    obj->param9C = mt19937_next() & 1;
    if (obj->param9C == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
    }
    obj->state = (void (*)(struct Actor *))spawn_child_4049_move;
}

/* Plays sprite action 0xD and the effect 0x2563 at the object's base position, sets slot 0x4B to -1, then moves
 * the object on to set_anim_0e_save_timer. */
void set_anim_0d_place_part(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
    place_effect_at_base(obj, 0x2563);
    set_slot_value(0x4B, -1);
    obj->state = (void (*)(struct Actor *))set_anim_0e_save_timer;
}

/* Plays sprite action 0xA on obj, then moves obj on to spawn_child_4048_aim. */
void set_anim_0a_next(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
    obj->state = (void (*)(struct Actor *))spawn_child_4048_aim;
}

/* Releases the object's child until none is left, then clears the object's state (no more steps). */
void step_remove_children_then_idle(struct Actor *obj)
{
    while (obj->child != NULL)
    {
        obj_release((struct PoolObj *)obj->child);
    }
    obj->state = (void (*)(struct Actor *))NULL;
}

/* One frame of a rise: adds the actor's upward speed (targetH) to its height (posH, 8.8 fixed point),
   then slows the speed by 0x80. Once the height in whole pixels is 0x28 or less, it snaps to 0x2800
   and the actor's state is cleared. */
void step_rise_until_height(struct Actor *obj)
{
    s32 h;

    obj->posZ += obj->targetZ;
    obj->targetZ -= 0x80;
    h = obj->posZ;
    if (h < 0)
    {
        h += 0xFF;
    }
    h >>= 8;
    if (h <= 0x28)
    {
        obj->posZ = 0x2800;
        obj->state = (void (*)(struct Actor *))NULL;
    }
}

// Once the actor's pose has finished (flag 8) it goes idle: it takes action 0, drops effect 0x24E0 on
// each child's base and releases the child, then clears its state.
void step_place_children_then_idle(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        while (obj->child != NULL)
        {
            effect_spawn_at(0x24E0, (obj->child)->baseX / 0x100, (obj->child)->baseY / 0x100,
                            (obj->child)->baseZ / 0x100, obj);
            obj_release((struct PoolObj *)obj->child);
        }
        obj->state = (void (*)(struct Actor *))NULL;
    }
}

/* Plays pose action 6 and effect 0x24FB at the actor's base. The actor then waits in
   spawn_child_4046 until the pose ends (flag 8). */
void set_anim_06_place_part(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        place_effect_at_base(obj, 0x24FB);
        obj->state = (void (*)(struct Actor *))spawn_child_4046;
    }
}

/* Plays animation 2, spawns effect 0x24BA at the actor's base point, then hands over to
 * spawn_actor_children. */
void set_anim_02_place_part_24ba(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    place_effect_at_base(obj, 0x24BA);
    obj->state = (void (*)(struct Actor *))spawn_actor_children;
}

/* Once the pose has finished (flag 8), plays action 0xE, saves the old param9C in obj->wait and sets
   up the throwing countdown (param9C = 0x32 frames, paramA0 = 0x14), then moves on to
   step_link_or_countdown_a. */
void set_anim_0e_save_timer(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xE, 0, 0);
        obj->timer = obj->param9C;
        obj->param9C = 0x32;
        obj->paramA0 = 0x14;
        obj->paramA8 = 0;
        obj->dh = 3;
        obj->state = (void (*)(struct Actor *))step_link_or_countdown_a;
    }
}
