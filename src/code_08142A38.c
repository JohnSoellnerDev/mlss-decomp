#include "global.h"
#include "struct/record.h"
#include "struct/enemy_fn.h"
#include "stack_arg.h"
#include "ram_routines.h"
#include "struct/owner.h"
#include "struct/bits3.h"
#include "struct/behavior.h"
#include "struct/flags20_d.h"
#include "struct/word20_c.h"
#include "struct/flags1_d6.h"
#include "struct/sprite.h"
#include "enemy/enemy_ai_states.h"
#include "enemy/enemy_state.h"
#include "field/obj_state.h"
#include "gfx/sprite_parts.h"
#include "text/text_window.h"
#include "field/obj_flags.h"
#include "struct/enemy.h"


struct Bits2
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 rest : 5;
};

struct Flag210
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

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

struct Bits1
{
    u8 bit0 : 1;
    u8 field1 : 2;
    u8 rest : 5;
};

struct Enemy;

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

struct Obj;
u8 step_pos_xyz(struct Obj *obj);
struct Owner;
void enemy_hop_land_on_partner(struct Owner *owner, struct Enemy *ent, EnemyFn *out);
u8 step_pos_xy_c(struct Obj *obj);
s8 collide_react(u32 unused, struct Obj *obj, struct Obj *other, s32 dist, s32 speed, s32 chanceX, s32 chanceY, s32 boxFlags, s32 boxIndex);
void enemy_run_move(void);
void load_record_fields(struct Enemy *obj, s16 index);
void load_hit_box_words(struct Enemy *obj, s16 index);
void setup_random_offset_state(void *ctx, struct Enemy *ent, EnemyFn *out);
void aim_and_start_move(void);
void start_move_to_3d(struct Obj *obj, s32 x, s32 y, s32 z, s32 speed, ByteArg relative);
void link_to_owner_entry(struct Owner *owner, struct Enemy *obj, EnemyFn *nextState);
void load_record_fields_scaled(struct Enemy *obj, s16 index);
void obj_state_run_advance(void *ctx, struct Enemy *ent);
void start_move_to(struct Obj *obj, s32 x, s32 y, s32 speed, SlotFlagArg relative);
void enemy_timer_then_cell(u8 *owner, struct Enemy *ent, void **out);
void enemy_hop_face_partner(void);
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
s8 wander_to_edge(struct Obj *obj, u16 dist, s32 speed);
u8 find_active_entry(u8 *pair, u8 *chosen);
void load_box_oriented(s16 *box, struct Enemy *ent, u32 a, u32 b);
struct SceneObj;
u32 boxes_overlap_oriented(s16 *hitBox, struct SceneObj *self, struct SceneObj *other, s32 zAbove, s32 zBelow);
void enemy_hop_state_runner(u8 *owner, struct Enemy *ent);
void enemy_hop_start_kick(void);
struct State;
void run_state_handler(struct Obj *obj, struct State *state);
void reset_record_fields(struct Enemy *ent);
void obj_set_motion_a_08046AA4(void *obj, u32 a, u32 b, s32 c, u32 d);
struct FieldObj;
void obj_advance_axes(struct FieldObj *obj);
void tick_store(void *ctx, struct State *state, u32 *out);
void start_wander_b(u32 unused, struct Obj *obj, u32 *nextState);
void enemy_hop_return_home(void);
void enemy_kick_after_probe(struct Owner *owner, struct Enemy *ent, EnemyFn *out);
void random_collide(void);
void load_record_state_b(void);
void start_wander(u32 unused, struct Obj *obj, u32 *nextState);
u8 step_pos_xy_plain(struct Obj *obj);
struct SceneObj;
u8 point_in_box(s16 *bounds, struct SceneObj *obj, s32 zMaxIn, s32 zMinIn);
struct Enemy;
void obj_box_to_stack(s16 *box, struct Enemy *obj, u16 flags, u16 index);


struct __attribute__((packed)) Facing3
{
    u8 dir : 3;
    u8 rest : 5;
};

/* Eight-way facing from one actor towards another, -1 when they stand on the same spot. */
static inline s32 facing_towards(struct Enemy *ent, struct Enemy *target)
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
void enemy_start_return_home(void *owner, struct Enemy *ent, void **out)
{
    struct Home *home = (struct Home *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)(struct EnemyAiRecord *)ent->rec;
    s32 dx;
    s32 dy;
    s32 facing;
    s32 (*div)(s32, s32);
    u32 cell;
    u16 speed;
    u8 zero = 0;

    ((struct Bits3 *)&ent->unk214)->field0 = 4;
    ent->sprite->animSpeed = rec[ent->index + 0x42];
    dx = ent->homeX - ent->posX;
    dy = ent->homeY - ent->posY;
    if ((dx | dy) != 0)
    {
        ent->unk2 = ((u32)(u16)angle_of_vector16(dx, dy) + 0x10) >> 8;
    }
    else
    {
        ent->unk2 = 0xFF;
    }
    div = (s32 (*)(s32, s32))(gMathRoutines + ((u32)iwram_div - (u32)iwram_sqrt));
    /* eight-way facing towards home, -1 when already there */
    dx = home->homeX - ent->posX;
    dy = home->homeY - ent->posY;
    if ((dx | dy) != 0)
    {
        facing = (((s32)((u16)angle_of_vector16(dx, dy) + 0x1000)) >> 13) & 7;
    }
    else
    {
        facing = -1;
    }
    cell = div(facing, 2);
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    speed = *(u16 *)(rec + home->index * 2 + 0x46);
    start_move_to((struct Obj *)ent, home->homeX, home->homeY, speed, zero);
    *out = enemy_wait_after_step_b;
}



/* find_touching_partner as enemy_idle_handler has it inlined: the active partner, if it is inside
 * the enemy's 0x11 x 0x1C box. */
static inline u8 touching_partner(struct Owner *owner, struct Enemy *ent, struct Enemy **out)
{
    u8 idx;
    s16 box[8];
    struct Enemy *partner;

    if (!find_active_entry((u8 *)owner, &idx))
    {
        return 0;
    }
    partner = ((struct Enemy **)owner)[idx + 10];
    load_box_oriented(box, ent, 0x11, 0x1C);
    if (!(u8)boxes_overlap_oriented(box, (struct SceneObj *)ent, (struct SceneObj *)partner, box[4], box[5]))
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
void enemy_collide_then_idle(struct Owner *owner, struct Enemy *ent, void **out)
{
    u16 *table = ent->wanderDist;
    u8 *rec = (u8 *)(struct EnemyAiRecord *)ent->rec;
    u8 activeIdx;
    u32 partnerIdx;
    u32 speed;
    u32 kick;
    u8 offX;
    u8 offY;
    s32 cellOffset;
    struct Enemy *partner;
    s32 cell;

    ent->index = rand_below(4, mt19937_next());
    if (((struct Flags1D6 *)&ent->unk1D6)->bit4)
    {
        ((struct Bits3 *)&ent->unk214)->field0 = 2;
        ent->sprite->animSpeed = rec[ent->index + 0x28];
        speed = *(u16 *)(rec + ent->index * 2 + 0x2C);
        kick = rec[rand_below(2, mt19937_next()) + 0x34];
        offX = rec[0x36];
        offY = rec[0x37];
        cellOffset = 4;
    }
    else
    {
        ((struct Bits3 *)&ent->unk214)->field0 = 4;
        ent->sprite->animSpeed = table[ent->index + 4];
        speed = table[ent->index];
        kick = table[rand_below(2, mt19937_next()) + 0x18];
        offX = ent->unk140;
        offY = ent->unk141;
        cellOffset = 0;
    }
    if (find_active_entry((u8 *)owner, &activeIdx))
    {
        partnerIdx = activeIdx;
    }
    else
    {
        partnerIdx = (u32)(owner->flags208 << 30) >> 31; // flags208 bit 1
    }
    partner = ((struct Enemy **)owner)[partnerIdx + 10]; // owner->entries[partnerIdx]
    collide_react((u32)owner, (struct Obj *)ent, (struct Obj *)partner, kick, speed, (s8)offX, (s8)offY, 0x22, 0);
    // facing (Facing3.dir at 0x24) / 2
    cell = ((s32 (*)(s32, s32))(gMathRoutines + ((u32)iwram_div - (u32)iwram_sqrt)))((u32)(ent->unk24 << 29) >> 29, 2);
    obj_set_cell_coord((struct FieldObj *)ent, cell + (s8)cellOffset, 0);
    *out = enemy_idle_handler;
}

/* Enemy idle: counts its idle timer down; a partner standing at its height starts an engage. Otherwise, when the
 * countdown ends and the random roll passes, it starts walking (or the other way round when the walk timer is up),
 * and between those it stays idle with a new wait picked from the enemy's table. */
void enemy_idle_handler(struct Owner *owner, struct Enemy *ent, void **state_out)
{
    struct Home *home = (struct Home *)((u8 *)ent + 0x58);
    u16 *table = ent->wanderDist;
    u8 *rec = (u8 *)(struct EnemyAiRecord *)ent->rec;
    struct Enemy *hero;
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
                if (hero != owner->tgtB && owner->tgtB->posZ == ent->posZ)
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
            ((struct Bits3 *)&ent->unk214)->field0 = 2;
            cell = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((struct Facing3 *)&ent->unk24)->dir, 2);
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
    if (step_pos_xy_c((struct Obj *)ent))
        return;
    if (!(home->flags & 0x10) && home->countdown == 0
        && (u8)rand_below(100, mt19937_next()) < *(u16 *)(rec + 0x22))
    {
        ((struct Bits3 *)&ent->unk214)->field0 = 2;
        cell = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((struct Facing3 *)&ent->unk24)->dir, 2);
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
void enemy_engage_setup(struct Owner *owner, struct Enemy *ent, void **out)
{
    struct Home *home = (struct Home *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)(struct EnemyAiRecord *)ent->rec;
    u8 activeIdx;
    u32 partnerIdx;
    struct Enemy *partner;
    s32 facing;
    struct Facing3 *face;
    u32 cell;

    if (find_active_entry((u8 *)owner, &activeIdx))
    {
        partnerIdx = activeIdx;
    }
    else
    {
        partnerIdx = (u32)(owner->flags208 << 30) >> 31; /* flags208 bit 1 */
    }
    partner = ((struct Enemy **)owner)[partnerIdx + 10]; /* owner->entries[partnerIdx] */
    ((struct Bits3 *)&ent->unk214)->field0 = 1;
    ent->unk239 = rec[home->index + 0x40];
    facing = facing_towards(ent, partner);
    face = (struct Facing3 *)&ent->unk24;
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
void enemy_charge_handler(struct Owner *owner, struct Enemy *ent, void **out)
{
    u8 zero = 0;
    struct Home *home = (struct Home *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)(struct EnemyAiRecord *)ent->rec;
    s16 box[8];
    u8 partnerIdx;
    struct Enemy *partner;
    s32 facing;
    struct Facing3 *face;
    u32 cell;
    u16 speed;

    if (ent->unk1D2 != 0)
    {
        s32 left = ent->unk1D2 - 1;

        ent->unk1D2 = left;
        if ((left << 16) != 0)
        {
            return;
        }
        if (!find_active_entry((u8 *)owner, &partnerIdx))
        {
            out[0] = enemy_sway_then_check;
            return;
        }
        partner = ((struct Enemy **)owner)[partnerIdx + 10];
        ((struct Bits3 *)&ent->unk214)->field0 = 1;
        facing = facing_towards(ent, partner);
        face = (struct Facing3 *)&ent->unk24;
        face->dir = facing;
        cell = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(face->dir, 2);
        obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
        speed = *(u16 *)(rec + home->index * 2 + 0x44);
        start_move_to((struct Obj *)ent, partner->posX + partner->vx * 20, partner->posY + partner->vy * 20, speed, zero);
        return;
    }
    if (!step_pos_xy_plain((struct Obj *)ent))
    {
        obj_box_to_stack(box, (struct Enemy *)ent, 0x12, 0);
        if (point_in_box(box, (struct SceneObj *)ent, 0x7FFF, 0))
        {
            ent->unk1D2 = rec[home->index + 0x58];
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
void enemy_sway_then_check(void *owner, struct Enemy *ent, void **out)
{
    u8 **routines = &gMathRoutines;
    s16 box[8];

    ent->sprite->animSpeed = ((s32 (*)(s32, s32))(*routines + ((u32)iwram_div - (u32)iwram_sqrt)))(ent->swayPhase, 0x100);
    ent->swayPhase += ent->unk30A;
    if (--ent->unk1D2 == 0)
    {
        s8 *mode = (s8 *)&ent->unk214;

        *mode = (*mode & -8) | 1; /* mode = 1 */
        /* facing (Facing3.dir at 0x24) / 2 */
        obj_set_cell_coord((struct FieldObj *)ent, ((s32 (*)(s32, s32))(*routines + ((u32)iwram_div - (u32)iwram_sqrt)))((u32)(ent->unk24 << 29) >> 29, 2), 0);
        obj_box_to_stack(box, (struct Enemy *)ent, 0x22, 0);
        if (point_in_box(box, (struct SceneObj *)ent, 0x7FFF, 0))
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
void contact_states_enemy_return_home(void *owner, struct Enemy *ent, void **out)
{
    struct Home *home = (struct Home *)((u8 *)ent + 0x58);
    u8 *rec = (u8 *)(struct EnemyAiRecord *)ent->rec;
    s32 dx;
    s32 dy;
    s32 facing;
    s32 (*div)(s32, s32);
    u32 cell;
    u16 speed;
    u8 zero = 0;

    ((struct Bits3 *)&ent->unk214)->field0 = 4;
    ent->sprite->animSpeed = rec[ent->index + 0x4C];
    dx = ent->homeX - ent->posX;
    dy = ent->homeY - ent->posY;
    if ((dx | dy) != 0)
    {
        ent->unk2 = ((u32)(u16)angle_of_vector16(dx, dy) + 0x10) >> 8;
    }
    else
    {
        ent->unk2 = 0xFF;
    }
    div = (s32 (*)(s32, s32))(gMathRoutines + ((u32)iwram_div - (u32)iwram_sqrt));
    /* eight-way facing towards home, -1 when already there */
    dx = home->homeX - ent->posX;
    dy = home->homeY - ent->posY;
    if ((dx | dy) != 0)
    {
        facing = (((s32)((u16)angle_of_vector16(dx, dy) + 0x1000)) >> 13) & 7;
    }
    else
    {
        facing = -1;
    }
    cell = div(facing, 2);
    obj_set_cell_coord((struct FieldObj *)ent, cell, 0);
    speed = *(u16 *)(rec + home->index * 2 + 0x50);
    start_move_to((struct Obj *)ent, home->homeX, home->homeY, speed, zero);
    *out = enemy_wait_after_step;
}


/* Runs when the enemy's walk home is done: loads the wait time from the record's table (index + 0x58) into
 * timerB and sets the next states to tick_store, enemy_collide_then_idle and start_wander_b. */
void enemy_wait_after_step(void *owner, struct Enemy *ent, void **out)
{
    u8 *rec = (u8 *)(struct EnemyAiRecord *)ent->rec;

    if (!step_pos_xy_plain((struct Obj *)ent))
    {
        ent->unk1D2 = rec[ent->index + 0x58];
        out[0] = tick_store;
        out[3] = start_wander_b;
        out[1] = enemy_collide_then_idle;
    }
}

/* First step of an enemy's motion: starts motion mode 2 with the record's value (unk24) and speed (unk26),
   advances its axes, clears flags1D6 bit0, and makes enemy_start_motion_if_free the next handler. */
void enemy_begin_motion(void *owner, struct Enemy *ent, void **handlers)
{
    struct EnemyAiRecord *rec = (struct EnemyAiRecord *)ent->rec;

    obj_set_motion_a_08046AA4(ent, 2, 0, rec->unk24, rec->unk26);
    obj_advance_axes((struct FieldObj *)ent);
    ((struct Flags1D6 *)&ent->unk1D6)->bit0 = 0;
    handlers[0] = enemy_start_motion_if_free;
}

/* Contact-state handler that sends an enemy back to idle: sets bit 4 of its flags33E, resets its record fields,
 * clears its timer, flags1D6 bit 4 and homeDz, then runs run_state_handler with enemy_collide_then_idle as the
 * handler. */
void contact_states_enemy_reset_idle(void *owner, struct Enemy *ent, void **out)
{
    ((struct Flag33E *)&ent->unk33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->unk1D4 = 0;
    ((struct Flags1D6 *)&ent->unk1D6)->bit4 = 0;
    ent->homeDZ = 0;
    ent->unk198 = run_state_handler;
    ent->unk1A0[0] = enemy_collide_then_idle;
}

/* Looks up the owner's active entry and tests its oriented box against ent's box (format 0x11,
   offset 0x1C). Returns 1 and stores the entry in *out when they touch (out may be NULL), else 0. */
u8 find_touching_partner(struct Owner *owner, struct Enemy *ent, struct Enemy **out)
{
    u8 activeIdx;
    s16 box[8];
    struct Enemy *partner;

    if (!find_active_entry((u8 *)owner, &activeIdx))
    {
        return 0;
    }
    partner = ((struct Enemy **)owner)[activeIdx + 10];
    load_box_oriented(box, ent, 0x11, 0x1C);
    if (!(u8)boxes_overlap_oriented(box, (struct SceneObj *)ent, (struct SceneObj *)partner, box[4], box[5]))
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
void enemy_wait_after_step_b(void *owner, struct Enemy *ent, void **out)
{
    u8 *rec = (u8 *)(struct EnemyAiRecord *)ent->rec;

    if (!step_pos_xy_plain((struct Obj *)ent))
    {
        ent->unk1D2 = rec[ent->index + 0x4E];
        out[0] = tick_store;
        out[3] = start_wander_b;
        out[1] = enemy_collide_random_kick;
    }
}

/* Wait state for an enemy: while its sprite has bit 3 of flags12 set, counts down timerB (the frames
 * left to wait). When the count reaches zero, the enemy's next handler becomes enemy_start_partner_walk. */
void enemy_wait_sprite_timer(void *owner, struct Enemy *ent, void **out)
{
    if (ent->sprite->flags.byte & 8)
    {
        s32 framesLeft = ent->unk1D2 - 1;

        ent->unk1D2 = framesLeft;
        if ((framesLeft << 16) == 0)
        {
            out[0] = enemy_start_partner_walk;
        }
    }
}

/* Contact-state handler that sends an enemy to the random kick: sets bit 4 of its flags33E, resets its
 * record fields, then runs run_state_handler with enemy_collide_random_kick as the handler. Unlike
 * contact_states_enemy_reset_idle it leaves the timer and homeDz alone. */
void enemy_reset_state_b(void *owner, struct Enemy *ent, void **out)
{
    ((struct Flag33E *)&ent->unk33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->unk198 = run_state_handler;
    ent->unk1A0[0] = enemy_collide_random_kick;
}

void enemy_z_step_done_wait(void *owner, struct Enemy *ent, void **next)
{
    u8 *rec = (u8 *)(struct EnemyAiRecord *)ent->rec;
    u8 done = step_pos_xyz((struct Obj *)ent);

    /* A fall or hop step that has run out of steps: land at the current height,
       start the wait timer from the record, and queue the timer, wander-start
       and random-edge states. */
    if (!done)
    {
        ent->unk2EC = ent->posZ + ent->unk18;
        ent->unk2F4 = done;
        ent->unk1D2 = rec[ent->index + 0x44];
        next[0] = tick_store;
        next[3] = start_wander_b;
        next[1] = enemy_wander_random_edge;
    }
}

void enemy_move_home_3d(void *owner, struct Enemy *ent, void **next)
{
    u8 *rec = (u8 *)(struct EnemyAiRecord *)ent->rec;
    u16 speed;
    u8 relative;

    /* Walks an enemy back to its home spot in 3D: sets its sprite frame from the
       record, starts the move at the record's speed, then waits for it to finish. */
    ent->sprite->animSpeed = rec[ent->index + 0x38];
    speed = *(u16 *)(rec + ent->index * 2 + 0x3C);
    relative = 0;
    start_move_to_3d((struct Obj *)ent, ent->homeX, ent->homeY, ent->homeZ + ent->homeDZ, speed, relative);
    next[0] = enemy_z_step_done_wait;
}

void enemy_wander_random_edge(void *owner, struct Enemy *ent, void **out)
{
    /* Starts a wander to a random edge of the box: picks a speed and a step count from the enemy's
       table at random, walks to the edge with them, then moves on to enemy_wait_then_wander. */
    u16 *table = ent->wanderDist;
    s32 distIdx = rand_below(4, mt19937_next());
    u16 speed = table[distIdx];
    s32 stepsIdx = rand_below(2, mt19937_next());

    wander_to_edge((struct Obj *)ent, table[stepsIdx + 0x18], speed);
    out[0] = enemy_wait_then_wander;
}

/* Starts an enemy wandering: marks it (flags33E bit 4), reloads its record fields, lands it at
   its current Z plus dz, takes the record's hop step and sends it to the wander-run state. */
void enemy_start_wander_setup(void *owner, struct Enemy *ent, void **out)
{
    struct EnemyAiRecord *rec = (struct EnemyAiRecord *)ent->rec;

    ((struct Flag33E *)&ent->unk33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->unk2EC = ent->posZ + ent->unk18;
    ent->unk2F4 = 0;
    ent->unk2F8 = rec->unk23;
    ent->unk1D4 = 0;
    ent->unk198 = enemy_state_wander_run;
    ent->unk1A0[0] = enemy_wander_random_edge;
}

/* Picks one of the record's four variants at random and loads its sprite frame and wait timer. */
void enemy_rand_setup(struct Enemy *ent)
{
    struct Record **recField = &ent->rec;
    u8 *recBytes = (u8 *)*recField;

    ent->index = rand_below(4, mt19937_next());
    ent->sprite->animSpeed = recBytes[ent->index + 0x1A];
    ent->unk1D2 = ((u8 *)*recField)[ent->index + 0x16];
    ent->unk1A0[0] = enemy_timer_then_cell;
}

/* Returns 1 if target is inside any of ent's sensor boxes, else 0. The sensor table's box count is
   byte 0xB; box i is read with obj_box_to_stack (flags 0x22, index 8 * i + 0xC). */
u8 enemy_sensor_hit(struct Enemy *ent, struct Enemy *target)
{
    u8 *sensorBytes = (u8 *)ent->sensor;
    u8 boxCount = sensorBytes[0xB];
    u8 i;
    s16 sensorBox[8];

    for (i = 0; i < boxCount; i++)
    {
        obj_box_to_stack(sensorBox, (struct Enemy *)ent, 0x22, ((((u32)i << 19) + 0xC0000) >> 16));
        if (point_in_box(sensorBox, (struct SceneObj *)target, 0x7FFF, 0))
        {
            return 1;
        }
    }
    return 0;
}

/* Idle state for an enemy sibling: does nothing, and waits until the sibling's jump is run from enemy_run_move. */
void enemy_sibling_noop_state(void)
{
}

/* Activates an enemy: resets its record fields, clears flags20D bit 2 and sets flags210 bit 4, zeroes
 * its timer, links its sprite, sets its mode to 1 and loads sprite record 3, then starts it in the run
 * state with enemy_run_move as its handler. */
void enemy_activate(void *owner, struct Enemy *ent, void **out)
{
    reset_record_fields(ent);
    ((struct Flags20D *)&ent->unk20D)->bit2 = 0;
    ((struct Flag210 *)&ent->unk210)->bit4 = 1;
    ent->unk1D4 = 0;
    obj_set_sprite_link((struct FieldObj *)ent, 1);
    ((struct Bits3 *)&ent->unk214)->field0 = 1;
    obj_load_record((struct RecObj *)ent->sprite, 3, -1, (void (*)(void *, s32))0, 0);
    sprite_step_e6a0(ent->sprite);
    ent->unk198 = run_state_handler;
    ent->unk1A0[0] = enemy_run_move;
}

/* Puts the enemy back to its reset state: sets flags33E bit 4, clears its record fields and timer, then
 * runs run_state_handler as its state and enemy_kick_after_probe as its handler. */
void enemy_reset_timer(void *owner, struct Enemy *ent, void **out)
{
    ((struct Flag33E *)&ent->unk33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->unk1D4 = 0;
    ent->unk198 = run_state_handler;
    ent->unk1A0[0] = enemy_kick_after_probe;
}

/* One frame of a fall: gravity adds 0x100 to the vertical speed dz. Once the enemy's height reaches
 * its target height (tgtZ), it switches to enemy_hop_state_runner and sets the first handler slot to
 * enemy_hop_start_kick. */
void enemy_fall_step(void *owner, struct Enemy *ent, void **out)
{
    ent->unk18 += 0x100;
    if (ent->posZ + ent->unk18 >= ent->unk2D4)
    {
        ent->unk198 = enemy_hop_state_runner;
        out[0] = enemy_hop_start_kick;
    }
}

/* Landing: reloads the enemy's sprite record at its current animation (cell 2), steps the sprite once,
   clears the vertical speed, and makes enemy_partner_in_box_check the next handler. */
void enemy_land_reload_sprite(void *owner, struct Enemy *ent, void **nextFn)
{
    obj_load_record((struct RecObj *)ent->sprite, ent->sprite->anim, 2, (void (*)(void *, s32))0, 0);
    sprite_step_e6a0(ent->sprite);
    ent->unk18 = 0;
    nextFn[0] = enemy_partner_in_box_check;
}

/* Once the enemy has finished stepping, it waits: when step_pos_xy_plain reports no move left, it sets
 * the wait timer from the record's byte at index + 0x6C and installs tick_store (the countdown), with
 * enemy_hop_start_kick and start_wander_b as the next states. */
void enemy_wait_after_step_c(void *owner, struct Enemy *ent, void **handlers)
{
    u8 *record = (u8 *)(struct EnemyAiRecord *)ent->rec;

    if (!step_pos_xy_plain((struct Obj *)ent))
    {
        ent->unk1D2 = record[ent->index + 0x6C];
        handlers[0] = tick_store;
        handlers[3] = start_wander_b;
        handlers[1] = enemy_hop_start_kick;
    }
}

/* Runs once the fall is over (step_pos_xyz returns 0): ent lands at posZ + dz. If ent is inside its own
 * 0x22 box it starts wandering, followed by the kick. Otherwise it heads home. */
void enemy_after_fall_check_box(void *owner, struct Enemy *ent, void **handlers)
{
    s16 box[8];
    u8 moving = step_pos_xyz((struct Obj *)ent);

    if (!moving)
    {
        ent->unk2EC = ent->posZ + ent->unk18;
        ent->unk2F4 = 0;
        obj_box_to_stack(box, (struct Enemy *)ent, 0x22, 0);
        if (point_in_box(box, (struct SceneObj *)ent, 0x7FFF, 0))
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
void enemy_hop_fall_then_next(void *owner, struct Enemy *ent, void **out)
{
    struct Behavior *behavior = (struct Behavior *)((u8 *)ent + 0x58);

    if (ent->unk18 > 0)
    {
        ent->unk18 -= ent->unk2DC;
        if (ent->unk18 <= 0)
        {
            ent->unk18 = 0;
        }
        else
        {
            ent->unk2DC += ent->unk248;
        }
    }
    {
        s32 timer = behavior->timerB - 1;

        behavior->timerB = timer;
        if ((timer << 16) == 0)
        {
            ((struct Flag33E *)&ent->unk33E)->bit3 = 0;
            out[0] = out[1];
        }
    }
}

/* Runs each frame of an xyz move. When step_pos_xyz reports the move is over, the next state
 * becomes enemy_hop_land_on_partner. */
void enemy_xyz_step_done(void *unused, struct Enemy *ent, void **next_state)
{
    if (!step_pos_xyz((struct Obj *)ent))
    {
        *next_state = enemy_hop_land_on_partner;
    }
}

/* Finds the owner's active partner. Returns 1 if the partner's box overlaps ent's box (built
 * from the 0x11/0x1C box data), and stores the partner in *out when out is not NULL. */
u8 find_partner_in_box(struct Owner *owner, struct Enemy *ent, struct Enemy **out)
{
    u8 slot;
    s16 box[8];
    struct Enemy *partner;

    if (!find_active_entry((u8 *)owner, &slot))
    {
        return 0;
    }
    partner = ((struct Enemy **)owner)[slot + 10];
    if (out)
    {
        *out = partner;
    }
    load_box_oriented(box, ent, 0x11, 0x1C);
    if ((u8)boxes_overlap_oriented(box, (struct SceneObj *)ent, (struct SceneObj *)partner, box[4], box[5]))
    {
        return 1;
    }
    return 0;
}

/* Reads the actor's collision box (type 0x22). If its point (box[4], box[5]) is outside the box
 * and the actor can't step there, returns without changing *out; otherwise sets out[0] to random_collide. */
void enemy_box_point_then_collide(void *owner, struct Enemy *ent, void **out)
{
    s16 box[8];

    obj_box_to_stack(box, (struct Enemy *)ent, 0x22, 0);
    if (!point_in_box(box, (struct SceneObj *)ent, box[4], box[5]))
    {
        if (step_pos_xy_plain((struct Obj *)ent))
        {
            return;
        }
    }
    out[0] = random_collide;
}

/* Dash towards the owner's target: remember the current position as home, then start a move
   that leads the target by its velocity (vx/vy, scaled by 16). Next state: the box check after the step. */
void enemy_dash_to_owner_target(struct Owner *owner, struct Enemy *ent, void **out)
{
    register struct Enemy *self asm("r12") = ent;
    register void **nextState asm("r4") = out;
    u8 zero = 0;
    struct Enemy *target;
    register struct Enemy *pos asm("r3");
    u16 speed;

    if (owner == NULL)
        speed = 0;
    target = owner->unk200;
    self->homeX = (pos = self, pos->posX);
    self->homeY = pos->posY;
    speed = *(u16 *)((u8 *)(struct EnemyAiRecord *)self->rec + self->index * 2 + 0x2A);
    start_move_to((struct Obj *)self, target->posX + (target->vx << 4), target->posY + (target->vy << 4), speed, zero);
    *nextState = enemy_after_step_box_check;
}

/* Once the sprite's flag 0x8 (bit 3 of flags12) is set, sets the actor's scale to 0x600, clears
 * its mode bit 0 and moves on to load_record_state_b. */
void enemy_wait_sprite_flag_then_load(void *owner, struct Enemy *ent, void **out)
{
    if (ent->sprite->flags.byte & 8)
    {
        ent->unk272[1] = 0x600;
        ((struct Bits3 *)&ent->unk214)->field0 = 0;
        out[0] = load_record_state_b;
    }
}

/* Collide callback that sends an enemy back to its run state: sets flags33E bit 4, reloads its record
 * fields, clears its timer, then makes run_state_handler the state and random_collide the handler. */
void enemy_reset_collide(void *owner, struct Enemy *ent, void **out)
{
    ((struct Flag33E *)&ent->unk33E)->bit4 = 1;
    reset_record_fields(ent);
    ent->unk1D4 = 0;
    ent->unk198 = run_state_handler;
    ent->unk1A0[0] = random_collide;
}

/* Empty handler for entity mode 46: does nothing. */
void entity_mode_46_noop(void)
{
}

/* Gives an enemy its default behaviour: a 30-frame wait (timerB), tick_store as its per-frame handler,
   start_wander_b as its prep step, speed2 0x200, and start_wander as its callback. */
void enemy_set_default_handlers(void *owner, struct Enemy *ent)
{
    ent->unk1D2 = 0x1E;
    ent->unk1A0[0] = tick_store;
    ent->prep = start_wander_b;
    ent->unk23E = 0x200;
    ent->unk1AC = start_wander;
}

/* When the enemy is not busy: the first call starts its motion (mode 2, speed rec->unk27) and sets
 * flags1D6 bit0. Once bit0 is set, the next call sets the wait timer (timerB = rec->unk38) and hands
 * the enemy over to enemy_collide_then_idle through nextState. */
void enemy_start_motion_if_free(void *owner, struct Enemy *ent, void **nextState)
{
    struct EnemyAiRecord *rec = (struct EnemyAiRecord *)ent->rec;

    if (!((struct Flags1D6 *)&ent->unk1D6)->bit0)
    {
        if (!obj_flags_2b5_30_set((struct FieldObj *)ent))
        {
            obj_set_motion_a_08046AA4(ent, 2, 0, 0x100, rec->unk27);
            obj_advance_axes((struct FieldObj *)ent);
            ((struct Flags1D6 *)&ent->unk1D6)->bit0 = 1;
        }
    }
    else
    {
        if (!obj_flags_2b5_30_set((struct FieldObj *)ent))
        {
            ent->unk1D2 = rec->unk38;
            nextState[0] = enemy_collide_then_idle;
        }
    }
}

/* If the owner's active partner stands inside the enemy's sensor box, sets *out to
 * enemy_hop_face_partner so the enemy turns to face it. */
void enemy_partner_in_box_check(struct Owner *owner, struct Enemy *ent, void **out)
{
    u8 activeIdx;
    s16 box[8];
    struct Enemy *partner;

    if (find_active_entry((u8 *)owner, &activeIdx))
    {
        partner = ((struct Enemy **)owner)[activeIdx + 10];
        obj_box_to_stack(box, (struct Enemy *)ent, 0x22, 0xC);
        if (point_in_box(box, (struct SceneObj *)partner, 0x7FFF, 0))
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
void enemy_after_step_box_check(void *owner, struct Enemy *ent, void **handlers)
{
    s16 box[8];

    if (!step_pos_xy_plain((struct Obj *)ent))
    {
        obj_box_to_stack(box, (struct Enemy *)ent, 0x22, 0);
        ent->unk1D2 = (s8)((u8 *)(struct EnemyAiRecord *)ent->rec)[0x42];
        if (point_in_box(box, (struct SceneObj *)ent, 0x7FFF, 0))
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
void enemy_load_frame_wait(void *owner, struct Enemy *ent, void **handlers)
{
    u8 *rec = (u8 *)(struct EnemyAiRecord *)ent->rec;

    ent->sprite->animSpeed = rec[ent->index + 0x32];
    ((struct Bits3 *)&ent->unk214)->field0 = 1;
    ent->sprite->flags.bits.mode = 1;
    obj_load_record((struct RecObj *)ent->sprite, 5, 0, (void (*)(void *, s32))0, 0);
    sprite_step_e6a0(ent->sprite);
    handlers[0] = enemy_sprite_scale_check;
}

/* Handler that waits for the enemy's sprite to grow past scale point 0x18F (sprite unk2C). Then the
 * enemy takes scale 0x1200, loads animation 7, goes back to mode 0, and hands over to the handler
 * queued in slot 2 (handlers[0] = handlers[2]). */
void enemy_sprite_scale_check(void *owner, struct Enemy *ent, void **handlers)
{
    if (ent->sprite->unk2C > 0x18F)
    {
        ent->unk272[1] = 0x1200;
        obj_load_record((struct RecObj *)ent->sprite, 5, 7, (void (*)(void *, s32))0, 0);
        sprite_step_e6a0(ent->sprite);
        ((struct Bits3 *)&ent->unk214)->field0 = 0;
        handlers[0] = handlers[2];
    }
}

/* AI state: runs the current handler, then checks whether the owner's active hero is inside the
 * enemy's detection box (rec->detectBox). If so, the enemy goes through enemy_enter_next_state on to
 * enemy_contact_state_handler. */
void enemy_contact_check_state(struct Owner *owner, struct Enemy *ent)
{
    EnemyFn *handler = &ent->unk1A0[0];
    u8 heroIdx;
    struct Enemy *hero;
    struct EnemyAiRecord *rec;

    (*handler)(owner, ent, handler);
    if (!find_active_entry((u8 *)owner, &heroIdx))
    {
        return;
    }
    hero = ((struct Enemy **)owner)[heroIdx + 10]; /* owner->entries[heroIdx] */
    rec = (struct EnemyAiRecord *)ent->rec;
    {
        s16 box[8];

        box[0] = rec->detectBox[0] << 4;
        box[2] = rec->detectBox[1] << 4;
        box[4] = rec->detectBox[2] << 4;
        box[1] = rec->detectBox[3] << 4;
        box[3] = rec->detectBox[4] << 4;
        box[5] = rec->detectBox[5] << 4;
        if ((u8)boxes_overlap_oriented(box, (struct SceneObj *)ent, (struct SceneObj *)hero, box[4], box[5]))
        {
            ent->unk198 = enemy_enter_next_state;
            ent->unk19C = enemy_contact_state_handler;
        }
    }
}

/* AI state: runs the current handler, and once it reports done (flags1D6 bit 0) checks whether the
 * owner's active hero touches the contact box in the enemy's record (bytes 0x36..0x3B, in 16ths).
 * Touching: runs enemy_run_handler_advance with link_to_owner_entry as handler, then goes on to
 * enemy_enter_contact_state; otherwise enters enemy_enter_contact_state on the next frame. */
void enemy_contact_state_handler(void *owner, struct Enemy *ent, void **out)
{
    u8 *ai = (u8 *)ent + 0x58;     /* ai + 0x140 is ent->state */
    EnemyFn *handler = &ent->unk1A0[0];
    u8 heroIdx;
    struct Enemy *hero;

    (*handler)(owner, ent, handler);
    if (!(ent->unk1D6 & 1))
    {
        return;
    }
    if (find_active_entry(owner, &heroIdx))
    {
        hero = ((struct Enemy **)owner)[heroIdx + 10];   /* owner->entries[heroIdx] */
        {
            s16 box[8];
            u8 *rec;
            u8 *contactBox;

            rec = (u8 *)(struct EnemyAiRecord *)ent->rec;

            contactBox = rec + 0x36;
            box[0] = (s8)*contactBox << 4;
            box[2] = (s8)rec[0x37] << 4;
            box[4] = (s8)rec[0x38] << 4;
            box[1] = (s8)rec[0x39] << 4;
            box[3] = (s8)rec[0x3A] << 4;
            box[5] = (s8)rec[0x3B] << 4;
            if ((u8)boxes_overlap_oriented(box, (struct SceneObj *)ent, (struct SceneObj *)hero, box[4], box[5]))
            {
                ent->unk198 = enemy_run_handler_advance;
                ent->unk19C = enemy_enter_contact_state;
                *handler = link_to_owner_entry;
                ent->unk1A0[1] = link_to_owner_entry;
                return;
            }
        }
    }
    *(void **)(ai + 0x140) = enemy_enter_contact_state;
}

/* AI state: runs the enemy's current handler, then moves to its next state (stateNext) once the handler
 * is done: flags1D6 bit 0 set, or bits 2 and 3 both set. Otherwise the enemy stays in this state. */
void enemy_run_handler_advance(void *owner, struct Enemy *ent)
{
    EnemyFn *slot = &ent->unk1A0[0];
    u8 flags;

    (*slot)(owner, ent, slot);
    flags = ent->unk1D6;
    if (!(flags & 1))
    {
        u32 bit2 = ((u32)flags << 29) >> 31;

        if (((((u32)flags << 28) >> 31) & bit2) == 0)
        {
            return;
        }
    }
    ent->unk198 = ent->unk19C;
}

/* AI state the enemy enters after the contact check. Loads record fields 0x10, makes stateNext the
 * current state, gives the enemy the random-target handlers with mode field0 = 1, and places it at
 * cell 4 (direction 0). Then it runs the new state at once. */
void enemy_enter_next_state(void *owner, struct Enemy *ent)
{
    load_record_fields(ent, 0x10);
    ent->unk198 = ent->unk19C;
    ent->unk1A0[0] = obj_random_target_b;
    ent->unk1A0[1] = obj_random_target_b;
    ((struct Bits3 *)&ent->unk214)->field0 = 1;
    obj_set_cell_coord((struct FieldObj *)ent, 4, 0);
    ((void (*)(void *, struct Enemy *))ent->unk198)(owner, ent);
}

/* AI state entered when a contact check starts again (see enemy_contact_state_handler). Loads record
 * fields 0 and the hit-box words, sets mode field0 to 3, makes enemy_contact_check_state the current
 * state with setup_random_offset_state as its handler, then runs that state at once. */
void enemy_enter_contact_state(void *owner, struct Enemy *ent)
{
    load_record_fields(ent, 0);
    load_hit_box_words(ent, 0);
    ((struct Bits3 *)&ent->unk214)->field0 = 3;
    ent->unk198 = enemy_contact_check_state;
    ent->unk1A0[0] = setup_random_offset_state;
    ent->unk1A0[1] = setup_random_offset_state;
    enemy_contact_check_state(owner, ent);
}

/* Sets flags33E bit 4 and flags2B6 bit 6 on the enemy, then enters its contact state. */
void enemy_mark_and_enter_contact(void *owner, struct Enemy *ent)
{
    ((struct Flag33E *)&ent->unk33E)->bit4 = 1;
    ((struct Flag2B6 *)&ent->unk2B6)->bit6 = 1;
    enemy_enter_contact_state(owner, ent);
}

/* AI state: if the owner's active hero stands inside the enemy's sensor box (sensor words 4..7,
 * in 16ths, plus 8), the enemy engages: it loads its scaled record fields, sets the 3-bit field
 * at bits 15..17 of word 0x20C to 1 and flags 0x20D bit 6 and 0x20E bit 2, nudges dz up by one,
 * marks the handler busy (flags1D6 bit 1 set, bit 0 cleared) and starts obj_state_run_advance
 * with enemy_end_countdown as handler, going on to enemy_setup_wait. */
void enemy_contact_engage(struct Owner *owner, struct Enemy *ent)
{
    u8 heroIdx;
    struct Enemy *hero;
    void (*state)(void *, struct Enemy *);

    if (!find_active_entry((u8 *)owner, &heroIdx))
    {
        return;
    }
    hero = ((struct Enemy **)owner)[heroIdx + 10];   /* owner->entries[heroIdx] */
    {
        s16 box[8];
        s16 *sensor = ent->sensor;
        s32 edge;

        box[0] = ((edge = sensor[4]) << 4) + 8;
        box[3] = ((edge = sensor[5]) << 4) + 8;
        box[1] = ((edge = sensor[6]) << 4) + 8;
        box[2] = ((edge = sensor[7]) << 4) + 8;
        if (!point_in_box(box, (struct SceneObj *)hero, 0x7FFF, 0))
        {
            return;
        }
    }
    load_record_fields_scaled(ent, 0);
    *(u32 *)((u8 *)ent + 0x20C) = (*(u32 *)((u8 *)ent + 0x20C) & 0xFFFC7FFF) | 0x8000;
    {
        s32 flags = ent->unk20D;

        ent->unk20D = flags | 0x40;
    }
    ent->unk18 += 1;
    {
        s32 flags = ent->unk20E;

        ent->unk20E = flags | 4;
    }
    ((struct Flags1D6 *)&ent->unk1D6)->bit1 = 1;
    ((struct Flags1D6 *)&ent->unk1D6)->bit0 = 0;
    ent->unk198 = state = (void (*)(void *, struct Enemy *))obj_state_run_advance;
    ent->unk19C = enemy_setup_wait;
    ent->unk1A0[0] = enemy_end_countdown;
    ent->unk1A0[1] = enemy_end_countdown;
    state(owner, ent);
}
