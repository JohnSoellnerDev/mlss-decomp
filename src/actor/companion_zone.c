/* Companion objects that wander in their zone, play the run animation, jump, and spawn and
 * return home. */

#include "global.h"
#include "struct/behavior.h"
#include "struct/sensor.h"
#include "struct/sprite.h"
#include "struct/owner.h"
#include "struct/cell.h"
#include "struct/bits3.h"
#include "struct/lo3_bits.h"
#include "struct/bit5_bits.h"
#include "struct/bit3_bits.h"
#include "struct/bit4_bits.h"
#include "struct/seq_bits.h"
#include "stack_arg.h"
#include "text/text_window.h"
#include "system/ram_routines.h"
#include "actor/companion_zone.h"
#include "enemy/enemy_motion.h"
#include "field/obj_flags.h"
#include "field/obj_state.h"
#include "field/obj_tweens.h"
#include "gfx/sprite_parts.h"
#include "scene/zone_hits.h"
#include "actor/companion_ai.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "struct/companion_obj.h"
#include "struct/room.h"
#include "struct/field_obj.h"

struct ZoneAnim
{
    u8 filler0[0x1A];
    s16 unk1A;
    u16 unk1C;
    s16 unk1E;
};

struct FieldObj;
struct Room;

void zone_move_handler(struct Room *owner, struct CompanionObj *obj, u32 *slot)
{
    struct Behavior *ai = (struct Behavior *)((u8 *)obj + 0x58);
    struct Sensor *sensor = obj->sensor;
    struct CompanionObj *target;
    s16 box[8];
    s32 dx;
    s32 dy;
    s32 adx;
    s32 ady;
    s32 z;
    u32 dir;
    u16 speed;
    ByteArg zero = { 0 };

    switch (zone_point_code((struct Room *)owner, (struct FieldObj *)obj, 0))
    {
    case -1:
        goto halt;
    case 2:
        target = (struct CompanionObj *)owner->subA;
        break;
    case 0:
        target = owner->entries[0];
        break;
    case 1:
        target = owner->entries[1];
        break;
    }
    if ((sensor->unk18 << 8) > target->z + target->dz || (sensor->unk1A << 8) < target->z + target->dz)
    {
    halt:
        obj_halt((struct FieldObj *)obj, 1);
        return;
    }
    dx = target->x - obj->x;
    dy = target->y - obj->y;
    adx = dx;
    if (dx < 0)
        adx = -dx;
    ady = dy;
    if (dy < 0)
        ady = -dy;
    if (adx > ady)
    {
        obj->sprite->anim = 1;
        obj->sprite->mirror.bits.flip = dx < 0;
        dir = 2;
        if (dx < 0)
            dir = 6;
        obj->facing.bits.dir = dir;
    }
    else
    {
        obj->sprite->anim = dy >= 0 ? 2 : 0;
        dir = dy >= 0 ? 4 : 0;
        obj->facing.bits.dir = dir;
    }
    if ((u8)obj_target_in_reach((struct FieldObj *)obj, (struct FieldObj *)target))
    {
        if (ai->timer >= ai->anim158->unk1A)
        {
            ai->index += ai->anim158->unk1C;
            if (ai->index > ai->anim158->unk1E)
                ai->index = ai->anim158->unk1E;
        }
        ai->timer = 0;
        obj_random_cell((struct FieldObj *)obj, 4);
        *slot = (u32)zone_target_check;
        return;
    }
    {
        s32 vx = target->x - obj->x;
        s32 vy = target->y - obj->y;

        obj->angle = (vx | vy) ? (angle_of_vector16(vx, vy) + 0x10) >> 8 : 0xFF;
    }
    obj_box_to_stack(box, (struct FieldObj *)obj, 0x28, 0x10);
    box[0] = -box[0];
    box[3] = -box[3];
    if ((u8)boxes_overlap(box, (struct FieldObj *)obj, (struct FieldObj *)target, 0x7FFF, 0x7FFF))
        speed = obj->speed2F8;
    else
        speed = obj->speed23E;
    if ((s32)distance_xy((struct FieldObj *)target, (struct FieldObj *)obj) <= 0x2000)
        z = target->z + target->dz + 0x800;
    else
        z = target->z + target->dz + 0x2900;
    start_move_to_3d((struct FieldObj *)obj, target->x, target->y, z, speed, zero);
    step_pos_xyz((struct FieldObj *)obj);
    ai->timer++;
}

struct Bits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};

/* The part of an Obj from offset 0x58 on (the AI state handlers keep a pointer to it) */
struct ObjAi
{
    u8 filler0[0x14C];
    void *handlerC;   /* obj->handlerC */
    u8 filler150[0x178 - 0x150];
    u16 index178;     /* obj->index1D0 */
    u16 wait17A;      /* obj->wait1D2 */
    u16 phase17C;     /* obj->phase1D4 */
    u8 flags17E;      /* obj->flags1D6 */
};

/* gFrameAttrTable[kind * 16 + direction + 8]: the way an object of that kind faces */

enum Facing
{
    FACING_UP,
    FACING_RIGHT,
    FACING_DOWN,
    FACING_LEFT
};

/* Sprite tween modes (see field/obj_move.c) */
enum TweenMode
{
    TWEEN_STEP = 1,  /* add a step every frame until the target */
    TWEEN_TIMED = 2, /* reach the target after a number of frames */
};

/* Advances every running sprite tween by a frame */

void zone_entry_handler(struct Room *parent, struct FieldObj *obj)
{
    u16 *table;
    struct Sensor *sensor;
    struct FieldObj *entry;
    u16 *ea;
    s32 *tbl2;
    u8 idx;
    s8 zone;
    s32 pick;
    s32 dx;
    s32 dy;
    s32 ax;
    s32 ay;
    u32 rnd;
    u8 pick2;
    u32 face;
    s32 four;
    struct Bits3 *fb;

    table = obj->ai.params.wander.speed;
    sensor = (struct Sensor *)obj->ai.sensor;
    zone = zone_point_code((struct Room *)parent, obj, 0);
    if (zone != -1)
    {
        if (find_active_entry(parent, &idx) != 0)
            pick = idx;
        else
            pick = ((u32)parent->flags208 << 30) >> 31;
        entry = *(struct FieldObj **)((pick << 2) + (u32)parent + 0x28);
        {
            register s32 lo asm("r0") = sensor->unk18 << 8;

            if (lo <= entry->posZ + entry->zOffset && (sensor->unk1A << 8) >= entry->posZ + entry->zOffset)
            {
                rnd = mt19937_next();
                pick2 = rand_below(4, rnd);
                tbl2 = &obj->moveStartX;
                ea = &table[pick2];
                obj->moveSpeed = ea[0];
                *tbl2 = (s16)ea[0];
                obj->arcStep = ea[8];
                obj->gravity = (s16)ea[12];
                dx = entry->posX - obj->posX;
                dy = entry->posY - obj->posY;
                ax = dx;
                if (dx < 0)
                    ax = -dx;
                ay = dy;
                if (dy < 0)
                    ay = -dy;
                if (ax > ay)
                {
                    obj->sprite->anim = 1;
                    obj->sprite->mirror.bits.flip = dx >> 31;
                    ((struct Bits3 *)&obj->touch.bytes.b24)->field0 = dx < 0 ? 6 : 2;
                }
                else
                {
                    obj->sprite->anim = ((~dy) >> 31) & 2;
                    four = 4;
                    fb = (struct Bits3 *)&obj->touch.bytes.b24;
                    fb->field0 = ((~dy) >> 31) & four;
                }
                obj_load_record(obj->sprite, obj->sprite->anim, -1, NULL, 0);
                face = ((u32)obj->touch.bytes.b24 << 29) >> 30;
                obj_set_cell_coord((struct FieldObj *)obj, face, 0);
                obj_halt(obj, 0);
            }
        }
    }
}

/*
 * State that starts the move out of the zone: the sprite stretches back to full width (0x100)
 * over one of four random durations, then the object is set to zone_move_handler. Its
 * flags20C bits 5-7 are set for the whole move.
 */
void enter_zone_move(s32 unused, struct FieldObj *obj, void **handler_slot)
{
    u16 *params;
    u8 scaling;
    u32 rnd;
    u32 choice;
    u16 frames;

    {
        register u32 ofs asm("r0") = 0x100;

        params = (u16 *)((u8 *)obj + ofs);
    }
    if ((obj->ai.flags.byte & 4) == 0) /* stretch not started yet */
    {
        obj_set_sprite_link((struct FieldObj *)obj, 1);
        rnd = mt19937_next();
        choice = rand_below(4, rnd);
        frames = params[choice + 20];
        obj_set_motion_a_08046AA4((struct FieldObj *)obj, 2, 0, 0x100, frames);
        obj_advance_axes((struct FieldObj *)obj);
        ((struct Bits *)&obj->ai.flags.byte)->b2 = 1;
    }
    scaling = obj_flags_2b5_30_set((struct FieldObj *)obj);
    if (scaling == 0)
    {
        obj_clear_flags_2b5_30((struct FieldObj *)obj);
        ((struct Bits *)&obj->flags.bytes.b20C)->b7 = 1;
        ((struct Bits *)&obj->flags.bytes.b20C)->b6 = 1;
        ((struct Bits *)&obj->flags.bytes.b20C)->b5 = 1;
        ((struct Bits *)&obj->ai.flags.byte)->b2 = 0;
        *handler_slot = zone_move_handler;
    }
}

/*
 * State that sends the object home: squash its sprite to 1/16 width over one
 * of four random durations, then warp it back to its home position and leave
 * it hidden there, waiting in zone_entry_handler.
 */
void enter_zone_entry(s32 unused, struct FieldObj *obj, void **handler_slot)
{
    u16 *params;
    u8 squashing;
    u32 rnd;
    u32 choice;
    u16 frames;

    params = obj->ai.params.wander.speed;
    if ((obj->ai.flags.byte & 4) == 0) /* squash not started yet */
    {
        rnd = mt19937_next();
        choice = rand_below(4, rnd);
        frames = params[choice + 20];
        obj_set_motion_a_08046AA4((struct FieldObj *)obj, TWEEN_TIMED, 0, 0x10, frames);
        obj_advance_axes((struct FieldObj *)obj);
        ((struct Bits *)&obj->ai.flags.byte)->b2 = 1;
    }
    squashing = obj_flags_2b5_30_set((struct FieldObj *)obj);
    if (squashing == 0)
    {
        obj_clear_flags_2b5_30((struct FieldObj *)obj);
        obj_set_sprite_link((struct FieldObj *)obj, 0);
        obj->posX = obj->homeX;
        obj->posY = obj->homeY;
        obj->posZ = obj->homeZ;
        obj->zOffset = obj->homeZOffset;
        obj->ai.index = *(u16 *)((s8 *)obj->ai.rec + 0x18);
        ((struct Bits *)&obj->flags.bytes.b20C)->b7 = 0;
        ((struct Bits *)&obj->flags.bytes.b20C)->b6 = 0;
        ((struct Bits *)&obj->flags.bytes.b20C)->b5 = 0;
        ((struct Bits *)&obj->ai.flags.byte)->b2 = 0;
        *handler_slot = zone_entry_handler;
    }
}

/* Loads the first half of the object's parameter table (tbl) from its animation record (animTbl):
 * tbl[0..3] by a 4-halfword copy, tbl[4..7] and tbl[20..23] from single bytes, and the record's
 * middle block copied to obj + 0x110. The second half of the record is loaded by the function
 * described further down (the comment before the one that puts the object at its linked position). */
void load_anim_tables_plain(struct FieldObj *obj)
{
    register s16 *tbl asm("r4");
    s8 *rec;

    tbl = obj->ai.params.wander.speed;
    rec = (s8 *)obj->ai.rec;
    cpu_set(rec, tbl, 4);
    rec += 8;
    tbl[4] = rec[0];
    tbl[5] = rec[1];
    rec += 2;
    tbl[6] = rec[0];
    rec += 1;
    tbl[7] = rec[0];
    rec += 1;
    cpu_set(rec, (u8 *)obj + 0x110, 4);
    rec += 8;
    tbl[20] = rec[0];
    tbl[21] = rec[1];
    rec += 2;
    tbl[22] = rec[0];
    tbl[23] = rec[1];
}

/* Whether obj can reach target: obj's box, grown by 0x28 as its reach, must overlap the target's
   box. Then the offset along the dominant axis decides: within 0x3000 it depends on the facing
   (flags24 & 7, one of 8 directions) of the two objects; farther out, the target's edge facing
   obj is checked with edge_facing_ok. */
u32 obj_target_in_reach(struct FieldObj *obj, struct FieldObj *target)
{
    s16 hitbox[8];
    s32 targetX;
    s32 targetY;
    s32 objX;
    s32 objY;
    s32 deltaX;
    s32 deltaY;
    s32 absDeltaX;
    s32 absDeltaY;
    s32 dist;
    s32 edgeX;
    s32 edgeY;

    targetX = target->posX;
    targetY = target->posY;
    objX = obj->posX;
    objY = obj->posY;
    obj_box_to_stack(hitbox, obj, 0x28, 8);
    hitbox[0] = -hitbox[0];
    hitbox[3] = -hitbox[3];
    if ((u8)boxes_overlap(hitbox, (struct FieldObj *)obj, (struct FieldObj *)target, 0x7FFF, 0x7FFF) == 0)
        return 0;

    deltaX = targetX - objX;
    absDeltaX = deltaX < 0 ? -deltaX : deltaX;
    deltaY = targetY - objY;
    absDeltaY = deltaY < 0 ? -deltaY : deltaY;
    if (absDeltaX >= absDeltaY)
    {
        dist = deltaX;
        if ((dist < 0 ? -dist : dist) <= 0x3000)
        {
            if (dist < 0)
            {
                if ((obj->touch.bytes.b24 & 7) != 2 && (target->touch.bytes.b24 & 7) == 2)
                    return 1;
                if (targetY >= objY)
                {
                    if ((target->touch.bytes.b24 & 7) == 1)
                        return 1;
                }
                else
                {
                    if ((target->touch.bytes.b24 & 7) == 3)
                        return 1;
                }
            }
            else
            {
                if ((obj->touch.bytes.b24 & 7) != 6 && (target->touch.bytes.b24 & 7) == 6)
                    return 1;
                if (targetY >= objY)
                {
                    if ((target->touch.bytes.b24 & 7) == 7)
                        return 1;
                }
                else
                {
                    if ((target->touch.bytes.b24 & 7) == 5)
                        return 1;
                }
            }
        }
        else
        {
            dist = target->posX - obj->posX;
            if (dist < 0)
                dist = -dist;
            edgeX = targetY - target->boxDepth - dist;
            edgeX = objY - edgeX;
            edgeY = target->posY + dist;
            edgeY -= objY;
            if (deltaX < 0)
                return edge_facing_ok(target, edgeX, edgeY, 2, 1, 3);
            return edge_facing_ok(target, edgeX, edgeY, 6, 7, 5);
        }
    }
    else
    {
        dist = deltaY;
        if ((dist < 0 ? -dist : dist) <= 0x3000)
        {
            if (deltaY < 0)
            {
                if ((obj->touch.bytes.b24 & 7) != 4 && (target->touch.bytes.b24 & 7) == 4)
                    return 1;
                if (targetX >= objX)
                {
                    if ((target->touch.bytes.b24 & 7) == 5)
                        return 1;
                }
                else
                {
                    if ((target->touch.bytes.b24 & 7) == 3)
                        return 1;
                }
            }
            else
            {
                if ((obj->touch.bytes.b24 & 7) != 0 && (target->touch.bytes.b24 & 7) == 0)
                    return 1;
                if (targetX >= objX)
                {
                    if ((target->touch.bytes.b24 & 7) == 7)
                        return 1;
                }
                else
                {
                    if ((target->touch.bytes.b24 & 7) == 1)
                        return 1;
                }
            }
        }
        else
        {
            if (deltaY < 0)
                dist = -deltaY;
            edgeX = targetX - MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(target->boxWidth, 2) - dist;
            edgeX = objX - edgeX;
            edgeY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(target->boxWidth, 2) + targetX + dist;
            edgeY -= objX;
            if (deltaY < 0)
                return edge_facing_ok(target, edgeX, edgeY, 4, 5, 3);
            return edge_facing_ok(target, edgeX, edgeY, 0, 7, 1);
        }
    }
    return 0;
}

/*
 * Seek handler: when an active owner entry is near, pick a point beside obj
 * from the direction to it (on an odd roll of 0-99 by quadrant = 8-way
 * direction / 2, otherwise by the 8-way direction itself; only cases 0-3 set
 * a point) and probe it 3 px above obj's height. If nothing is in the way,
 * start walking and hand over to obj_run_step. Otherwise keep stepping, and
 * when the step ends wander toward an edge picked at random from obj->tbl.
 */
void obj_seek_entry(struct Room *owner, struct FieldObj *obj, void **slot)
{
    struct FieldObj *target;
    u8 *base58;
    u16 *table;
    u8 idx;
    s32 roll;
    s32 dir;
    s32 quadrant;
    s32 (*div)(s32, s32);
    s32 dx;
    s32 dy;
    s32 aimX;
    s32 aimY;
    s32 z;
    u8 blocked;
    u8 stepped;
    s32 pickA;
    s32 pickB;
    u16 wanderA;
    s16 wanderB;

    base58 = (u8 *)obj + 0x58;
    table = obj->ai.params.wander.speed;
    if (find_active_entry(owner, &idx) != 0)
    {
        /* owner->entries[idx] */
        target = *(owner->entries + idx);
        if ((u8)obj_near(obj, target) != 0)
        {
            roll = rand_below(100, mt19937_next());
            if ((roll & 1) != 0)
            {
                div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
                dx = target->posX - obj->posX;
                dy = target->posY - obj->posY;
                if ((dx | dy) != 0)
                    dir = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
                else
                    dir = -1;
                quadrant = div(dir, 2);
                switch (quadrant)
                {
                case 0:
                    aimX = obj->posX - 0x600;
                    aimY = obj->posY - 0x1500;
                    break;
                case 1:
                    aimX = obj->posX + 0x1200;
                    aimY = obj->posY - 0x600;
                    break;
                case 2:
                    aimX = obj->posX + 0x500;
                    aimY = obj->posY;
                    break;
                case 3:
                    aimX = obj->posX - 0x1200;
                    aimY = obj->posY;
                    break;
                }
            }
            else
            {
                dx = target->posX - obj->posX;
                dy = target->posY - obj->posY;
                if ((dx | dy) != 0)
                    dir = ((angle_of_vector16(dx, dy) + 0x1000) >> 13) & 7;
                else
                    dir = -1;
                switch (dir)
                {
                case 0:
                    aimX = obj->posX - 0x600;
                    aimY = obj->posY - 0x1500;
                    break;
                case 1:
                    aimX = obj->posX + 0x1200;
                    aimY = obj->posY;
                    break;
                case 2:
                    aimX = obj->posX + 0x500;
                    aimY = obj->posY + 0xA00;
                    break;
                case 3:
                    aimX = obj->posX - 0x1200;
                    aimY = obj->posY;
                    break;
                }
            }
            z = obj->posZ + obj->zOffset + 0x300;
            blocked = probe_body_hit((struct FieldObj *)owner, obj->u.enemy.body, aimX, aimY, z, 1, NULL);
            if (blocked == 0)
            {
                obj_start_walk(owner, obj, 0, 1);
                *(u16 *)(base58 + 0x17C) = blocked; /* obj->unk1D4 = 0 */
                *slot = obj_run_step;
                return;
            }
        }
    }
    stepped = step_pos_xy_c(obj);
    if (stepped == 0)
    {
        pickA = rand_below(2, mt19937_next());
        wanderA = table[pickA + 0x18];
        pickB = rand_below(4, mt19937_next());
        wanderB = table[pickB];
        wander_to_edge(obj, wanderA, wanderB);
    }
}

/* Run handler: plays the three stages of the run animation, starting the next stage each time
 * the cell's animation finishes. Once the last stage's cell counter passes 95, clears the run
 * flags on obj and its linked object and hands over to obj_after_run. */
void obj_run_step(void *owner, struct FieldObj *obj, void **handler_slot)
{
    u16 *stage;
    struct Cell *cell;

    stage = &obj->ai.timer;
    switch (*stage)
    {
    case 0:
        cell = (struct Cell *)obj->sprite;
        if ((cell->unk12 & SPRITE_ANIM_DONE) != 0)
        {
            obj_start_walk(owner, obj, 1, 1);
            *stage = *stage + 1;
        }
        break;
    case 1:
        cell = (struct Cell *)obj->sprite;
        if ((cell->unk12 & SPRITE_ANIM_DONE) != 0)
        {
            obj_start_walk(owner, obj, 2, 1);
            *stage = *stage + 1;
        }
        break;
    case 2:
        cell = (struct Cell *)obj->sprite;
        if (cell->unk2C > 95)
        {
            obj->flags.bits.unk20D_2 = 0;
            obj->u.enemy.body->flags.bits.unk20D_2 = 0;
            obj->flags.bits.state = 0;
            *handler_slot = obj_after_run;
        }
        break;
    }
}

// Runs the owner's linked object through its phases (phase1D4). Phase 2 picks at random: 60% of
// the time it hops in place and goes to phase 0x400 (wait for the sprite's anim to end); otherwise
// it launches toward the focus target (phase 3). Phase 3 rises and then aims at the focus (phase 4),
// phase 4 homes in on it, and phase 5 (or 6, for the landing) keeps moving until the box overlaps
// the target, then hands the object back to the seek/wander states. Phase 0x401 starts a walk.
void obj_after_run(struct Room *owner, struct FieldObj *obj, void **slot)
{
    struct ObjAi *ai;
    u16 *table;
    struct FieldObj *target;
    s16 box[8];
    s32 dx;
    s32 dy;
    s32 dist;
    s32 z;
    s16 scale;
    u8 *aiFlags;
    struct FieldObj *body;
    ByteArg zero = { 0 };

    ai = (struct ObjAi *)((u8 *)obj + 0x58);
    table = obj->u.enemy.body->ai.params.wander.speed;
    target = (struct FieldObj *)owner->subA;
    switch (obj->ai.timer)
    {
    case 2:
        if ((u32)rand_below(100, mt19937_next()) < 60)
        {
            struct Bits *bits;

            obj_place_linked(obj, 0);
            obj_set_motion_a_08046AA4((struct FieldObj *)obj->u.enemy.body, 2, 0, 0x100, 1);
            obj_set_motion_b((struct FieldObj *)obj->u.enemy.body, 2, 0, 0x100, 1);
            obj_advance_axes((struct FieldObj *)obj->u.enemy.body);
            obj_clear_flags_2b5_30((struct FieldObj *)obj->u.enemy.body);
            obj_clear_flags_2b5_c0((struct FieldObj *)obj->u.enemy.body);
            obj->u.enemy.body->flags.bits.state = 4;
            obj->u.enemy.body->sprite->animSpeed = table[rand_below(4, mt19937_next()) + 4];
            bits = (struct Bits *)&obj->u.enemy.body->flags.bytes.b20C;
            bits->b5 = 0;
            bits->b7 = 0;
            bits->b6 = 0;
            ((struct Bits *)&obj->u.enemy.body->flags.bytes.b20F)->b2 = 0;
            obj->ai.timer = 0x400;
        }
        else
        {
            struct Bits *bits;

            bits = (struct Bits *)&obj->u.enemy.body->flags.bytes.b20C;
            bits->b5 = 1;
            bits->b7 = 1;
            bits->b6 = 1;
            obj_place_linked(obj, 1);
            ((struct Bits *)&obj->u.enemy.body->flags.bytes.b20F)->b2 = 1;
            scale = kind_value(3);
            obj_set_motion_a_08046AA4((struct FieldObj *)obj->u.enemy.body, 2, 0, scale, 1);
            obj_set_motion_b((struct FieldObj *)obj->u.enemy.body, 2, 0, scale, 1);
            obj_advance_axes((struct FieldObj *)obj->u.enemy.body);
            obj_clear_flags_2b5_30((struct FieldObj *)obj->u.enemy.body);
            obj_clear_flags_2b5_c0((struct FieldObj *)obj->u.enemy.body);
            obj->u.enemy.body->moveStepZ = table[rand_below(4, mt19937_next()) + 8];
            obj->u.enemy.body->gravity = (s16)table[rand_below(4, mt19937_next()) + 12];
            obj->u.enemy.body->flags.bits.state = 0;
            dx = target->posX - obj->posX;
            dy = target->posY - obj->posY;
            dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy) / 256;
            obj->u.enemy.body->speedX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, dist);
            obj->u.enemy.body->speedY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, dist);
            obj->ai.timer++;
        }
        break;
    case 3:
        body = obj->u.enemy.body;
        body->posX += body->speedX;
        body->posY += body->speedY;
        body->zOffset += body->moveStepZ;
        body->moveStepZ -= body->gravity;
        if (obj->u.enemy.body->moveStepZ <= 0)
        {
            obj_set_motion_a_08046AA4((struct FieldObj *)obj->u.enemy.body, 2, 0, 5,
                                      (u16)((s16)kind_value(3) / 2));
            obj_set_motion_b((struct FieldObj *)obj->u.enemy.body, 2, 0, 5, (u16)((s16)kind_value(3) / 2));
            obj->ai.index = 30;
            obj->u.enemy.body->flags.bits.state = 4;
            obj->u.enemy.body->sprite->animSpeed = table[rand_below(4, mt19937_next()) + 4];
            obj->ai.waitTimer = table[rand_below(4, mt19937_next()) + 20];
            slot[0] = tick_store;
            slot[3] = obj_after_run;
            obj->u.enemy.body->moveDestX = ((struct FieldObj *)owner->subA)->posX;
            obj->u.enemy.body->moveDestY = ((struct FieldObj *)owner->subA)->posY;
            obj->ai.timer++;
        }
        break;
    case 4:
        dx = obj->u.enemy.body->moveDestX + (target->posX - obj->u.enemy.body->moveDestX) / 20;
        dy = obj->u.enemy.body->moveDestY + (target->posY - obj->u.enemy.body->moveDestY) / 20;
        z = target->posZ + target->zOffset + 0xF00;
        start_move_to_3d(obj->u.enemy.body, dx, dy, z, table[rand_below(4, mt19937_next())], zero);
        if (obj->u.enemy.body->speedX == 0 || obj->u.enemy.body->speedY == 0)
        {
            dx = target->posX - obj->u.enemy.body->posX;
            dy = target->posY - obj->u.enemy.body->posY;
            dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy) / 256;
            if (obj->u.enemy.body->speedX == 0)
                obj->u.enemy.body->speedX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, dist);
            if (obj->u.enemy.body->speedY == 0)
                obj->u.enemy.body->speedY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, dist);
        }
        else
        {
            obj->u.enemy.body->speedX -=
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->u.enemy.body->speedY, 2);
            obj->u.enemy.body->speedY -=
                MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->u.enemy.body->speedY, 2);
        }
        ai->phase17C++;
    case 5:
        obj_box_to_stack(box, obj, 0x28, 0x10);
        box[0] = -box[0];
        box[3] = -box[3];
        aiFlags = &ai->flags17E;
        if (((struct Bits *)aiFlags)->b4 == 0)
        {
            if ((u8)boxes_overlap(box, (struct FieldObj *)obj, (struct FieldObj *)target, 0x7FFF, 0x7FFF) ==
                0)
                ((struct Bits *)aiFlags)->b4 = 1;
        }
        else if ((u8)boxes_overlap(box, (struct FieldObj *)obj, (struct FieldObj *)target, 0x7FFF, 0x7FFF) !=
                     0 &&
                 ai->index178 == 0)
        {
            dx = target->posX - obj->u.enemy.body->posX;
            dy = target->posY - obj->u.enemy.body->posY;
            dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy) / 256;
            obj->u.enemy.body->speedX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx, dist);
            obj->u.enemy.body->speedY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy, dist);
            ((struct Bits *)aiFlags)->b4 = 0;
            ai->phase17C++;
            return;
        }
        obj->u.enemy.body->posX += obj->u.enemy.body->speedX;
        obj->u.enemy.body->posY += obj->u.enemy.body->speedY;
        obj->u.enemy.body->zOffset += obj->u.enemy.body->moveStepZ;
        obj_advance_axes((struct FieldObj *)obj->u.enemy.body);
        if (obj->u.enemy.body->sprite->unk04 <= 0xA0)
        {
            obj_clear_flags_2b5_30((struct FieldObj *)obj->u.enemy.body);
            ((struct Bits *)&ai->flags17E)->b2 = 1;
        }
        if (obj->u.enemy.body->sprite->scale <= 0xA0)
        {
            obj_clear_flags_2b5_c0((struct FieldObj *)obj->u.enemy.body);
            ((struct Bits *)&ai->flags17E)->b3 = 1;
        }
        if (!(obj->u.enemy.body->flags.bytes.b20C & 1) || (obj->u.enemy.body->flags.bytes.b216 & 0x20) ||
            (ai->flags17E & 0xC) == 0xC)
        {
            ((struct Bits *)&ai->flags17E)->b3 = 0;
            ((struct Bits *)&ai->flags17E)->b2 = 0;
            obj_set_or_add_pos((struct FieldObj *)obj->u.enemy.body, obj->posX, obj->posY,
                               obj->posZ + obj->zOffset, 1, 0);
            obj_set_active((struct FieldObj *)obj->u.enemy.body, 0);
            obj_set_sprite_link((struct FieldObj *)obj->u.enemy.body, 0);
            ai->wait17A = table[rand_below(4, mt19937_next()) + 20];
            slot[0] = tick_store;
            slot[3] = start_wander_b;
            ai->handlerC = obj_seek_entry;
            return;
        }
        if (ai->index178 != 0)
            ai->index178--;
        ai->phase17C--;
        break;
    case 6:
        body = obj->u.enemy.body;
        body->posX += body->speedX;
        body->posY += body->speedY;
        obj_advance_axes(body);
        if (obj->u.enemy.body->sprite->unk04 <= 0xA0)
        {
            obj_clear_flags_2b5_30((struct FieldObj *)obj->u.enemy.body);
            ((struct Bits *)&obj->ai.flags.byte)->b2 = 1;
        }
        if (obj->u.enemy.body->sprite->scale <= 0xA0)
        {
            obj_clear_flags_2b5_c0((struct FieldObj *)obj->u.enemy.body);
            ((struct Bits *)&obj->ai.flags.byte)->b3 = 1;
        }
        if (!(obj->u.enemy.body->flags.bytes.b20C & 1) || (obj->u.enemy.body->flags.bytes.b216 & 0x20) ||
            (obj->ai.flags.byte & 0xC) == 0xC)
        {
            obj->flags.bits.unk20D_2 = 1;
            ((struct Bits *)&ai->flags17E)->b3 = 0;
            ((struct Bits *)&ai->flags17E)->b2 = 0;
            obj_set_or_add_pos((struct FieldObj *)obj->u.enemy.body, obj->posX, obj->posY,
                               obj->posZ + obj->zOffset, 1, 0);
            obj_set_active((struct FieldObj *)obj->u.enemy.body, 0);
            obj_set_sprite_link((struct FieldObj *)obj->u.enemy.body, 0);
            ai->wait17A = table[rand_below(4, mt19937_next()) + 20];
            slot[0] = tick_store;
            slot[3] = start_wander_b;
            ai->handlerC = obj_seek_entry;
            return;
        }
        break;
    case 0x400:
        if (obj->u.enemy.body->sprite->flags.bits.animDone)
        {
            obj_set_sprite_link((struct FieldObj *)obj->u.enemy.body, 0);
            obj_set_active((struct FieldObj *)obj->u.enemy.body, 0);
            obj->ai.waitTimer = 15;
            slot[3] = slot[0];
            slot[0] = tick_store;
            obj->ai.timer++;
        }
        break;
    case 0x401:
        obj_start_walk(owner, obj, 2, 0);
        obj->flags.bits.state = 1;
        obj->sprite->flags.bits.mode = 0;
        obj->ai.waitTimer = 60;
        slot[0] = tick_store;
        slot[3] = start_wander_b;
        obj->ai.handler[1] = obj_seek_entry;
        break;
    }
    obj->u.enemy.body->boxWidth = depth_scale_c(obj->sprite->scale);
    obj->u.enemy.body->boxHeight = depth_scale_b(obj->sprite->scale);
    obj->u.enemy.body->boxDepth = depth_scale_a(obj->sprite->scale);
}

/*
 * Puts the object at its linked object's position (z + dz as its height), loads cell
 * record 0xC, sets its flags, and fills its parameter table from the second half of its
 * animation record (load_anim_tables_plain loads the first half):
 *   tbl[8..11] <- rec[0x1C..0x23]   tbl[12..15] <- rec[0x24..0x27]
 *   tbl[4..7]  <- rec[0x28..0x2B]   tbl[20..23] <- rec[0x2C..0x2F]
 *   tbl[0..3]  <- rec[0x30..0x37]
 * (cpu_set with control 4 copies four halfwords; the single bytes are signed.)
 */
void obj_init_from_link(struct FieldObj *obj)
{
    s16 *tbl;
    s8 *rec;

    tbl = obj->ai.params.wander.speed;
    obj_set_or_add_pos((struct FieldObj *)obj, obj->u.enemy.body->posX, obj->u.enemy.body->posY,
                       obj->u.enemy.body->posZ + obj->u.enemy.body->zOffset, 1, 0);
    obj->flags.bits.state = 4;
    obj_load_record(obj->sprite, 0xC, -1, NULL, 0);
    obj->flags.bits.stoppedByTiles = 1;
    obj->flags.bits.airborne = 0;
    obj->flags.bits.unk20D_6 = 0;
    obj->flags.bits.unk20E_2 = 0;
    /* the 3-bit field at bits 15-17 of the flags word = 1 */
    *(u32 *)&obj->flags.bytes.b20C = (*(u32 *)&obj->flags.bytes.b20C & 0xFFFC7FFF) | 0x8000;
    ((struct Bits *)&obj->flags.bytes.b20F)->b2 = 1;

    rec = (s8 *)obj->ai.rec;
    cpu_set(rec + 0x1C, &obj->ai.params.wander.jumpSpeed[0], 4);
    tbl[12] = rec[0x24];
    tbl[13] = rec[0x25];
    tbl[14] = rec[0x26];
    tbl[15] = rec[0x27];
    tbl[4] = rec[0x28];
    tbl[5] = rec[0x29];
    tbl[6] = rec[0x2A];
    tbl[7] = rec[0x2B];
    tbl[20] = rec[0x2C];
    tbl[21] = rec[0x2D];
    tbl[22] = rec[0x2E];
    tbl[23] = rec[0x2F];
    cpu_set(rec + 0x30, tbl, 4);
}

// Starts one stage (mode 0, 1 or 2) of the object's run animation: picks one of the four
// random values in tbl[4..7] for the cell, and if face_target is set first turns the
// object toward the owner's active entry (directions in flags24: 0 up, 2 right, 4 down,
// 6 left). The frame comes from gFrameAttrTable by kind (flags216) and direction, plus 4/8/12.
void obj_start_walk(struct Room *owner, struct FieldObj *obj, u16 mode, u8 face_target)
{
    struct FieldObj *target;
    u16 *params;
    u8 activeIdx;
    s32 pick;
    s32 targetIdx;
    s32 dx;
    s32 dy;
    s32 absDx;
    s32 absDy;
    u32 frame;
    s32 down;
    struct Bits3 *dirBits;

    params = obj->ai.params.wander.speed;
    pick = rand_below(4, mt19937_next());
    obj->sprite->animSpeed = params[pick + 4];
    obj->flags.bits.state = 1;
    if (face_target != 0)
    {
        if (find_active_entry(owner, &activeIdx) != 0)
            targetIdx = activeIdx;
        else
            targetIdx = ((u32)owner->flags208 << 30) >> 31;
        target = *(struct FieldObj **)((targetIdx << 2) + (u32)owner + 0x28);
        dx = target->posX - obj->posX;
        dy = target->posY - obj->posY;
        absDx = dx;
        if (dx < 0)
            absDx = -dx;
        absDy = dy;
        if (dy < 0)
            absDy = -dy;
        if (absDx > absDy)
        {
            /* face left or right, mirrored when the target is to the left */
            obj->sprite->anim = 1;
            obj->sprite->mirror.bits.flip = dx >> 31;
            ((struct Bits3 *)&obj->touch.bytes.b24)->field0 = dx < 0 ? 6 : 2;
        }
        else
        {
            /* face down (dy >= 0) or up */
            obj->sprite->anim = ((~dy) >> 31) & 2;
            down = 4;
            dirBits = (struct Bits3 *)&obj->touch.bytes.b24;
            dirBits->field0 = ((~dy) >> 31) & down;
        }
    }
    switch (mode)
    {
    case 0:
        frame = gFrameAttrTable[((((u32)obj->flags.bytes.b216 << 28) >> 30) << 4) +
                                (((u32)obj->touch.bytes.b24 << 29) >> 29) + 8];
        frame += 4;
        break;
    case 1:
        frame = gFrameAttrTable[((((u32)obj->flags.bytes.b216 << 28) >> 30) << 4) +
                                (((u32)obj->touch.bytes.b24 << 29) >> 29) + 8];
        frame += 8;
        break;
    case 2:
        frame = gFrameAttrTable[((((u32)obj->flags.bytes.b216 << 28) >> 30) << 4) +
                                (((u32)obj->touch.bytes.b24 << 29) >> 29) + 8];
        frame += 0xC;
        break;
    default:
        return;
    }
    obj_set_cell_coord((struct FieldObj *)obj, frame, 0);
    obj->sprite->flags.bits.mode = 1;
}

/* Shows the object's linked object in front of it, by the way it faces (gFrameAttrTable), 6 pixels
   above it, with animation 0xC (alt set; slightly different offsets) or 0xD. Coordinates are in
   1/256 pixels. */
void obj_place_linked(struct FieldObj *obj, u8 alt)
{
    struct FieldObj *linked;
    s32 x;
    s32 y;
    s32 facing;

    linked = obj->u.enemy.body;
    if (alt != 0)
    {
        facing = gFrameAttrTable[((((u32)obj->flags.bytes.b216 << 28) >> 30) << 4) +
                                 (((u32)obj->touch.bytes.b24 << 29) >> 29) + 8];
        switch (facing)
        {
        case FACING_RIGHT:
            x = obj->posX + 0x1200;
            y = obj->posY - 0x600;
            break;
        case FACING_UP:
            x = obj->posX - 0x600;
            y = obj->posY - 0x1500;
            break;
        case FACING_DOWN:
            x = obj->posX + 0x500;
            y = obj->posY;
            break;
        case FACING_LEFT:
            x = obj->posX - 0x1200;
            y = obj->posY;
            break;
        }
    }
    else
    {
        facing = gFrameAttrTable[((((u32)obj->flags.bytes.b216 << 28) >> 30) << 4) +
                                 (((u32)obj->touch.bytes.b24 << 29) >> 29) + 8];
        switch (facing)
        {
        case FACING_UP:
            x = obj->posX - 0x600;
            y = obj->posY - 0x1500;
            break;
        case FACING_RIGHT:
            x = obj->posX + 0x1200;
            y = obj->posY;
            break;
        case FACING_DOWN:
            x = obj->posX + 0x500;
            y = obj->posY + 0xA00;
            break;
        case FACING_LEFT:
            x = obj->posX - 0x1200;
            y = obj->posY;
            break;
        }
    }
    obj_set_or_add_pos((struct FieldObj *)linked, x, y, obj->posZ + obj->zOffset + 0x600, 1, 0);
    if (alt != 0)
    {
        obj_load_record(linked->sprite, 0xC, -1, NULL, 0);
    }
    else
    {
        obj_load_record(linked->sprite, 0xD, -1, NULL, alt);
    }
    sprite_step_e6a0(linked->sprite);
    obj_set_active((struct FieldObj *)linked, 1);
    obj_set_sprite_link((struct FieldObj *)linked, 1);
}

/* Scale for the box depth (unk276) of a cell at `depth` (cell->scaleY6): the first of the three band
 * tables (see depth_scale_b). Bands end at depths 208, 256, 304, 352, 400, 448 and 512; deeper gives 0. */
u32 depth_scale_a(s16 depth)
{
    if (depth <= 208)
        return 0x400;
    if (depth <= 256)
        return 0x600;
    if (depth <= 304)
        return 0x600;
    if (depth <= 352)
        return 0x700;
    if (depth <= 400)
        return 0x800;
    if (depth <= 448)
        return 0x800;
    if (depth <= 512)
        return 0xA00;
    return 0;
}

/* Scale for a cell at depth `depth` (cell->scaleY6), taken from the middle one of three band
 * tables (depth_scale_a/c are the others). Bands end at depths 208, 256, 304, 352, 400, 448 and
 * 512; deeper than 512 gives 0. */
u32 depth_scale_b(s16 depth)
{
    if (depth <= 208)
        return 0x500;
    if (depth <= 256)
        return 0x700;
    if (depth <= 304)
        return 0x900;
    if (depth <= 352)
        return 0xB00;
    if (depth <= 400)
        return 0xC00;
    if (depth <= 448)
        return 0xD00;
    if (depth <= 512)
        return 0xF00;
    return 0;
}

/* Box width scale (obj->body->unk272[0], 8.8) for a cell at depth `depth` (cell->scaleY6). Three
 * band tables (depth_scale_a/b/c) share the same depth bands: 208, 256, 304, 352, 400, 448 and 512;
 * deeper than 512 gives 0. */
u32 depth_scale_c(s16 depth)
{
    if (depth <= 208)
        return 0x800;
    if (depth <= 256)
        return 0xA00;
    if (depth <= 304)
        return 0xA00;
    if (depth <= 352)
        return 0xC00;
    if (depth <= 400)
        return 0xC00;
    if (depth <= 448)
        return 0x1200;
    if (depth <= 512)
        return 0x1400;
    return 0;
}

/* Returns the motion scale for a kind, in 8.8 fixed point (0x100 is 1.0): 0 -> 1.0, 1 -> 1.5,
 * 2 and up -> 1.375, negative -> 1/16. */
u32 kind_value(s8 kind)
{
    if (kind == 0)
        return 0x100;
    if (kind == 1)
        return 0x180;
    if (kind > 1)
        return 0x160;
    return 0x10;
}

/* Returns 1 if self's hit box (flags 0x28, index 8) overlaps other's box within a 0x30 z-range, else 0. */
u32 obj_near(void *self, void *other)
{
    s16 box[8];
    u32 hit;

    obj_box_mirror_to_stack(box, self, 0x28, 8);
    hit = boxes_overlap(box, self, other, 0x30, 0x30);
    if ((hit << 24) != 0)
        hit = 1;
    return hit;
}

/* Sets an object up as an AI-driven walker: flags33E bit 4 on, its linked object's flags20D bit 2 off,
 * its record fields reset and the linked object initialised, then flags33D bit 3 on and its index and
 * flags1D6 bit 0 cleared; its handlers become run_state_handler, start_wander_b and obj_seek_entry. */
void obj_init_ai(s32 unused, struct FieldObj *obj)
{
    struct FieldObj **linkSlot;

    ((struct Bits *)&obj->u.enemy.flags.bytes.b33E)->b4 = 1;
    linkSlot = &obj->u.enemy.body;
    (*linkSlot)->flags.bits.unk20D_2 = 0;
    reset_record_fields(obj);
    obj_init_from_link(*linkSlot);
    ((struct Bits *)&obj->u.enemy.flags.bytes.b33D)->b3 = 1;
    obj->ai.index = 0;
    ((struct Bits *)&obj->ai.flags.byte)->b0 = 0;
    obj->ai.state = run_state_handler;
    obj->ai.handler[0] = start_wander_b;
    obj->ai.handler[1] = obj_seek_entry;
}

/* The facing direction (0-7) in unk24's low 3 bits. */
static inline u32 obj_facing(struct FieldObj *obj)
{
    return ((u32)obj->touch.bytes.b24 << 29) >> 29;
}
struct CompanionObj;
struct Room;

/* Halts the object: clears its seq mid2 bits and unk2B4, then hands it to the zone entry handler when
 * entry is nonzero, or to the zone move handler when entry is 0. */
void obj_halt(struct FieldObj *obj, u8 entry)
{
    ((struct SeqBits *)&obj->flags.bytes.b212)->dir = 0;
    obj->blinkTimer = 0;
    if (entry == 0)
    {
        obj->ai.handler[0] = enter_zone_move;
    }
    else
    {
        obj->ai.handler[0] = enter_zone_entry;
    }
}

/* Whether obj's facing is one of the directions that may pass the edge at (x, y). The edge sits at
 * the object's width (width283 * 0x100) from its origin: near the corner any of dirDiag, dirY or dirX
 * passes, past the edge in y only dirY passes (it's the side the point is on), past it in x only dirX,
 * and past both only dirDiag. */
u32 edge_facing_ok(struct FieldObj *obj, s32 x, s32 y, u8 dirDiag, u8 dirY, u8 dirX)
{
    s32 edge;

    edge = obj->spriteHeight << 8;
    if (x <= edge)
    {
        if (y <= edge)
        {
            if (obj_facing(obj) == dirDiag || obj_facing(obj) == dirY || obj_facing(obj) == dirX)
                return 1;
        }
        else
        {
            if (obj_facing(obj) == dirY)
                return 1;
        }
    }
    else
    {
        if (y <= edge)
        {
            if (obj_facing(obj) == dirX)
                return 1;
        }
        else
        {
            if (obj_facing(obj) == dirDiag)
                return 1;
        }
    }
    return 0;
}

/* Picks a random entry (table slots 4-7) as the object's cell value, sets the low 3 mode
   bits of flags214 to 1, and moves the object to the cell at baseKind plus the frame
   attribute for its unk216 and facing (gFrameAttrTable). */
void obj_random_cell(struct FieldObj *obj, s32 baseKind)
{
    u8 kind;
    s16 *table;
    u8 *cell;
    u16 value;
    s32 idx;

    kind = baseKind;
    table = obj->ai.params.wander.speed;
    idx = rand_below(4, mt19937_next());
    cell = (u8 *)obj->sprite;
    value = table[idx + 4];
    cell[0x20] = value;
    obj->flags.bits.state = 1;
    obj_set_cell_coord((struct FieldObj *)obj,
                       kind + gFrameAttrTable[((((u32)obj->flags.bytes.b216 << 28) >> 30) << 4) +
                                              (((u32)obj->touch.bytes.b24 << 29) >> 29) + 8],
                       0);
}

/* Checks obj against its zone: if it has left the zone it halts. If it is still in the zone but out
   of reach of the parent's target, it reloads its wait (timerB from entryIndex) and sets the
   handlers zone_timer_step (slot[0]) and zone_start_move (slot[3]). */
void zone_target_check(struct Room *parent, struct FieldObj *obj, void **slot)
{
    if (zone_point_code(parent, obj, 0) == -1)
    {
        obj_halt(obj, 1);
    }
    else if ((u8)obj_target_in_reach(obj, parent->subA) == 0)
    {
        obj->ai.waitTimer = obj->ai.index;
        slot[0] = zone_timer_step;
        slot[3] = zone_start_move;
    }
}

/* Starts the zone AI: plain animation tables, motion axis A eased to 0x10 at speed 1, sprite
 * unlinked, the current position kept as home, the wait between moves loaded from the record,
 * and zone_entry_handler installed as the state handler. */
void obj_reset_home(void *parent, struct FieldObj *obj)
{
    ((struct Bit4Bits *)&obj->u.enemy.flags.bytes.b33E)->bit4 = 0;
    load_anim_tables_plain(obj);
    obj_set_motion_a_08046AA4((struct FieldObj *)obj, 2, 0, 0x10, 1);
    obj_advance_axes((struct FieldObj *)obj);
    obj_clear_flags_2b5_30((struct FieldObj *)obj);
    obj_set_sprite_link((struct FieldObj *)obj, 0);
    obj->homeX = obj->posX;
    obj->homeY = obj->posY;
    obj->homeZ = obj->posZ;
    obj->homeZOffset = obj->zOffset;
    obj->ai.index = ((u16 *)obj->ai.rec)[0x18 / 2];
    obj->ai.state = run_state_handler;
    obj->ai.handler[0] = zone_entry_handler;
}

/* Turns the object off (not active) and unlinks it from its sprite. */
void obj_deactivate(struct FieldObj *obj)
{
    obj_set_active((struct FieldObj *)obj, 0);
    obj_set_sprite_link((struct FieldObj *)obj, 0);
}

/* Loads the record for the object's kind (0 or 1) into its cell, marks its low3 state as 1, and hands the
 * object's next step to follow_entry_axis. */
void obj_load_kind_record(s32 unused, struct FieldObj *obj, void **handler)
{
    s32 kind;

    kind = obj->ai.hopHeight;
    switch (kind)
    {
    case 0:
        obj_load_record(obj->sprite, 6, -1, NULL, kind);
        break;
    case 1:
        obj_load_record(obj->sprite, 7, -1, NULL, 0);
        break;
    }
    obj->flags.bits.state = 1;
    handler[0] = follow_entry_axis;
}

/* Once obj's cell value v2C passes 0xDF, clears obj's and its linked object's flags and starts the
 * linked one at a random offset: 3 times in 4 (roll above 249 of 1000) with flag 1 and
 * spawn_big_handler, else with flag 0 and spawn_small_handler. obj goes on to zone_pick_handler. */
void obj_roll_spawn(s32 unused, struct FieldObj *obj, void **slot)
{
    struct FieldObj *linked = obj->u.enemy.body;
    u32 rnd;

    if (obj->sprite->unk2C > 0xDF)
    {
        obj->flags.bits.state = 0;
        obj->flags.bits.unk20D_2 = 0;
        ((struct Bit5Bits *)&linked->flags.bytes.b216)->bit5 = 0;
        rnd = mt19937_next();
        if ((u32)rand_below(1000, rnd) > 249)
        {
            spawn_random_offset((struct CompanionObj *)linked, 1);
            linked->ai.handler[0] = spawn_big_handler;
        }
        else
        {
            spawn_random_offset((struct CompanionObj *)linked, 0);
            linked->ai.handler[0] = spawn_small_handler;
        }
        *slot = zone_pick_handler;
    }
}

/* Runs when an object's wait in its zone is over (see zone_timer_step): picks a new random cell (kind 0),
 * puts zone_move_handler in slot[3] for the next wait, and runs that handler now. */
void zone_start_move(void *parent, struct FieldObj *obj, void **slot)
{
    void (*handler)();

    obj_random_cell(obj, 0);
    handler = zone_move_handler;
    slot[3] = handler;
    handler(parent, obj, slot);
}

/* Counts down the wait (timerB) of an object that is still in its zone. If it has left the zone it
   halts. When the wait runs out, the handler in slot[0] is replaced by slot[3] (zone_start_move). */
void zone_timer_step(void *parent, struct FieldObj *obj, void **slot)
{
    if (zone_point_code(parent, obj, 0) == -1)
    {
        obj_halt(obj, 1);
    }
    else
    {
        obj->ai.waitTimer--;
        if (obj->ai.waitTimer == 0)
        {
            slot[0] = slot[3];
        }
    }
}

/* Handler for a small spawn (see obj_roll_spawn): the object moves on to obj_jump_step. */
void spawn_small_handler(s32 unused0, s32 unused1, void **next)
{
    next[0] = obj_jump_step;
}

/* Handler for a big spawn (see obj_roll_spawn): puts obj_apply_speed_xy in the slot, so the object moves
 * by its speed in x and y next. */
void spawn_big_handler(s32 unused0, s32 unused1, void **slot)
{
    *slot = obj_apply_speed_xy;
}

/* Picks the handler for an object in a zone: entry_switch_handler when the object is not linked; otherwise
 * obj_load_kind_record, for the active entry if it is within reach, else for the other entry, or nothing
 * when neither is. The chosen handler goes to *out. */
void zone_pick_handler(void *owner, struct FieldObj *obj, void **out)
{
    u8 entry;
    void *handler;

    if (obj->u.enemy.body == NULL)
    {
        handler = entry_switch_handler;
    }
    else
    {
        find_active_entry(owner, &entry);
        if (!entry_within_reach((struct CompanionObj *)obj, ((void **)owner)[entry + 10]))
        {
            entry = entry == 0;
            if (!entry_within_reach((struct CompanionObj *)obj, ((void **)owner)[entry + 10]))
                return;
        }
        handler = obj_load_kind_record;
    }
    *out = handler;
}

/* Jump step: each frame the height dz drops by jumpCount, and jumpCount grows by 0x20 (gravity).
   When dz reaches the ground, the object lands: dz is clamped to 0, the bit3 flag in flags20D is
   cleared, and obj_air_step becomes the next handler. */
void obj_jump_step(s32 unused, struct FieldObj *obj, void **next)
{
    obj->zOffset -= obj->gravity;
    if (obj->zOffset <= 0)
    {
        obj->zOffset = 0;
        obj->flags.bits.stoppedByTiles = 0;
        next[0] = obj_air_step;
    }
    else
        obj->gravity += 0x20;
}

/* Moves the object one frame by its X and Y speeds (speedX, speedY). The first argument is unused. */
void obj_apply_speed_xy(s32 unused, struct FieldObj *obj)
{
    obj->posX += obj->speedX;
    obj->posY += obj->speedY;
}

/* Airborne step: while the height dz is above 255 it restarts the jump (jumpCount = jumpInit) and hands over
   to obj_jump_step; below that it just moves the object by its X and Y speeds. */
void obj_air_step(s32 unused, struct FieldObj *obj, void **next)
{
    if (obj->zOffset > 255)
    {
        obj->gravity = obj->moveStartOffset;
        next[0] = obj_jump_step;
    }
    else
    {
        obj->posX += obj->speedX;
        obj->posY += obj->speedY;
    }
}
