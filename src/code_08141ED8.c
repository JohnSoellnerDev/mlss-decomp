#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/owner.h"
#include "struct/mode_bits.h"
#include "struct/bits3.h"
#include "struct/behavior.h"
#include "struct/half_bit4.h"
#include "struct/sprite.h"
#include "enemy/enemy_ai_states.h"
#include "field/obj_flags.h"
#include "field/obj_settle_on_tiles.h"
#include "field/obj_state.h"
#include "gfx/sprite_parts.h"
#include "text/text_window.h"
#include "enemy/enemy_motion.h"
#include "struct/enemy.h"

struct HalfBits7
{
    u16 lo : 7;
    u16 mid2 : 2;
    u16 hi : 7;
};

struct EnemyRec
{
    u8 filler0[0x1A];
    u16 waitTimer;
    u8 filler1C[0x1E - 0x1C];
    u8 frames[4];
    u8 bobAmp;        /* amplitude of the hover bob (times sin / 64) */
    u8 filler23;
    u16 hoverHeight;  /* hover height above the ground, in 16 px units */
    u16 hoverSpeed;   /* how fast the hover height is approached, per frame */
    u8 aimFrame[4];   /* sprite frame while aiming, per variant */
    u8 aimTime[4];    /* frames spent aiming before the leap, per variant */
    u16 leapSpeed[4]; /* speed of the leap at the hero, per variant */
};

/* The record of a hovering enemy that leads a group (enemy_state_run_move); bobSpeed goes to
 * Actor.hopStep. */
struct HoverRec
{
    u8 bobAmp;        /* amplitude of the hover bob (times sin / 64) */
    u8 bobSpeed;
    u16 hoverHeight;  /* hover height above the ground, in 16 px units */
    u16 hoverSpeed;   /* how fast the hover height is approached, per frame */
};

struct Bits4
{
    u8 low4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct Bits1
{
    u8 bit0 : 1;
    u8 field1 : 2;
    u8 rest : 5;
};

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

struct ByteLo2
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 rest : 5;
};

struct Byte56
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
struct SceneObj;
u32 boxes_overlap(s16 *extents, struct SceneObj *self, struct SceneObj *other, s32 zAbove, s32 zBelow);
struct MapTile;
/* The calls below build its byte arguments in their stack slots (SlotFlagArg, see stack_arg.h). */
struct MapTile *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, ByteArg adjustArg, ByteArg flagArg);
u8 find_active_entry(u8 *pair, u8 *chosen);
struct SceneObj;
u8 point_in_box(s16 *bounds, struct SceneObj *obj, s32 zMaxIn, s32 zMinIn);

extern u8 gUnk_02000001[];

/* The step of size stepX / stepY towards the facing of obj (Actor.dir bits 0-2, clockwise from up)
 * in *dx / *dy; returns the facing, 0xFF if out of range. */
static inline u8 facing_offset(struct Enemy *obj, s32 *dx, s32 *dy, s32 stepX, s32 stepY)
{
    switch (((u32)obj->unk24 << 29) >> 29)
    {
    case 0:
        *dx = 0;
        *dy = -stepY;
        return 0;
    case 1:
        *dx = stepX;
        *dy = -stepY;
        return 1;
    case 2:
        *dx = stepX;
        *dy = 0;
        return 2;
    case 3:
        *dx = stepX;
        *dy = stepY;
        return 3;
    case 4:
        *dx = 0;
        *dy = stepY;
        return 4;
    case 5:
        *dx = -stepX;
        *dy = stepY;
        return 5;
    case 6:
        *dx = -stepX;
        *dy = 0;
        return 6;
    case 7:
        *dx = -stepX;
        *dy = -stepY;
        return 7;
    }
    return 0xFF;
}

/* Looks up the owner's active entry (find_active_entry); its index goes to *idx. */
static inline u8 active_entry(struct Owner *owner, u8 *idx)
{
    return find_active_entry((u8 *)owner, idx);
}

/* Enemy state for a hovering enemy: runs its current AI handler, then (unless it is aiming at,
 * moving to or returning from a hero) bobs it up and down on a sine wave above landZ and moves
 * landZ towards the record's hover height above the ground (posZ) at the record's hover speed. */
void enemy_state_wander_run(struct Owner *owner, struct Enemy *ent)
{
    struct EnemyRec *rec = (struct EnemyRec *)ent->rec;
    void **handler = (void **)&ent->unk1A0[0];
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

    ((void (*)(struct Owner *, struct Enemy *, void **))*handler)(owner, ent, handler);
    next = *handler;
    if (next == enemy_aim_at_partner || next == enemy_move_to_partner_3d || next == enemy_move_home_3d
        || next == enemy_z_step_done_wait)
    {
        return;
    }
    bobAmp = rec->bobAmp;
    baseZ = &ent->unk2EC;
    height = *baseZ - ent->posZ;
    bob = gSineTable[ent->unk2F4 & 0xFF] / 0x40;
    ent->unk18 = height + bobAmp * bob;
    /* the bob's phase advances with the sprite's frame */
    bobSpeed = ent->unk2F8;
    frame = ent->sprite->animSpeed;
    phaseStep = frame * bobSpeed + 8;
    ent->unk2F4 = ((phaseStep / 0x10) + ent->unk2F4) & 0xFF;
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

/* Enemy idle wait: counts the wait timer down. When it runs out, aims at the partner if one is in the sensor, else restarts the wait from the record and picks a random wander time (table entries 0x14-0x17) before moving on to wander at a random edge. */
void enemy_wait_then_wander(u8 *owner, struct Enemy *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    u16 *table = ent->wanderDist;
    struct EnemyRec *rec = (struct EnemyRec *)ent->rec;
    u16 *timer = &ent->unk1D4;
    s32 ticks = *timer;
    s32 next;

    if (ticks == 0)
    {
        if (enemy_partner_in_sensor((struct Owner *)owner, (struct Enemy *)ent))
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
    if (step_pos_xy_c((struct Obj *)ent))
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
void enemy_aim_at_partner(struct Owner *owner, struct Enemy *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    struct EnemyRec *rec = (struct EnemyRec *)ent->rec;
    u8 activeIdx;
    u32 index;
    struct Enemy *partner;
    s32 variant;
    s32 dx;
    s32 dy;
    s32 dir;
    u32 (*divide)(u32, u32);

    /* the hero in front, or the leading one (flags208 bit 1) */
    if (find_active_entry((u8 *)owner, &activeIdx) != 0)
    {
        index = activeIdx;
    }
    else
    {
        index = ((u32)owner->flags208 << 30) >> 31;
    }
    partner = ((struct Enemy **)((u8 *)owner + 0x28))[index];
    variant = rand_below(4, mt19937_next());
    ai->index = variant;
    ((struct Bits3 *)&ent->unk214)->field0 = 1;
    /* rec->aimFrame[ai->index] */
    ent->sprite->animSpeed = ((u8 *)rec)[ai->index + 0x28];
    divide = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
    dx = partner->posX - ent->posX;
    dy = partner->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        /* one of 8 directions */
        u16 angle = angle_of_vector16(dx, dy);
        dir = (((s32)(angle + 0x1000)) >> 13) & 7;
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
void enemy_move_to_partner_3d(struct Owner *owner, struct Enemy *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    struct EnemyRec *rec = (struct EnemyRec *)ent->rec;
    u8 activeIdx;
    u32 index;
    struct Enemy *partner;
    u32 (*divide)(u32, u32);
    s32 dx;
    s32 dy;
    s32 dir;
    u8 facing;

    if (ent->unk1D2 != 0)
    {
        /* the hero in front, or the leading one (flags208 bit 1) */
        if (find_active_entry((u8 *)owner, &activeIdx) != 0)
        {
            index = activeIdx;
        }
        else
        {
            index = ((u32)owner->flags208 << 30) >> 31;
        }
        partner = ((struct Enemy **)((u8 *)owner + 0x28))[index];
        divide = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
        dx = partner->posX - ent->posX;
        dy = partner->posY - ent->posY;
        if ((dx | dy) != 0)
        {
            u16 angle = angle_of_vector16(dx, dy);
            dir = (((s32)(angle + 0x1000)) >> 13) & 7;
        }
        else
        {
            dir = -1;
        }
        facing = divide(dir, 2);
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)ent->unk24 << 29) >> 29, 2) != facing)
        {
            obj_set_cell_coord((struct FieldObj *)ent, facing + 4, 0);
        }
        {
            s32 left = ai->timerB - 1;
            ai->timerB = left;
            if ((u16)left == 0)
            {
                start_move_to_3d((struct Obj *)ent, partner->posX + (partner->vx << 4), partner->posY + (partner->vy << 4),
                                 partner->posZ + partner->unk18, ((u16 *)((u8 *)rec + ai->index * 2))[0x18], (u8)0);
                ai->homeX = ent->posX;
                ai->homeY = ent->posY;
                ai->homeZ = ent->posZ;
                ai->homeDZ = ent->unk18;
                *(u8 *)&ai->flags |= ENEMY_AI_MOVING;
            }
        }
    }
    else
    {
        if (ent->unk1D6 & ENEMY_AI_MOVING)
        {
            if (step_pos_xyz((struct Obj *)ent) == 0)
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
void enemy_collide_random_kick(struct Owner *owner, struct Enemy *ent, void **out)
{
    u16 *table = ent->wanderDist;
    u8 activeSlot;
    s32 variant;
    s32 side;
    u16 speed;
    u16 kick;
    void *partner;

    variant = rand_below(4, mt19937_next());
    ((struct Bits3 *)&ent->unk214)->field0 = 4;
    {
        struct Sprite *sprite = ent->sprite;
        u16 *entry = (u16 *)((s8)variant * 2 + (u32)table);
        sprite->animSpeed = entry[4];
        speed = entry[0];
    }
    side = rand_below(2, mt19937_next());
    kick = table[side + 0x18];
    if (find_active_entry((u8 *)owner, &activeSlot) != 0)
        partner = *(void **)((u8 *)owner + activeSlot * 4 + 0x28);
    else
        partner = *(void **)((u8 *)owner + (((u32)owner->flags208 << 30) >> 31) * 4 + 0x28);
    collide_react((u32)owner, (struct Obj *)ent, partner, kick, speed, (s8)*((u8 *)table + 0x40), (s8)*((u8 *)table + 0x41), 0x22, 0);
    *out = enemy_touch_partner_or_step;
}

/* Enemy AI step: when its timer has run out and a hero touches it inside its 0x22 box on its own
 * height (or the other hero is on its height), turn to that hero (enemy_turn_to_partner); else the
 * timer restarts at the record's wait time. Meanwhile it keeps walking; once the walk ends it waits
 * a random variant's time (table[0x14..0x17]) and then kicks (enemy_collide_random_kick). */
void enemy_touch_partner_or_step(struct Owner *owner, struct Enemy *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    u16 *table = ent->wanderDist;
    u16 *timer = &ent->unk1D4;
    s32 left = *timer;
    struct Enemy *partner;
    s16 box[8];

    if (left == 0)
    {
        if (find_touching_partner(owner, ent, &partner))
        {
            obj_box_to_stack(box, (struct Enemy *)ent, 0x22, 0);
            if (point_in_box(box, (struct SceneObj *)ent, 0x7FFF, 0))
            {
                if (partner->posZ == ent->posZ)
                {
                    out[0] = enemy_turn_to_partner;
                    return;
                }
                if (partner != owner->tgtB && owner->tgtB->posZ == ent->posZ)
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
    if (step_pos_xy((struct Obj *)ent))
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
void enemy_turn_to_partner(struct Owner *owner, struct Enemy *ent, void **out)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)ent + 0x58);
    struct EnemyRec *rec = (struct EnemyRec *)ent->rec;
    u8 activeIdx;
    u32 index;
    struct Enemy *partner;
    u32 (*divide)(u32, u32);
    s32 dx;
    s32 dy;
    s32 dir8;
    u8 facing;
    s32 pick;
    u32 zero;
    u16 wait;
    u16 *variant;

    if (find_active_entry((u8 *)owner, &activeIdx) != 0)
    {
        index = activeIdx;
    }
    else
    {
        index = ((u32)owner->flags208 << 30) >> 31;
    }
    partner = ((struct Enemy **)((u8 *)owner + 0x28))[index];
    divide = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
    dx = partner->posX - ent->posX;
    dy = partner->posY - ent->posY;
    if ((dx | dy) != 0)
    {
        u16 angle = angle_of_vector16(dx, dy);
        dir8 = (((s32)(angle + 0x1000)) >> 13) & 7;
    }
    else
    {
        dir8 = -1;
    }
    facing = divide(dir8, 2);
    if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((u32)ent->unk24 << 29) >> 29, 2) != facing)
    {
        obj_set_cell_coord((struct FieldObj *)ent, facing, 0);
    }
    pick = rand_below(4, mt19937_next());
    variant = &ai->index;
    zero = 0;
    *variant = pick;
    wait = ((u8 *)rec)[*variant + 0x26];
    ai->timerB = wait;
    ((struct Bits3 *)&ent->unk214)->field0 = 1;
    ent->sprite->animSpeed = ((u8 *)rec)[*variant + 0x22];
    obj_load_record((struct RecObj *)ent->sprite, 3, -1, (void (*)(void *, s32))0, zero);
    sprite_step_e6a0(ent->sprite);
    *out = enemy_wait_sprite_timer;
}

/* Starts an enemy's walk that follows a partner: loads the walk animation, picks the partner from
 * the owner's active entry, starts the move toward it, and saves the start position in the AI
 * block for the leap. Then the AI goes on with enemy_partner_walk_step. */
void enemy_start_partner_walk(struct Owner *owner, struct Enemy *ent, void **out)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct EnemyRec *rec = (struct EnemyRec *)ent->rec;
    u16 *indexPtr = (u16 *)((u8 *)ent + 0x1D0);
    u8 activeIdx;
    u32 partnerIdx;
    u16 wait;
    u16 speed;

    wait = ((u8 *)rec)[*indexPtr + 0x2E];
    ent->unk1D2 = wait;
    obj_load_record((struct RecObj *)ent->sprite, 3, -1, (void (*)(void *, s32))0, 0);
    sprite_step_e6a0(ent->sprite);
    ent->sprite->animSpeed = ((u8 *)rec)[*indexPtr + 0x2A];
    ent->sprite->flags.bits.mode = 0;
    ((struct Bits3 *)&ent->unk214)->field0 = 1;
    if (find_active_entry((u8 *)owner, &activeIdx) != 0)
    {
        partnerIdx = activeIdx;
    }
    else
    {
        partnerIdx = ((u32)owner->flags208 << 30) >> 31;
    }
    owner = (struct Owner *)((struct Enemy **)((u8 *)owner + 0x28))[partnerIdx];
    ((struct Bits3 *)&ent->unk214)->field0 = 1;
    obj_load_record((struct RecObj *)ent->sprite, 3, -1, (void (*)(void *, s32))0, 0);
    sprite_step_e6a0(ent->sprite);
    speed = ((u16 *)((u8 *)rec + *(u16 *)(ai + 0x178) * 2))[0x1D];
    start_move_to((struct Obj *)ent, ((struct Enemy *)owner)->posX, ((struct Enemy *)owner)->posY, speed, (u8)0);
    *(s32 *)(ai + 0x184) = ent->posX;
    *(s32 *)(ai + 0x188) = ent->posY;
    *(s32 *)(ai + 0x18C) = ent->posZ;
    *(s32 *)(ai + 0x190) = ent->unk18;
    ((struct Bits1 *)(ai + 0x17E))->bit0 = 0;
    ((struct Bits4 *)(ai + 0x17E))->bit4 = 0;
    *out = enemy_partner_walk_step;
}

/* Enemy AI step for a walk that follows a partner: while a walk is under way it waits for the
 * sprite's animation and then re-aims; otherwise, when its timer runs out, it picks a hero (or
 * the group's target) on its level, aims at it and walks to it. It goes home when it has left
 * its area or has no partner to walk to. Between walks it steps its position. */
void enemy_partner_walk_step(struct Owner *owner, struct Enemy *ent, void **out)
{
    u8 *ai = (u8 *)ent + 0x58;
    struct EnemyRec *rec = (struct EnemyRec *)ent->rec;
    struct Enemy *partner;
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

    if (ent->unk1D6 & 1)
    {
        if (ent->sprite->flags.byte & 8)
        {
            timerLeft = ent->unk1D2 - 1;
            ent->unk1D2 = timerLeft;
            if ((timerLeft << 16) == 0)
            {
                ent->unk1D2 = (s8)((u8 *)rec)[ent->index + 0x2E];
                ((struct Bits3 *)&ent->unk214)->field0 = 3;
                divide = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
                dx = partner->posX - ent->posX;
                dy = partner->posY - ent->posY;
                if ((dx | dy) != 0)
                {
                    u16 angle = angle_of_vector16(dx, dy);
                    dir = (((s32)(angle + 0x1000)) >> 13) & 7;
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
    timerLeft = ent->unk1D2 - 1;
    ent->unk1D2 = timerLeft;
    if ((timerLeft << 16) == 0)
    {
        obj_box_to_stack(box, (struct Enemy *)ent, 0x22, 0);
        inBox = point_in_box(box, (struct SceneObj *)ent, 0x7FFF, 0);
        if (!inBox)
        {
            *out = enemy_start_return_home;
            return;
        }
        if (find_active_entry((u8 *)owner, &activeIdx) == 0)
        {
            *out = enemy_start_return_home;
            return;
        }
        partner = ((struct Enemy **)((u8 *)owner + 0x28))[activeIdx];
        if (partner->posZ != ent->posZ)
        {
            if (partner != owner->tgtB && owner->tgtB->posZ != ent->posZ)
            {
                *out = enemy_start_return_home;
                return;
            }
            partner = owner->tgtB;
        }
        if (*(u8 *)(ai + 0x17E) & 0x10)
        {
            ((struct Bits3 *)&ent->unk214)->field0 = 3;
            divide = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div);
            dx = partner->posX - ent->posX;
            dy = partner->posY - ent->posY;
            if ((dx | dy) != 0)
            {
                u16 angle = angle_of_vector16(dx, dy);
                dir = (((s32)(angle + 0x1000)) >> 13) & 7;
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
            ((struct Bits3 *)&ent->unk214)->field0 = 1;
            obj_load_record((struct RecObj *)ent->sprite, 3, -1, (void (*)(void *, s32))0, 0);
            sprite_step_e6a0(ent->sprite);
            speed = ((u16 *)((u8 *)rec + *(u16 *)(ai + 0x178) * 2))[0x1D];
        }
        dx = partner->posX - ent->posX;
        dy = partner->posY - ent->posY;
        if ((dx | dy) != 0)
        {
            u16 angle = angle_of_vector16(dx, dy);
            facing = (u32)(angle + 0x10) >> 8;
        }
        else
        {
            facing = 0xFF;
        }
        relative = 0;
        ent->unk2 = facing;
        start_move_to((struct Obj *)ent, partner->posX + (partner->vx << 4), partner->posY + (partner->vy << 4), speed, relative);
        ((struct BehaviorFlags *)ai)->bit4 = !((struct BehaviorFlags *)ai)->bit4;
        ((struct Behavior *)ai)->timerB = ((u8 *)rec)[((struct Behavior *)ai)->index + 0x2E];
    }
    step_pos_xy_plain((struct Obj *)ent);
}
