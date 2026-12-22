/* Enemy AI states that track, charge at, wait for, chase and bump into the heroes, and send an
 * enemy home. */

#include "global.h"
#include "struct/owner.h"
#include "struct/bits3.h"
#include "struct/behavior.h"
#include "struct/sprite.h"
#include "struct/record.h"
#include "struct/enemy_fn.h"
#include "struct/flags20_d.h"
#include "struct/flags1_d6.h"
#include "struct/field_obj.h"
#include "struct/mode3.h"
#include "struct/owner_flags.h"
#include "struct/sensor_box.h"
#include "struct/flags8.h"
#include "struct/sensor.h"
#include "struct/sprite_bits11.h"
#include "struct/motion_bits.h"
#include "system/ram_routines.h"
#include "enemy/enemy_ai_states.h"
#include "field/obj_state.h"
#include "gfx/sprite_parts.h"
#include "text/text_window.h"
#include "enemy/enemy_motion.h"
#include "stack_arg.h"
#include "enemy/enemy_state.h"
#include "field/obj_flags.h"
#include "field/obj_entry_update.h"
#include "scene/zone_hits.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "struct/enemy_rec.h"
#include "struct/bits4.h"
#include "struct/bits1.h"
#include "field/obj_tweens.h"
#include "struct/room.h"

/* Behavior.flags as bits (bit 4: enemy_partner_walk_step's next walk aims straight at the hero) */
struct BehaviorFlags
{
    u8 filler0[0x17E];
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

/* Behavior.flags / Actor.flags1D6: a move started by start_move_to is in progress */
#define ENEMY_AI_MOVING 0x10

struct Room;

/* Enemy state for a hovering enemy: runs its current AI handler, then (unless it is aiming at,
 * moving to or returning from a hero) bobs it up and down on a sine wave above landZ and moves
 * landZ towards the record's hover height above the ground (posZ) at the record's hover speed. */
void enemy_state_wander_run(struct Room *owner, struct FieldObj *ent)
{
    struct EnemyRec *rec = (struct EnemyRec *)ent->ai.rec;
    void **handler = (void **)&ent->ai.handler[0];
    void *next;
    u8 bobAmp;
    s32 *baseZ;
    s32 height;
    s32 bob;
    s32 phaseStep;
    s32 bobSpeed;
    s8 frame;
    u16 hoverHeight;
    u16 hoverSpeed;
    s32 targetHeight;

    ((void (*)(struct Room *, struct FieldObj *, void **))*handler)(owner, ent, handler);
    next = *handler;
    if (next == enemy_aim_at_partner || next == enemy_move_to_partner_3d || next == enemy_move_home_3d ||
        next == enemy_z_step_done_wait)
    {
        return;
    }
    bobAmp = rec->bobAmp;
    baseZ = &ent->pivotZ;
    height = *baseZ - ent->posZ;
    bob = gSineTable[((u32)ent->arcPos) & 0xFF] / 0x40;
    ent->zOffset = height + bobAmp * bob;
    /* the bob's phase advances with the sprite's frame */
    bobSpeed = ent->arcStep;
    frame = ent->sprite->animSpeed;
    phaseStep = frame * bobSpeed + 8;
    ent->arcPos = ((phaseStep / 0x10) + ((u32)ent->arcPos)) & 0xFF;
    hoverHeight = rec->hoverHeight;
    hoverSpeed = rec->hoverSpeed;
    targetHeight = hoverHeight << 12;
    if (*baseZ - ent->posZ > targetHeight)
    {
        *baseZ -= hoverSpeed;
        if (*baseZ - ent->posZ <= targetHeight)
            *baseZ = ent->posZ + targetHeight;
    }
    else if (*baseZ - ent->posZ < targetHeight)
    {
        *baseZ += hoverSpeed;
        if (*baseZ - ent->posZ >= targetHeight)
            *baseZ = ent->posZ + targetHeight;
    }
}

/* Enemy idle wait: counts the wait timer down. When it runs out, aims at the partner if one is in the
 * sensor, else restarts the wait from the record and picks a random wander time (table entries 0x14-0x17)
 * before moving on to wander at a random edge. */
void enemy_wait_then_wander(struct Room *owner, struct FieldObj *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    u16 *table = ent->ai.params.wander.speed;
    struct EnemyRec *rec = (struct EnemyRec *)ent->ai.rec;
    u16 *timer = &ent->ai.timer;
    s32 ticks = *timer;
    s32 next;

    if (ticks == 0)
    {
        if (enemy_partner_in_sensor(owner, ent))
        {
            out[0] = enemy_aim_at_partner;
            return;
        }
        next = rec->waitTimer;
    }
    else
    {
        next = ticks - 1;
    }
    *timer = next;
    if (step_pos_xy_c(ent))
    {
        return;
    }
    {
        u32 rnd = mt19937_next();
        s32 pick = rand_below(4, rnd);
        ai->timerB = table[pick + 0x14];
    }
    out[0] = tick_store;
    out[3] = enemy_wander_random_edge;
}

/* Enemy AI step: the hero has come into view. Picks a random variant (0-3), shows its aiming
 * frame (EnemyRec.aimFrame), turns to face the hero in front (or the leading one) and aims
 * for the variant's aim time (EnemyRec.aimTime) before enemy_move_to_partner_3d leaps. */
void enemy_aim_at_partner(struct Room *owner, struct FieldObj *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    struct EnemyRec *rec = (struct EnemyRec *)ent->ai.rec;
    u8 activeIdx;
    u32 index;
    struct FieldObj *partner;
    s32 variant;
    s32 dx;
    s32 dy;
    s32 dir;
    u32 (*divide)(u32, u32);

    /* the hero in front, or the leading one (flags208 bit 1) */
    if (find_active_entry(owner, &activeIdx) != 0)
    {
        index = activeIdx;
    }
    else
    {
        index = ((u32)owner->flags208 << 30) >> 31;
    }
    partner = *(owner->entries + index);
    variant = rand_below(4, mt19937_next());
    ai->index = variant;
    ent->flags.bits.state = 1;
    /* rec->aimFrame[ai->index] */
    ent->sprite->animSpeed = ((u8 *)rec)[ai->index + 0x28];
    divide = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
    dx = partner->posX - ent->posX;
    dy = partner->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        /* one of 8 directions */
        u16 angle = angle_of_vector16(dx, dy);
        dir = ((angle + 0x1000) >> 13) & 7;
    }
    else
    {
        dir = -1;
    }
    {
        u8 facing = divide(dir, 2);
        obj_set_cell_coord((struct FieldObj *)ent, facing + 4, 0);
    }
    ((struct Bits4 *)&ai->flags)->bit4 = 0; /* not ENEMY_AI_MOVING */
    /* rec->aimTime[ai->index] */
    ai->timerB = ((u8 *)rec)[ai->index + 0x2C];
    out[0] = enemy_move_to_partner_3d;
}

/* Enemy AI step: while aiming (timerB counts down), face the active hero; when it runs out, leap
 * in 3D at where the hero will be in 16 frames, at the variant's leap speed (EnemyRec.leapSpeed),
 * remembering the start spot. Once the leap is over, head back there (enemy_move_home_3d). */
void enemy_move_to_partner_3d(struct Room *owner, struct FieldObj *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    struct EnemyRec *rec = (struct EnemyRec *)ent->ai.rec;
    u8 activeIdx;
    u32 index;
    struct FieldObj *partner;
    u32 (*divide)(u32, u32);
    s32 dx;
    s32 dy;
    s32 dir;
    u8 facing;

    if (ent->ai.waitTimer != 0)
    {
        /* the hero in front, or the leading one (flags208 bit 1) */
        if (find_active_entry(owner, &activeIdx) != 0)
        {
            index = activeIdx;
        }
        else
        {
            index = ((u32)owner->flags208 << 30) >> 31;
        }
        partner = *(owner->entries + index);
        divide = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
        dx = partner->posX - ent->posX;
        dy = partner->posY - ent->posY;
        if ((dx | dy) != 0)
        {
            u16 angle = angle_of_vector16(dx, dy);
            dir = ((angle + 0x1000) >> 13) & 7;
        }
        else
        {
            dir = -1;
        }
        facing = divide(dir, 2);
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2) != facing)
        {
            obj_set_cell_coord((struct FieldObj *)ent, facing + 4, 0);
        }
        {
            s32 left = ai->timerB - 1;
            ai->timerB = left;
            if ((u16)left == 0)
            {
                start_move_to_3d(ent, partner->posX + (partner->speedX << 4),
                                 partner->posY + (partner->speedY << 4), partner->posZ + partner->zOffset,
                                 ((u16 *)((u8 *)rec + ai->index * 2))[0x18], (u8)0);
                ai->homeX = ent->posX;
                ai->homeY = ent->posY;
                ai->homeZ = ent->posZ;
                ai->homeDZ = ent->zOffset;
                *&ai->flags |= ENEMY_AI_MOVING;
            }
        }
    }
    else
    {
        if (ent->ai.flags.byte & ENEMY_AI_MOVING)
        {
            if (step_pos_xyz(ent) == 0)
            {
                *out = enemy_move_home_3d;
            }
        }
    }
}

/* Enemy AI step after its wait: picks a random variant (table[variant] is the speed,
 * table[variant + 4] the sprite frame), then a random kick (table[0x18 + side]) and collides with
 * the owner's active partner in the 0x22 box via collide_react. Hands over to
 * enemy_touch_partner_or_step. */
void enemy_collide_random_kick(struct Room *owner, struct FieldObj *ent, void **out)
{
    u16 *table = ent->ai.params.wander.speed;
    u8 activeSlot;
    s32 variant;
    s32 side;
    u16 speed;
    u16 kick;
    void *partner;

    variant = rand_below(4, mt19937_next());
    ent->flags.bits.state = 4;
    {
        struct Sprite *sprite = ent->sprite;
        u16 *entry = (u16 *)((s8)variant * 2 + (u32)table);
        sprite->animSpeed = entry[4];
        speed = entry[0];
    }
    side = rand_below(2, mt19937_next());
    kick = table[side + 0x18];
    if (find_active_entry(owner, &activeSlot) != 0)
        partner = *(owner->entries + activeSlot);
    else
        partner = *(owner->entries + (((u32)owner->flags208 << 30) >> 31));
    collide_react((u32)owner, ent, partner, kick, speed, (s8) * ((u8 *)table + 0x40),
                  (s8) * ((u8 *)table + 0x41), 0x22, 0);
    *out = enemy_touch_partner_or_step;
}

/* Enemy AI step: when its timer has run out and a hero touches it inside its 0x22 box on its own
 * height (or the other hero is on its height), turn to that hero (enemy_turn_to_partner); else the
 * timer restarts at the record's wait time. Meanwhile it keeps walking; once the walk ends it waits
 * a random variant's time (table[0x14..0x17]) and then kicks (enemy_collide_random_kick). */
void enemy_touch_partner_or_step(struct Room *owner, struct FieldObj *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    u16 *table = ent->ai.params.wander.speed;
    u16 *timer = &ent->ai.timer;
    s32 left = *timer;
    struct FieldObj *partner;
    s16 box[8];

    if (left == 0)
    {
        if (find_touching_partner(owner, ent, &partner))
        {
            obj_box_to_stack(box, ent, 0x22, 0);
            if (point_in_box(box, (struct FieldObj *)ent, 0x7FFF, 0))
            {
                if (partner->posZ == ent->posZ)
                {
                    out[0] = enemy_turn_to_partner;
                    return;
                }
                if (partner != (struct FieldObj *)owner->subB &&
                    ((struct FieldObj *)owner->subB)->posZ == ent->posZ)
                {
                    out[0] = enemy_turn_to_partner;
                    return;
                }
            }
        }
        {
            struct EnemyRec *rec = (struct EnemyRec *)ai->anim158;
            u16 wait = rec->waitTimer;
            ai->timer = wait;
        }
    }
    else
    {
        *timer = left - 1;
    }
    if (step_pos_xy(ent))
    {
        return;
    }
    {
        s32 pick = rand_below(4, mt19937_next());
        ai->timerB = table[pick + 0x14];
    }
    out[0] = tick_store;
    out[3] = enemy_collide_random_kick;
}

/* Enemy AI step: turn to face the active hero (the 8-way direction to it, halved to the
 * sprite's 4-way facing), pick a random variant, show its frame and set its wait time, then
 * play the sprite and hand over to enemy_wait_sprite_timer. */
void enemy_turn_to_partner(struct Room *owner, struct FieldObj *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    struct EnemyRec *rec = (struct EnemyRec *)ent->ai.rec;
    u8 activeIdx;
    u32 index;
    struct FieldObj *partner;
    u32 (*divide)(u32, u32);
    s32 dx;
    s32 dy;
    s32 dir8;
    u8 facing;
    s32 pick;
    u32 zero;
    u16 wait;
    u16 *variant;

    if (find_active_entry(owner, &activeIdx) != 0)
    {
        index = activeIdx;
    }
    else
    {
        index = ((u32)owner->flags208 << 30) >> 31;
    }
    partner = *(owner->entries + index);
    divide = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
    dx = partner->posX - ent->posX;
    dy = partner->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        u16 angle = angle_of_vector16(dx, dy);
        dir8 = ((angle + 0x1000) >> 13) & 7;
    }
    else
    {
        dir8 = -1;
    }
    facing = divide(dir8, 2);
    if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2) != facing)
    {
        obj_set_cell_coord((struct FieldObj *)ent, facing, 0);
    }
    pick = rand_below(4, mt19937_next());
    variant = &ai->index;
    zero = 0;
    *variant = pick;
    wait = ((u8 *)rec)[*variant + 0x26];
    ai->timerB = wait;
    ent->flags.bits.state = 1;
    ent->sprite->animSpeed = ((u8 *)rec)[*variant + 0x22];
    obj_load_record(ent->sprite, 3, -1, NULL, zero);
    sprite_step_e6a0(ent->sprite);
    *out = enemy_wait_sprite_timer;
}

/* Starts an enemy's walk that follows a partner: loads the walk animation, picks the partner from
 * the owner's active entry, starts the move toward it, and saves the start position in the AI
 * block for the leap. Then the AI goes on with enemy_partner_walk_step. */
void enemy_start_partner_walk(struct Room *owner, struct FieldObj *ent, void **out)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct EnemyRec *rec = (struct EnemyRec *)ent->ai.rec;
    u16 *indexPtr = &ent->ai.index;
    u8 activeIdx;
    u32 partnerIdx;
    u16 wait;
    u16 speed;

    wait = ((u8 *)rec)[*indexPtr + 0x2E];
    ent->ai.waitTimer = wait;
    obj_load_record(ent->sprite, 3, -1, NULL, 0);
    sprite_step_e6a0(ent->sprite);
    ent->sprite->animSpeed = ((u8 *)rec)[*indexPtr + 0x2A];
    ent->sprite->flags.bits.mode = 0;
    ent->flags.bits.state = 1;
    if (find_active_entry(owner, &activeIdx) != 0)
    {
        partnerIdx = activeIdx;
    }
    else
    {
        partnerIdx = ((u32)owner->flags208 << 30) >> 31;
    }
    owner = *(owner->entries + partnerIdx);
    ent->flags.bits.state = 1;
    obj_load_record(ent->sprite, 3, -1, NULL, 0);
    sprite_step_e6a0(ent->sprite);
    speed = ((u16 *)((u8 *)rec + *(u16 *)(ai + 0x178) * 2))[0x1D];
    start_move_to(ent, ((struct FieldObj *)owner)->posX, ((struct FieldObj *)owner)->posY, speed, (u8)0);
    *(s32 *)(ai + 0x184) = ent->posX;
    *(s32 *)(ai + 0x188) = ent->posY;
    *(s32 *)(ai + 0x18C) = ent->posZ;
    *(s32 *)(ai + 0x190) = ent->zOffset;
    ((struct Bits1 *)(ai + 0x17E))->bit0 = 0;
    ((struct Bits4 *)(ai + 0x17E))->bit4 = 0;
    *out = enemy_partner_walk_step;
}

/* Enemy AI step for a walk that follows a partner: while a walk is under way it waits for the
 * sprite's animation and then re-aims; otherwise, when its timer runs out, it picks a hero (or
 * the group's target) on its level, aims at it and walks to it. It goes home when it has left
 * its area or has no partner to walk to. Between walks it steps its position. */
void enemy_partner_walk_step(struct Room *owner, struct FieldObj *ent, void **out)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct EnemyRec *rec = (struct EnemyRec *)ent->ai.rec;
    struct FieldObj *partner;
    u8 activeIdx;
    s16 box[8];
    u32 (*divide)(u32, u32);
    s32 dx;
    s32 dy;
    s32 dir;
    u16 facing;
    u32 speed;
    s32 timerLeft;
    u8 relative;
    s32 inBox;

    if (ent->ai.flags.byte & 1)
    {
        if (ent->sprite->flags.bits.animDone)
        {
            timerLeft = ent->ai.waitTimer - 1;
            ent->ai.waitTimer = timerLeft;
            if ((timerLeft << 16) == 0)
            {
                ent->ai.waitTimer = (s8)((u8 *)rec)[ent->ai.index + 0x2E];
                ent->flags.bits.state = 3;
                divide = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
                dx = partner->posX - ent->posX;
                dy = partner->posY - ent->posY;
                if ((dx | dy) != 0)
                {
                    u16 angle = angle_of_vector16(dx, dy);
                    dir = ((angle + 0x1000) >> 13) & 7;
                }
                else
                {
                    dir = -1;
                }
                obj_set_cell_coord((struct FieldObj *)ent, divide(dir, 2), 0);
                ((struct Bits1 *)(ai + 0x17E))->bit0 = 0;
            }
        }
        return;
    }
    timerLeft = ent->ai.waitTimer - 1;
    ent->ai.waitTimer = timerLeft;
    if ((timerLeft << 16) == 0)
    {
        obj_box_to_stack(box, ent, 0x22, 0);
        inBox = point_in_box(box, (struct FieldObj *)ent, 0x7FFF, 0);
        if (!inBox)
        {
            *out = enemy_start_return_home;
            return;
        }
        if (find_active_entry(owner, &activeIdx) == 0)
        {
            *out = enemy_start_return_home;
            return;
        }
        partner = *(owner->entries + activeIdx);
        if (partner->posZ != ent->posZ)
        {
            if (partner != (struct FieldObj *)owner->subB &&
                ((struct FieldObj *)owner->subB)->posZ != ent->posZ)
            {
                *out = enemy_start_return_home;
                return;
            }
            partner = (struct FieldObj *)owner->subB;
        }
        if (*(ai + 0x17E) & 0x10)
        {
            ent->flags.bits.state = 3;
            divide = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
            dx = partner->posX - ent->posX;
            dy = partner->posY - ent->posY;
            if ((dx | dy) != 0)
            {
                u16 angle = angle_of_vector16(dx, dy);
                dir = ((angle + 0x1000) >> 13) & 7;
            }
            else
            {
                dir = -1;
            }
            obj_set_cell_coord((struct FieldObj *)ent, divide(dir, 2), 0);
            speed = ((u16 *)((u8 *)rec + *(u16 *)(ai + 0x178) * 2))[0x19];
        }
        else
        {
            ent->flags.bits.state = 1;
            obj_load_record(ent->sprite, 3, -1, NULL, 0);
            sprite_step_e6a0(ent->sprite);
            speed = ((u16 *)((u8 *)rec + *(u16 *)(ai + 0x178) * 2))[0x1D];
        }
        dx = partner->posX - ent->posX;
        dy = partner->posY - ent->posY;
        if ((dx | dy) != 0)
        {
            u16 angle = angle_of_vector16(dx, dy);
            facing = (angle + 0x10) >> 8;
        }
        else
        {
            facing = 0xFF;
        }
        relative = 0;
        ent->heading = facing;
        start_move_to(ent, partner->posX + (partner->speedX << 4), partner->posY + (partner->speedY << 4),
                      speed, relative);
        ((struct BehaviorFlags *)ai)->bit4 = !((struct BehaviorFlags *)ai)->bit4;
        ((struct Behavior *)ai)->timerB = ((u8 *)rec)[((struct Behavior *)ai)->index + 0x2E];
    }
    step_pos_xy_plain(ent);
}

struct Home
{
    u8 filler0[0x158];
    struct EnemyAiRecord *rec;
    u8 filler15C[0x178 - 0x15C];
    u16 index;
    u16 timerB; /* the actor's timerB: frames left to wait (e.g. before a charge) */
    u16 timer;
    u8 flags;   /* the actor's flags1D6 */
    u8 filler17F[0x184 - 0x17F];
    s32 homeX;
    s32 homeY;
    u8 filler18C[0x190 - 0x18C];
    u32 countdown;
};

struct FieldObj;

/* The enemy record (struct Record) as the AI states read it. */
struct EnemyAiRecord
{
    u8 filler0[0x1A];
    s8 detectBox[6]; /* box (x0, y0, z0, x1, y1, z1, in 16s) that sets the enemy on a hero */
    u8 filler20[0x23 - 0x20];
    u8 unk23;
    s16 unk24;
    u8 unk26;
    u8 unk27;
    u8 filler28[0x38 - 0x28];
    u16 unk38;
};

struct Flag33E
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct Flag2B6
{
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 rest : 1;
};

struct Room;

struct __attribute__((packed)) Facing3
{
    u8 dir : 3;
    u8 rest : 5;
};

/* Eight-way facing from one actor towards another, -1 when they stand on the same spot. */
static inline s32 facing_towards(struct FieldObj *ent, struct FieldObj *target)
{
    s32 dx = target->posX - ent->posX;
    s32 dy = target->posY - ent->posY;

    if ((dx | dy) != 0)
    {
        return (((s32)((u16)angle_of_vector16(dx, dy) + 0x1000)) >> 13) & 7;
    }
    return -1;
}

/* Sends the enemy back to its home point (where enemy_engage_setup saved it): mode 4, sprite
 * frame rec[index + 0x42], angle02 and its cell turned towards home, and a move there at speed
 * rec u16[0x46 + index * 2]; enemy_wait_after_step_b takes over when it arrives. */
void enemy_start_return_home(void *owner, struct FieldObj *ent, void **out)
{
    struct Home *home = (struct Home *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)ent->ai.rec;
    s32 dx;
    s32 dy;
    s32 facing;
    s32 (*div)(s32, s32);
    u32 cell;
    u16 speed;
    u8 zero = 0;

    ent->flags.bits.state = 4;
    ent->sprite->animSpeed = rec[ent->ai.index + 0x42];
    dx = ent->homeX - ent->posX;
    dy = ent->homeY - ent->posY;
    if ((dx | dy) != 0)
    {
        ent->heading = ((u32)angle_of_vector16(dx, dy) + 0x10) >> 8;
    }
    else
    {
        ent->heading = 0xFF;
    }
    div = (s32 (*)(s32, s32))(gMathRoutines + (iwram_div - iwram_sqrt));
    /* eight-way facing towards home, -1 when already there */
    dx = home->homeX - ent->posX;
    dy = home->homeY - ent->posY;
    if ((dx | dy) != 0)
    {
        facing = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        facing = -1;
    }
    cell = div(facing, 2);
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    speed = *(u16 *)(rec + home->index * 2 + 0x46);
    start_move_to(ent, home->homeX, home->homeY, speed, zero);
    *out = enemy_wait_after_step_b;
}

/* find_touching_partner as enemy_idle_handler has it inlined: the active partner, if it is inside
 * the enemy's 0x11 x 0x1C box. */
static inline u8 touching_partner(struct Room *owner, struct FieldObj *ent, struct FieldObj **out)
{
    u8 idx;
    s16 box[8];
    struct FieldObj *partner;

    if (!find_active_entry(owner, &idx))
    {
        return 0;
    }
    partner = *(owner->entries + idx);
    load_box_oriented(box, ent, 0x11, 0x1C);
    if (!(u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, (struct FieldObj *)partner, box[4], box[5]))
    {
        return 0;
    }
    if (out)
    {
        *out = partner;
    }
    return 1;
}

/* Picks one of four random collide reactions (frame, speed, one of two kicks, push offsets),
 * from the ROM record when flags1D6 bit 4 is set (mode 2, cells +4) or from the actor's own
 * table otherwise (mode 4), knocks the actor back off the active partner (or the default one
 * flags208 bit 1 picks), turns its cell to its facing and goes on to enemy_idle_handler. */
void enemy_collide_then_idle(struct Room *owner, struct FieldObj *ent, void **out)
{
    u16 *table = ent->ai.params.wander.speed;
    u8 *rec = (u8 *)ent->ai.rec;
    u8 activeIdx;
    u32 partnerIdx;
    u32 speed;
    u32 kick;
    u8 offX;
    u8 offY;
    s32 cellOffset;
    struct FieldObj *partner;
    s32 cell;

    ent->ai.index = rand_below(4, mt19937_next());
    if (((struct Flags1D6 *)&ent->ai.flags.byte)->bit4)
    {
        ent->flags.bits.state = 2;
        ent->sprite->animSpeed = rec[ent->ai.index + 0x28];
        speed = *(u16 *)(rec + ent->ai.index * 2 + 0x2C);
        kick = rec[rand_below(2, mt19937_next()) + 0x34];
        offX = rec[0x36];
        offY = rec[0x37];
        cellOffset = 4;
    }
    else
    {
        ent->flags.bits.state = 4;
        ent->sprite->animSpeed = table[ent->ai.index + 4];
        speed = table[ent->ai.index];
        kick = table[rand_below(2, mt19937_next()) + 0x18];
        offX = ((u8)ent->ai.params.wander.unk40);
        offY = ((u8)ent->ai.params.wander.unk41);
        cellOffset = 0;
    }
    if (find_active_entry(owner, &activeIdx))
    {
        partnerIdx = activeIdx;
    }
    else
    {
        partnerIdx = (u32)(owner->flags208 << 30) >> 31; // flags208 bit 1
    }
    partner = *(owner->entries + partnerIdx);
    collide_react((u32)owner, ent, partner, kick, speed, (s8)offX, (s8)offY, 0x22, 0);
    // facing (Facing3.dir at 0x24) / 2
    cell = ((s32 (*)(s32, s32))(gMathRoutines + ((u32)iwram_div - (u32)iwram_sqrt)))(
        (u32)(ent->touch.bytes.b24 << 29) >> 29, 2);
    obj_set_cell_coord((struct FieldObj *)ent, cell + (s8)cellOffset, 0);
    *out = enemy_idle_handler;
}

/* Enemy idle: counts its idle timer down; a partner standing at its height starts an engage. Otherwise, when the
 * countdown ends and the random roll passes, it starts walking (or the other way round when the walk timer is up),
 * and between those it stays idle with a new wait picked from the enemy's table. */
void enemy_idle_handler(struct Room *owner, struct FieldObj *ent, void **state_out)
{
    struct Home *home = (struct Home *)((u8 *)ent + 0x58);
    u16 *table = ent->ai.params.wander.speed;
    u8 *rec = (u8 *)ent->ai.rec;
    struct FieldObj *hero;
    u32 cell;

    if (!(home->flags & 0x10))
    {
        if (home->timer == 0)
        {
            if (touching_partner(owner, ent, &hero))
            {
                if (hero->posZ == ent->posZ)
                {
                    *state_out = enemy_engage_setup;
                    return;
                }
                if (hero != (struct FieldObj *)owner->subB &&
                    ((struct FieldObj *)owner->subB)->posZ == ent->posZ)
                {
                    *state_out = enemy_engage_setup;
                    return;
                }
            }
            home->timer = *(u16 *)((u8 *)home->rec + 0x1A);
        }
        else
        {
            home->timer--;
        }
    }
    if (home->flags & 0x10)
    {
        if (--home->timerB == 0)
        {
            ent->flags.bits.state = 2;
            cell =
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((struct Facing3 *)&ent->touch.bytes.b24)->dir, 2);
            obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
            home->countdown = *(u16 *)(rec + 0x3A);
            ((struct Flags1D6 *)&home->flags)->bit4 = 0;
            *state_out = enemy_begin_motion;
            return;
        }
    }
    else if (home->countdown != 0)
    {
        home->countdown--;
    }
    if (step_pos_xy_c(ent))
        return;
    if (!(home->flags & 0x10) && home->countdown == 0 &&
        (u8)rand_below(100, mt19937_next()) < *(u16 *)(rec + 0x22))
    {
        ent->flags.bits.state = 2;
        cell = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((struct Facing3 *)&ent->touch.bytes.b24)->dir, 2);
        obj_set_cell_coord((struct FieldObj *)ent, cell + 4, 0);
        ((struct Flags1D6 *)&home->flags)->bit4 = 1;
        *state_out = enemy_begin_motion;
    }
    else if (home->flags & 0x10)
    {
        *state_out = enemy_collide_then_idle;
    }
    else
    {
        home->timerB = table[rand_below(4, mt19937_next()) + 0x14];
        state_out[0] = tick_store;
        state_out[3] = enemy_collide_then_idle;
    }
}

/*
 * Starts an enemy's charge: picks the active partner (or the default one flags208 bit 1 picks),
 * sets mode 1 and byte239 to rec[index + 0x40], turns towards the partner, waits rec[index + 0x3C]
 * frames (timerB) and saves where it stands as its home point. enemy_charge_handler takes over.
 */
void enemy_engage_setup(struct Room *owner, struct FieldObj *ent, void **out)
{
    struct Home *home = (struct Home *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)ent->ai.rec;
    u8 activeIdx;
    u32 partnerIdx;
    struct FieldObj *partner;
    s32 facing;
    struct Facing3 *face;
    u32 cell;

    if (find_active_entry(owner, &activeIdx))
    {
        partnerIdx = activeIdx;
    }
    else
    {
        partnerIdx = (u32)(owner->flags208 << 30) >> 31; /* flags208 bit 1 */
    }
    partner = *(owner->entries + partnerIdx);
    ent->flags.bits.state = 1;
    ent->animSpeed = rec[home->index + 0x40];
    facing = facing_towards(ent, partner);
    face = (struct Facing3 *)&ent->touch.bytes.b24;
    face->dir = facing;
    cell = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(face->dir, 2);
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    {
        u8 wait = rec[home->index + 0x3C];

        home->timerB = wait;
    }
    home->homeX = ent->posX;
    home->homeY = ent->posY;
    *out = enemy_charge_handler;
}

/* Enemy charge state. While timerB counts down the enemy waits; when it runs out it faces the
 * active partner and charges at where the partner will be in 20 frames (or sways, with no
 * partner). Once the move ends, an enemy still inside its own 0x12 box waits rec[index + 0x58]
 * frames and collides, otherwise it returns home. */
void enemy_charge_handler(struct Room *owner, struct FieldObj *ent, void **out)
{
    u8 zero = 0;
    struct Home *home = (struct Home *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)ent->ai.rec;
    s16 box[8];
    u8 partnerIdx;
    struct FieldObj *partner;
    s32 facing;
    struct Facing3 *face;
    u32 cell;
    u16 speed;

    if (ent->ai.waitTimer != 0)
    {
        s32 left = ent->ai.waitTimer - 1;

        ent->ai.waitTimer = left;
        if ((left << 16) != 0)
        {
            return;
        }
        if (!find_active_entry(owner, &partnerIdx))
        {
            out[0] = enemy_sway_then_check;
            return;
        }
        partner = *(owner->entries + partnerIdx);
        ent->flags.bits.state = 1;
        facing = facing_towards(ent, partner);
        face = (struct Facing3 *)&ent->touch.bytes.b24;
        face->dir = facing;
        cell = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(face->dir, 2);
        obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
        speed = *(u16 *)(rec + home->index * 2 + 0x44);
        start_move_to(ent, partner->posX + partner->speedX * 20, partner->posY + partner->speedY * 20, speed,
                      zero);
        return;
    }
    if (!step_pos_xy_plain(ent))
    {
        obj_box_to_stack(box, ent, 0x12, 0);
        if (point_in_box(box, (struct FieldObj *)ent, 0x7FFF, 0))
        {
            ent->ai.waitTimer = rec[home->index + 0x58];
            out[0] = tick_store;
            out[3] = start_wander_b;
            out[1] = enemy_collide_then_idle;
        }
        else
        {
            out[0] = contact_states_enemy_return_home;
        }
    }
}

/* Enemy sway state (a charge with no partner): the sprite frame follows swayPhase, which advances
 * by swayStep each frame. When timerB runs out it sets mode 1 and turns its cell to its facing;
 * an enemy still inside its own 0x22 box then wanders and collides, otherwise it returns home. */
void enemy_sway_then_check(void *owner, struct FieldObj *ent, void **out)
{
    u8 **routines = &gMathRoutines;
    s16 box[8];

    ent->sprite->animSpeed =
        ((s32 (*)(s32, s32))(*routines + ((u32)iwram_div - (u32)iwram_sqrt)))(((s16)ent->axisACur), 0x100);
    ent->axisACur += ent->axisAStep;
    if (--ent->ai.waitTimer == 0)
    {
        s8 *mode = &ent->flags.bytes.b214;

        *mode = (*mode & -8) | 1; /* mode = 1 */
        /* facing (Facing3.dir at 0x24) / 2 */
        obj_set_cell_coord((struct FieldObj *)ent,
                           ((s32 (*)(s32, s32))(*routines + ((u32)iwram_div - (u32)iwram_sqrt)))(
                               (u32)(ent->touch.bytes.b24 << 29) >> 29, 2),
                           0);
        obj_box_to_stack(box, ent, 0x22, 0);
        if (point_in_box(box, (struct FieldObj *)ent, 0x7FFF, 0))
        {
            out[0] = start_wander_b;
            out[1] = enemy_collide_then_idle;
        }
        else
        {
            out[0] = contact_states_enemy_return_home;
        }
    }
}

/* Sends the enemy back to its home point after a charge or sway that left its box: like
 * enemy_start_return_home, but with sprite frame rec[index + 0x4C], speed rec u16[0x50 + index * 2]
 * and enemy_wait_after_step taking over when it arrives. */
void contact_states_enemy_return_home(void *owner, struct FieldObj *ent, void **out)
{
    struct Home *home = (struct Home *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)ent->ai.rec;
    s32 dx;
    s32 dy;
    s32 facing;
    s32 (*div)(s32, s32);
    u32 cell;
    u16 speed;
    u8 zero = 0;

    ent->flags.bits.state = 4;
    ent->sprite->animSpeed = rec[ent->ai.index + 0x4C];
    dx = ent->homeX - ent->posX;
    dy = ent->homeY - ent->posY;
    if ((dx | dy) != 0)
    {
        ent->heading = ((u32)angle_of_vector16(dx, dy) + 0x10) >> 8;
    }
    else
    {
        ent->heading = 0xFF;
    }
    div = (s32 (*)(s32, s32))(gMathRoutines + (iwram_div - iwram_sqrt));
    /* eight-way facing towards home, -1 when already there */
    dx = home->homeX - ent->posX;
    dy = home->homeY - ent->posY;
    if ((dx | dy) != 0)
    {
        facing = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        facing = -1;
    }
    cell = div(facing, 2);
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    speed = *(u16 *)(rec + home->index * 2 + 0x50);
    start_move_to(ent, home->homeX, home->homeY, speed, zero);
    *out = enemy_wait_after_step;
}

/* Runs when the enemy's walk home is done: loads the wait time from the record's table (index + 0x58) into
 * timerB and sets the next states to tick_store, enemy_collide_then_idle and start_wander_b. */
void enemy_wait_after_step(void *owner, struct FieldObj *ent, void **out)
{
    u8 *rec = (u8 *)ent->ai.rec;

    if (!step_pos_xy_plain(ent))
    {
        ent->ai.waitTimer = rec[ent->ai.index + 0x58];
        out[0] = tick_store;
        out[3] = start_wander_b;
        out[1] = enemy_collide_then_idle;
    }
}

/* First step of an enemy's motion: starts motion mode 2 with the record's value (unk24) and speed (unk26),
   advances its axes, clears flags1D6 bit0, and makes enemy_start_motion_if_free the next handler. */
void enemy_begin_motion(void *owner, struct FieldObj *ent, void **handlers)
{
    struct EnemyAiRecord *rec = (struct EnemyAiRecord *)ent->ai.rec;

    obj_set_motion_a_08046AA4((struct FieldObj *)ent, 2, 0, rec->unk24, rec->unk26);
    obj_advance_axes((struct FieldObj *)ent);
    ((struct Flags1D6 *)&ent->ai.flags.byte)->bit0 = 0;
    handlers[0] = enemy_start_motion_if_free;
}

/* Contact-state handler that sends an enemy back to idle: sets bit 4 of its flags33E, resets its record fields,
 * clears its timer, flags1D6 bit 4 and homeDz, then runs run_state_handler with enemy_collide_then_idle as the
 * handler. */
void contact_states_enemy_reset_idle(void *owner, struct FieldObj *ent, void **out)
{
    ((struct Flag33E *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->ai.timer = 0;
    ((struct Flags1D6 *)&ent->ai.flags.byte)->bit4 = 0;
    ent->homeZOffset = 0;
    ent->ai.state = run_state_handler;
    ent->ai.handler[0] = enemy_collide_then_idle;
}

/* Looks up the owner's active entry and tests its oriented box against ent's box (format 0x11,
   offset 0x1C). Returns 1 and stores the entry in *out when they touch (out may be NULL), else 0. */
u8 find_touching_partner(struct Room *owner, struct FieldObj *ent, struct FieldObj **out)
{
    u8 activeIdx;
    s16 box[8];
    struct FieldObj *partner;

    if (!find_active_entry(owner, &activeIdx))
    {
        return 0;
    }
    partner = *(owner->entries + activeIdx);
    load_box_oriented(box, ent, 0x11, 0x1C);
    if (!(u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, (struct FieldObj *)partner, box[4], box[5]))
    {
        return 0;
    }
    if (out)
    {
        *out = partner;
    }
    return 1;
}

/* Runs once the enemy's step has ended (step_pos_xy_plain returns 0): starts its wait timer from
 * the record's table at +0x4E, and sets the next handlers (out[0], out[1], out[3]) for the wait. */
void enemy_wait_after_step_b(void *owner, struct FieldObj *ent, void **out)
{
    u8 *rec = (u8 *)ent->ai.rec;

    if (!step_pos_xy_plain(ent))
    {
        ent->ai.waitTimer = rec[ent->ai.index + 0x4E];
        out[0] = tick_store;
        out[3] = start_wander_b;
        out[1] = enemy_collide_random_kick;
    }
}

/* Wait state for an enemy: while its sprite has bit 3 of flags12 set, counts down timerB (the frames
 * left to wait). When the count reaches zero, the enemy's next handler becomes enemy_start_partner_walk. */
void enemy_wait_sprite_timer(void *owner, struct FieldObj *ent, void **out)
{
    if (ent->sprite->flags.bits.animDone)
    {
        s32 framesLeft = ent->ai.waitTimer - 1;

        ent->ai.waitTimer = framesLeft;
        if ((framesLeft << 16) == 0)
        {
            out[0] = enemy_start_partner_walk;
        }
    }
}

/* Contact-state handler that sends an enemy to the random kick: sets bit 4 of its flags33E, resets its
 * record fields, then runs run_state_handler with enemy_collide_random_kick as the handler. Unlike
 * contact_states_enemy_reset_idle it leaves the timer and homeDz alone. */
void enemy_reset_state_b(void *owner, struct FieldObj *ent, void **out)
{
    ((struct Flag33E *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->ai.state = run_state_handler;
    ent->ai.handler[0] = enemy_collide_random_kick;
}

void enemy_z_step_done_wait(void *owner, struct FieldObj *ent, void **next)
{
    u8 *rec = (u8 *)ent->ai.rec;
    u8 done = step_pos_xyz(ent);

    /* A fall or hop step that has run out of steps: land at the current height,
       start the wait timer from the record, and queue the timer, wander-start
       and random-edge states. */
    if (!done)
    {
        ent->pivotZ = ent->posZ + ent->zOffset;
        ent->arcPos = done;
        ent->ai.waitTimer = rec[ent->ai.index + 0x44];
        next[0] = tick_store;
        next[3] = start_wander_b;
        next[1] = enemy_wander_random_edge;
    }
}

void enemy_move_home_3d(void *owner, struct FieldObj *ent, void **next)
{
    u8 *rec = (u8 *)ent->ai.rec;
    u16 speed;
    u8 relative;

    /* Walks an enemy back to its home spot in 3D: sets its sprite frame from the
       record, starts the move at the record's speed, then waits for it to finish. */
    ent->sprite->animSpeed = rec[ent->ai.index + 0x38];
    speed = *(u16 *)(rec + ent->ai.index * 2 + 0x3C);
    relative = 0;
    start_move_to_3d(ent, ent->homeX, ent->homeY, ent->homeZ + ent->homeZOffset, speed, relative);
    next[0] = enemy_z_step_done_wait;
}

void enemy_wander_random_edge(void *owner, struct FieldObj *ent, void **out)
{
    /* Starts a wander to a random edge of the box: picks a speed and a step count from the enemy's
       table at random, walks to the edge with them, then moves on to enemy_wait_then_wander. */
    u16 *table = ent->ai.params.wander.speed;
    s32 distIdx = rand_below(4, mt19937_next());
    u16 speed = table[distIdx];
    s32 stepsIdx = rand_below(2, mt19937_next());

    wander_to_edge(ent, table[stepsIdx + 0x18], speed);
    out[0] = enemy_wait_then_wander;
}

/* Starts an enemy wandering: marks it (flags33E bit 4), reloads its record fields, lands it at
   its current Z plus dz, takes the record's hop step and sends it to the wander-run state. */
void enemy_start_wander_setup(void *owner, struct FieldObj *ent, void **out)
{
    struct EnemyAiRecord *rec = (struct EnemyAiRecord *)ent->ai.rec;

    ((struct Flag33E *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->pivotZ = ent->posZ + ent->zOffset;
    ent->arcPos = 0;
    ent->arcStep = rec->unk23;
    ent->ai.timer = 0;
    ent->ai.state = enemy_state_wander_run;
    ent->ai.handler[0] = enemy_wander_random_edge;
}

/* Picks one of the record's four variants at random and loads its sprite frame and wait timer. */
void enemy_rand_setup(struct FieldObj *ent)
{
    struct Record **recField = &ent->ai.rec;
    u8 *recBytes = (u8 *)*recField;

    ent->ai.index = rand_below(4, mt19937_next());
    ent->sprite->animSpeed = recBytes[ent->ai.index + 0x1A];
    ent->ai.waitTimer = ((u8 *)*recField)[ent->ai.index + 0x16];
    ent->ai.handler[0] = enemy_timer_then_cell;
}

/* Returns 1 if target is inside any of ent's sensor boxes, else 0. The sensor table's box count is
   byte 0xB; box i is read with obj_box_to_stack (flags 0x22, index 8 * i + 0xC). */
u8 enemy_sensor_hit(struct FieldObj *ent, struct FieldObj *target)
{
    u8 *sensorBytes = (u8 *)ent->ai.sensor;
    u8 boxCount = sensorBytes[0xB];
    u8 i;
    s16 sensorBox[8];

    for (i = 0; i < boxCount; i++)
    {
        obj_box_to_stack(sensorBox, ent, 0x22, (((i << 19) + 0xC0000) >> 16));
        if (point_in_box(sensorBox, (struct FieldObj *)target, 0x7FFF, 0))
        {
            return 1;
        }
    }
    return 0;
}

/* Idle state for an enemy sibling: does nothing, and waits until the sibling's jump is run from
 * enemy_run_move. */
void enemy_sibling_noop_state(void)
{
}

/* Activates an enemy: resets its record fields, clears flags20D bit 2 and sets flags210 bit 4, zeroes
 * its timer, links its sprite, sets its mode to 1 and loads sprite record 3, then starts it in the run
 * state with enemy_run_move as its handler. */
void enemy_activate(void *owner, struct FieldObj *ent, void **out)
{
    reset_record_fields(ent);
    ent->flags.bits.unk20D_2 = 0;
    ent->flags.bits.savedSolidToBros = 1;
    ent->ai.timer = 0;
    obj_set_sprite_link((struct FieldObj *)ent, 1);
    ent->flags.bits.state = 1;
    obj_load_record(ent->sprite, 3, -1, NULL, 0);
    sprite_step_e6a0(ent->sprite);
    ent->ai.state = run_state_handler;
    ent->ai.handler[0] = enemy_run_move;
}

/* Puts the enemy back to its reset state: sets flags33E bit 4, clears its record fields and timer, then
 * runs run_state_handler as its state and enemy_kick_after_probe as its handler. */
void enemy_reset_timer(void *owner, struct FieldObj *ent, void **out)
{
    ((struct Flag33E *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->ai.timer = 0;
    ent->ai.state = run_state_handler;
    ent->ai.handler[0] = enemy_kick_after_probe;
}

/* One frame of a fall: gravity adds 0x100 to the vertical speed dz. Once the enemy's height reaches
 * its target height (tgtZ), it switches to enemy_hop_state_runner and sets the first handler slot to
 * enemy_hop_start_kick. */
void enemy_fall_step(void *owner, struct FieldObj *ent, void **out)
{
    ent->zOffset += 0x100;
    if (ent->posZ + ent->zOffset >= ent->moveDestZ)
    {
        ent->ai.state = enemy_hop_state_runner;
        out[0] = enemy_hop_start_kick;
    }
}

/* Landing: reloads the enemy's sprite record at its current animation (cell 2), steps the sprite once,
   clears the vertical speed, and makes enemy_partner_in_box_check the next handler. */
void enemy_land_reload_sprite(void *owner, struct FieldObj *ent, void **nextFn)
{
    obj_load_record(ent->sprite, ent->sprite->anim, 2, NULL, 0);
    sprite_step_e6a0(ent->sprite);
    ent->zOffset = 0;
    nextFn[0] = enemy_partner_in_box_check;
}

/* Once the enemy has finished stepping, it waits: when step_pos_xy_plain reports no move left, it sets
 * the wait timer from the record's byte at index + 0x6C and installs tick_store (the countdown), with
 * enemy_hop_start_kick and start_wander_b as the next states. */
void enemy_wait_after_step_c(void *owner, struct FieldObj *ent, void **handlers)
{
    u8 *record = (u8 *)ent->ai.rec;

    if (!step_pos_xy_plain(ent))
    {
        ent->ai.waitTimer = record[ent->ai.index + 0x6C];
        handlers[0] = tick_store;
        handlers[3] = start_wander_b;
        handlers[1] = enemy_hop_start_kick;
    }
}

/* Runs once the fall is over (step_pos_xyz returns 0): ent lands at posZ + dz. If ent is inside its own
 * 0x22 box it starts wandering, followed by the kick. Otherwise it heads home. */
void enemy_after_fall_check_box(void *owner, struct FieldObj *ent, void **handlers)
{
    s16 box[8];
    u8 moving = step_pos_xyz(ent);

    if (!moving)
    {
        ent->pivotZ = ent->posZ + ent->zOffset;
        ent->arcPos = 0;
        obj_box_to_stack(box, ent, 0x22, 0);
        if (point_in_box(box, (struct FieldObj *)ent, 0x7FFF, 0))
        {
            handlers[0] = start_wander_b;
            handlers[1] = enemy_hop_start_kick;
        }
        else
        {
            handlers[0] = enemy_hop_return_home;
        }
    }
}

/* One frame of a hop's fall: the height drops by the fall speed (dz) and the speed grows by the acceleration while
   the actor is still in the air. When the fall timer (behavior timerB) runs out, the motion bit (flags33E bit 3)
   is cleared and the next state, out[1], becomes the current one, out[0]. */
void enemy_hop_fall_then_next(void *owner, struct FieldObj *ent, void **out)
{
    struct Behavior *behavior = (struct Behavior *)((u8 *)ent + 0x58);

    if (ent->zOffset > 0)
    {
        ent->zOffset -= ent->moveStepZ;
        if (ent->zOffset <= 0)
        {
            ent->zOffset = 0;
        }
        else
        {
            ent->moveStepZ += ent->gravity;
        }
    }
    {
        s32 timer = behavior->timerB - 1;

        behavior->timerB = timer;
        if ((timer << 16) == 0)
        {
            ((struct Flag33E *)&ent->u.enemy.flags.bytes.b33E)->bit3 = 0;
            out[0] = out[1];
        }
    }
}

/* Runs each frame of an xyz move. When step_pos_xyz reports the move is over, the next state
 * becomes enemy_hop_land_on_partner. */
void enemy_xyz_step_done(void *unused, struct FieldObj *ent, void **next_state)
{
    if (!step_pos_xyz(ent))
    {
        *next_state = enemy_hop_land_on_partner;
    }
}

/* Finds the owner's active partner. Returns 1 if the partner's box overlaps ent's box (built
 * from the 0x11/0x1C box data), and stores the partner in *out when out is not NULL. */
u8 find_partner_in_box(struct Room *owner, struct FieldObj *ent, struct FieldObj **out)
{
    u8 slot;
    s16 box[8];
    struct FieldObj *partner;

    if (!find_active_entry(owner, &slot))
    {
        return 0;
    }
    partner = *(owner->entries + slot);
    if (out)
    {
        *out = partner;
    }
    load_box_oriented(box, ent, 0x11, 0x1C);
    if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, (struct FieldObj *)partner, box[4], box[5]))
    {
        return 1;
    }
    return 0;
}

/* Reads the actor's collision box (type 0x22). If its point (box[4], box[5]) is outside the box
 * and the actor can't step there, returns without changing *out; otherwise sets out[0] to random_collide. */
void enemy_box_point_then_collide(void *owner, struct FieldObj *ent, void **out)
{
    s16 box[8];

    obj_box_to_stack(box, ent, 0x22, 0);
    if (!point_in_box(box, (struct FieldObj *)ent, box[4], box[5]))
    {
        if (step_pos_xy_plain(ent))
        {
            return;
        }
    }
    out[0] = random_collide;
}

/* Dash towards the owner's target: remember the current position as home, then start a move
   that leads the target by its velocity (vx/vy, scaled by 16). Next state: the box check after the step. */
void enemy_dash_to_owner_target(struct Room *owner, struct FieldObj *ent, void **out)
{
    register struct FieldObj *self asm("r12") = ent;
    register void **nextState asm("r4") = out;
    u8 zero = 0;
    struct FieldObj *target;
    register struct FieldObj *pos asm("r3");
    u16 speed;

    if (owner == NULL)
        speed = 0;
    target = (struct FieldObj *)owner->subA;
    self->homeX = (pos = self, pos->posX);
    self->homeY = pos->posY;
    speed = *(u16 *)((u8 *)self->ai.rec + self->ai.index * 2 + 0x2A);
    start_move_to(self, target->posX + (target->speedX << 4), target->posY + (target->speedY << 4), speed,
                  zero);
    *nextState = enemy_after_step_box_check;
}

/* Once the sprite's flag 0x8 (bit 3 of flags12) is set, sets the actor's scale to 0x600, clears
 * its mode bit 0 and moves on to load_record_state_b. */
void enemy_wait_sprite_flag_then_load(void *owner, struct FieldObj *ent, void **out)
{
    if (ent->sprite->flags.bits.animDone)
    {
        ent->boxHeight = 0x600;
        ent->flags.bits.state = 0;
        out[0] = load_record_state_b;
    }
}

/* Collide callback that sends an enemy back to its run state: sets flags33E bit 4, reloads its record
 * fields, clears its timer, then makes run_state_handler the state and random_collide the handler. */
void enemy_reset_collide(void *owner, struct FieldObj *ent, void **out)
{
    ((struct Flag33E *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->ai.timer = 0;
    ent->ai.state = run_state_handler;
    ent->ai.handler[0] = random_collide;
}

/* Empty handler for entity mode 46: does nothing. */
void entity_mode_46_noop(void)
{
}

/* Gives an enemy its default behaviour: a 30-frame wait (timerB), tick_store as its per-frame handler,
   start_wander_b as its prep step, speed2 0x200, and start_wander as its callback. */
void enemy_set_default_handlers(void *owner, struct FieldObj *ent)
{
    ent->ai.waitTimer = 0x1E;
    ent->ai.handler[0] = tick_store;
    ent->ai.prep = start_wander_b;
    ent->moveSpeed = 0x200;
    ent->ai.nextHandler = start_wander;
}

/* When the enemy is not busy: the first call starts its motion (mode 2, speed rec->unk27) and sets
 * flags1D6 bit0. Once bit0 is set, the next call sets the wait timer (timerB = rec->unk38) and hands
 * the enemy over to enemy_collide_then_idle through nextState. */
void enemy_start_motion_if_free(void *owner, struct FieldObj *ent, void **nextState)
{
    struct EnemyAiRecord *rec = (struct EnemyAiRecord *)ent->ai.rec;

    if (!((struct Flags1D6 *)&ent->ai.flags.byte)->bit0)
    {
        if (!obj_flags_2b5_30_set((struct FieldObj *)ent))
        {
            obj_set_motion_a_08046AA4((struct FieldObj *)ent, 2, 0, 0x100, rec->unk27);
            obj_advance_axes((struct FieldObj *)ent);
            ((struct Flags1D6 *)&ent->ai.flags.byte)->bit0 = 1;
        }
    }
    else
    {
        if (!obj_flags_2b5_30_set((struct FieldObj *)ent))
        {
            ent->ai.waitTimer = rec->unk38;
            nextState[0] = enemy_collide_then_idle;
        }
    }
}

/* If the owner's active partner stands inside the enemy's sensor box, sets *out to
 * enemy_hop_face_partner so the enemy turns to face it. */
void enemy_partner_in_box_check(struct Room *owner, struct FieldObj *ent, void **out)
{
    u8 activeIdx;
    s16 box[8];
    struct FieldObj *partner;

    if (find_active_entry(owner, &activeIdx))
    {
        partner = *(owner->entries + activeIdx);
        obj_box_to_stack(box, ent, 0x22, 0xC);
        if (point_in_box(box, (struct FieldObj *)partner, 0x7FFF, 0))
        {
            out[0] = enemy_hop_face_partner;
        }
    }
}

/*
 * Picks the enemy's next handlers once its step has finished. handlers[0] ticks it and handlers[3]
 * waits for its frame. The box of the enemy's own record is checked against the enemy: inside, it
 * wanders or collides at random, outside, it aims and starts a move.
 */
void enemy_after_step_box_check(void *owner, struct FieldObj *ent, void **handlers)
{
    s16 box[8];

    if (!step_pos_xy_plain(ent))
    {
        obj_box_to_stack(box, ent, 0x22, 0);
        ent->ai.waitTimer = (s8)((u8 *)ent->ai.rec)[0x42];
        if (point_in_box(box, (struct FieldObj *)ent, 0x7FFF, 0))
        {
            handlers[0] = tick_store;
            handlers[3] = enemy_load_frame_wait;
            handlers[2] = start_wander_b;
            handlers[1] = random_collide;
        }
        else
        {
            handlers[0] = tick_store;
            handlers[3] = enemy_load_frame_wait;
            handlers[2] = aim_and_start_move;
        }
    }
}

/* Sets the enemy's frame from its record (byte at index + 0x32), sets its mode field0 and the sprite's
   flags12 field1 to 1, loads animation 5 on the sprite, and makes enemy_sprite_scale_check the next
   handler. */
void enemy_load_frame_wait(void *owner, struct FieldObj *ent, void **handlers)
{
    u8 *rec = (u8 *)ent->ai.rec;

    ent->sprite->animSpeed = rec[ent->ai.index + 0x32];
    ent->flags.bits.state = 1;
    ent->sprite->flags.bits.mode = 1;
    obj_load_record(ent->sprite, 5, 0, NULL, 0);
    sprite_step_e6a0(ent->sprite);
    handlers[0] = enemy_sprite_scale_check;
}

/* Handler that waits for the enemy's sprite to grow past scale point 0x18F (sprite unk2C). Then the
 * enemy takes scale 0x1200, loads animation 7, goes back to mode 0, and hands over to the handler
 * queued in slot 2 (handlers[0] = handlers[2]). */
void enemy_sprite_scale_check(void *owner, struct FieldObj *ent, void **handlers)
{
    if (ent->sprite->unk2C > 0x18F)
    {
        ent->boxHeight = 0x1200;
        obj_load_record(ent->sprite, 5, 7, NULL, 0);
        sprite_step_e6a0(ent->sprite);
        ent->flags.bits.state = 0;
        handlers[0] = handlers[2];
    }
}

/* AI state: runs the current handler, then checks whether the owner's active hero is inside the
 * enemy's detection box (rec->detectBox). If so, the enemy goes through enemy_enter_next_state on to
 * enemy_contact_state_handler. */
void enemy_contact_check_state(struct Room *owner, struct FieldObj *ent)
{
    EnemyFn *handler = &ent->ai.handler[0];
    u8 heroIdx;
    struct FieldObj *hero;
    struct EnemyAiRecord *rec;

    (*handler)(owner, ent, handler);
    if (!find_active_entry(owner, &heroIdx))
    {
        return;
    }
    hero = *(owner->entries + heroIdx);
    rec = (struct EnemyAiRecord *)ent->ai.rec;
    {
        s16 box[8];

        box[0] = rec->detectBox[0] << 4;
        box[2] = rec->detectBox[1] << 4;
        box[4] = rec->detectBox[2] << 4;
        box[1] = rec->detectBox[3] << 4;
        box[3] = rec->detectBox[4] << 4;
        box[5] = rec->detectBox[5] << 4;
        if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, (struct FieldObj *)hero, box[4], box[5]))
        {
            ent->ai.state = enemy_enter_next_state;
            ent->ai.nextState = enemy_contact_state_handler;
        }
    }
}

/* AI state: runs the current handler, and once it reports done (flags1D6 bit 0) checks whether the
 * owner's active hero touches the contact box in the enemy's record (bytes 0x36..0x3B, in 16ths).
 * Touching: runs enemy_run_handler_advance with link_to_owner_entry as handler, then goes on to
 * enemy_enter_contact_state; otherwise enters enemy_enter_contact_state on the next frame. */
void enemy_contact_state_handler(struct Room *owner, struct FieldObj *ent, void **out)
{
    u8 *ai = (u8 *)ent + 0x58;     /* ai + 0x140 is ent->state */
    EnemyFn *handler = &ent->ai.handler[0];
    u8 heroIdx;
    struct FieldObj *hero;

    (*handler)(owner, ent, handler);
    if (!(ent->ai.flags.byte & 1))
    {
        return;
    }
    if (find_active_entry(owner, &heroIdx))
    {
        hero = *(owner->entries + heroIdx);   /* owner->entries[heroIdx] */
        {
            s16 box[8];
            u8 *rec;
            u8 *contactBox;

            rec = (u8 *)ent->ai.rec;

            contactBox = rec + 0x36;
            box[0] = (s8)*contactBox << 4;
            box[2] = (s8)rec[0x37] << 4;
            box[4] = (s8)rec[0x38] << 4;
            box[1] = (s8)rec[0x39] << 4;
            box[3] = (s8)rec[0x3A] << 4;
            box[5] = (s8)rec[0x3B] << 4;
            if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, (struct FieldObj *)hero, box[4],
                                           box[5]))
            {
                ent->ai.state = enemy_run_handler_advance;
                ent->ai.nextState = enemy_enter_contact_state;
                *handler = link_to_owner_entry;
                ent->ai.handler[1] = link_to_owner_entry;
                return;
            }
        }
    }
    *(void **)(ai + 0x140) = enemy_enter_contact_state;
}

/* AI state: runs the enemy's current handler, then moves to its next state (stateNext) once the handler
 * is done: flags1D6 bit 0 set, or bits 2 and 3 both set. Otherwise the enemy stays in this state. */
void enemy_run_handler_advance(void *owner, struct FieldObj *ent)
{
    EnemyFn *slot = &ent->ai.handler[0];
    u8 flags;

    (*slot)(owner, ent, slot);
    flags = ent->ai.flags.byte;
    if (!(flags & 1))
    {
        u32 bit2 = ((u32)flags << 29) >> 31;

        if (((((u32)flags << 28) >> 31) & bit2) == 0)
        {
            return;
        }
    }
    ent->ai.state = ent->ai.nextState;
}

/* AI state the enemy enters after the contact check. Loads record fields 0x10, makes stateNext the
 * current state, gives the enemy the random-target handlers with mode field0 = 1, and places it at
 * cell 4 (direction 0). Then it runs the new state at once. */
void enemy_enter_next_state(void *owner, struct FieldObj *ent)
{
    load_record_fields(ent, 0x10);
    ent->ai.state = ent->ai.nextState;
    ent->ai.handler[0] = obj_random_target_b;
    ent->ai.handler[1] = obj_random_target_b;
    ent->flags.bits.state = 1;
    obj_set_cell_coord((struct FieldObj *)ent, 4, 0);
    ent->ai.state(owner, ent);
}

/* AI state entered when a contact check starts again (see enemy_contact_state_handler). Loads record
 * fields 0 and the hit-box words, sets mode field0 to 3, makes enemy_contact_check_state the current
 * state with setup_random_offset_state as its handler, then runs that state at once. */
void enemy_enter_contact_state(void *owner, struct FieldObj *ent)
{
    load_record_fields(ent, 0);
    load_hit_box_words(ent, 0);
    ent->flags.bits.state = 3;
    ent->ai.state = enemy_contact_check_state;
    ent->ai.handler[0] = setup_random_offset_state;
    ent->ai.handler[1] = setup_random_offset_state;
    enemy_contact_check_state(owner, ent);
}

/* Sets flags33E bit 4 and flags2B6 bit 6 on the enemy, then enters its contact state. */
void enemy_mark_and_enter_contact(void *owner, struct FieldObj *ent)
{
    ((struct Flag33E *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 1;
    ((struct Flag2B6 *)&ent->move.bytes.b2B6)->bit6 = 1;
    enemy_enter_contact_state(owner, ent);
}

/* AI state: if the owner's active hero stands inside the enemy's sensor box (sensor words 4..7,
 * in 16ths, plus 8), the enemy engages: it loads its scaled record fields, sets the 3-bit field
 * at bits 15..17 of word 0x20C to 1 and flags 0x20D bit 6 and 0x20E bit 2, nudges dz up by one,
 * marks the handler busy (flags1D6 bit 1 set, bit 0 cleared) and starts obj_state_run_advance
 * with enemy_end_countdown as handler, going on to enemy_setup_wait. */
void enemy_contact_engage(struct Room *owner, struct FieldObj *ent)
{
    u8 heroIdx;
    struct FieldObj *hero;
    void (*state)(void *, struct FieldObj *);

    if (!find_active_entry(owner, &heroIdx))
    {
        return;
    }
    hero = *(owner->entries + heroIdx);
    {
        s16 box[8];
        s16 *sensor = ent->ai.sensor;
        s32 edge;

        box[0] = ((edge = sensor[4]) << 4) + 8;
        box[3] = ((edge = sensor[5]) << 4) + 8;
        box[1] = ((edge = sensor[6]) << 4) + 8;
        box[2] = ((edge = sensor[7]) << 4) + 8;
        if (!point_in_box(box, (struct FieldObj *)hero, 0x7FFF, 0))
        {
            return;
        }
    }
    load_record_fields_scaled(ent, 0);
    *(u32 *)((u8 *)ent + 0x20C) = (*(u32 *)((u8 *)ent + 0x20C) & 0xFFFC7FFF) | 0x8000;
    {
        ent->flags.bits.unk20D_6 = 1;
    }
    ent->zOffset += 1;
    {
        ent->flags.bits.unk20E_2 = 1;
    }
    ((struct Flags1D6 *)&ent->ai.flags.byte)->bit1 = 1;
    ((struct Flags1D6 *)&ent->ai.flags.byte)->bit0 = 0;
    ent->ai.state = state = obj_state_run_advance;
    ent->ai.nextState = enemy_setup_wait;
    ent->ai.handler[0] = enemy_end_countdown;
    ent->ai.handler[1] = enemy_end_countdown;
    state(owner, ent);
}

struct RecBox
{
    u8 filler0[0x18];
    s8 unk18;
    s8 unk19;
    s8 unk1A;
    s8 unk1B;
    s8 unk1C;
    s8 unk1D;
};

/* Once the sprite's current animation has finished (flags12 bit 3): picks one of four moves at
 * random, its kind from the u16 table at Enemy+0x108 (into unk239 and sprite->unk20) and its
 * speed from the table at Enemy+0x100 (into unk23E), sets the moving flags and starts moving to
 * the sensor's point (unk18/1A/1C, in 16 px tiles; unk1B8-1BC get it in pixels).
 * enemy_check_flags then runs the move. */
void enemy_start_random_move(struct Room *owner, struct FieldObj *ent, u32 *state_out)
{
    struct Sprite **spritep = &ent->sprite;

    if ((*spritep)->flags.bits.animDone)
    {
        u8 *speeds = (u8 *)ent + 0x100;
        struct SensorBox *sensor = (struct SensorBox *)ent->ai.sensor;
        struct Sprite *sprite;
        u32 move;
        u32 offset;
        u8 *kinds;
        u16 kind;

        ent->flags.bits.state = 3;
        move = rand_below(4, mt19937_next());
        sprite = *spritep;
        offset = (u16)move << 1;
        kinds = (u8 *)ent + 0x108;
        kind = *(u16 *)(kinds + offset);
        ent->animSpeed = kind;
        sprite->animSpeed = kind;
        ent->moveSpeed = *(u16 *)(speeds + offset);
        ((struct Flags8 *)&ent->flags.bytes.b20C)->bit5 = 1;
        ((struct Flags8 *)&ent->flags.bytes.b20C)->bit7 = 1;
        ((struct Flags8 *)&ent->flags.bytes.b20C)->bit6 = 1;
        ent->flags.bits.savedSolidToBros = 1;
        {
            s32 tileX = sensor->unk18;
            ent->ai.vecX = tileX << 4;
        }
        {
            s32 tileY = sensor->unk1A;
            ent->ai.vecY = tileY << 4;
        }
        {
            s32 tileZ = sensor->unk1C;
            ent->ai.floorHeight = tileZ << 4;
        }
        obj_start_move_quarter(ent, 1, ent->ai.vecX << 8, ent->ai.vecY << 8);
        obj_move_interp(ent);
        *state_out = (u32)enemy_check_flags;
    }
}

/*
 * Wait state (enemy_setup_wait): runs the movement handler and counts unk1D4 down. Once it is 0,
 * if the active party member stands inside the enemy's zone (sensor) and overlaps its hit box
 * (rec[0x18..0x1D]), the enemy spots it: enemy_enter_queued_state, then enemy_chase_owner_step.
 */
void enemy_wait_spot_owner(struct Room *owner, struct FieldObj *ent)
{
    u8 *handlerSlot = (u8 *)ent + 0x1A0;
    void (*handler)(struct Room *, struct FieldObj *, u8 *) =
        *(void (**)(struct Room *, struct FieldObj *, u8 *))handlerSlot;
    u8 activeIdx;

    handler(owner, ent, handlerSlot);
    if (ent->ai.timer == 0)
    {
        if (find_active_entry(owner, &activeIdx) != 0)
        {
            struct SensorBox *zone = (struct SensorBox *)ent->ai.sensor;
            void *target = *(owner->entries + activeIdx);
            s16 box[8];
            s32 tile;

            /* zone tiles to tile centres in pixels: left, right, bottom, top */
            box[0] = ((tile = zone->unk10) << 4) + 8;
            box[3] = ((tile = zone->unk12) << 4) + 8;
            box[1] = ((tile = zone->unk14) << 4) + 8;
            box[2] = ((tile = zone->unk16) << 4) + 8;
            if (point_in_box(box, target, 0x7FFF, 0) != 0)
            {
                struct RecBox *rec = (struct RecBox *)ent->ai.rec;

                /* hit box bytes: x0, y0, z above, x1, y1, z below */
                box[0] = rec->unk18 << 4;
                box[2] = rec->unk19 << 4;
                box[4] = rec->unk1A << 4;
                box[1] = rec->unk1B << 4;
                box[3] = rec->unk1C << 4;
                box[5] = rec->unk1D << 4;
                if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, target, box[4], box[5]) != 0)
                {
                    ent->ai.state = enemy_enter_queued_state;
                    ent->ai.nextState = enemy_chase_owner_step;
                }
            }
        }
    }
    else
    {
        ent->ai.timer--;
    }
}

// Chase step, set by enemy_wait_spot_owner once the enemy has spotted a bro: turns the
// enemy toward the active bro (one of 8 directions), runs its movement handler (0x1A0),
// and when bit 0 of 0x1D6 is set checks the bro again. Inside the sensor area and the
// record's attack box (rec + 0x34) it engages (enemy_engage); otherwise it gives up and
// goes back to waiting (enemy_setup_wait). Offsets below are from ai = ent + 0x58.
void enemy_chase_owner_step(struct Room *owner, struct FieldObj *ent)
{
    u8 *ai = (u8 *)ent + 0x58;
    u8 leadIdx;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 dir;
    void (*moveFn)(struct Room *, struct FieldObj *, u8 *);
    u8 *moveSlot;

    if (find_active_entry(owner, &leadIdx) == 0)
    {
        leadIdx = ((struct OwnerFlags *)&owner->flags208)->bit2;
    }
    bro = *(owner->entries + leadIdx);
    dx = bro->posX - ent->posX;
    dy = bro->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        /* round the angle to the nearest of 8 directions */
        dir = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        dir = 0xFFFF;
    }
    if (dir != (((u32)ent->touch.bytes.b24 << 29) >> 29))
    {
        obj_set_stage((struct FieldObj *)ent, dir);
    }
    moveSlot = ai + 0x148;
    moveFn = *(void (**)(struct Room *, struct FieldObj *, u8 *))moveSlot;
    moveFn(owner, ent, moveSlot);
    if ((ai[0x17E] & 1) != 0)
    {
        struct SensorBox *sensor = *(struct SensorBox **)(ai + 0x15C);
        s16 box[8];
        s32 sv;

        bro = *(owner->entries + leadIdx);
        box[0] = ((sv = sensor->unk10) << 4) + 8;
        box[3] = ((sv = sensor->unk12) << 4) + 8;
        box[1] = ((sv = sensor->unk14) << 4) + 8;
        box[2] = ((sv = sensor->unk16) << 4) + 8;
        if (point_in_box(box, bro, 0x7FFF, 0) != 0)
        {
            s8 *rec = *(s8 **)(ai + 0x158);
            s8 *attackBox = rec + 0x34;

            ent->flags.bits.state = 3;
            box[0] = *attackBox << 4;
            attackBox++;
            box[2] = *attackBox << 4;
            attackBox++;
            box[4] = *attackBox << 4;
            attackBox++;
            box[1] = *attackBox << 4;
            attackBox++;
            box[3] = *attackBox << 4;
            attackBox++;
            box[5] = *attackBox << 4;
            if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, bro, box[4], box[5]) != 0)
            {
                *(void **)(ai + 0x140) = obj_state_run_advance;
                *(void **)(ai + 0x144) = enemy_setup_wait;
                *(void **)moveSlot = enemy_engage;
                return;
            }
        }
        *(void **)(ai + 0x140) = enemy_setup_wait;
    }
}

/* Puts the enemy to rest: marks it (unk33E bit 4, unk33D bit 3), clears its record fields and its
 * timer, resets its body's state bits (unk20D bit 2 off, bit 3 on, bits 5-6 off; mode unk214 = 0;
 * unk210 bit 3 off; the 3-bit field at bits 15-17 of the word at +0x20C = 1; unk20F bit 2 on),
 * unlinks the body's sprite and deactivates it. The AI then runs run_state_handler with
 * enemy_start_move as its movement handler. */
void enemy_go_dormant(struct Room *owner, struct FieldObj *ent)
{
    struct FieldObj *body = ent->u.enemy.body;

    {
        u8 *flags = &ent->u.enemy.flags.bytes.b33E;
        *flags = *flags | 0x10;
    }

    reset_record_fields(ent);
    ent->ai.timer = 0;
    {
        int bits = ent->u.enemy.flags.bytes.b33D;
        bits = bits | 0x08;
        ent->u.enemy.flags.bytes.b33D = bits;
    }
    body->flags.bits.unk20D_2 = 0;
    body->flags.bits.state = 0;
    body->flags.bits.unk210_3 = 0;
    {
        int bits = body->flags.bytes.b20D;
        bits = bits | 0x08;
        bits = bits & ~0x20;
        bits = bits & ~0x40;
        body->flags.bytes.b20D = bits;
    }
    *(u32 *)((u8 *)body + 0x20C) = (*(u32 *)((u8 *)body + 0x20C) & ~(7 << 15)) | (1 << 15);
    {
        u8 *flags = &body->flags.bytes.b20F;
        *flags = *flags | 0x04;
    }
    obj_set_sprite_link((struct FieldObj *)body, 0);
    obj_set_active((struct FieldObj *)body, 0);
    ent->ai.state = run_state_handler;
    ent->ai.handler[0] = enemy_start_move;
}

/* Picks a random direction for an idle enemy: checks for a collision with the partner,
   turns the enemy to face where it goes, puts it on the matching grid cell and switches
   it to enemy_walk. */
void enemy_start_move(struct Room *owner, struct FieldObj *ent, u32 *state_out)
{
    u8 *ai = (u8 *)ent + 0x58;
    u8 *table = (u8 *)ent + 0x100;
    u8 side;
    u8 partnerIdx;
    struct FieldObj *partner;
    u32 speed;
    s32 facing;
    u32 cell;

    side = rand_below(4, mt19937_next());
    if (find_active_entry(owner, &partnerIdx) != 0)
        partner = *(owner->entries + partnerIdx);
    else
        partner = *(owner->entries + ((struct OwnerFlags *)&owner->flags208)->bit1);
    speed = ((u16 *)table)[rand_below(2, mt19937_next()) + 0x18];
    collide_react((u32)owner, ent, (struct FieldObj *)partner, speed, ((u16 *)table)[side], (s8)table[0x40],
                  (s8)table[0x41], 0x22, 0);
    if ((ent->speedX | ent->speedY) != 0)
    {
        facing = ((angle_of_vector16(ent->speedX, ent->speedY) + 0x1000) >> 13) & 7;
    }
    else
    {
        facing = -1;
    }
    ((struct Mode3 *)&ent->touch.bytes.b24)->mode = facing;
    ent->flags.bits.state = 3;
    ent->sprite->flags.bits.mode = 0;
    ent->sprite->animSpeed = ((u16 *)table)[side + 4];
    cell = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2);
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    *(u16 *)(ai + 0x178) = side;
    *state_out = (u32)enemy_walk;
}

/* Walk state (set by enemy_start_move). Every unk1D4 frames (reloaded from rec + 0x1A) it looks for the
 * active bro in its sight box (rec + 0x1C): a bro in sight ends the walk, and the enemy waits
 * rec[0x26 + attack] frames with animation rec[0x22 + attack] (enemy_wait_timer, attack = unk1D0).
 * When the walk's steps run out it pauses for one of its 4 wait times (ent + 0x128) and walks again. */
void enemy_walk(struct Room *owner, struct FieldObj *ent, u32 *state_out)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct RecBox *rec = (struct RecBox *)ent->ai.rec;

    if (ent->ai.timer == 0)
    {
        s16 sightBox[8];
        u8 broIdx;
        u16 interval;

        if (find_active_entry(owner, &broIdx) != 0)
        {
            struct FieldObj *bro = *(owner->entries + broIdx);

            load_box_oriented(sightBox, ent, 0x11, 0x1C);
            if ((u8)boxes_overlap_oriented(sightBox, (struct FieldObj *)ent, bro, sightBox[4], sightBox[5]) !=
                0)
            {
                ent->ai.waitTimer = *(u8 *)(ent->ai.index + (u32)rec + 0x26);
                ent->sprite->animSpeed = *(u8 *)(ent->ai.index + (u32)rec + 0x22);
                ent->flags.bits.state = 1;
                *state_out = (u32)enemy_wait_timer;
                return;
            }
        }
        interval = *(u16 *)((u8 *)rec + 0x1A);
        *(u16 *)(ai + 0x17C) = interval; /* unk1D4 */
    }
    else
    {
        ent->ai.timer--;
    }
    if (step_pos_xy(ent) == 0)
    {
        u32 pick = rand_below(4, mt19937_next());
        u32 off = pick << 1;
        u8 *waitTimes = ai + 0xD0; /* ent + 0x128 */
        u16 wait = *(u16 *)(waitTimes + off);

        *(u16 *)(ai + 0x17A) = wait; /* unk1D2 */
        *state_out = (u32)tick_store;
        state_out[3] = (u32)enemy_start_move;
    }
}

/*
 * Enemy state after enemy_walk found a bro in front of it: counts the wait timer unk1D2 down while
 * turning to face the active bro (4 facings, cell = direction / 2). When it runs out the enemy picks
 * a random attack (unk1D0, 0-3) and goes to enemy_approach_bro. With no active bro left it waits a
 * random one of its 4 wait times (u16s at ent + 0x128) in tick_store, then walks on (enemy_start_move).
 */
void enemy_wait_timer(struct Room *owner, struct FieldObj *ent, u32 *state_out)
{
    u8 *params = (u8 *)ent + 0x100;
    u8 broIdx;
    u8 found;
    register struct Room *own asm("r6");

    found = find_active_entry(owner, &broIdx);
    own = owner;
    if (found == 0)
    {
        ent->ai.waitTimer = ((u16 *)params)[rand_below(4, mt19937_next()) + 20];
        *state_out = (u32)tick_store;
        state_out[3] = (u32)enemy_start_move;
    }
    else if (--ent->ai.waitTimer == 0)
    {
        ent->ai.index = rand_below(4, mt19937_next());
        *state_out = (u32)enemy_approach_bro;
    }
    else
    {
        struct FieldObj *bro = *(struct FieldObj **)((u8 *)own + broIdx * 4 + 0x28);
        u8 *facing = &broIdx;
        s32 (*div)(s32, s32) = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
        s32 dx = bro->posX - ent->posX;
        s32 dy = bro->posY - ent->posY;
        s32 dir;

        if ((dx | dy) != 0)
        {
            /* round the angle to the nearest of 8 directions */
            dir = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
        }
        else
        {
            dir = -1;
        }
        /* broIdx's slot is reused for the new facing */
        *facing = div(dir, 2);
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2) != broIdx)
        {
            obj_set_cell_coord((struct FieldObj *)ent, broIdx, ent->sprite->frame);
        }
    }
}

static inline void load_ai_rec(struct FieldObj *ent, u8 **ai, u8 **hit)
{
    *ai = (u8 *)ent + 0x58;
    *hit = (u8 *)ent->ai.rec;
}

void enemy_approach_bro(struct Room *owner, struct FieldObj *ent, u32 *state_out)
{
    u8 *ai;
    u8 *hit;
    struct FieldObj *body;
    u8 idx;
    u8 active;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 ax;
    s32 ay;
    load_ai_rec(ent, &ai, &hit);
    body = ent->u.enemy.body;
    ent->flags.bits.unk20D_2 = 0;
    obj_set_or_add_pos((struct FieldObj *)body, ent->posX, ent->posY, (ent->posZ + ent->zOffset) + 0x1800, 1,
                       0);
    if (probe_body_hit((struct FieldObj *)owner, body, body->posX, body->posY, body->posZ + body->zOffset, 1,
                       NULL) != 0)
    {
        enemy_start_move(owner, ent, state_out);
        return;
    }
    if (find_active_entry(owner, &idx) != 0)
    {
        active = idx;
    }
    else
    {
        do
        {
            active = ((struct OwnerFlags *)&owner->flags208)->bit1;
        } while (0);
    }
    bro = *((struct FieldObj **)((((u8 *)owner) + (active * 4)) + 0x28));
    dx = bro->posX - ent->posX;
    dy = bro->posY - ent->posY;
    ent->gravity = *((u16 *)((hit + ((*((u16 *)(ai + 0x178))) << 1)) + 0x36));
    ax = dx;
    if (ax < 0)
    {
        ax = -ax;
    }
    ay = dy;
    if (ay < 0)
    {
        ay = -ay;
    }
    if (ax > ay)
    {
        ent->sprite->anim = (0, 4);
        ent->sprite->mirror.bits.flip = dx >> 31;
    }
    else
    {
        ent->sprite->anim = (dy >= 0) ? 5 : 3;
        ent->sprite->mirror.bits.flip = 0;
    }
    obj_refresh_sub_attr((struct FieldObj *)ent);
    ent->flags.bits.state = 1;
    ent->sprite->flags.bits.mode = 1;
    ent->sprite->animSpeed = *((hit + (*((u16 *)(ai + 0x178)))) + 0x2A);
    *state_out = (u32)enemy_ready_check;
}

/* One step of a chasing enemy: it aims for the point mirrored through the active partner (so it
   closes in on the partner from the far side), picks the sprite animation from the larger axis
   of the distance (side or up/down), copies the facing to its body and hands over to
   enemy_move_body. */
void enemy_chase_step(struct Room *owner, struct FieldObj *ent, u32 *state_out)
{
    u8 zero = 0;
    u8 idx;
    u8 active;
    u8 *aiState = (u8 *)ent + 0x58;
    u8 *rec = (u8 *)ent->ai.rec;
    struct FieldObj *body = ent->u.enemy.body;
    struct FieldObj *target;
    u8 *ctx;
    u8 *anchor;
    s32 mirrorX;
    s32 mirrorY;
    s32 zTarget;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    u16 speed;

    if (find_active_entry(owner, &idx) != 0)
    {
        active = idx;
    }
    else
    {
        active = ((struct OwnerFlags *)&owner->flags208)->bit1;
    }
    target = *(owner->entries + active);
    mirrorX = target->posX + (target->posX - ent->posX);
    mirrorY = target->posY + (target->posY - ent->posY);
    ctx = *(u8 **)((u8 *)owner + 0x200);
    if (*(s16 *)(ctx + 4) == 0x55)
    {
        anchor = *(u8 **)((u8 *)owner + 0x204);
        zTarget = *(s32 *)(anchor + 0x14) + *(s32 *)(anchor + 0x18) + 0x3600;
    }
    else
    {
        zTarget = *(s32 *)(ctx + 0x14) + 0x1800;
    }
    speed = *(u16 *)(rec + (*(u16 *)(aiState + 0x178) << 1) + 0x2E);
    dx = mirrorX - ent->posX;
    dy = mirrorY - ent->posY;
    start_move_to_3d(body, mirrorX, mirrorY, zTarget, speed, zero);
    absDx = dx;
    if (absDx < 0)
    {
        absDx = -absDx;
    }
    absDy = dy;
    if (absDy < 0)
    {
        absDy = -absDy;
    }
    if (absDx > absDy)
    {
        ent->sprite->anim = 4;
        ent->sprite->mirror.bits.flip = dx >> 31;
    }
    else
    {
        struct Sprite *s = ent->sprite;
        s32 anim = 3;

        if (dy >= 0)
        {
            anim = 5;
        }
        s->anim = anim;
        ent->sprite->mirror.bits.flip = 0;
    }
    obj_load_record(ent->sprite, ent->sprite->anim, 1, NULL, 0);
    ent->flags.bits.state = 0;
    body->sprite->anim = ent->sprite->anim + 3;
    body->sprite->mirror.bits.flip = ent->sprite->mirror.bits.flip;
    obj_refresh_sub_attr((struct FieldObj *)body);
    obj_set_active((struct FieldObj *)body, 1);
    obj_set_sprite_link((struct FieldObj *)body, 1);
    *state_out = (u32)enemy_move_body;
}

void enemy_move_body(struct Room *owner, struct FieldObj *ent, u32 *state_out)
{
    u8 *ai = (u8 *)ent + 0x58;
    u8 *rec = (u8 *)ent->ai.rec;
    struct FieldObj *body = ent->u.enemy.body;
    u8 hit;
    u8 i;

    if (ent->sprite->flags.bits.animDone)
    {
        ent->flags.bits.state = 0;
    }
    body->posX += body->speedX;
    body->posY += body->speedY;
    body->zOffset += body->moveStepZ;
    body->moveStepZ -= ent->gravity;
    hit = 0;
    if (owner->listB2Count != 0)
    {
        for (i = owner->listB2Start; i < owner->listB2Start + owner->listB2Count; i++)
        {
            struct FieldObj *other = *(owner->entries + i);

            if ((other->flags.bytes.b20C & 1) != 0)
            {
                if (body->posX + (body->boxWidth >> 1) >= other->posX - (other->boxWidth >> 1) &&
                    body->posX - (body->boxWidth >> 1) <= other->posX + (other->boxWidth >> 1) &&
                    body->posY >= other->posY - other->boxDepth && body->posY - body->boxDepth <= other->posY)
                {
                    s32 bz = body->posZ + body->zOffset;

                    if (bz + body->boxHeight >= other->posZ + other->zOffset &&
                        bz <= other->posZ + other->zOffset + other->boxHeight)
                    {
                        hit = 1;
                        break;
                    }
                }
            }
        }
    }
    {
        if ((*(u32 *)&body->flags.bytes.b20C & 0x02000001) == 0 ||
            (*(u32 *)((u8 *)body + 0x24) & 0x1F800) != 0 || (body->flags.bytes.b216 & 0x20) != 0 ||
            (body->touch.bytes.b25 & 2) != 0 || (body->prev.touch.bytes.b24 & 0x78) != 0 || hit != 0)
        {
            u8 wait;

            ent->flags.bits.unk20D_2 = 1;
            obj_set_sprite_link((struct FieldObj *)body, 0);
            obj_set_active((struct FieldObj *)body, 0);
            wait = *(u8 *)(*(u16 *)(ai + 0x178) + (u32)rec + 0x3E);
            *(u16 *)(ai + 0x17A) = wait;
            *state_out = (u32)tick_store;
            state_out[3] = (u32)start_wander_b;
            state_out[1] = (u32)enemy_start_move;
        }
    }
}

/* Idle enemies in sprite mode 0 start chasing once the sprite's counter (unk2A) has reached its
 * limit (unk20). Otherwise the state stays as it is. */
void enemy_ready_check(struct Room *owner, struct FieldObj *ent, u32 *state_out)
{
    if (ent->sprite->frame == 0)
    {
        if (ent->sprite->unk2A <= ent->sprite->animSpeed)
        {
            *state_out = (u32)enemy_chase_step;
        }
    }
}

/* Engages the enemy with the party member that is in play (the active one, else the leader from
   flags208 bit 2): starts a quarter-length move to that member's position, then hands over to
   move_step_handler. */
void enemy_engage(struct Room *owner, struct FieldObj *ent, u32 *state_out)
{
    u8 partyIdx;

    if (find_active_entry(owner, &partyIdx) == 0)
    {
        partyIdx = ((struct OwnerFlags *)&owner->flags208)->bit2;
    }
    {
        struct FieldObj *partner = *(owner->entries + partyIdx);
        obj_start_move_quarter(ent, 0, partner->posX, partner->posY);
    }
    obj_move_interp(ent);
    ((struct Flags8 *)&ent->ai.flags.byte)->bit1 = 1;
    ((struct Flags8 *)&ent->ai.flags.byte)->bit0 = 0;
    *state_out = (u32)move_step_handler;
}

/* Spotted the owner: load all five record blocks of the enemy (record 0xF), switch to the queued
 * state (unk19C), let both movement slots pick random targets, set the mode to 1 and run the new state
 * on this frame. */
void enemy_enter_queued_state(struct Room *owner, struct FieldObj *ent)
{
    void (*nextState)(struct Room *, struct FieldObj *);

    load_record_fields(ent, 0xF);
    ent->ai.state = ent->ai.nextState;
    ent->ai.handler[0] = obj_random_target_b;
    ent->ai.handler[1] = obj_random_target_b;
    ent->flags.bits.state = 1;
    nextState = ent->ai.state;
    nextState(owner, ent);
}

// Setup for an enemy that waits next to its owner: loads its record fields and hit box words,
// sets the wait timer from table entry 0xB, points unk198 and both unk1A0 entries at their
// handlers, and runs enemy_wait_spot_owner once to start the wait.
void enemy_setup_wait(struct Room *owner, struct FieldObj *ent)
{
    void (*wait)(struct Room *, struct FieldObj *);

    load_record_fields(ent, 0);
    load_hit_box_words(ent, 0);
    set_timer_from_table(ent, 0xB);
    ent->ai.state = enemy_wait_spot_owner;
    ent->ai.handler[0] = setup_random_offset_state;
    ent->ai.handler[1] = setup_random_offset_state;
    wait = enemy_wait_spot_owner;
    wait(owner, ent);
}

/* Runs once a move step is taken: while the enemy is still moving it keeps interpolating its position.
 * When the move is over it sets the "lined up" flag (unk1D6 bit 0), clears "moving" (bit 1), and sets the
 * stopped bits in unk20D and unk210. */
void enemy_check_flags(struct Room *owner, struct FieldObj *enemy)
{
    if (advance_move_step(owner, enemy) == 1)
    {
        obj_move_interp(enemy);
    }
    else
    {
        ((struct Flags8 *)&enemy->ai.flags.byte)->bit0 = 1;
        ((struct Flags8 *)&enemy->ai.flags.byte)->bit1 = 0;
        enemy->flags.bits.stoppedByTiles = 1;
        enemy->flags.bits.unk210_3 = 1;
        enemy->flags.bits.usesUpperFloor = 1;
    }
}

/* Ends an enemy's countdown (unk18) once it runs out: the enemy's flag bit2 at unk20E is cleared,
 * its cell coordinate is set to 6, its mode becomes 0x10, its unk214 mode is set to 1, and the state
 * becomes enemy_start_random_move. */
void enemy_end_countdown(struct Room *owner, struct FieldObj *ent, u32 *state)
{
    if (ent->zOffset <= 0)
    {
        ent->zOffset = 0;
        ent->flags.bits.unk20E_2 = 0;
        obj_set_cell_coord((struct FieldObj *)ent, 6, 0);
        flags_obj_set_mode((struct FieldObj *)ent, 0x10);
        ent->flags.bits.state = 1;
        *state = (u32)enemy_start_random_move;
    }
}

/* Gives up tracking the hero: flags the enemy (unk33E bit 4), sets its cell frame to 5,
 * clears its mode and the two bits that keep it tracking, then runs the hero contact check again. */
void enemy_stop_tracking(struct Room *owner, struct FieldObj *ent)
{
    {
        u8 *flags = &ent->u.enemy.flags.bytes.b33E;
        *flags = *flags | 0x10;
    }
    obj_set_cell_coord((struct FieldObj *)ent, 5, 0);
    ent->flags.bits.state = 0;
    ent->flags.bits.unk210_3 = 0;
    ent->flags.bits.usesUpperFloor = 0;
    ((struct Flags8 *)&ent->move.bytes.b2B6)->bit6 = 1;
    enemy_contact_engage(owner, ent);
}

/* Wait state set by enemy_setup_wait_b: runs the enemy's movement handler (ai + 0x148, i.e. unk1A0)
 * and its body's, if it has one, and counts unk1D4 down. Once it is 0, an active bro that overlaps
 * the enemy's hit box (rec bytes 0x18..0x1D) sends it to enemy_setup_idle, which goes on to
 * enemy_idle_runner. */
void enemy_wait_b_runner(struct Room *owner, struct FieldObj *ent)
{
    u8 *ai = (u8 *)ent + 0x58;
    u8 *bodyAi = (u8 *)ent->u.enemy.body + 0x58;
    void (*handler)(struct Room *, struct FieldObj *, u8 *);
    u8 *handlerSlot;
    s32 timer;

    handlerSlot = ai + 0x148;
    handler = *(void (**)(struct Room *, struct FieldObj *, u8 *))handlerSlot;
    handler(owner, ent, handlerSlot);
    handlerSlot = bodyAi + 0x148;
    handler = *(void (**)(struct Room *, struct FieldObj *, u8 *))handlerSlot;
    if (handler != NULL)
    {
        handler(owner, ent, handlerSlot);
    }
    timer = ent->ai.timer;
    if (timer == 0)
    {
        u8 activeIdx[4];
        s16 box[8];

        if (find_active_entry(owner, activeIdx) != 0)
        {
            struct RecBox *rec = (struct RecBox *)ent->ai.rec;
            void *bro = *(owner->entries + activeIdx[0]);

            /* hit box bytes: x0, y0, z above, x1, y1, z below */
            box[0] = rec->unk18 << 4;
            box[2] = rec->unk19 << 4;
            box[4] = rec->unk1A << 4;
            box[1] = rec->unk1B << 4;
            box[3] = rec->unk1C << 4;
            box[5] = rec->unk1D << 4;
            if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, bro, box[4], box[5]) != 0)
            {
                ent->ai.state = enemy_setup_idle;
                ent->ai.nextState = enemy_idle_runner;
            }
        }
    }
    else
    {
        ent->ai.timer = timer - 1;
    }
}

/* AI state of an idle enemy: turns it to face the active bro (one of 8 directions), runs its own
 * per-frame handler (ai + 0x148) and its body's. Once flag bit 0 (ai + 0x17E) is set, it goes on
 * to enemy_idle_update if the bro is inside its sight box (the record's 6 bytes at 0x34, in 16ths
 * of a pixel), otherwise it waits (mode 3, enemy_setup_wait_b). */
void enemy_idle_runner(struct Room *owner, struct FieldObj *ent)
{
    u8 broIndex;
    u8 *ai = (u8 *)ent + 0x58;
    u8 *bodyAi = (u8 *)ent->u.enemy.body + 0x58;
    struct FieldObj *bro;
    s32 dx;
    s32 dy;
    s32 dir;
    void (*handler)(struct Room *, struct FieldObj *, u8 *);
    u8 *handlerSlot;
    u8 *bodySlot;

    if (find_active_entry(owner, &broIndex) == 0)
    {
        broIndex = ((struct OwnerFlags *)&owner->flags208)->bit2;
    }
    bro = *(owner->entries + broIndex);
    dx = bro->posX - ent->posX;
    dy = bro->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        /* round the 16-bit angle to the nearest eighth of a turn */
        dir = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        dir = 0xFFFF;
    }
    if (dir != (((u32)ent->touch.bytes.b24 << 29) >> 29))
    {
        obj_set_stage((struct FieldObj *)ent, dir);
    }
    handlerSlot = ai + 0x148;
    handler = *(void (**)(struct Room *, struct FieldObj *, u8 *))handlerSlot;
    handler(owner, ent, handlerSlot);
    bodySlot = bodyAi + 0x148;
    handler = *(void (**)(struct Room *, struct FieldObj *, u8 *))bodySlot;
    if (handler != NULL)
    {
        handler(owner, ent, bodySlot);
    }
    if ((ai[0x17E] & 1) != 0)
    {
        s8 *record = *(s8 **)(ai + 0x158);
        s16 sightBox[8];

        s8 *boxBytes = record + 0x34;
        sightBox[0] = *boxBytes << 4;
        boxBytes++;
        sightBox[2] = *boxBytes << 4;
        boxBytes++;
        sightBox[4] = *boxBytes << 4;
        boxBytes++;
        sightBox[1] = *boxBytes << 4;
        boxBytes++;
        sightBox[3] = *boxBytes << 4;
        boxBytes++;
        sightBox[5] = *boxBytes << 4;
        if ((u8)boxes_overlap_oriented(sightBox, (struct FieldObj *)ent, bro, sightBox[4], sightBox[5]) != 0)
        {
            *(void **)(ai + 0x140) = enemy_idle_update;
            *(void **)handlerSlot = obj_find_active_state;
            *(void **)(ai + 0x14C) = obj_find_active_state;
        }
        else
        {
            ent->flags.bits.state = 3;
            *(void **)(ai + 0x140) = enemy_setup_wait_b;
        }
    }
}

/* AI state while a bro is in sight (entered from enemy_idle_runner). Runs the enemy's per-frame
   handler while it is inside its area box (else flags it as out of range), and the body's.
   Out of range (flag bit 0): back at its home spot it settles (cell from gFrameAttrTable, mode
   0x10, then enemy_timer_step / enemy_run_body_handler); otherwise it waits the record's time
   (mode 3, enemy_setup_wait_b) or goes back to enemy_setup_idle, and runs that state at once.
   In range: it falls back to enemy_setup_idle once the active bro leaves its sight box (the
   record's 6 bytes at 0x34, in 16ths of a pixel).
   AI block (ent + 0x58): +0x140 state, +0x144 next state, +0x148 per-frame handler,
   +0x158 record, +0x17A wait timer, +0x17E flags. */
void enemy_idle_update(struct Room *owner, struct FieldObj *ent)
{
    u8 *ai = (u8 *)ent + 0x58;
    u8 *bodyAi = (u8 *)ent->u.enemy.body + 0x58;
    s16 areaBox[8];

    obj_box_to_stack(areaBox, ent, 0x22, 0);
    if (point_in_box(areaBox, (struct FieldObj *)ent, 0x7FFF, 0) != 0)
    {
        void (*handler)(struct Room *, struct FieldObj *, u8 *) = ent->ai.handler[0];

        handler(owner, ent, (u8 *)ent + 0x1A0);
    }
    else
    {
        ((struct Flags8 *)&ent->ai.flags.byte)->bit0 = 1;
    }
    {
        u8 *bodySlot = bodyAi + 0x148;
        void (*bodyHandler)(struct Room *, struct FieldObj *, u8 *) =
            *(void (**)(struct Room *, struct FieldObj *, u8 *))bodySlot;

        if (bodyHandler != NULL)
        {
            bodyHandler(owner, ent, bodySlot);
        }
    }
    if ((ai[0x17E] & 1) != 0)
    {
        /* out of range: settle at home, or wait / go idle */
        if (ent->moveDestX == ent->posX && ent->moveDestY == ent->posY &&
            (ent->u.enemy.body->flags.bytes.b20C & 1) == 0)
        {
            obj_set_cell_coord((struct FieldObj *)ent,
                               gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                                               (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8] +
                                   4,
                               0);
            flags_obj_set_mode((struct FieldObj *)ent, 0x10);
            *(void **)(ai + 0x140) = enemy_timer_step;
            *(void **)(ai + 0x144) = enemy_run_body_handler;
        }
        else
        {
            if (((((u32)ent->flags.bytes.b213 << 27) >> 28) & 3) == 0)
            {
                u8 *rec;
                u16 waitTime;

                ent->flags.bits.state = 3;
                rec = *(u8 **)(ai + 0x158);
                waitTime = *(u16 *)(rec + 0x16);
                *(u16 *)(ai + 0x17A) = waitTime;
                if (*(u16 *)(rec + 0x16) != 0)
                {
                    *(void **)(ai + 0x140) = obj_state_run_advance;
                    *(void **)(ai + 0x148) = tick_store;
                    *(void **)(ai + 0x144) = enemy_setup_wait_b;
                }
                else
                {
                    *(void **)(ai + 0x140) = enemy_setup_wait_b;
                }
            }
            else
            {
                *(void **)(ai + 0x140) = enemy_setup_idle;
            }
        }
        {
            void (*state)(struct Room *, struct FieldObj *) =
                *(void (**)(struct Room *, struct FieldObj *))(ai + 0x140);

            state(owner, ent);
        }
    }
    else
    {
        /* in range: lose interest once the active bro leaves the sight box */
        s16 sightBox[8];
        u8 broIndex;
        struct FieldObj *bro;
        s8 *boxBytes = *(s8 **)(ai + 0x158) + 0x34;

        if (find_active_entry(owner, &broIndex) == 0)
        {
            broIndex = ((struct OwnerFlags *)&owner->flags208)->bit2;
        }
        bro = *(owner->entries + broIndex);
        sightBox[0] = *boxBytes << 4;
        boxBytes++;
        sightBox[2] = *boxBytes << 4;
        boxBytes++;
        sightBox[4] = *boxBytes << 4;
        boxBytes++;
        sightBox[1] = *boxBytes << 4;
        boxBytes++;
        sightBox[3] = *boxBytes << 4;
        boxBytes++;
        sightBox[5] = *boxBytes << 4;
        if ((u8)boxes_overlap_oriented(sightBox, (struct FieldObj *)ent, bro, sightBox[4], sightBox[5]) == 0)
        {
            *(void **)(ai + 0x140) = enemy_setup_idle;
        }
    }
}

void enemy_timer_step(struct Room *owner, struct FieldObj *ent)
{
    struct FieldObj *body = ent->u.enemy.body;
    u8 *ai = (u8 *)ent + 0x58;
    u16 idx;
    u16 offset;
    s32 dir;
    s32 x;
    s32 y;
    s32 z;

    if (ent->ai.timer == 7 && ent->sprite->unk2C > 0xE0)
        ent->ai.timer++;
    {
        u16 *timer = (u16 *)(ai + 0x17C);

        if (*timer <= 5 && ent->sprite->flags.bits.animDone)
        {
            if (++*timer == 6)
            {
                obj_set_cell_coord((struct FieldObj *)ent,
                                   gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                                                   (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8] +
                                       8,
                                   0);
                (*timer)++;
                ent->sprite->flags.bits.mode = 1;
            }
        }
    }
    if (*(u16 *)(ai + 0x17C) < 8)
        return;

    *(u16 *)(ai + 0x17C) = 0;
    idx = rand_below(4, mt19937_next());
    offset = (*(s8 **)(ai + 0x158))[idx + 0x3A];
    ent->flags.bits.unk20D_2 = 0;
    dir = gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                          (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8];
    {
        u8 cell = dir;

        obj_set_cell_coord((struct FieldObj *)body, (cell & 1) + 0xC, 0);
    }
    flags_obj_set_mode((struct FieldObj *)body, 0xC);
    set_half_23e((struct FieldObj *)body, offset);
    obj_set_active((struct FieldObj *)body, 1);
    obj_set_sprite_link((struct FieldObj *)body, 1);
    body->flags.bits.state = 1;
    body->flags.bits.unk210_3 = 0;
    body->flags.bits.stoppedByTiles = 0;
    body->flags.bits.airborne = 0;
    body->flags.bits.unk20D_6 = 0;
    *(u32 *)((u8 *)body + 0x20C) &= ~(7 << 15);
    body->sprite->flags.bits.mode = 1;
    body->sprite->flags.bits.hold = 1;
    x = ent->posX;
    y = ent->posY;
    z = ent->posZ + ent->zOffset + 0x400;
    switch (dir)
    {
    case 0:
        y -= 0x100;
        break;
    case 1:
        x += 0x800;
        y += 0x100;
        break;
    case 2:
        y += 0x300;
        break;
    default:
        x -= 0x800;
        y += 0x100;
        break;
    }
    obj_set_or_add_pos((struct FieldObj *)body, x, y, z, 1, 0);
    *(void **)(ai + 0x140) = *(void **)(ai + 0x144);
    body->ai.handler[0] = enemy_body_contact;
}

/* AI state: if the enemy's body is not moving (body flag 0x20C bit 0 clear) there is no next
   state. If the body hits something it is unlinked and stopped and the enemy waits
   (mode 3, enemy_setup_wait_b). Otherwise the body starts moving as far as it can in the
   direction gFrameAttrTable gives for the enemy's row and facing (0 up, 1 right, 2 down,
   3 left), and the next state is enemy_after_contact. */
void enemy_body_contact(struct Room *owner, struct FieldObj *ent, u32 *state_out)
{
    struct FieldObj *body = ent->u.enemy.body;
    s32 dir;
    u32 moveX;
    u32 moveY;

    owner_entry(owner, 0xFF);
    if ((body->flags.bytes.b20C & 1) == 0)
    {
        *state_out = 0;
        return;
    }
    if (probe_body_hit((struct FieldObj *)owner, body, body->posX, body->posY, body->posZ + body->zOffset, 1,
                       NULL) != 0)
    {
        obj_set_sprite_link((struct FieldObj *)body, 0);
        obj_set_active((struct FieldObj *)body, 0);
        ent->flags.bits.state = 3;
        ent->ai.state = enemy_setup_wait_b; /* AI state (ai + 0x140) */
        *state_out = 0;
        return;
    }
    dir = gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                          (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8];
    /* a move relative to the body, out to the edge of the coordinate range */
    switch (dir)
    {
    case 0:
        moveX = 0;
        moveY = 0x80000000;
        break;
    case 1:
        moveX = 0x03FFFFFF;
        moveY = 0;
        break;
    case 2:
        moveX = 0;
        moveY = 0x03FFFFFF;
        break;
    case 3:
        moveX = 0x80000000;
        moveY = 0;
        break;
    }
    body->flags.bits.stoppedByTiles = 1;
    obj_start_move_zero_anchor(body, 1, moveX, moveY);
    obj_drift_with_cap_step(body);
    *state_out = (u32)enemy_after_contact;
}

/* Push the enemy at the party: its rec mode picks the attack (0: collide, 1: collide or wander, half speed on
 * a miss; anything else: wander). Speed and kind are random picks from the enemy's params table at ent + 0x100. */
void enemy_push_by_mode(struct Room *owner, struct FieldObj *ent, u32 *state_out)
{
    u8 *ai = (u8 *)ent + 0x58;
    u8 *params = (u8 *)ent + 0x100;
    u16 speed;
    u16 kind;
    u8 active_idx;
    struct FieldObj *partner;
    s32 mode;

    speed = ((u16 *)params)[rand_below(2, mt19937_next()) + 0x18];
    kind = ((u16 *)params)[rand_below(4, mt19937_next())];
    if (find_active_entry(owner, &active_idx) != 0)
        partner = *(owner->entries + active_idx);
    else
        partner = *(owner->entries + ((struct OwnerFlags *)&owner->flags208)->bit1);
    mode = *(s16 *)(*(u8 **)(ai + 0x158) + 0x1A);
    switch (mode)
    {
    case 0:
        collide_react((u32)owner, ent, (struct FieldObj *)partner, speed, kind, (s8)params[0x40],
                      (s8)params[0x41], 0x22, 0);
        break;
    case 1:
    {
        u8 coin = rand_below(100, mt19937_next()) & mode;

        if (coin != 0)
        {
            if (collide_react((u32)owner, ent, (struct FieldObj *)partner, speed, kind, (s8)params[0x40],
                              (s8)params[0x41], 0x22, 0) == -1)
                collide_react((u32)owner, ent, (struct FieldObj *)partner,
                              (u16)MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed, 2), kind,
                              (s8)params[0x40], (s8)params[0x41], 0x22, 0);
        }
        else
        {
            if (collide_wander_diag((u32)owner, ent, (struct FieldObj *)partner, speed, kind, params[0x40],
                                    params[0x41], 0x22, 0) == -1)
                collide_wander_diag((u32)owner, ent, (struct FieldObj *)partner,
                                    MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed, 2), kind, params[0x40],
                                    params[0x41], 0x22, 0);
        }
    }
    break;
    default:
        collide_wander_diag((u32)owner, ent, (struct FieldObj *)partner, speed, kind, params[0x40],
                            params[0x41], 0x22, 0);
        break;
    }
    ent->flags.bits.state = 4;
    obj_set_cell_coord((struct FieldObj *)ent,
                       MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2),
                       0);
    ent->sprite->animSpeed = ((u16 *)params)[*(u16 *)(ai + 0x178) + 4];
    *state_out = (u32)enemy_wait_sense;
}

/* Mode3 as a one-byte value (copied whole, edited in a register) */
struct Mode3Byte
{
    u8 mode : 3;
    u8 rest : 5;
} __attribute__((packed));

struct Ai
{
    u8 filler0[0xD0];
    u16 unkD0[4];
    u8 filler1D8[0x14C - 0xD8];
    void *handler_next;
    u8 filler150[0x178 - 0x150];
    /* the Ai view starts at enemy + 0x58: these are the enemy's unk1D0..unk1D6 */
    u16 unk178;
    u16 unk17A; /* = unk1D2: turn / step counter */
    u16 unk17C; /* = unk1D4: frame counter */
    u8 unk17E;  /* = unk1D6: bit 2 spotted (enemy_wait_scan), run direction (enemy_run_*) */
    u8 filler17F[0x184 - 0x17F];
    s32 unk184;
    s32 unk188;
};

struct StateOut
{
    void *state;
    void *unk4;
    void *unk8;
    void *unkC;
};

/* Which of the owner's two targets box_hit_kind tests the hit box against (see enemy/enemy_motion.c). */
enum BoxHitKind
{
    BOX_HIT_NONE = 0,   /* never hits */
    BOX_HIT_A = 1,
    BOX_HIT_B = 2,
    BOX_HIT_EITHER = 3, /* one of the two */
    BOX_HIT_BOTH = 4
};

/* Enemy state while it moves: once the move is done it waits one of its 4 wait times (unk128,
   picked at random; tick_store counts unk1D2 down), then goes on with enemy_push_by_mode. Every
   rec[0x1C] frames (counted in unk1D4) it checks the 0x11/0x1E box for either target: with one in
   it and in sight (companion_in_sight) it goes to enemy_pick_random_index to start the chase. */
void enemy_wait_sense(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    u8 *ai = (u8 *)ent + 0x58;
    u8 *rec = (u8 *)ent->ai.rec;
    s32 unused[4];

    if (step_pos_xy_b(ent) == 0)
    {
        u32 pick = rand_below(4, mt19937_next());

        ent->ai.waitTimer = ((u16 *)(ai + 0xD0))[pick]; // ent->unk128[pick]
        state_out->state = tick_store;
        state_out->unkC = enemy_push_by_mode;
    }
    if (ent->ai.timer == 0)
    {
        if ((u8)box_hit_kind((struct Room *)owner, ent, 0x11, 0x1E, BOX_HIT_EITHER) != 0)
        {
            if (companion_in_sight(owner, ent) == 0)
            {
                return;
            }
            state_out->state = enemy_pick_random_index;
        }
        ent->ai.timer = *(u16 *)(rec + 0x1C); // sense interval
    }
    else
    {
        ent->ai.timer--;
    }
}

/* Picks one of the record's four variants at random (unk1D0), takes that variant's step count
 * from the record's per-variant bytes, puts the enemy in mode 4 on animation 4 and hands it to
 * enemy_chase_companion. */
void enemy_pick_random_index(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    u8 *record = (u8 *)ent->ai.rec;

    ent->ai.index = rand_below(4, mt19937_next());
    ent->ai.waitTimer = record[ent->ai.index + 0x24];
    ent->flags.bits.state = 4;
    ent->sprite->anim = 4;
    obj_refresh_sub_attr((struct FieldObj *)ent);
    ent->sprite->animSpeed = 0x10;
    state_out->state = enemy_chase_companion;
}

/* While the enemy is in sight of its companion and its chase timer (unk1D2) runs, it steps toward the
   active party member, turns its facing and walk animation to the way it moves, and refreshes its
   sub-attributes if the animation changed. Out of sight it pushes by mode; with the timer done it idles. */
void enemy_chase_companion(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    u8 memberIdx;
    struct FieldObj *partner;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 toX;
    s32 toY;
    s32 facing;
    s32 quadrant;
    u8 prevAnim;

    if (companion_in_sight(owner, ent) == 0)
    {
        state_out->state = enemy_push_by_mode;
        return;
    }
    if (ent->ai.waitTimer != 0)
    {
        ent->ai.waitTimer--;
        if (find_active_entry(owner, &memberIdx) == 0)
        {
            state_out->state = enemy_push_by_mode;
            return;
        }
        partner = *(owner->entries + memberIdx);
        dx = partner->posX - ent->posX;
        dy = partner->posY - ent->posY;
        dx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, 0x10);
        dy = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, 0x10);
        dist = MATH_ROUTINE(s32 (*)(s32, s32),
                            iwram_div)(MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy), 0x10);
        ent->speedX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx << 4, dist) / 2;
        ent->speedY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy << 4, dist) / 2;
        ent->posX += ent->speedX;
        ent->posY += ent->speedY;
        {
            s32 fx = partner->posX - ent->posX;
            s32 fy = partner->posY - ent->posY;

            if (fx | fy)
            {
                /* Round the angle to the nearest of 8 directions. */
                facing = ((angle_of_vector16(fx, fy) + 0x1000) >> 13) & 7;
            }
            else
            {
                facing = -1;
            }
        }
        ((struct Mode3 *)&ent->touch.bytes.b24)->mode = facing;
        toX = partner->posX - ent->posX;
        toY = partner->posY - ent->posY;
        ent->heading = (toX | toY) ? (angle_of_vector16(toX, toY) + 0x10) >> 8 : 0xff;
        prevAnim = ent->sprite->anim;
        ent->sprite->mirror.bits.flip = 0;
        quadrant = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2);
        switch (quadrant)
        {
        case 0:
            ent->sprite->anim = 4;
            break;
        case 3:
            ent->sprite->mirror.bits.flip = 1;
            /* fall through: the side animation, flipped */
        case 1:
            ent->sprite->anim = 7;
            break;
        case 2:
            ent->sprite->anim = 0xA;
            break;
        }
        if (prevAnim != ent->sprite->anim)
        {
            obj_refresh_sub_attr((struct FieldObj *)ent);
        }
    }
    else
    {
        state_out->state = enemy_face_idle;
    }
}

/* Enemy state: sets body mode 4, plays the idle animation for the way the enemy faces (4 down,
   7 side, 0xA up; the other side is the side one flipped) in play mode 1, then goes on with
   enemy_face_companion. */
void enemy_face_idle(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    s32 quadrant;

    ent->flags.bits.state = 4;
    quadrant = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2);
    switch (quadrant)
    {
    case 0:
        ent->sprite->anim = 4;
        break;
    case 3:
        ent->sprite->mirror.bits.flip = 1;
        // fall through: the side animation, flipped
    case 1:
        ent->sprite->anim = 7;
        break;
    case 2:
        ent->sprite->anim = 0xA;
        break;
    }
    ent->sprite->flags.bits.mode = 1;
    obj_refresh_sub_attr((struct FieldObj *)ent);
    state_out->state = enemy_face_companion;
}

/* Enemy state: turns to face the active party member. Goes back to enemy_push_by_mode when that
   member is out of sight or gone; otherwise waits for the current animation to end. When the
   enemy is already in a facing animation (5, 8 or 0xB) it starts the chase, else it sets its
   facing to the direction of the member (8 directions) and plays the matching facing animation
   (down, side, up; the other side is the side one flipped). */
void enemy_face_companion(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    u8 memberIndex;
    struct FieldObj *member;
    s32 dx;
    s32 dy;
    s32 facing;
    s32 quadrant;

    if (companion_in_sight(owner, ent) == 0)
    {
        state_out->state = enemy_push_by_mode;
        return;
    }
    if (find_active_entry(owner, &memberIndex) == 0)
    {
        state_out->state = enemy_push_by_mode;
        return;
    }
    if (!ent->sprite->flags.bits.animDone)
    {
        return;
    }
    if (ent->sprite->anim == 5 || ent->sprite->anim == 8 || ent->sprite->anim == 0xB)
    {
        state_out->state = enemy_start_chase;
        ent->flags.bits.state = 0;
        return;
    }
    member = *(owner->entries + memberIndex);
    dx = member->posX - ent->posX;
    dy = member->posY - ent->posY;
    if (dx | dy)
    {
        // Round the angle to the nearest of 8 directions.
        facing = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
    }
    else
    {
        facing = -1;
    }
    ((struct Mode3 *)&ent->touch.bytes.b24)->mode = facing;
    ent->sprite->mirror.bits.flip = 0;
    quadrant = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2);
    switch (quadrant)
    {
    case 0:
        ent->sprite->anim = 5;
        break;
    case 3:
        ent->sprite->mirror.bits.flip = 1;
        // fall through: the side animation, flipped
    case 1:
        ent->sprite->anim = 8;
        break;
    case 2:
        ent->sprite->anim = 0xB;
        break;
    }
    obj_refresh_sub_attr((struct FieldObj *)ent);
    ent->sprite->flags.bits.mode = 1;
}

/* Enemy state after enemy_face_companion: leaps at the targeted party member (the active one,
   else the one bit 1 of the owner's unk208 picks), aiming where it will be in 6 frames, and up to
   the record's height for the leap index unk1D0 (the byte at 0x28 + index) above its own z, at
   the record's speed for that index (the u16 at 0x2C + index * 2). It faces the way it moves,
   remembers where it started (ai unk184/unk188) and goes on with enemy_approach_z. */
void enemy_start_chase(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58); /* ai->unk178 is ent->unk1D0 */
    u8 *rec = (u8 *)ent->ai.rec;
    u8 activeIndex;
    u32 memberIndex;
    struct FieldObj *member;
    u8 zero = 0;
    u16 speed;
    u8 height;
    s32 targetZ;
    s32 offVX;
    s32 offVY;
    s32 targetX;
    s32 targetY;

    memberIndex = find_active_entry(owner, &activeIndex) ? activeIndex : ((u32)owner->flags208 << 30) >> 31;
    member = *(owner->entries + memberIndex);
    speed = ((u16 *)(rec + 0x2C))[ai->unk178];
    /* the member's position 6 frames ahead (its speed is at 0x242/0x244) */
    offVX = 0x242;
    targetX = member->posX + *(s16 *)((u8 *)member + offVX) * 6;
    offVY = 0x244;
    targetY = member->posY + *(s16 *)((u8 *)member + offVY) * 6;
    start_move_to(ent, targetX, targetY, speed, zero);
    height = rec[ai->unk178 + 0x28];
    targetZ = ent->posZ + ent->zOffset + (height << 8);
    start_z_move(ent, targetZ, speed, 0, 0);
    ent->flags.bits.state = 0;
    /* heading 0-255, rounded; 0xFF when it doesn't move */
    if ((ent->speedX | ent->speedY) != 0)
    {
        ent->heading = ((u32)angle_of_vector16(ent->speedX, ent->speedY) + 0x10) >> 8;
    }
    else
    {
        ent->heading = 0xff;
    }
    ai->unk184 = ent->posX;
    ai->unk188 = ent->posY;
    ((struct Flags8 *)&ent->flags.bytes.b20F)->bit2 = 1;
    state_out->state = enemy_approach_z;
}

/* Enemy state: plays the standing animation for the way the enemy faces (its 8-way facing in the low
   3 bits of unk24, halved to 4 quadrants: 0 -> anim 3, 1 -> 6, 2 -> 9, 3 -> 6 mirrored), sets the
   wait timer (unk1D2) to 20 frames and goes on with enemy_wait_count. */
void enemy_start_wait(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    struct Ai *ai;
    s32 quadrant;

    ai = (struct Ai *)((u8 *)ent + 0x58);
    ent->sprite->mirror.bits.flip = 0; /* not mirrored */
    quadrant = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2);
    switch (quadrant)
    {
    case 0:
        ent->sprite->anim = 3;
        break;
    case 3:
        ent->sprite->mirror.bits.flip = 1;
        // fall through: the side animation, mirrored
    case 1:
        ent->sprite->anim = 6;
        break;
    case 2:
        ent->sprite->anim = 9;
        break;
    }
    obj_load_record(ent->sprite, ent->sprite->anim, -1, NULL, 0);
    sprite_step_e6a0(ent->sprite);
    ai->unk17A = 20; /* wait timer */
    state_out->state = enemy_wait_count;
}

/* Enemy state after enemy_start_wait: counts the wait timer unk1D2 down. When it runs out the
   enemy turns to its facing's cell, reloads the timer from its record (the byte at 0x40 + index
   unk1D0) and checks the 0x22 box in front of it: with something in it, it goes to tick_store;
   otherwise it moves back to (unk1DC, unk1E0) at the record's speed for that index (the u16 at
   0x38 + index * 2), with sprite byte 0x20 from the byte at 0x34 + index. */
void enemy_wait_count(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    u8 *rec = (u8 *)ent->ai.rec;
    s16 box[8];
    u16 speed;
    ByteArg zero;

    ent->ai.waitTimer--;
    if (ent->ai.waitTimer == 0)
    {
        ent->flags.bits.state = 4;
        obj_set_cell_coord(
            (struct FieldObj *)ent,
            MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2), 0);
        obj_box_to_stack(box, ent, 0x22, 0);
        ent->ai.waitTimer = rec[ent->ai.index + 0x40];
        if (point_in_box(box, (struct FieldObj *)ent, 0x7FFF, 0))
        {
            state_out->state = tick_store;
            state_out->unkC = enemy_push_by_mode;
        }
        else
        {
            speed = *(u16 *)(rec + ent->ai.index * 2 + 0x38);
            ent->sprite->animSpeed = rec[ent->ai.index + 0x34];
            ent->flags.bits.state = 3;
            zero.value = 0;
            enemy_start_move_3d(ent, ent->homeX, ent->homeY, ent->posZ, speed, zero, state_out, tick_store);
            state_out->unkC = enemy_push_by_mode;
        }
    }
}

/* Whether enemy ent sees the active companion. An enemy with no sensor (sensor->unk8 == 0) always
 * sees it. Otherwise the sensor's unk9 bits say which side the companion must be on: bit 0 below
 * the enemy, bit 1 to its left, bit 2 above it, and bit 3 means it counts from any side. */
u8 companion_in_sight(struct Room *owner, struct FieldObj *ent)
{
    u8 activeIdx;
    struct Sensor *sensor = (struct Sensor *)ent->ai.sensor;
    struct FieldObj *companion;
    u8 sides;

    if (sensor->unk8 == 0)
    {
        return 1;
    }
    {
        u32 slot = find_active_entry(owner, &activeIdx) ? activeIdx : ((u32)owner->flags208 << 30) >> 31;
        companion = *(owner->entries + slot);
    }
    sides = sensor->kind;
    if (((sides ^ 1) & 1) != 0 && companion->posY - ent->posY <= 0)
    {
        return 0;
    }
    if ((sides & 2) == 0 && companion->posX - ent->posX >= 0)
    {
        return 0;
    }
    if ((sides & 4) == 0 && companion->posY - ent->posY >= 0)
    {
        return 0;
    }
    if (sides & 8)
    {
        return 1;
    }
    if (companion->posX - ent->posX > 0)
    {
        return 1;
    }
    return 0;
}

/* Starts a 3D move of the enemy to (x, y, z) and sets its facing from the move's speed vector
 * (unk242, unk244), or 0xFF when it has no speed. The move ends in body_contact_enemy_move_3d_step,
 * and handler_next is kept in the AI for when it does. */
void enemy_start_move_3d(struct FieldObj *enemy, s32 x, s32 y, s32 z, u32 arg4, ByteArg arg5,
                         struct StateOut *state_out, void *handler_next)
{
    struct Ai *ai;

    ai = (struct Ai *)((u8 *)enemy + 0x58);
    start_move_to_3d(enemy, x, y, z, arg4, arg5);
    if ((enemy->speedX | enemy->speedY) != 0)
    {
        enemy->heading = ((u32)angle_of_vector16(enemy->speedX, enemy->speedY) + 0x10) >> 8;
    }
    else
    {
        enemy->heading = 0xff;
    }
    state_out->state = body_contact_enemy_move_3d_step;
    ai->handler_next = handler_next;
}

/* Moves the enemy one frame: adds its two per-frame steps (unk242 to unkC, unk244 to unk10), then
 * z_approach checks whether the approach has arrived. When it has, the enemy's flag bit 2 is
 * cleared and it goes to enemy_start_wait. */
void enemy_approach_z(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    s32 unused[4];

    ent->posX += ent->speedX;
    ent->posY += ent->speedY;
    if (z_approach(ent) == 0)
    {
        ((struct Flags8 *)&ent->flags.bytes.b20F)->bit2 = 0;
        state_out->state = enemy_start_wait;
    }
}

/* Sends a body-contact enemy back to idle: sets flag bit 4 of unk33E, resets its record fields
 * and frame counter (unk1D4), and makes run_state_handler its state, with enemy_push_by_mode in
 * the first sub-state slot. */
void body_contact_enemy_reset_idle(struct Room *owner, struct FieldObj *ent)
{
    ((struct Flags8 *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->ai.timer = 0;
    ent->ai.state = run_state_handler;
    ent->ai.handler[0] = enemy_push_by_mode;
}

/* After a contact: if the body's unk20C bit 0 is clear, reports state 0 and stops. Otherwise it clears the mode
   in unk214 when the body's sprite has unk12 bit 4 set. If unk216 bit 5 or unk25 bits 3-6 are set, it marks the
   enemy's unk20D bit 2, unlinks and deactivates the body and reports state 0; if not, it drifts the body one step. */
void enemy_after_contact(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    struct FieldObj *body = ent->u.enemy.body;

    if ((body->flags.bytes.b20C & 1) == 0)
    {
        state_out->state = NULL;
        return;
    }
    if (body->sprite->flags.bits.hold)
    {
        body->flags.bits.state = 0;
    }
    if ((((u32)body->flags.bytes.b216 << 26) >> 31 | ((u32)body->touch.bytes.b25 << 25) >> 28) != 0)
    {
        ent->flags.bits.unk20D_2 = 1;
        obj_set_sprite_link((struct FieldObj *)body, 0);
        obj_set_active((struct FieldObj *)body, 0);
        state_out->state = NULL;
        return;
    }
    obj_drift_with_cap_step(body);
}

/* Runs the enemy body's current handler (slot 0 of its handler pair; the handler gets the pair
 * so it can queue the next one). When the sprite's animation has finished (unk12 bit 3), the
 * enemy goes to mode 3 and enemy_setup_wait_b. */
void enemy_run_body_handler(struct Room *owner, struct FieldObj *ent)
{
    EnemyFn *handlers = ent->u.enemy.body->ai.handler;
    EnemyFn handler = handlers[0];

    if (handler != NULL)
    {
        handler(owner, ent, handlers);
    }
    if (ent->sprite->flags.bits.animDone)
    {
        ent->flags.bits.state = 3;
        ent->ai.state = enemy_setup_wait_b;
    }
}

/* Enter the idle state: load the record's fields (mask 0xF), set enemy_idle_runner as the
   per-frame state, point both sub-state slots at obj_random_target_b, set mode 1, and run
   the new state once right away. */
void enemy_setup_idle(struct Room *owner, struct FieldObj *ent)
{
    void (*state)(struct Room *, struct FieldObj *);

    load_record_fields(ent, 0xF);
    ent->ai.state = enemy_idle_runner;
    ent->ai.handler[0] = obj_random_target_b;
    ent->ai.handler[1] = obj_random_target_b;
    ent->flags.bits.state = 1;
    state = ent->ai.state;
    state(owner, ent);
}

/* Starts the enemy's second wait state: loads its record (scaled), sets its hit box and wait timer,
 * points its state slots at enemy_wait_b_runner / setup_random_offset_state, and runs the wait once. */
void enemy_setup_wait_b(struct Room *owner, struct FieldObj *ent)
{
    void (*wait)(struct Room *, struct FieldObj *);

    load_record_fields_scaled(ent, 0);
    load_hit_box_words(ent, 0);
    set_timer_from_table(ent, 0xB);
    ent->ai.state = enemy_wait_b_runner;
    ent->ai.handler[0] = setup_random_offset_state;
    ent->ai.handler[1] = setup_random_offset_state;
    wait = enemy_wait_b_runner;
    wait(owner, ent);
}

/* Stops an enemy that was tracking its target (variant b): sets the rest flags (unk33E bit 4, unk33D
   bit 3), clears bit 2 of the body's 0x20D flags and its first AI state, sets bit 6 of unk2B6, then
   enters the wait state with enemy_setup_wait_b. */
void enemy_stop_tracking_b(struct Room *owner, struct FieldObj *ent)
{
    ((struct Flags8 *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 1;
    ent->u.enemy.body->flags.bits.unk20D_2 = 0;
    ((struct Flags8 *)&ent->move.bytes.b2B6)->bit6 = 1;
    ent->u.enemy.body->ai.handler[0] = NULL;
    ((struct Flags8 *)&ent->u.enemy.flags.bytes.b33D)->bit3 = 1;
    enemy_setup_wait_b(owner, ent);
}

/* State handler for a 3D move started by enemy_start_move_3d: steps the enemy's position each frame, and
 * when the move ends (step_pos_xyz returns 0) the state becomes the handler kept in unk1A0[1]. */
void body_contact_enemy_move_3d_step(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    if (step_pos_xyz(ent) == 0)
    {
        state_out->state = ent->ai.handler[1];
    }
}

/* Enemy AI state: if the enemy is close to its partner (the active entry, or the companion when there is
   none), it starts to guard. Otherwise, when it has stopped moving, it picks a random wait from its
   wander table and goes to the edge. */
void enemy_seek_partner(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    u8 *wanderDist = (u8 *)ent + 0x100;

    struct
    {
        s16 box[8];
        u8 idx;
    } scan;
    struct FieldObj *partner;

    if (*(u16 *)((u8 *)ent->ai.sensor + 8) != 0)
    {
        register struct Room *self asm("r0");
        register u8 *arg asm("r1");
        u32 slot;

        self = owner;
        arg = (u8 *)&scan;
        arg += 16;
        if (find_active_entry(self, arg))
        {
            u8 *idxPtr = &scan.idx;
            slot = *idxPtr;
        }
        else
        {
            slot = ((u32)owner->flags208 << 30) >> 31;
        }
        partner = *(owner->entries + slot);
        obj_box_to_stack(scan.box, ent, 0x22, 0xA);
        if (point_in_box(scan.box, partner, 0x7FFF, 0))
        {
            state_out->state = enemy_start_guard;
            return;
        }
    }
    else if ((u8)box_hit_kind((struct Room *)owner, ent, 0x11, 0x18, 3))
    {
        state_out->state = enemy_start_guard;
        return;
    }
    if (step_pos_xy_c(ent) == 0)
    {
        u32 pick = rand_below(4, mt19937_next());

        ai->unk17A = *(u16 *)(wanderDist + 0x28 + pick * 2);
        state_out->state = tick_store;
        state_out->unkC = enemy_wander_to_edge;
    }
}

/* AI state: hop in place facing the hero. Each time a hop has landed (bit 4 of unk1D6, set
 * here once z_approach ends) and hops are left (unk1D4, also seen as ai->unk17C), turn towards
 * the active hero (or the one owner->unk208 picks) and start another hop to a random height at
 * a random speed from the record. With no hops left, go on with enemy_move_to_partner. */
void enemy_guard_aim(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)ent->ai.rec;
    u8 facing;
    u32 (*div)(u32, u32);
    u8 *facingOut;
    struct FieldObj *hero;
    s32 dx;
    s32 dy;
    s32 dir8;

    if ((ent->ai.flags.byte & 0x10) != 0)
    {
        if (ent->ai.timer != 0)
        {
            u32 heroIndex = find_active_entry(owner, &facing) ? facing : ((u32)owner->flags208 << 30) >> 31;
            hero = *(owner->entries + heroIndex);
            facingOut = &facing;
            div = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
            /* unkC, unk10: ent's x and y */
            dx = hero->posX - ent->posX;
            dy = hero->posY - ent->posY;
            if (dx | dy)
            {
                /* one of 8 directions, each centred on its angle */
                dir8 = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
            }
            else
            {
                dir8 = -1;
            }
            *facingOut = div(dir8, 2);
            if (MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2) !=
                facing)
            {
                obj_set_cell_coord((struct FieldObj *)ent, facing, 0);
            }
            {
                u8 height = rec[rand_below(4, mt19937_next()) + 0x22];
                u16 speed = ((u16 *)rec)[rand_below(4, mt19937_next()) + 0x13];
                start_z_move(ent, height << 8, speed, 0, 0);
            }
            ai->unk17C--;
            ((struct Flags8 *)&ai->unk17E)->bit4 = 0;
        }
        else
        {
            ((struct Flags8 *)&ent->flags.bytes.b20F)->bit2 = 0;
            state_out->state = enemy_move_to_partner;
        }
    }
    else
    {
        if (z_approach(ent) == 0)
        {
            ((struct Flags8 *)&ent->ai.flags.byte)->bit4 = 1;
        }
    }
}

/* Starts the enemy's waiting behaviour: remembers where it stands now as its home position,
 * picks a random variant 0-3 (its sprite takes the record's byte 6 + variant), clears the turn
 * timer and runs enemy_wait_scan through run_state_handler. */
void enemy_begin_wait(struct Room *owner, struct FieldObj *ent)
{
    ((struct Flags8 *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 1;
    ent->homeX = ent->posX;
    ent->homeY = ent->posY;
    ent->homeZ = ent->posZ;
    ent->homeZOffset = ent->zOffset;
    ((struct Flags8 *)&ent->u.enemy.flags.bytes.b33D)->bit3 = 1;
    ent->ai.index = rand_below(4, mt19937_next());
    ent->flags.bits.state = 1;
    ent->sprite->animSpeed = ((u8 *)ent->ai.rec)[ent->ai.index + 6];
    ent->ai.waitTimer = 0;
    ent->ai.state = run_state_handler;
    ent->ai.handler[0] = enemy_wait_scan;
}

/* AI state: stand and look around. Every 30 frames turn to a random one of the 8 directions (low
 * bits of unk24; the sprite shows dir / 2). When the hero is inside the sight box (box kind 0x11),
 * face the active hero (or the one owner->unk208 picks) and set the "spotted" bit 2 of unk1D6
 * (ai->unk17E is the same byte); the next frame sees it and starts the run, then the chase. */
void enemy_wait_scan(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    u8 heroSlot;
    u8 facing;
    u32 randomFacing;
    u32 (*div)(u32, u32);
    struct FieldObj *hero;
    s32 dx;
    s32 dy;
    s32 dir8;
    u16 *turnTimer;

    if ((ent->ai.flags.byte & 4) != 0)
    {
        ((struct Flags8 *)&ent->ai.flags.byte)->bit2 = 0;
        state_out->state = enemy_start_run;
        state_out->unk8 = enemy_chase_partner;
        return;
    }
    turnTimer = &ent->ai.waitTimer;
    if (*turnTimer != 0)
    {
        *turnTimer = *turnTimer - 1;
    }
    else
    {
        ((struct Mode3Byte *)&ent->touch.bytes.b24)->mode = rand_below(8, mt19937_next());
        randomFacing =
            MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((struct Mode3Byte *)&ent->touch.bytes.b24)->mode, 2);
        obj_set_cell_coord((struct FieldObj *)ent, randomFacing, 0);
        *turnTimer = 30;
    }
    if ((u8)box_hit_kind((struct Room *)owner, ent, 0x11, 0, 3) != 0)
    {
        u32 heroIndex = find_active_entry(owner, &heroSlot) ? heroSlot : ((u32)owner->flags208 << 30) >> 31;
        hero = *(owner->entries + heroIndex);
        div = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
        /* unkC, unk10: ent's x and y */
        dx = hero->posX - ent->posX;
        dy = hero->posY - ent->posY;
        if (dx | dy)
        {
            /* one of 8 directions, each centred on its angle */
            dir8 = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
        }
        else
        {
            dir8 = -1;
        }
        facing = div(dir8, 2);
        if (MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2) != facing)
        {
            obj_set_cell_coord((struct FieldObj *)ent, facing, 0);
        }
        ((struct Flags8 *)&ai->unk17E)->bit2 = 1;
    }
}

/* Starts a run for an enemy: picks one of the four random variants, takes its speed byte from the enemy's
 * record, clears the enemy's flag bits 5-7 and bit 4 of unk210 and bit 2 of unk20D, and hands the state
 * over to enemy_run_step. */
void enemy_start_run(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    u8 *record = (u8 *)ent->ai.rec;
    s32 flags;
    u8 low;

    ent->moveStepZ = 0x200;
    ent->ai.index = rand_below(4, mt19937_next());
    ent->moveTime = record[ent->ai.index + 0xE];
    low = ent->flags.bytes.b20C;
    flags = -0x21;
    flags &= low;
    flags &= 0x7F;
    flags &= -0x41;
    ent->flags.bytes.b20C = flags;
    ent->flags.bits.savedSolidToBros = 0;
    ent->flags.bits.unk20D_2 = 0;
    state_out->state = enemy_run_step;
}

/*
 * State set by enemy_start_run: shakes the enemy on the spot like enemy_run_wait. Every second
 * frame it steps unk2DC (x speed) right while bit 2 of unk1D6 is set (sprite link 0) or left
 * otherwise (link 1), and flips that bit after every two steps. When the unk2DE frames picked by
 * enemy_start_run are over, it faces right again (link 0) and goes back to state_out->unk8.
 */
void enemy_run_step(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    s32 step;
    s32 frames;
    s32 left;

    frames = ent->ai.timer + 1;
    ent->ai.timer = frames;
    if ((u16)frames > 1)
    {
        ent->ai.waitTimer++;
        if (ent->ai.flags.byte & 4)
        {
            obj_set_sprite_link((struct FieldObj *)ent, 0);
            ent->speedX = ent->moveStepZ;
            step = ent->speedX;
        }
        else
        {
            obj_set_sprite_link((struct FieldObj *)ent, 1);
            ent->speedX = -ent->moveStepZ;
            step = ent->speedX;
        }
        ent->posX += step;
        /* after two steps one way, turn round */
        if (ai->unk17A > 1)
        {
            u8 *dirFlags = &ai->unk17E;
            u8 oldFlags = *dirFlags;
            s32 newFlags;

            if (oldFlags & 4)
            {
                newFlags = oldFlags & ~4;
            }
            else
            {
                newFlags = oldFlags | 4;
            }
            *dirFlags = newFlags;
            ai->unk17A = 0;
        }
        ai->unk17C = 0;
    }
    left = ent->moveTime - 1;
    ent->moveTime = left;
    if ((u16)left == 0)
    {
        obj_set_sprite_link((struct FieldObj *)ent, 0);
        state_out->state = state_out->unk8;
    }
}

/* Chase the owner's active party member: try up to four spots beside it (the spot set depends on the
 * partner's facing quadrant) and take the first one that is open and not blocked by a body. If none is, go
 * back to the spawn point. */
void enemy_chase_partner(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    u8 *record = (u8 *)ent->ai.rec;
    u8 active_slot;
    s32 surf;
    s32 lo;
    s32 hi;
    u32 party_idx;
    struct FieldObj *partner;
    struct FieldObj *anchor = NULL;
    s32 attempt;
    u8 blocked;

    ent->flags.bits.unk20E_2 = 1;
    ent->flags.bits.state = 0;
    obj_set_sprite_link((struct FieldObj *)ent, 1);
    ent->moveTime = record[ent->ai.index + 0xA];
    ent->moveStepZ = 0x200;
    party_idx = find_active_entry(owner, &active_slot) ? active_slot : ((u32)owner->flags208 << 30) >> 31;
    partner = *(owner->entries + party_idx);
    for (attempt = 0; attempt < 4; attempt++)
    {
        s32 quadrant =
            MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)partner->touch.bytes.b24 << 29) >> 29, 2);

        anchor = partner;
        switch (quadrant)
        {
        case 0:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX, anchor->posY - 0x6000, anchor->posZ,
                                   0, 0);
                break;
            case 1:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX + 0x2000, anchor->posY - 0x2000,
                                   anchor->posZ, 0, 0);
                break;
            case 2:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX, anchor->posY + 0x3000, anchor->posZ,
                                   0, 0);
                break;
            case 3:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX - 0x2000, anchor->posY - 0x2000,
                                   anchor->posZ, 0, 0);
                break;
            }
            break;
        case 1:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX + 0x2000, anchor->posY - 0x2000,
                                   anchor->posZ, 0, 0);
                break;
            case 1:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX + 0x6000, anchor->posY, anchor->posZ,
                                   0, 0);
                break;
            case 2:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX + 0x2000, anchor->posY + 0x2000,
                                   anchor->posZ, 0, 0);
                break;
            case 3:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX - 0x3000, anchor->posY, anchor->posZ,
                                   0, 0);
                break;
            }
            break;
        case 2:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX, anchor->posY - 0x3000, anchor->posZ,
                                   0, 0);
                break;
            case 1:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX + 0x2000, anchor->posY + 0x2000,
                                   anchor->posZ, 0, 0);
                break;
            case 2:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX, anchor->posY + 0x6000, anchor->posZ,
                                   0, 0);
                break;
            case 3:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX - 0x2000, anchor->posY + 0x2000,
                                   anchor->posZ, 0, 0);
                break;
            }
            break;
        case 3:
            switch ((u32)rand_below(100, mt19937_next()) & 3)
            {
            case 0:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX - 0x2000, anchor->posY - 0x2000,
                                   anchor->posZ, 0, 0);
                break;
            case 1:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX + 0x3000, anchor->posY, anchor->posZ,
                                   0, 0);
                break;
            case 2:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX - 0x2000, anchor->posY + 0x2000,
                                   anchor->posZ, 0, 0);
                break;
            case 3:
                obj_set_or_add_pos((struct FieldObj *)ent, anchor->posX - 0x6000, anchor->posY, anchor->posZ,
                                   0, 0);
                break;
            }
            break;
        }
        blocked = *((u8 * (*)(u8 *, s32, s32, s32 *, s32 *, s32 *, SlotFlagArg, SlotFlagArg))
                        tile_query)(((u8 *)ent->map), ent->posX, ent->posY, &surf, &lo, &hi, (u8)0, (u8)1) &
                  0x80;
        if (blocked == 0 && probe_body_hit((struct FieldObj *)owner, ent, ent->posX, ent->posY,
                                           ent->posZ + ent->zOffset, 1, (u16 *)(u32)blocked) == 0)
        {
            state_out->state = enemy_run_wait;
            return;
        }
    }
    obj_set_or_add_pos((struct FieldObj *)ent, ent->prev.posX, ent->prev.posY, ent->prev.posZ, 0, 0);
    state_out->state = enemy_run_wait;
}

/*
 * Shakes the enemy on the spot: every second frame it steps unk2DC (x speed) right while bit 2 of
 * unk1D6 is set (sprite link 0) or left otherwise (link 1), and flips that bit after every two steps.
 * When the unk2DE frames are over it faces left (link 1), sets again the flag bits enemy_start_run
 * cleared and goes on to enemy_face_partner.
 */
void enemy_run_wait(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    s32 step;
    s32 frames;
    s32 left;

    frames = ent->ai.timer + 1;
    ent->ai.timer = frames;
    if ((u16)frames > 1)
    {
        ent->ai.waitTimer++;
        if (ent->ai.flags.byte & 4)
        {
            obj_set_sprite_link((struct FieldObj *)ent, 0);
            ent->speedX = ent->moveStepZ;
            step = ent->speedX;
        }
        else
        {
            obj_set_sprite_link((struct FieldObj *)ent, 1);
            ent->speedX = -ent->moveStepZ;
            step = ent->speedX;
        }
        ent->posX += step;
        /* after two steps one way, turn round */
        if (ai->unk17A > 1)
        {
            u8 *dirFlags = &ai->unk17E;
            u8 oldFlags = *dirFlags;
            s32 newFlags;

            if (oldFlags & 4)
            {
                newFlags = oldFlags & ~4;
            }
            else
            {
                newFlags = oldFlags | 4;
            }
            *dirFlags = newFlags;
            ai->unk17A = 0;
        }
        ai->unk17C = 0;
    }
    left = ent->moveTime - 1;
    ent->moveTime = left;
    if ((u16)left == 0)
    {
        obj_set_sprite_link((struct FieldObj *)ent, 1);
        ((struct Flags8 *)&ent->flags.bytes.b20C)->bit5 = 1;
        ((struct Flags8 *)&ent->flags.bytes.b20C)->bit7 = 1;
        ((struct Flags8 *)&ent->flags.bytes.b20C)->bit6 = 1;
        ent->flags.bits.savedSolidToBros = 1;
        ent->flags.bits.unk20D_2 = 1;
        state_out->state = enemy_face_partner;
    }
}

/*
 * After the shake (enemy_run_wait): turn to face the active hero (or the one owner->unk208 picks),
 * showing the facing's second cell set (facing + 4), take the sprite value and the wait time for the
 * current variant (ai->unk178) from the record, and wait that long before enemy_align_body_to_partner.
 */
void enemy_face_partner(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)ent->ai.rec;
    u8 heroSlot;
    u32 heroIndex;
    struct FieldObj *hero;
    s32 dx;
    s32 dy;
    s32 dir8;
    u32 (*div)(u32, u32);

    if (find_active_entry(owner, &heroSlot) != 0)
    {
        heroIndex = heroSlot;
    }
    else
    {
        heroIndex = ((u32)owner->flags208 << 30) >> 31;
    }
    hero = *(owner->entries + heroIndex);
    ent->flags.bits.state = 1;
    ent->sprite->animSpeed = rec[ai->unk178 + 0x12];
    div = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
    /* unkC, unk10: ent's x and y */
    dx = hero->posX - ent->posX;
    dy = hero->posY - ent->posY;
    if (dx | dy)
    {
        /* one of 8 directions, each centred on its angle */
        u16 angle = angle_of_vector16(dx, dy);
        dir8 = ((angle + 0x1000) >> 13) & 7;
    }
    else
    {
        dir8 = -1;
    }
    {
        u32 facing = div(dir8, 2);
        obj_set_cell_coord((struct FieldObj *)ent, facing + 4, 0);
    }
    /* frames to wait: tick_store counts ai->unk17A down, then switches to state_out->unkC */
    ai->unk17A = rec[ai->unk178 + 0x16];
    state_out->state = tick_store;
    state_out->unkC = enemy_align_body_to_partner;
}

void enemy_align_body_to_partner(struct Room *owner, struct FieldObj *ent, struct StateOut *state_out)
{
    struct Ai *ai = (struct Ai *)((u8 *)ent + 0x58);
    struct FieldObj *body = ent->u.enemy.body;
    u8 *rec = (u8 *)ent->ai.rec;
    u8 found_idx;
    struct FieldObj *target;
    u8 zero = 0;
    s32 cell;
    u32 k;
    u16 spd;
    s32 ax;
    s32 ay;

    if (find_active_entry(owner, &found_idx) != 0)
    {
        k = found_idx;
    }
    else
    {
        k = ((u32)owner->flags208 << 30) >> 31;
    }
    target = *(owner->entries + k);
    cell = (u8)MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2);

    enemy_clear_body_flags(body);
    obj_set_active((struct FieldObj *)body, 1);
    obj_set_sprite_link((struct FieldObj *)body, 1);

    switch (cell)
    {
    case 0:
        if (!(target->posY - ent->posY < -0x1000))
        {
            obj_set_active((struct FieldObj *)body, 0);
            obj_set_sprite_link((struct FieldObj *)body, 0);
            state_out->state = enemy_start_run;
            return;
        }
        obj_set_or_add_pos((struct FieldObj *)body, ent->posX, ent->posY, ent->posZ + ent->zOffset + 0x1400,
                           1, cell);
        break;
    case 1:
        if (!(target->posX - ent->posX > 0x1000))
        {
            obj_set_active((struct FieldObj *)body, 0);
            obj_set_sprite_link((struct FieldObj *)body, 0);
            state_out->state = enemy_start_run;
            return;
        }
        obj_set_or_add_pos((struct FieldObj *)body, ent->posX + 0xA00, ent->posY,
                           ent->posZ + ent->zOffset + 0x1400, cell, 0);
        break;
    case 2:
        if (!(target->posY - ent->posY > 0x1000))
        {
            obj_set_active((struct FieldObj *)body, 0);
            obj_set_sprite_link((struct FieldObj *)body, 0);
            state_out->state = enemy_start_run;
            return;
        }
        obj_set_or_add_pos((struct FieldObj *)body, ent->posX, ent->posY, ent->posZ + ent->zOffset + 0x1400,
                           1, 0);
        break;
    case 3:
        if (!(target->posX - ent->posX < -0x1000))
        {
            obj_set_active((struct FieldObj *)body, 0);
            obj_set_sprite_link((struct FieldObj *)body, 0);
            state_out->state = enemy_start_run;
            return;
        }
        obj_set_or_add_pos((struct FieldObj *)body, ent->posX - 0xA00, ent->posY,
                           ent->posZ + ent->zOffset + 0x1400, 1, 0);
        break;
    default:
        break;
    }

    obj_set_cell_coord((struct FieldObj *)ent, cell + 8, 0);
    body->flags.bits.state = 1;
    spd = *(u16 *)(rec + ai->unk178 * 2 + 0x1A);
    start_move_to(body, target->posX, target->posY, spd, zero);

    if (cell == 0)
    {
        ax = body->speedX;
        if (ax < 0)
            ax = -ax;
        ay = body->speedY;
        if (ay < 0)
            ay = -ay;
        if (ax >= ay)
        {
            obj_load_record(body->sprite, 0xB, -1, NULL, cell);
            body->sprite->mirror.bits.flip = (u32)body->speedX >> 31;
        }
        else
        {
            obj_load_record(body->sprite, 9, -1, NULL, cell);
            body->tileBoxWidth = 0x10;
            body->boxWidth = 0x10;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }
    else if (cell == 1)
    {
        ax = body->speedX;
        if (ax < 0)
            ax = -ax;
        ay = body->speedY;
        if (ay < 0)
            ay = -ay;
        if (ax <= ay)
        {
            obj_load_record(body->sprite, 0xB, -1, NULL, 0);
            body->sprite->mirror.bits.flip = (u32)~body->speedY >> 31;
        }
        else
        {
            obj_load_record(body->sprite, 0xA, -1, NULL, 0);
            body->tileBoxWidth = 6;
            body->boxWidth = 6;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }
    else if (cell == 2)
    {
        ax = body->speedX;
        if (ax < 0)
            ax = -ax;
        ay = body->speedY;
        if (ay < 0)
            ay = -ay;
        if (ax >= ay)
        {
            obj_load_record(body->sprite, 0xB, -1, NULL, 0);
            body->sprite->mirror.bits.flip = (u32)~body->speedX >> 31;
        }
        else
        {
            obj_load_record(body->sprite, 9, -1, NULL, 0);
            body->tileBoxWidth = 0x10;
            body->boxWidth = 0x10;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }
    else
    {
        ax = body->speedX;
        if (ax < 0)
            ax = -ax;
        ay = body->speedY;
        if (ay < 0)
            ay = -ay;
        if (ax <= ay)
        {
            obj_load_record(body->sprite, 0xB, -1, NULL, 0);
            body->sprite->mirror.bits.flip = (u32)body->speedY >> 31;
        }
        else
        {
            obj_load_record(body->sprite, 0xA, -1, NULL, 0);
            body->tileBoxWidth = 6;
            body->boxWidth = 6;
            body->tileBoxHeight = 6;
            body->boxHeight = 6;
            body->tileBoxDepth = 6;
            body->boxDepth = 6;
        }
    }

    sprite_step_e6a0(body->sprite);
    ai->unk17A = 0xF;
    ((struct Flags8 *)&ai->unk17E)->bit4 = 0;
    ent->flags.bits.unk20D_2 = 0;
    state_out->state = enemy_body_step;
}

/* ent->rec and the sensor box pointer after it (ai + 0x158), copied as one */
struct RecSensor
{
    struct Record *rec;
    void *sensor;
};
struct StateOut;

/* Enemy state while its body flies off: counts the timer unk1D2 down once (then shows the cell of
 * its quarter direction and sets unk1D6 bit 4) and moves the body by its velocity. While the body
 * is shown and its class method at 0x68 returns 0, it keeps flying. Otherwise the body is put away
 * and the enemy runs: after tick_store, enemy_start_run, then enemy_chase_partner when the owner's
 * zone has a point for it, else seek_run_enemy_return_home. */
void enemy_body_step(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct FieldObj *body = ent->u.enemy.body;
    s32 timer;

    if ((ent->ai.flags.byte & 0x10) == 0)
    {
        timer = ent->ai.waitTimer - 1;
        ent->ai.waitTimer = timer;
        if ((timer << 16) == 0)
        {
            /* direction (unk24 bits 0-2) / 2 */
            obj_set_cell_coord(
                (struct FieldObj *)ent,
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((u32)ent->touch.bytes.b24 << 29 >> 29, 2), 0);
            ((struct Flags8 *)&ent->ai.flags.byte)->bit4 = 1;
        }
    }
    body->posX = body->posX + body->speedX;
    body->posY = body->posY + body->speedY;
    if ((body->flags.bytes.b20F & 2) != 0 && (body->flags.bytes.b216 & 0x20) == 0 &&
        (body->flags.bytes.b20C & 1) != 0)
    {
        /* method entry: s16 offset to add to the object, then the function */
        u8 *method = ((u8 *)body->klass) + 0x68;
        s32 thisOffset = *(s16 *)method;

        if (((u8 (*)(struct FieldObj *))(*(u32 *)(method + 4)))(
                (struct FieldObj *)((u8 *)body + thisOffset)) == 0)
        {
            return;
        }
    }
    obj_set_cell_coord((struct FieldObj *)ent,
                       MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((u32)ent->touch.bytes.b24 << 29 >> 29, 2),
                       0);
    obj_set_active((struct FieldObj *)body, 0);
    obj_set_sprite_link((struct FieldObj *)body, 0);
    *(u16 *)(ai + 0x17A) = 1;
    ent->flags.bits.unk20D_2 = 1;
    out[0] = (u32)tick_store;
    out[3] = (u32)enemy_start_run;
    if (zone_point_code((struct Room *)owner, ent, 0) != -1)
    {
        out[2] = (u32)enemy_chase_partner;
    }
    else
    {
        out[2] = (u32)seek_run_enemy_return_home;
    }
}

/* Enemy state after seek_run_enemy_return_home put it back home: for runLeft frames it shivers,
   stepping `speed` sideways every other frame and turning round (unk1D6 bit 2) every second step.
   Then it faces left, gets its flags and palette (rec byte 6 + index) back and goes on with
   enemy_wait_scan. */
void enemy_run_return(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 *ai = (u8 *)ent + 0x58;
    s32 step;

    ent->ai.timer = ent->ai.timer + 1;
    if (ent->ai.timer > 1)
    {
        ent->ai.waitTimer = ent->ai.waitTimer + 1;
        if ((ent->ai.flags.byte & 4) != 0)
        {
            obj_set_sprite_link((struct FieldObj *)ent, 0);
            ent->speedX = ent->moveStepZ;
            step = ent->speedX;
        }
        else
        {
            obj_set_sprite_link((struct FieldObj *)ent, 1);
            ent->speedX = -ent->moveStepZ;
            step = ent->speedX;
        }
        ent->posX = ent->posX + step;
        /* ai + 0x17A..0x17E: ent->unk1D2, unk1D4, unk1D6 */
        if (*(u16 *)(ai + 0x17A) > 1)
        {
            if (((struct Flags8 *)(ai + 0x17E))->bit2)
            {
                ((struct Flags8 *)(ai + 0x17E))->bit2 = 0;
            }
            else
            {
                ((struct Flags8 *)(ai + 0x17E))->bit2 = 1;
            }
            *(u16 *)(ai + 0x17A) = 0;
        }
        *(u16 *)(ai + 0x17C) = 0;
    }
    {
        s32 framesLeft = ent->moveTime - 1;

        ent->moveTime = framesLeft;
        if ((framesLeft << 16) == 0)
        {
            obj_set_sprite_link((struct FieldObj *)ent, 1);
            ((struct Flags8 *)((u8 *)ent + 0x20C))->bit5 = 1;
            ((struct Flags8 *)((u8 *)ent + 0x20C))->bit7 = 1;
            ((struct Flags8 *)((u8 *)ent + 0x20C))->bit6 = 1;
            ent->flags.bits.savedSolidToBros = 1;
            ent->flags.bits.unk20D_2 = 1;
            ent->flags.bits.state = 1;
            {
                struct Sprite *sprite = ent->sprite;
                u32 index = *(u16 *)(ai + 0x178); /* ent->index */
                u32 rec = *(u32 *)(ai + 0x158);   /* ent->rec */

                sprite->animSpeed = *((u8 *)(index + rec) + 6);
            }
            out[0] = (u32)enemy_wait_scan;
        }
    }
}

/* Resets the enemy's body flags for a newly placed body (the bits are not all named yet): in 0x20D sets bit 3
 * and clears bits 2, 5 and 6; clears bit 2 of 0x20E and 0x20F; clears bits 15-17 of the word at 0x20C and sets
 * bits 5-7 of the byte there. */
void enemy_clear_body_flags(struct FieldObj *ent)
{
    ent->flags.bits.unk20E_2 = 0;
    ent->flags.bits.stoppedByTiles = 1;
    ent->flags.bits.airborne = 0;
    ent->flags.bits.unk20D_6 = 0;
    *(u32 *)((u8 *)ent + 0x20C) = *(u32 *)((u8 *)ent + 0x20C) & 0xFFFC7FFF;
    ((struct Flags8 *)&ent->flags.bytes.b20F)->bit2 = 0;
    ((struct Flags8 *)((u8 *)ent + 0x20C))->bit7 = 1;
    ((struct Flags8 *)((u8 *)ent + 0x20C))->bit6 = 1;
    ((struct Flags8 *)((u8 *)ent + 0x20C))->bit5 = 1;
    ent->flags.bits.unk20E_2 = 0;
    ent->flags.bits.unk20D_2 = 0;
}

/* Starts an enemy running back to its home point (homeZ plus homeDZ for height) at speed 0x200
   for 0x3C frames. Its next step, enemy_run_return, is written to nextFn[0]. */
void seek_run_enemy_return_home(struct Room *owner, struct FieldObj *ent, u32 *nextFn)
{
    obj_set_or_add_pos((struct FieldObj *)ent, ent->homeX, ent->homeY, ent->homeZ + ent->homeZOffset, 0, 0);
    ent->moveStepZ = 0x200;
    ent->moveTime = 0x3C;
    nextFn[0] = (u32)enemy_run_return;
}

void enemy_move_to_partner(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct Record *rec = ent->ai.rec;
    struct FieldObj *partner;
    u8 idx;
    s32 pick;
    u16 speed;
    u8 zero = 0;

    if (find_active_entry(owner, &idx) != 0)
    {
        partner = *(owner->entries + idx);
    }
    else
    {
        partner = *(owner->entries + ((u32)(owner->flags208 << 30) >> 31));
    }
    pick = rand_below(4, mt19937_next());
    speed = *(u16 *)((u8 *)rec + pick * 2 + 0x2E);
    start_move_to(ent, partner->posX, partner->posY, speed, zero);
    *(s32 *)(ai + 0x184) = ent->posX;
    *(s32 *)(ai + 0x188) = ent->posY;
    *out = (u32)enemy_step_wait;
}

/* Starts a guard: a random entry of the enemy's record sets unk1D4 from its byte 0x1E, the enemy
 * is marked in bit 4 of unk1D6, guard mode 1 is set in unk214, and the next handler is
 * enemy_guard_aim. */
void enemy_start_guard(struct Room *owner, struct FieldObj *ent, u32 *next)
{
    struct Record *rec = ent->ai.rec;
    s32 pick = rand_below(4, mt19937_next());

    u8 *entry = (u8 *)(pick + (u32)rec);

    ent->ai.timer = entry[0x1E];
    {
        u8 *p = &ent->ai.flags.byte;
        *p = *p | 0x10;
    }
    *(u32 *)((u8 *)ent + 0x20C) = (*(u32 *)((u8 *)ent + 0x20C) & 0xFFFC7FFF) | 0x8000;
    {
        u8 *p = &ent->flags.bytes.b20F;
        *p = *p | 4;
    }
    ent->flags.bits.state = 1;
    next[0] = (u32)enemy_guard_aim;
}

/* Picks a random distance from the wander table and a random step count, walks the enemy to the edge of
 * its box with wander_to_edge, then hands over to enemy_seek_partner. The step counts sit at +0x30 of the
 * table. */
void enemy_wander_to_edge(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u16 *table = ent->ai.params.wander.speed;
    s32 distIdx = rand_below(4, mt19937_next());
    u16 speed = table[distIdx];
    s32 stepsIdx = rand_below(2, mt19937_next());
    u16 steps = *(u16 *)((u8 *)table + stepsIdx * 2 + 0x30);

    wander_to_edge(ent, steps, speed);
    ent->flags.bits.state = 3;
    out[0] = (u32)enemy_seek_partner;
}

/* Puts the enemy into its idle state: sets the idle flag (unk33E bit 4, which enemy_release_body clears),
 * reloads its record fields, and makes run_state_handler its update, with enemy_wander_to_edge as the step. */
void enemy_go_idle(struct Room *owner, struct FieldObj *ent)
{
    ((struct Flags8 *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->ai.state = run_state_handler;
    ent->ai.handler[0] = enemy_wander_to_edge;
}

/* Waits for the enemy's step to end (step_pos_xy_plain returns 0), then sets the next state to
 * enemy_move_home in out[0]. */
void enemy_step_wait(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    if (step_pos_xy_plain(ent) == 0)
    {
        out[0] = (u32)enemy_move_home;
    }
}

/* Picks one of the record's four speeds at random, then starts the enemy moving back to its home
   point at that speed. Once there it switches to enemy_home_step. */
void enemy_move_home(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    struct Record *rec = ent->ai.rec;
    s32 pick = rand_below(4, mt19937_next());
    u16 speed = *(u16 *)((u8 *)rec + pick * 2 + 0x36);
    start_move_to(ent, ent->homeX, ent->homeY, speed, (u8)0);
    *out = (u32)enemy_home_step;
}

/* Move handler for the way back home: once the enemy has stepped to its home point (step_pos_xy_plain
 * returns 0), it takes its wait time from the record, goes to tick_store, and sets enemy_wander_to_edge as
 * the state after that. */
void enemy_home_step(struct Room *owner, struct FieldObj *ent, u32 *states)
{
    struct Record *rec = ent->ai.rec;

    if (step_pos_xy_plain(ent) == 0)
    {
        ent->ai.waitTimer = rec->unk3E;
        states[0] = (u32)tick_store;
        states[3] = (u32)enemy_wander_to_edge;
    }
}

/* Undoes enemy_go_idle: clears unk33E bit 4, reloads the enemy's record fields and hit box for
   mode 0, clears its body's flags (clear_obj_flags) and its own (movement mode 0, unk20C bits 5-7,
   unk20F bit 2; unk20E bit 2 set), detaches its sprite link and runs enemy_zone_pick under
   run_state_handler. */
void enemy_release_body(struct Room *owner, struct FieldObj *ent)
{
    ((struct Flags8 *)&ent->u.enemy.flags.bytes.b33E)->bit4 = 0;
    load_record_fields(ent, 0);
    load_hit_box_words(ent, 0);
    clear_obj_flags(ent->u.enemy.body);
    ent->flags.bits.state = 0;
    ((struct Flags8 *)&ent->flags.bytes.b20C)->bit7 = 0;
    ((struct Flags8 *)&ent->flags.bytes.b20C)->bit6 = 0;
    ((struct Flags8 *)&ent->flags.bytes.b20C)->bit5 = 0;
    obj_set_sprite_link((struct FieldObj *)ent, 0);
    ((struct Flags8 *)&ent->flags.bytes.b20F)->bit2 = 0;
    ent->flags.bits.unk20E_2 = 1;
    ent->ai.state = run_state_handler;
    ent->ai.handler[0] = enemy_zone_pick;
}

/* Makes the enemy's body jump onto the active partner's position: a long leap (0x39 units ahead of the
   partner when both partners are in state 4), otherwise a short one (0x20 ahead). The jump is skipped if
   the landing tile is solid or the body would hit something. On success the body is activated, linked to
   the sprite, and the jump's end callback (enemy_timer_expire) is returned in out. */
void enemy_jump_partner(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 *ai = (u8 *)ent->u.enemy.body + 0x58;
    struct FieldObj *body = ent->u.enemy.body;
    struct FieldObj *partner;
    u8 idx;
    u8 *slot;
    u32 index;
    s32 landZ;
    s32 tileB;
    s32 tileC;
    u8 blocked;
    u8 solid;

    slot = &idx;
    if (find_active_entry(owner, slot) == 0)
        index = (u32)(owner->flags208 << 30) >> 31;
    else
        index = idx;
    *slot = index;
    partner = *(owner->entries + idx);
    if (((s16)((struct FieldObj *)owner->subA)->action) == 4 &&
        ((s16)((struct FieldObj *)owner->subB)->action) == 4)
    {
        blocked = *((u8 * (*)(u8 *, s32, s32, s32 *, s32 *, s32 *, SlotFlagArg, SlotFlagArg)) tile_query)(
                      ((u8 *)ent->map), partner->posX + partner->speedX * 0x39,
                      partner->posY + partner->speedY * 0x39, &landZ, &tileB, &tileC, (u8)0, (u8)1) &
                  0x80;
        if (blocked)
            return;
        blocked = probe_body_hit((struct FieldObj *)owner, ent, partner->posX + partner->speedX * 0x39,
                                 partner->posY + partner->speedY * 0x39, landZ, 1, NULL);
        if (blocked)
            return;
        obj_set_or_add_pos((struct FieldObj *)body, partner->posX + partner->speedX * 0x39,
                           partner->posY + partner->speedY * 0x39, landZ, 1, 0);
    }
    else
    {
        solid = *((u8 * (*)(u8 *, s32, s32, s32 *, s32 *, s32 *, SlotFlagArg, SlotFlagArg)) tile_query)(
                    ((u8 *)ent->map), partner->posX + partner->speedX * 0x20,
                    partner->posY + partner->speedY * 0x20, &landZ, &tileB, &tileC, (u8)0, (u8)1) &
                0x80;
        if (solid)
            return;
        blocked = probe_body_hit((struct FieldObj *)owner, ent, partner->posX + partner->speedX * 0x20,
                                 partner->posY + partner->speedY * 0x20, landZ, 1, NULL);
        if (blocked)
            return;
        obj_set_or_add_pos((struct FieldObj *)body, partner->posX + partner->speedX * 0x20,
                           partner->posY + partner->speedY * 0x20, landZ, 1, 0);
    }
    body->sprite->mirror.bits.vflip = 1;
    *(s32 *)(ai + 0x188) = partner->posY;
    ent->u.enemy.body->flags.bits.stoppedByTiles = 0;
    obj_set_active((struct FieldObj *)ent->u.enemy.body, 1);
    obj_set_sprite_link((struct FieldObj *)ent->u.enemy.body, 1);
    ent->u.enemy.body->flags.bits.state = 1;
    obj_load_record(ent->u.enemy.body->sprite, 1, -1, NULL, 0);
    sprite_step_e6a0(ent->u.enemy.body->sprite);
    ent->u.enemy.body->ai.vecY = ent->u.enemy.body->prevSpriteY;
    *(u16 *)(ai + 0x17C) = 0;
    *out = (u32)enemy_timer_expire;
}

void enemy_move_checked(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct RecSensor rs;
    struct FieldObj *partner;
    u8 idx;
    u8 *slot;
    u32 index;
    s32 dy;
    u16 wait;
    u16 time;
    u8 blocked;

    slot = &idx;
    if (find_active_entry(owner, slot) == 0)
    {
        index = (u32)(owner->flags208 << 30) >> 31;
    }
    else
    {
        index = idx;
    }
    *slot = index;
    partner = *(owner->entries + idx);
    ent->posX = ent->u.enemy.body->posX;
    ent->posY = ent->u.enemy.body->posY;
    ent->posZ = ent->u.enemy.body->posZ;
    dy = ent->u.enemy.body->homeY - partner->posY;
    if (dy >= 0)
    {
        dy += 0xA000;
        ent->zOffset = partner->zOffset + dy;
    }
    else
    {
        ent->zOffset = partner->zOffset + 0xA000;
    }
    rs.rec = *(struct Record **)(ai + 0x158);
    rs.sensor = *(void **)(ai + 0x15C);
    ent->moveStepZ = *(u16 *)((u8 *)rs.rec + 0x30);
    wait = *(u16 *)((u8 *)rs.rec + 0x2E);
    *(u16 *)(ai + 0x17A) = wait;
    blocked =
        tile_blocks_move((struct Room *)owner, ent->posX, ent->posY, ent->posZ, ent->tileBoxHeight, 1, NULL);
    if (blocked != 0)
    {
        out[0] = (u32)enemy_fall_end_state;
        return;
    }
    ((struct Flags8 *)((u8 *)ent + 0x20C))->bit7 = 1;
    ((struct Flags8 *)((u8 *)ent + 0x20C))->bit6 = 1;
    ((struct Flags8 *)((u8 *)ent + 0x20C))->bit5 = 1;
    obj_set_sprite_link((struct FieldObj *)ent, 1);
    ((struct Flags8 *)&ent->flags.bytes.b20F)->bit2 = 1;
    time = *(u16 *)((u8 *)rs.rec + 0x32);
    *(u16 *)(ai + 0x17C) = time;
    ent->moveSpeed = *(u16 *)((u8 *)rs.rec + 0x34);
    out[0] = (u32)enemy_fall_decay;
}

/* Runs the enemy's state handler, then (unless it moved on to enemy_hop_start or enemy_fall_pos)
   makes it hover: its drawn height is its hover z above posZ plus a sine bob, the bob phase advances
   by its bob speed times the sprite's animation speed, and the hover z eases by 0x60 a frame towards
   32 pixels (0x2000) above posZ. */
static inline void clamp_hover(s32 *hoverZ, struct FieldObj *ent, s32 target)
{
    s32 z;

    if (*hoverZ - ent->posZ > target)
    {
        *hoverZ -= 0x60;
        z = ent->posZ;
        if (*hoverZ - z > target)
            return;
        *hoverZ = z + target;
    }
    else
    {
        if (*hoverZ - ent->posZ >= target)
            return;
        *hoverZ += 0x60;
        z = ent->posZ;
        if (*hoverZ - z < target)
            return;
        *hoverZ = z + 0x2000;
    }
}

void enemy_update_landing(struct Room *owner, struct FieldObj *ent)
{
    EnemyFn *handler = &ent->ai.handler[0];
    EnemyFn next;
    s32 *hoverZ;
    s32 hoverHeight;
    s32 bob;
    s32 phaseStep;
    s32 bobSpeed;
    s8 animSpeed;

    (*handler)(owner, ent, handler);
    next = *handler;
    if (next == enemy_hop_start || next == enemy_fall_pos)
        return;
    hoverZ = &ent->pivotZ;
    hoverHeight = *hoverZ - ent->posZ;
    bob = gSineTable[((u32)ent->arcPos) & 0xFF] / 0x40;
    ent->zOffset = hoverHeight + bob * 2;
    bobSpeed = ent->arcStep;
    animSpeed = ent->sprite->animSpeed;
    phaseStep = animSpeed * bobSpeed + 8;
    ent->arcPos = ((phaseStep / 0x10) + ((u32)ent->arcPos)) & 0xFF;
    clamp_hover(hoverZ, ent, 0x2000);
}

/* Enemy AI state: bumps into the partner (the active entry, or the companion when there is none) with a
   random push from the enemy's wander table, then switches to waiting before the next bump. */
void enemy_start_bump(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 activeIdx;
    u8 *wanderDist;
    struct FieldObj *partner;
    u8 pick;
    u16 offset;
    u16 *entry;

    wanderDist = (u8 *)ent + 0x100;
    pick = rand_below(4, mt19937_next());
    if (find_active_entry(owner, &activeIdx) != 0)
        partner = *(owner->entries + activeIdx);
    else
        partner = *(owner->entries + (((u32)owner->flags208 << 30) >> 31));
    offset = ((u16 *)wanderDist)[rand_below(2, mt19937_next()) + 0x18];
    entry = (u16 *)(pick * 2 + (u32)wanderDist);
    collide_react((u32)owner, ent, (struct FieldObj *)partner, offset, entry[0], (s8)wanderDist[0x40],
                  (s8)wanderDist[0x41], 0x22, 0);
    ent->flags.bits.state = 3;
    ent->sprite->animSpeed = entry[4];
    *out = (u32)enemy_bump_wait;
}

/* Enemy state after enemy_start_bump: every rec->unk1A frames (counted down in unk1D4) it checks
   whether its box (0x14 x 0x22) overlaps the active brother's, and if enemy_companion_hit says
   so, goes on to enemy_aim_and_move. Otherwise it keeps moving until its steps run out, then
   waits wanderDist[0x14 + rand(4)] frames (tick_store counts unk1D2 down) and bumps again. */
void enemy_bump_wait(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 *ai = (u8 *)ent + 0x58; /* ai + 0x17A is ent->unk1D2, ai + 0x17C ent->unk1D4 */
    struct Record *rec = ent->ai.rec;
    u16 *table = ent->ai.params.wander.speed;
    struct FieldObj *brother;
    s16 box[8];
    u8 activeIdx;

    if (ent->ai.timer == 0)
    {
        if (find_active_entry(owner, &activeIdx) != 0)
        {
            brother = *(owner->entries + activeIdx);
            obj_box_mirror_to_stack(box, ent, 0x14, 0x22);
            if ((u8)boxes_overlap(box, (struct FieldObj *)ent, brother, 0x7ff, 0x7fff) != 0)
            {
                if (enemy_companion_hit(owner, ent) != 0)
                {
                    out[0] = (u32)enemy_aim_and_move;
                    return;
                }
            }
        }
        {
            u16 checkInterval = rec->unk1A;

            *(u16 *)(ai + 0x17C) = checkInterval;
        }
    }
    else
    {
        ent->ai.timer = ent->ai.timer - 1;
    }
    if (step_pos_xy_c(ent) == 0)
    {
        s32 pick = rand_below(4, mt19937_next());
        u16 wait = table[pick + 0x14];

        *(u16 *)(ai + 0x17A) = wait;
        out[0] = (u32)tick_store;
        out[3] = (u32)enemy_start_bump;
    }
}

/* Chase state, entered from enemy_bump_wait: turns to face the active brother (or the default one),
 * sets the sprite's animation speed (rec byte 0x2A + index), heads for the brother at the speed
 * rec->unk2E[index] and gives the chase rec byte 0x36 + index frames (unk1D2) in enemy_move_to_target.
 * index (ai + 0x178) is the variant 0-3 picked for the current move. */
void enemy_aim_and_move(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 *ai;
    struct Record *rec;
    struct FieldObj *brother;
    u8 activeIdx;
    u8 zero;
    u32 index;
    s32 dx;
    s32 dy;
    u32 heading;
    u16 chaseTime;
    u16 speed;

    ai = (u8 *)ent + 0x58;
    rec = ent->ai.rec;
    if (find_active_entry(owner, &activeIdx) != 0)
    {
        index = activeIdx;
    }
    else
    {
        index = (u32)(owner->flags208 << 30) >> 31;
    }
    brother = *(owner->entries + index);
    dx = brother->posX - ent->posX;
    dy = brother->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        heading = ((u32)(angle_of_vector16(dx, dy) + 0x10)) >> 8;
    }
    else
    {
        heading = 0xff;
    }
    ent->heading = heading;
    ent->sprite->animSpeed = ((u8 *)rec)[*(u16 *)(ai + 0x178) + 0x2A];
    speed = (&rec->unk2E)[*(u16 *)(ai + 0x178)];
    start_move_to(ent, brother->posX, brother->posY, speed, zero = 0);
    chaseTime = ((u8 *)rec)[*(u16 *)(ai + 0x178) + 0x36];
    *(u16 *)(ai + 0x17A) = chaseTime;
    *out = (u32)enemy_move_to_target;
}

/* Chooses the enemy's next state while it moves toward its target. Its probe box is checked against the active
 * partner's box: clear of it, the enemy starts a hop; still touching it, the enemy keeps stepping until its
 * counter (enemy+0x1D2) runs out, then it aims and moves. Writes the new state through stateOut. */
void enemy_move_to_target(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct FieldObj *partner;

    struct
    {
        s16 box[8];
        u8 idx;
    } probe;

    u32 partnerIdx;
    register u8 *arg asm("r1");

    arg = (u8 *)&probe;
    arg += 16;
    if (find_active_entry(owner, arg) != 0)
    {
        u8 *ip = &probe.idx;

        partnerIdx = *ip;
    }
    else
        partnerIdx = (u32)(owner->flags208 << 30) >> 31;
    partner = *(owner->entries + partnerIdx);
    obj_box_mirror_to_stack(probe.box, ent, 0x14, 0x26);
    if ((u8)boxes_overlap(probe.box, (struct FieldObj *)ent, partner, 0x7FFF, 0x7FFF) == 0)
        *stateOut = (u32)enemy_hop_start;
    else
    {
        u16 *counter = (u16 *)(ai + 0x17A);
        int value = *counter - 1;
        *counter = value;
        if ((u16)value != 0 && step_pos_xy_plain(ent) != 0)
            return;
        *stateOut = (u32)enemy_aim_and_move;
    }
}

/* Starts a hop toward the partner the enemy is after (the active entry's, else the one the owner's
 * flag picks): walks to it at the record's speed for this index, rises by the record's hop height,
 * turns to face its velocity, saves its home position, and hands off to enemy_fall_pos. */
void enemy_hop_start(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct Record *rec = ent->ai.rec;
    struct FieldObj *partner;
    u8 activeIdx;
    u32 index;
    u16 speed;
    u8 kind;
    u8 zero = 0;
    s32 (*divFn)(s32, s32);
    s32 dir8;

    if (find_active_entry(owner, &activeIdx) != 0)
    {
        index = activeIdx;
    }
    else
    {
        index = (u32)(owner->flags208 << 30) >> 31;
    }
    partner = *(owner->entries + index);
    speed = *(u16 *)((u8 *)rec + *(u16 *)(ai + 0x178) * 2 + 0x3E);
    start_move_to(ent, partner->posX, partner->posY, speed, zero);
    kind = *((u8 *)rec + *(u16 *)(ai + 0x178) + 0x3A);
    start_z_move(ent, ent->posZ + ent->zOffset + (kind << 8), speed, 0, 0);
    divFn = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    if ((ent->speedX | ent->speedY) != 0)
    {
        dir8 = ((angle_of_vector16(ent->speedX, ent->speedY) + 0x1000) >> 13) & 7;
    }
    else
    {
        dir8 = -1;
    }
    kind = divFn(dir8, 2);
    if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2) != kind)
    {
        obj_set_cell_coord((struct FieldObj *)ent, kind, 0);
    }
    ent->flags.bits.state = 0;
    *(s32 *)(ai + 0x184) = ent->posX;
    *(s32 *)(ai + 0x188) = ent->posY;
    *(s32 *)(ai + 0x18C) = ent->posZ;
    *(s32 *)(ai + 0x190) = ent->zOffset;
    *out = (u32)enemy_fall_pos;
}

/* Hop back home: turns to face its home spot (homeX/homeY, saved by enemy_hop_start where the hop
 * began), moves back to it in 3D (homeZ + homeDZ, at the speed rec->unk4A[index]), takes sprite
 * mode 4 with the animation speed rec->unk46 and goes on to enemy_z_fall_step. As the original
 * does, index and the home spot are read through ent + 0x58 (ai + 0x178 = index, ai + 0x184 = homeX). */
void enemy_hop_3d(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct Record *rec = ent->ai.rec;
    s32 dx = ent->homeX - ent->posX;
    s32 dy = ent->homeY - ent->posY;
    u32 heading;
    u16 speed;
    u8 zero;

    if ((dx | dy) != 0)
    {
        heading = ((u32)(angle_of_vector16(dx, dy) + 0x10)) >> 8;
    }
    else
    {
        heading = 0xff;
    }
    ent->heading = heading;
    speed = *(u16 *)((u8 *)rec + *(u16 *)(ai + 0x178) * 2 + 0x4A);
    start_move_to_3d(ent, *(s32 *)(ai + 0x184), *(s32 *)(ai + 0x188),
                     *(s32 *)(ai + 0x18C) + *(s32 *)(ai + 0x190), speed, zero = 0);
    ent->flags.bits.state = 4;
    ent->sprite->animSpeed = rec->unk46;
    *out = (u32)enemy_z_fall_step;
}

/* Enemy state after a collision: picks a random kick from its table (at +0x100) and collides
 * with a partner from the party, then sets its cell coordinate and its sprite action from the
 * kick's entries, switches to mode 3 and moves on to enemy_idle_walk. */
void enemy_collide_settle(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 partyIdx;
    u8 *table;
    struct FieldObj *partner;
    u8 pick;
    u16 *kick;

    table = (u8 *)ent + 0x100;
    pick = rand_below(4, mt19937_next());
    if (find_active_entry(owner, &partyIdx) != 0)
        partner = *(owner->entries + partyIdx);
    else
        partner = *(owner->entries + (((u32)owner->flags208 << 30) >> 31));
    kick = (u16 *)(pick * 2 + (u32)table);
    collide_react((u32)owner, ent, (struct FieldObj *)partner, kick[0x18], kick[0], (s8)table[0x40],
                  (s8)table[0x41], 0x22, 0);
    obj_set_cell_coord((struct FieldObj *)ent,
                       gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                                       (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8],
                       0);
    ent->flags.bits.state = 3;
    ent->sprite->animSpeed = kick[4];
    ent->sprite->flags.bits.mode = 0;
    *out = (u32)enemy_idle_walk;
}

/*
 * Enemy state while it wanders (set up by enemy_collide_settle): every rec->unk1A frames
 * (counted down in unk1D4) it checks whether it touches the active brother, and if so goes
 * on to enemy_pose_a. Otherwise it keeps walking until its steps run out, then waits:
 * 40% of the time standing still (cell +0x10) for the record's byte at 0x4A + rand(4)
 * frames, else for wanderDist[0x14 + rand(4)] frames; then enemy_collide_settle again.
 */
void enemy_idle_walk(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u8 *ai = (u8 *)ent + 0x58; /* ai + 0x158 is ent->rec, ai + 0x17A ent->unk1D2 */
    struct Record *rec = ent->ai.rec;
    u16 *table = ent->ai.params.wander.speed;
    u16 *checkTimer = &ent->ai.timer;
    u32 roll;

    if (*checkTimer == 0)
    {
        if ((u8)enemy_touches_companion_oriented(owner, ent) != 0)
        {
            out[0] = (u32)enemy_pose_a;
            return;
        }
        *checkTimer = rec->unk1A;
    }
    else
    {
        (*checkTimer)--;
    }
    if (step_pos_xy_c(ent) != 0)
    {
        return;
    }
    roll = rand_below(100, mt19937_next());
    if (roll > 59)
    {
        s32 pick = rand_below(4, mt19937_next());
        u16 wait = *(u8 *)(pick + *(u32 *)(ai + 0x158) + 0x4A);

        *(u16 *)(ai + 0x17A) = wait;
        /* the standing cell for (unk216 bits 2-3, direction) */
        obj_set_cell_coord((struct FieldObj *)ent,
                           gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                                           (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8] +
                               0x10,
                           0);
        ent->flags.bits.state = 1;
        ent->sprite->flags.bits.mode = 0;
    }
    else
    {
        s32 pick = rand_below(4, mt19937_next());
        u16 wait = table[pick + 0x14];

        *(u16 *)(ai + 0x17A) = wait;
        obj_refresh_sub_attr((struct FieldObj *)ent);
        ent->flags.bits.state = 0;
    }
    /* tick_store counts unk1D2 down, then switches to out[3] */
    out[0] = (u32)tick_store;
    out[3] = (u32)enemy_collide_settle;
}

/* Enemy state entered when it touches the active brother (from enemy_idle_walk): picks one of
 * four pose variants (index), plays the pose cell (+4) once at the record's speed for that
 * variant, flags the pose as running (unk1D6 bit 0) and hands over to enemy_face_owner. */
void enemy_pose_a(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    struct Record *rec = ent->ai.rec;
    s32 variant = rand_below(4, mt19937_next());
    u16 *variantIndex = &ent->ai.index;

    *variantIndex = variant;
    /* the pose cell for (unk216 bits 2-3, direction) */
    obj_set_cell_coord((struct FieldObj *)ent,
                       gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                                       (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8] +
                           4,
                       0);
    ent->flags.bits.state = 4;
    ent->sprite->flags.bits.mode = 1;
    /* animation speed: the record's byte at 0x22 + variant */
    ent->sprite->animSpeed = *((u8 *)(*variantIndex + (u32)rec) + 0x22);
    ((struct Flags8 *)&ent->ai.flags.byte)->bit0 = 1;
    ent->flags.bits.unk20D_2 = 0;
    out[0] = (u32)enemy_face_owner;
}

/*
 * Enemy state after enemy_pose_a, in two phases. While unk1D6 bit 0 is set it waits for the pose
 * animation to end (sprite flag 8), then loads a wait time (the record's s8 at 0x26 + index) and
 * plays the next animation. Once the wait has run out it turns towards the targeted brother (the
 * active one, else the one bit 1 of the owner's flags208 picks): sideways when he is farther away in
 * x than in y (direction 2 right / 6 left, mirrored for left), else up (0) or down (4); then plays
 * that direction's animation and moves on to enemy_place_on_owner.
 */
void enemy_face_owner(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u32 recBase = (u32)ent->ai.rec;
    struct FieldObj *target;
    u8 activeIndex;
    s32 targetIndex;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    s32 down;
    struct Mode3 *direction;

    if (((struct Flags8 *)&ent->ai.flags.byte)->bit0 != 0)
    {
        if (ent->sprite->flags.bits.animDone)
        {
            ent->ai.waitTimer = *(s8 *)((ent->ai.index + recBase) + 0x26);
            /* the animation cell for (unk216 bits 2-3, direction) */
            obj_set_cell_coord((struct FieldObj *)ent,
                               gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                                               (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8] +
                                   8,
                               0);
            ent->sprite->flags.bits.mode = 0;
            ((struct Flags8 *)&ent->ai.flags.byte)->bit0 = 0;
        }
    }
    else if (--ent->ai.waitTimer == 0)
    {
        if (find_active_entry(owner, &activeIndex) != 0)
            targetIndex = activeIndex;
        else
            targetIndex = ((u32)owner->flags208 << 30) >> 31;
        /* owner->party[targetIndex] */
        target = *(struct FieldObj **)((targetIndex << 2) + (u32)owner + 0x28);
        dx = target->posX - ent->posX;
        dy = target->posY - ent->posY;
        absDx = dx;
        if (dx < 0)
            absDx = -dx;
        absDy = dy;
        if (dy < 0)
            absDy = -dy;
        if (absDx > absDy)
        {
            ent->sprite->anim = 1;
            ent->sprite->mirror.bits.flip = dx >> 31;
            ((struct Mode3 *)&ent->touch.bytes.b24)->mode = dx < 0 ? 6 : 2;
        }
        else
        {
            /* dy >= 0: down (direction 4, sprite row 2), else up (0) */
            ent->sprite->anim = ((~dy) >> 31) & 2;
            down = 4;
            direction = (struct Mode3 *)&ent->touch.bytes.b24;
            direction->mode = ((~dy) >> 31) & down;
        }
        obj_set_cell_coord((struct FieldObj *)ent,
                           gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                                           (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8] +
                               0xC,
                           0);
        ent->flags.bits.state = 1;
        ent->sprite->flags.bits.mode = 1;
        out[0] = (u32)enemy_place_on_owner;
    }
}

/*
 * Once the enemy's animation has reached its end (sprite flag 8), releases its body in front
 * of it (above, right, at, or left of it, by its facing direction), gives the body a random
 * one of four looks and starts its swing (centre at its position, zero radii and angles),
 * loads the swing timer from the record and hands over to enemy_after_step_906c.
 */
void enemy_place_on_owner(struct Room *owner, struct FieldObj *ent, u32 *out)
{
    u16 *ai = (u16 *)((u8 *)ent + 0x58); /* ai[0xBC] is ent->index, ai[0xBD] ent->unk1D2 */
    struct Record *rec = ent->ai.rec;
    u16 *table = ent->ai.params.wander.speed;
    struct FieldObj *body = ent->u.enemy.body;
    s32 facing;
    s32 pick;
    u16 timer;

    if (!ent->sprite->flags.bits.animDone)
    {
        return;
    }
    enemy_place_body_quadrant(body);
    /* direction 0-7 (unk24 & 7) to a quarter: 0 up, 1 right, 2 down, 3 left */
    facing = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)ent->touch.bytes.b24 << 29) >> 29, 2);
    switch (facing)
    {
    case 0:
        obj_set_or_add_pos((struct FieldObj *)body, ent->posX, ent->posY - ent->boxDepth,
                           ent->posZ + ent->zOffset + 0x800, 1, 0);
        break;
    case 1:
        obj_set_or_add_pos((struct FieldObj *)body, ent->posX + 0xA00, ent->posY,
                           ent->posZ + ent->zOffset + 0x800, 1, 0);
        break;
    case 2:
        obj_set_or_add_pos((struct FieldObj *)body, ent->posX, ent->posY, ent->posZ + ent->zOffset + 0x800, 1,
                           0);
        break;
    case 3:
        obj_set_or_add_pos((struct FieldObj *)body, ent->posX - 0xA00, ent->posY,
                           ent->posZ + ent->zOffset + 0x800, 1, 0);
        break;
    }
    obj_set_active((struct FieldObj *)body, 1);
    obj_set_sprite_link((struct FieldObj *)body, 1);
    pick = rand_below(4, mt19937_next());
    body->sprite->animSpeed = table[pick + 4];

    /* swing: centre where the body is, radii and angles from zero */
    body->pivotX = body->posX;
    body->pivotY = body->posY;
    body->pivotZ = body->posZ;
    body->arcPos = 0;
    body->arcAngle = 0;
    body->axisAStep = 0x100;
    body->axisBStep = 0x180;
    body->axisEOffset = 0;
    body->axisETarget = 0;
    body->axisCStep = 0xC0;
    body->axisDStep = 0x140;

    /* swing timer: the record's u16 at 0x2A for this enemy's index */
    timer = *(u16 *)((u8 *)rec + ai[0xBC] * 2 + 0x2A);
    ai[0xBD] = timer;
    obj_set_cell_coord((struct FieldObj *)ent,
                       gFrameAttrTable[((((u32)ent->flags.bytes.b216 << 28) >> 30) << 4) +
                                       (((u32)ent->touch.bytes.b24 << 29) >> 29) + 8] +
                           0x10,
                       0);
    ent->flags.bits.state = 1;
    ent->sprite->flags.bits.mode = 0;
    *out = (u32)enemy_after_step_906c;
}

/* The enemy's released body homes in on the active brother on a swinging path: its swing centre
   moves towards him (higher up unless a brother is in state 4) while the body circles the
   centre on an ellipse whose radii grow and shrink. Touching a brother in state 5, or the swing
   timer running out, hands over to bump_attack_enemy_move_3d_step; with no active brother the
   enemy waits and settles. */
void enemy_after_step_906c(struct Room *owner, struct FieldObj *ent, u32 *next)
{
    u8 zero = 0;
    u8 *ai = (u8 *)ent + 0x58;
    struct Record *rec = ent->ai.rec;
    u16 *table = ent->ai.params.wander.speed;
    struct FieldObj *body = ent->u.enemy.body;
    struct FieldObj *target;
    u8 targetIdx;
    u16 speed;
    s32 targetZ;
    s32 rateX;
    s32 rateY;
    s32 distX;
    s32 distY;

    /* no active brother: wait, then settle */
    if (find_active_entry(owner, &targetIdx) == 0)
    {
        ent->ai.waitTimer = table[ent->ai.index + 0x14];
        next[0] = (u32)tick_store;
        next[3] = (u32)enemy_collide_settle;
        return;
    }
    target = *(owner->entries + targetIdx);
    /* the body touches a brother in state 5: fast turn rates, go on with the body step */
    if (widths_overlap_x(body, (struct FieldObj *)target) != 0 &&
        heights_overlap_y(body, (struct FieldObj *)target) != 0 && ((s16)target->action) == 5)
    {
        body->axisCStep = 0x500;
        body->axisDStep = 0x500;
        body->flags.bits.stoppedByTiles = 0;
        next[0] = (u32)bump_attack_enemy_move_3d_step;
    }
    else
    {
        /* target height and speed depend on whether a brother is in state 4 */
        if (((s16)((struct FieldObj *)owner->subA)->action) != 4 &&
            ((s16)((struct FieldObj *)owner->subB)->action) != 4)
        {
            targetZ =
                ((struct FieldObj *)owner->subA)->posZ + ((struct FieldObj *)owner->subA)->zOffset + 0x2900;
            speed = *(u16 *)((u8 *)((u16 *)rec + *(u16 *)(ai + 0x178)) + 0x3A);
        }
        else
        {
            targetZ = ((struct FieldObj *)owner->subA)->posZ + ((struct FieldObj *)owner->subA)->zOffset;
            speed = *(u16 *)((u8 *)((u16 *)rec + *(u16 *)(ai + 0x178)) + 0x32);
        }
        /* the radius rates follow the speed and keep their sign */
        rateX = speed;
        if ((s16)body->axisAStep < 0)
        {
            rateX = -rateX;
        }
        body->axisAStep = rateX;
        rateY = speed + 0x80;
        if ((s16)body->axisBStep < 0)
        {
            rateY = -rateY;
        }
        body->axisBStep = rateY;

        /* the angle along the longer axis to the brother turns faster */
        distX = target->posX - body->posX;
        if (distX < 0)
        {
            distX = -distX;
        }
        distY = target->posY - body->posY;
        if (distY < 0)
        {
            distY = -distY;
        }
        if (distX >= distY)
        {
            body->axisCStep = 0x140;
            body->axisDStep = 0xC0;
        }
        else
        {
            body->axisCStep = 0xC0;
            body->axisDStep = 0x140;
        }
        start_move_to_3d(body, target->posX, target->posY, targetZ, speed, zero);

        /* move the centre along, then place the body on the ellipse around it */
        body->moveStepX = body->speedX;
        body->moveStepY = body->speedY;
        body->gravity = body->moveStepZ << 1;
        body->pivotX += (s16)body->moveStepX;
        body->pivotY += (s16)body->moveStepY;
        body->pivotZ += body->gravity;
        {
            s32 cosX;
            s32 sinY;

            cosX = gCosineTable[((s32)((u32)body->axisEOffset) / 0x100) & 0xFF] / 0x40;
            sinY = gSineTable[((s32)((u32)body->axisETarget) / 0x100) & 0xFF] / 0x40;
            body->posX =
                body->pivotX + cosX * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)body->arcPos), 0x100);
            body->posY = body->pivotY +
                         sinY * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)body->arcAngle), 0x100);
        }
        body->zOffset += body->gravity;
        body->axisEOffset = ((((s32)((u32)body->axisEOffset) + (s16)body->axisCStep) / 0x100) & 0xFF) << 8;
        body->axisETarget = ((((s32)((u32)body->axisETarget) + (s16)body->axisDStep) / 0x100) & 0xFF) << 8;
        /* the radii bounce between 0 and 22 * speed */
        body->arcPos += (s16)body->axisAStep;
        if ((s32)((u32)body->arcPos) < 0 || (s32)((u32)body->arcPos) > speed * 0x16)
        {
            ((struct MotionBits *)&body->move.bytes.b2B5)->xMode = 1;
        }
        body->arcAngle += (s16)body->axisBStep;
        if ((s32)((u32)body->arcAngle) < 0 || (s32)((u32)body->arcAngle) > speed * 0x16)
        {
            ((struct MotionBits *)&body->move.bytes.b2B5)->yMode = 1;
        }
        if (((struct MotionBits *)&body->move.bytes.b2B5)->xMode != 0)
        {
            body->axisAStep = -body->axisAStep;
            ((struct MotionBits *)&body->move.bytes.b2B5)->xMode = 0;
        }
        if (((struct MotionBits *)&body->move.bytes.b2B5)->yMode != 0)
        {
            body->axisBStep = -body->axisBStep;
            ((struct MotionBits *)&body->move.bytes.b2B5)->yMode = 0;
        }
        if ((body->flags.bytes.b20C & 1) == 0)
        {
            obj_set_sprite_link((struct FieldObj *)body, 0);
            ent->flags.bits.unk20D_2 = 1;
            next[0] = (u32)enemy_collide_settle;
        }

        body->speedX = body->posX - body->prev.posX;
        body->speedY = body->posY - body->prev.posY;
        /* when the swing timer runs out: recentre the swing, reset radii, angles and rates */
        if (--*(u16 *)(ai + 0x17A) != 0)
        {
            return;
        }
        body->pivotX = body->posX;
        body->pivotY = body->posY;
        body->arcPos = 0;
        body->arcAngle = 0;
        body->axisAStep = 0x100;
        body->axisBStep = 0x100;
        body->axisEOffset = 0;
        body->axisETarget = 0;
        body->axisCStep = 0x500;
        body->axisDStep = 0x500;
        body->flags.bits.stoppedByTiles = 0;
        next[0] = (u32)bump_attack_enemy_move_3d_step;
    }
}

/* One frame of a bump-attack enemy's 3D move: the position orbits its base point on the two
   angle-driven ellipses (amplitude unk2F0/unk2F4, angles unk328/unk32C), the amplitude and angle
   speeds grow by the record's rise step, and when the height progress passes 0x13FFF the enemy is
   deactivated and settles. */
void bump_attack_enemy_move_3d_step(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    struct FieldObj *body;
    s32 cosScaled;
    s32 sinScaled;
    u16 riseStep;

    body = ent->u.enemy.body;
    cosScaled = gCosineTable[((s32)((u32)body->axisEOffset) / 0x100) & 0xFF] / 0x40;
    sinScaled = gSineTable[((s32)((u32)body->axisETarget) / 0x100) & 0xFF] / 0x40;
    body->posX =
        body->pivotX + cosScaled * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)body->arcPos), 0x100);
    body->posY =
        body->pivotY + sinScaled * MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)body->arcAngle), 0x100);
    riseStep = *(u16 *)(body->ai.index * 2 + (u32)body->ai.rec + 0x42);
    body->zOffset += riseStep;
    body->axisAStep = riseStep;
    body->axisBStep = riseStep + 0x80;
    body->arcPos += (s16)body->axisAStep;
    if ((s32)((u32)body->arcPos) < 0 || (s32)((u32)body->arcPos) > riseStep + 0xC00)
    {
        body->arcPos = riseStep + 0xC00;
    }
    body->arcAngle += (s16)body->axisBStep;
    if ((s32)((u32)body->arcAngle) < 0 || (s32)((u32)body->arcAngle) > riseStep + 0xC00)
    {
        body->arcAngle = riseStep + 0xC00;
    }
    body->axisEOffset += (s16)body->axisCStep;
    if ((s32)((u32)body->axisEOffset) > 0xFF00)
    {
        body->axisEOffset = 0;
    }
    body->axisETarget += (s16)body->axisDStep;
    if ((s32)((u32)body->axisETarget) > 0xFF00)
    {
        body->axisETarget = 0;
    }
    body->speedX = body->posX - body->prev.posX;
    body->speedY = body->posY - body->prev.posY;
    if (body->zOffset > 0x13FFF)
    {
        obj_set_active((struct FieldObj *)body, 0);
        obj_set_sprite_link((struct FieldObj *)body, 0);
        {
            u8 *p = &ent->flags.bytes.b20D;
            *p = *p | 4;
        }
        *stateOut = (u32)enemy_collide_settle;
    }
}

/* Puts the object `part` next to the enemy it is linked to (part->body), on the side that enemy
 * faces: gFrameAttrTable turns its facing (unk24 bits 0-2) into a quarter, 0 up, 1 right,
 * 2 down, 3 left. Up is part->unk276 above it; the heights are above the enemy's own (posZ +
 * unk18), 0x900 up/down, 0xF00 at the sides. */
void enemy_place_body_quadrant(struct FieldObj *part)
{
    struct FieldObj *carrier;
    u8 quarter;

    carrier = part->u.enemy.body;
    quarter = gFrameAttrTable[((((u32)carrier->flags.bytes.b216 << 28) >> 30) << 4) +
                              (((u32)carrier->touch.bytes.b24 << 29) >> 29) + 8];
    switch (quarter)
    {
    case 0:
        obj_set_or_add_pos((struct FieldObj *)part, carrier->posX, carrier->posY - part->boxDepth,
                           carrier->posZ + carrier->zOffset + 0x900, 1, 0);
        break;
    case 1:
        obj_set_or_add_pos((struct FieldObj *)part, carrier->posX + 0xA00, carrier->posY + 0x500,
                           carrier->posZ + carrier->zOffset + 0xF00, 1, 0);
        break;
    case 2:
        obj_set_or_add_pos((struct FieldObj *)part, carrier->posX, carrier->posY + 0x300,
                           carrier->posZ + carrier->zOffset + 0x900, 1, 0);
        break;
    case 3:
        obj_set_or_add_pos((struct FieldObj *)part, carrier->posX - 0xA00, carrier->posY + 0x500,
                           carrier->posZ + carrier->zOffset + 0xF00, 1, 0);
        break;
    }
}

/* Returns 1 when the enemy's oriented hit box overlaps the owner's active companion (the entry
   find_active_entry picks), 0 when there is no active companion or they don't overlap. */
u32 enemy_touches_companion_oriented(struct Room *owner, struct FieldObj *ent)
{
    s16 box[8];
    u8 activeIdx;
    struct FieldObj *partner;
    u32 touching;

    if (find_active_entry(owner, &activeIdx) == 0)
    {
        return 0;
    }
    partner = *(owner->entries + activeIdx);
    load_box_oriented(box, ent, 0x11, 0x1C);
    touching = boxes_overlap_oriented(box, (struct FieldObj *)ent, partner, box[4], box[5]);
    if ((u8)touching)
    {
        touching = 1;
    }
    return touching;
}

/* Puts the enemy to sleep: marks it dormant, clears the body's active bit, resets its record,
 * deactivates the body, and installs the idle state (run_state_handler, enemy_collide_settle). */
void enemy_go_dormant_b(struct Room *owner, struct FieldObj *ent)
{
    struct FieldObj *body;

    {
        u8 *p = &ent->u.enemy.flags.bytes.b33E;
        *p = *p | 0x10;
    }

    body = ent->u.enemy.body;
    body->flags.bits.unk20D_2 = 0;
    reset_record_fields(ent);
    enemy_deactivate_body(ent->u.enemy.body);
    ent->ai.timer = 0;
    {
        u8 *p = &ent->u.enemy.flags.bytes.b33D;
        *p = *p | 8;
    }
    ent->ai.state = run_state_handler;
    ent->ai.handler[0] = enemy_collide_settle;
}

/* Returns 1 when the enemy's hit box overlaps the active companion's box, 0 otherwise (or when no
   companion is active). */
u8 enemy_companion_hit(struct Room *owner, struct FieldObj *ent)
{
    s16 box[8];
    u8 activeIdx;
    struct FieldObj *partner;

    if (find_active_entry(owner, &activeIdx) == 0)
    {
        return 0;
    }
    partner = *(owner->entries + activeIdx);
    load_box_oriented(box, ent, 0x11, 0x1C);
    if ((u8)boxes_overlap_oriented(box, (struct FieldObj *)ent, partner, box[4], box[5]))
    {
        return 1;
    }
    return 0;
}

/* Falls the enemy home in 3D, one step per frame. When its last step is done it sets the landing
 * height (posZ + unk18), clears unk2F4, loads the wait timer (unk1D2) from the record's byte table
 * at rec + index + 0x52, then hands over to tick_store, which runs the timer out before
 * enemy_start_bump. */
void enemy_z_fall_step(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    struct Record *rec;
    u8 moving;

    rec = ent->ai.rec;
    moving = step_pos_xyz(ent);
    if (moving == 0)
    {
        ent->pivotZ = ent->posZ + ent->zOffset;
        ent->arcPos = 0;
        ent->ai.waitTimer = *(u8 *)(ent->ai.index + (u32)rec + 0x52);
        stateOut[0] = (u32)tick_store;
        stateOut[3] = (u32)enemy_start_bump;
    }
}

/* Falling state: moves the enemy by its velocity (vx, vy) each frame while z_approach brings it down
 * to its height. Then the hover centre (unk2EC) becomes posZ + unk18, the bob phase (unk2F4) is
 * cleared, and the enemy goes on to enemy_hop_3d. */
void enemy_fall_pos(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    u8 done;

    ent->posX = ent->posX + ent->speedX;
    ent->posY = ent->posY + ent->speedY;
    done = z_approach(ent);
    if (done == 0)
    {
        ent->pivotZ = ent->posZ + ent->zOffset;
        ent->arcPos = 0;
        stateOut[0] = (u32)enemy_hop_3d;
    }
}

/* Ends a bump attack: sets bit 4 of unk33E, resets the enemy's record, sets its landing height to just
 * above its current z (posZ + unk18), clears unk2F4 and unk1D4, sets unk2F8 to 0x10, and switches it
 * to enemy_update_landing with enemy_start_bump as the sub-state. */
void bump_attack_enemy_reset_idle(struct Room *owner, struct FieldObj *ent)
{
    {
        u8 *flags = &ent->u.enemy.flags.bytes.b33E;
        *flags = *flags | 0x10;
    }
    reset_record_fields(ent);
    ent->pivotZ = ent->posZ + ent->zOffset;
    ent->arcPos = 0;
    {
        u16 timer = 0x10;
        ent->arcStep = timer;
    }
    ent->ai.timer = 0;
    ent->ai.state = enemy_update_landing;
    ent->ai.handler[0] = enemy_start_bump;
}

/* Clears the body's motion flags: bit 3 of unk20D, bits 5-7 of unk20C and bit 2 of unk20F. */
void clear_obj_flags(struct FieldObj *body)
{
    body->flags.bits.stoppedByTiles = 0;
    ((struct Flags8 *)&body->flags.bytes.b20C)->bit6 = 0;
    ((struct Flags8 *)&body->flags.bytes.b20C)->bit7 = 0;
    ((struct Flags8 *)&body->flags.bytes.b20C)->bit5 = 0;
    ((struct Flags8 *)&body->flags.bytes.b20F)->bit2 = 0;
}

/* Ends a fall: the enemy goes to mode 4, the sprite's mode bits are cleared,
 * its vertical speed is set from the record's first speed, and the next state is enemy_check_axis. */
void enemy_fall_end_state(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    ent->flags.bits.state = 4;
    ent->sprite->flags.bits.mode = 0;
    ent->moveStepZ = ent->ai.rec->speeds[0];
    *stateOut = (u32)enemy_check_axis;
}

/* Enemy state while it falls: drops the height (unk18) by zspeed each frame, copies the body's unk52 into
   the body's unk1BA, and adds the gravity (unk1D2) to zspeed. When the height reaches the floor it is set
   to 0 and the state moves on to enemy_fall_end_state. */
void enemy_fall_decay(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    struct FieldObj *body;

    ent->zOffset = ent->zOffset - ent->moveStepZ;
    body = ent->u.enemy.body;
    body->ai.vecY = body->prevSpriteY;
    ent->moveStepZ += ent->ai.waitTimer;
    if (ent->zOffset <= 0)
    {
        ent->zOffset = 0;
        *stateOut = (u32)enemy_fall_end_state;
    }
}

/* Counts an enemy body's wait timer (unk1D4) up one frame and sets its unk23B to 0xF0. Once the count
 * passes 0x3B, the body is deactivated, loses its sprite link, and the enemy's state becomes
 * enemy_move_checked. */
void enemy_timer_expire(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    struct FieldObj *body;
    s32 frames;

    body = ent->u.enemy.body;
    body->spriteOfsY = 0xF0;
    frames = body->ai.timer + 1;
    body->ai.timer = frames;
    if ((u16)frames > 0x3B)
    {
        obj_set_active((struct FieldObj *)ent->u.enemy.body, 0);
        obj_set_sprite_link((struct FieldObj *)ent->u.enemy.body, 0);
        *stateOut = (u32)enemy_move_checked;
    }
}

/* When the enemy is in its zone (zone_point_code finds it, code not -1), picks one of the record's four entries at
 * random, takes its value as unk1D2, and sets the enemy to jump to its partner (mode 0). */
void enemy_zone_pick(struct Room *owner, struct FieldObj *ent, u32 *stateOut)
{
    s8 zoneHit;
    u8 pick;

    zoneHit = zone_point_code((struct Room *)owner, ent, 0);
    if (zoneHit != -1)
    {
        pick = rand_below(4, mt19937_next());
        ent->ai.waitTimer = *(u8 *)(pick + (u32)ent->ai.rec + 0x2A);
        ent->ai.index = pick;
        ent->flags.bits.state = 0;
        *stateOut = (u32)enemy_jump_partner;
    }
}

// Puts an enemy body to sleep: it goes inactive and unlinks from its sprite, its
// movement flags are cleared, and its sprite is reloaded with record 0xF.
void enemy_deactivate_body(struct FieldObj *body)
{
    obj_set_active((struct FieldObj *)body, 0);
    obj_set_sprite_link((struct FieldObj *)body, 0);
    body->flags.bits.airborne = 0;
    body->flags.bits.unk20D_6 = 0;
    body->flags.bits.stoppedByTiles = 1;
    {
        u8 *flags20E = &body->flags.bytes.b20E;
        *flags20E = *flags20E | 4;
    }
    *(u32 *)((u8 *)body + 0x20C) = (*(u32 *)((u8 *)body + 0x20C) & 0xFFFC7FFF) | 0x8000;
    {
        u8 *flags20F = &body->flags.bytes.b20F;
        *flags20F = *flags20F | 4;
    }
    obj_load_record(body->sprite, 0xF, -1, NULL, 0);
}

// Raises the enemy by its vertical speed. When its offset (unk52) falls below its height
// (unk283), it lands: flags are cleared, the sprite link is dropped and the state moves to
// enemy_zone_pick. owner is unused here.
void enemy_check_axis(struct Room *owner, struct FieldObj *enemy, u32 *nextState)
{
    s32 offY;

    enemy->zOffset = enemy->zOffset + enemy->moveStepZ;
    offY = *(s16 *)&enemy->prevSpriteY;
    if (offY < -enemy->spriteHeight)
    {
        ((struct Flags8 *)&enemy->flags.bytes.b20C)->bit7 = 0;
        ((struct Flags8 *)&enemy->flags.bytes.b20C)->bit6 = 0;
        ((struct Flags8 *)&enemy->flags.bytes.b20C)->bit5 = 0;
        obj_set_sprite_link((struct FieldObj *)enemy, 0);
        ((struct Flags8 *)&enemy->flags.bytes.b20F)->bit2 = 0;
        *nextState = (u32)enemy_zone_pick;
    }
}
