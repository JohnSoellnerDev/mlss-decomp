#include "global.h"
#include "ram_routines.h"

struct HalfBit0
{
    u16 bit0 : 1;
    u16 hi : 15;
};

struct HalfBit6
{
    u16 lo : 6;
    u16 bit6 : 1;
    u16 hi : 9;
};

struct PoseBits11
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

struct Pose
{
    u8 filler0[0xE];
    u16 unkE;
    u8 filler10;
    u8 flags11;
    u8 flags12;
    u8 filler13[0x16 - 0x13];
    u16 unk16;
    u8 filler18[0x1E - 0x18];
    u8 unk1E;
    u8 filler1F;
    u8 amount20;
    u8 waitFlag21;
          u8 filler22;
      u8 unk23;
      u8 filler24[0xBA - 0x24];
              u16 unkBA;
};

#define POSE_FLIPPED 0x40 // Pose.flags11: drawn mirrored horizontally
#define POSE_FREE    0x20 // Pose.flags12: the record has been released


struct Rec
{
    struct Rec *ringNext;
          u8 filler4[0x10 - 0x4];
      struct Pose *pose10;
      u8 filler14[0x38 - 0x14];
      struct Actor *field38;
          u8 filler3C[0x48 - 0x3C];
      s32 unk48;
      void (*state)(struct Actor *);
      u8 filler50[0x78 - 0x50];
      u16 arrive78;
    u8 filler7A[0x7C - 0x7A];
    u8 unk7C;
    u8 unk7D;
    u8 flags7E;
    u8 filler7F[0x81 - 0x7F];
    u8 flags81;
    u8 filler82[0xD8 - 0x82];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 fillerE4[0xEC - 0xE4];
    s16 slot;
          u8 fillerEE[0xF0 - 0xEE];
      struct SlotTable *table;
      u8 fillerF4[0xF6 - 0xF4];
      s16 timer;
      u8 filler0F8[0x110 - 0xF8];
      u8 status110;
      u8 status111;
};

/* one entry of a record's slot table; an actor attached to it runs its routine */
struct SlotEntry
{
    u8 filler0[0x4];
    void (*routine4)(struct Actor *); /* run by poll_link_routine once the state isn't busy */
    u8 flags8;          /* bits 5, 6: cleared ones set the actor's flags77 bits 6, 5 */
    u8 filler9[0xE - 0x9];
    s16 offE;
    s16 off10;
    u16 unk12;
};

struct SlotTable
{
    u8 filler0[0xC];
    struct SlotEntry *entries;
};

struct CandMgr
{
    u8 filler0[0x8];
    u8 status08;
    u8 filler09[0xC - 0x9];
    u8 flags0C;
    u8 filler0D[0x58 - 0x0D];
    struct Rec *slotTab[6];
    struct Rec *candA;
    struct Rec *candB;
          struct Rec *list78;
      struct Rec *cand7C;
    u8 filler80[0x84 - 0x80];
    s32 unk84;
    u8 filler88[0x2BF - 0x88];
    u8 unk2BF;
    u8 filler2C0[0x2F9 - 0x2C0];
    u8 unk2F9; /* 1: a contacted part waits for its pose instead of linking to the partner */
};

struct Actor
{
    u8 filler0[0x4];
    void (*routine4)(struct Actor *);
    struct Pose *pose;
          u8 filler0C[0x10 - 0x0C];
      s32 posX;
      s32 posY;
      s32 posZ;
      u8 filler1C[0x28 - 0x1C];
      struct Rec *data;
    struct Actor *owner;
    struct Actor *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 unk44;
        u8 unk45;
        u8 unk46;
        u8 unk47;
        u8 unk48;
        u8 unk49;
        u8 filler4A[0x4C - 0x4A];
    void (*state)(struct Actor *);
    void (*savedState)(struct Actor *);
    s32 field54;
    s32 field58;
        s32 field5C;
        s32 field60;
        s32 field64;
    struct Actor *activeNext;
    struct Actor *link;
    u8 filler70[0x76 - 0x70];
    u8 mode;
    u8 flags77;
    u8 flags78;
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s16 progress;
    u32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
                  u8 filler90[0x94 - 0x90];
        s32 unk94;
        s32 unk98;
        s32 unk9C;
        s32 unkA0;
        s32 unkA4;
      s32 waitCount;
      u16 timer;
      s16 offX;
      s16 offY;
      s16 offZ;
      u8 fillerB4[0xC8 - 0xB4];
      u16 unkC8;
      u16 unkCA;
      u8 unkCC;
      u8 fillerCD[0xF0 - 0xCD];
    void *dataPtr;
    u8 counter;
};

void on_arrive(struct Actor *obj);
void poll_link_routine(struct Actor *obj);

struct PoseBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct CandBits
{
    u8 low : 4;
    u8 high : 4;
};

struct PoseFlags11
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct FlagBits81
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 rest : 5;
};

extern struct CandMgr *gWorld;
extern const u16 gActionCodes[];

void place_part_sprite(struct Actor *obj);
void effect_follow(struct Actor *obj);
s32 is_state_busy(void);
void release_object(void *obj);
void task_list_remove(struct Actor *obj);
void pair_begin_setup(void *p);
void pair_begin_setup_b(void *p);
void place_targets(struct Actor *obj, s32 x, s32 y, s32 z, s32 w);
void set_step_and_offsets(struct Actor *obj, s32 a, s32 b);
void start_action_5(struct Actor *obj);
void sprite_set_action(struct Actor *obj, s32 a, s32 b, s32 c);
void task_create_list_4c(void (*fn)(struct Actor *), void *obj);
void task_release_obj(struct Actor *obj);
void noop_state_080883dc(struct Actor *obj);
void obj_step_velocity(struct Actor *obj);
void set_targets_from_record(struct Actor *obj);
void noop_state_08087c7c(struct Actor *obj);
void obj_stop_step(struct Actor *obj);
void obj_list_remove(struct Actor *obj);
void set_cur_flags_both(s32 flags);
void start_motion(struct Actor *obj);
void link_index_state(struct Actor *obj);
void mark_candidate_pair(struct Actor *obj);
void stop_unless_flagged(struct Actor *obj);
void timed_motion_done(struct Actor *obj);
void clear_candidate_pair(struct Actor *obj);
void *find_lowest_order_pose(struct Actor *obj);
void finish_step_and_place(struct Actor *obj);
void obj_place_step(struct Actor *obj);
void set_slot_value(s32 a, s32 b);
s32 resolve_contact_action(struct Actor *a, struct Actor *b, s32 c, s32 d, s32 e);
void wait_pose_flag(struct Actor *obj);
void set_motion_start(struct Actor *obj, s32 a);
void enter_finish_rebuild(struct Actor *obj);
void obj_release(struct Actor *obj);
u32 arc_tan2(s32 x, s32 y);
extern const s16 gOffsetRows[];
struct Actor *obj_spawn(struct Rec *rec, s32 type, s32 x, s32 y, s32 h, s32 a, s32 b);
void obj_list_push_default(struct Actor *obj);
void run_sequence_of_obj(struct Actor *obj);
void actor_init_linked(struct Actor *obj);

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct StatusBits110
{
    u8 low5 : 5;
    u8 high3 : 3;
} __attribute__((packed));

struct LinkBitsCC
{
    u8 low7 : 7;
    u8 bit7 : 1;
} __attribute__((packed));

void sub_08087FCC(struct Actor *obj, s32 divisor);

/*
 * Starts a jump to (x, y, z), in pixels, that peaks at height peakH. A peak
 * below the landing or the current height makes it a straight move. Otherwise
 * unk94 / unk98 get the square roots of the fall and rise (the arc's shape for
 * the height curve). The move takes 0x20 frames (sub_08087FCC sets the speed).
 */
void sub_080865F8(struct Actor *obj, s32 x, s32 y, s32 z, s32 peakH)
{
    s32 *arcTotal;
    s32 *arcRise;
    s32 startZ;
    s32 top;
    s32 fallRoot;
    s32 riseRoot;
    s32 flip;

    x <<= 8;
    y = y * 0x100;
    z <<= 8;
    peakH <<= 8;
    obj->targetX = x;
    obj->targetY = y;
    obj->offX = (x - obj->posX) / 4;
    obj->offY = (y - obj->posY) / 4;
    if (peakH < z || peakH < obj->posZ)
    {
        /* no arc: straight to the landing height */
        obj->targetH = z;
        obj->offZ = (z - obj->posZ) / 4;
        obj->unk94 = 0;
    }
    else
    {
        obj->targetH = peakH;
        obj->offZ = 0;
        arcTotal = &obj->unk94;
        arcRise = &obj->unk98;
        startZ = obj->posZ;
        top = obj->targetH;
        flip = 0;
        if (top < startZ)
        {
            if (top < z)
            {
                top = startZ + z - top;
                flip = 1;
            }
            else
                top = startZ;
        }
        else if (top < z)
            top = z;
        /* gMathRoutines starts with the integer square root */
        fallRoot = ((s32 (*)(s32))gMathRoutines)((top - z) << 8);
        riseRoot = ((s32 (*)(s32))gMathRoutines)((top - startZ) << 8);
        *arcTotal = riseRoot + fallRoot;
        *arcRise = riseRoot;
        if (flip)
        {
            *arcTotal = -*arcTotal;
            *arcRise = -*arcRise;
        }
    }
    obj->progress = 0x4000;
    sub_08087FCC(obj, 0x20);
}

/* Returns the face code of the first axis on which the hit boxes of self and other touch (0 if they don't
 * meet): 1 and 2 are x faces, 3 and 4 height, 5 and 6 y. Each axis gives the gap between the boxes and how fast
 * they close; the axis with the shortest time to contact wins. */
s32 contact_face(struct Actor *self, struct Actor *other)
{
    s8 *selfBox = (s8 *)&self->unk44;
    s8 *otherBox = (s8 *)&other->unk44;
    s32 face;
    s32 selfLo;
    s32 selfHi;
    s32 otherLo;
    s32 otherHi;
    s32 gap;
    s32 approach;
    s32 gap2;
    s32 approach2;
    s32 face2;

    if (self->pose->flags11 & POSE_FLIPPED)
    {
        selfLo = -selfBox[0];
        selfHi = -selfBox[1];
    }
    else
    {
        selfLo = selfBox[1];
        selfHi = selfBox[0];
    }
    if (other->pose->flags11 & POSE_FLIPPED)
    {
        otherLo = -otherBox[0];
        otherHi = -otherBox[1];
    }
    else
    {
        otherLo = otherBox[1];
        otherHi = otherBox[0];
    }

    /* x */
    gap = (other->baseX + (otherHi << 8)) - (self->baseX + (selfLo << 8));
    approach = (other->baseX - self->baseX) - (other->posX - self->posX);
    if (gap >= 0)
    {
        face = 1;
    }
    else
    {
        gap = (self->baseX + (selfHi << 8)) - (other->baseX + (otherLo << 8));
        approach = -approach;
        face = 0;
        if (gap >= 0)
            face = 2;
    }
    if (face != 0 && gap > approach)
        return 0;

    /* y */
    gap2 = (other->baseY + (otherBox[4] << 8)) - (self->baseY + (selfBox[5] << 8));
    approach2 = (other->baseY - self->baseY) - (other->posY - self->posY);
    if (gap2 >= 0)
    {
        face2 = 5;
    }
    else
    {
        gap2 = (self->baseY + (selfBox[4] << 8)) - (other->baseY + (otherBox[5] << 8));
        approach2 = -approach2;
        face2 = 0;
        if (gap2 >= 0)
            face2 = 6;
    }
    if (face2 != 0 && gap2 > approach2)
        return 0;
    if (face == 0 && face2 == 0)
    {
        approach = 0;
    }
    else if (gap * approach2 <= gap2 * approach)
    {
        gap = gap2;
        approach = approach2;
        face = face2;
    }

    /* height */
    gap2 = (other->baseH + (otherBox[2] << 8)) - (self->baseH + (selfBox[3] << 8));
    approach2 = (other->baseH - self->baseH) - (other->posZ - self->posZ);
    if (gap2 >= 0)
    {
        face2 = 3;
    }
    else
    {
        gap2 = (self->baseH + (selfBox[2] << 8)) - (other->baseH + (otherBox[3] << 8));
        approach2 = -approach2;
        face2 = 0;
        if (gap2 >= 0)
            face2 = 4;
    }
    if (face2 != 0 && gap2 > approach2)
        return 0;
    if (gap * approach2 <= gap2 * approach)
        face = face2;
    return face;
}

/* Springs the object toward its record's target on x and h: the distance from the base point / 32
 * is added to the velocity (offX/offZ), which is then damped to 0xF2/0x100 and added to the
 * position. Once velocity and pull are both small (v*v + a*a <= 0x40 on each axis) it snaps to the
 * target and stops. */
void obj_step_velocity(struct Actor *obj)
{
    struct Rec *rec = obj->data;
    s32 distX = rec->targetX - obj->baseX;
    s32 distH;
    s32 pullX;
    s32 pullH;

    if (distX < 0)
        distX += 0x1F;
    pullX = distX >> 5;
    distH = rec->targetH - obj->baseH;
    if (distH < 0)
        distH += 0x1F;
    pullH = distH >> 5;
    *(u16 *)&obj->offX += pullX;
    *(u16 *)&obj->offZ += pullH;
    obj->offX = (obj->offX * 0xF2) / 0x100;
    obj->offZ = (obj->offZ * 0xF2) / 0x100;
    obj->posX += obj->offX;
    obj->posZ += obj->offZ;
    if (obj->offX * obj->offX + pullX * pullX <= 0x40 && obj->offZ * obj->offZ + pullH * pullH <= 0x40)
    {
        obj->posX = obj->data->targetX;
        obj->posZ = obj->data->targetH;
        obj->state = NULL;
    }
}

void copy_obj_mode_to_world(struct Actor *obj);
// Attaches an actor to entry `entryIndex` of its record's slot table. It takes the owner and the
// entry's offsets and link flags, and, when it is the record's head (or a flagged part), links the
// flagged parts and every piece of the record's ring to that entry. It then starts the link routine.
void obj_attach(struct Actor *obj, struct Actor *owner, s32 entryIndex)
{
    struct SlotEntry *slot;
    struct Rec *rec;
    s32 unset;
    u8 held;

    if ((obj->mode & 6) != 4)
        return;
    *((u8 *)gWorld + 0x2BF) |= 1; /* gWorld->unk2BF */
    obj->owner = owner;
    ((struct ObjFlags77 *)obj)->bit3 = 0;
    ((struct ObjFlags77 *)obj)->bit4 = 0;
    slot = &obj->data->table->entries[entryIndex];
    /* entry flag bits 5 and 6 that are clear */
    unset = (slot->flags8 & 0x60) ^ 0x60;
    ((struct ObjFlags77 *)obj)->bit6 = (unset >> 5) & 1;
    ((struct ObjFlags77 *)obj)->bit5 = (unset >> 6) & 1;
    obj->link = (struct Actor *)slot;
    rec = obj->data;
    if (rec != NULL && ((struct Actor *)((u8 *)rec + 8) == obj || (obj->flags & 8)))
    {
        struct Actor *part = rec->field38;
        struct Rec *first = rec->ringNext;
        struct Rec *cur;
        struct Rec *next;

        for (; part != NULL; part = part->child)
        {
            if (part->flags & 8)
                part->link = (struct Actor *)slot;
        }
        cur = first;
        if (cur != NULL && cur != rec)
        {
            do
            {
                *(struct SlotEntry **)((u8 *)cur + 0x74) = slot;
                part = cur->field38;
                next = cur->ringNext;
                for (; part != NULL; part = part->child)
                {
                    if (part->flags & 8)
                        part->link = (struct Actor *)slot;
                }
                cur = next;
            } while (cur != rec);
        }
    }
    ((struct StatusBits110 *)&obj->data->status110)->low5 = entryIndex;
    obj->activeNext = (struct Actor *)on_arrive;
    obj->field54 = (s32)set_targets_from_record;
    obj->unk9C = slot->offE;
    obj->unkA0 = slot->off10;
    /* low 15 bits, sign-extended */
    obj->unkA4 = ((s32)(slot->unk12 << 17)) >> 17;
    held = obj->unkCC & 0x80;
    if (held != 0)
    {
        ((struct LinkBitsCC *)&obj->unkCC)->bit7 = 0;
    }
    else
    {
        obj->unkC8 = held;
        ((struct LinkBitsCC *)&obj->unkCC)->low7 = 0;
        obj->unkCA = held;
    }
    copy_obj_mode_to_world(obj);
    run_sequence_of_obj(obj);
    obj->state = poll_link_routine;
}

/*
 * Attaches an actor in mode 4 (bits 1-2 of mode) to entry `index` of its
 * record's slot table, under `owner`: takes the entry's flags and offsets,
 * records the index in the record's status, sets the arrive / retarget
 * callbacks, starts the actor's sequence and then waits to run the entry's
 * routine (poll_link_routine).
 */
void obj_attach_entry(struct Actor *obj, struct Actor *owner, s32 index)
{
    struct SlotEntry *ent;
    s32 cleared;
    u8 heldCC;

    if ((obj->mode & 6) != 4)
        return;
    *((u8 *)gWorld + 0x2BF) |= 1; /* gWorld->unk2BF */
    obj->owner = owner;
    ((struct ObjFlags77 *)obj)->bit3 = 0;
    ((struct ObjFlags77 *)obj)->bit4 = 0;
    ent = &obj->data->table->entries[index];
    /* entry flag bits 5 and 6 that are clear */
    cleared = (ent->flags8 & 0x60) ^ 0x60;
    ((struct ObjFlags77 *)obj)->bit6 = (cleared >> 5) & 1;
    ((struct ObjFlags77 *)obj)->bit5 = (cleared >> 6) & 1;
    obj->link = (struct Actor *)ent;
    ((struct StatusBits110 *)&obj->data->status110)->low5 = index;
    obj->activeNext = (struct Actor *)on_arrive;
    obj->field54 = (s32)set_targets_from_record;
    obj->unk9C = ent->offE;
    obj->unkA0 = ent->off10;
    /* low 15 bits, sign-extended */
    obj->unkA4 = ((s32)(ent->unk12 << 17)) >> 17;
    heldCC = obj->unkCC & 0x80;
    if (heldCC != 0)
    {
        ((struct LinkBitsCC *)&obj->unkCC)->bit7 = 0;
    }
    else
    {
        obj->unkC8 = heldCC;
        ((struct LinkBitsCC *)&obj->unkCC)->low7 = 0;
        obj->unkCA = heldCC;
    }
    run_sequence_of_obj(obj);
    obj->state = poll_link_routine;
}

void obj_arrive_check(struct Actor *obj);

/* Sets the step (stepX/Y/Z) to the direction (dx, dy, dh) scaled to length 0x200. */
static inline void set_step_toward(s16 *stepX, s16 *stepY, s16 *stepZ, s32 dx, s32 dy, s32 dh)
{
    s32 speed = 0x200;
    s32 len;

    dx /= 4;
    dy /= 4;
    dh /= 4;
    if (dx == 0 && dy == 0 && dh == 0)
    {
        *stepX = 0;
        *stepY = 0;
        *stepZ = 0;
    }
    else
    {
        /* gMathRoutines starts with the integer square root */
        len = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy + dh * dh);
        *stepX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed * dx, len);
        *stepY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed * dy, len);
        *stepZ = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed * dh, len);
    }
}

/* Sets the actor's step (offX/offY/offZ) to length 0x200 toward its record's target. Without a step
   it stops walking and returns to savedState; otherwise it picks the walk animation for slots -1 and
   -2, faces the step's direction and continues in obj_arrive_check. Not matching: the target spills
   targetX to the stack (a 20-byte frame instead of 16) and sets up the two -1 arguments of
   sprite_set_action as r1 = -1, r2 = r1 instead of the other way round. */
NONMATCH("asm/code_080865F8/obj_track_target.s", void obj_track_target(struct Actor *obj))
{
    struct Rec *rec = obj->data;
    s32 targetX = rec->targetX;
    s32 baseX = obj->baseX;
    s32 targetY = rec->targetY;
    s32 baseY = obj->baseY;
    s32 targetH = rec->targetH;
    s32 baseH = obj->baseH;
    s16 *offX = &obj->offX;
    s16 *offY = &obj->offY;
    s16 *offZ = &obj->offZ;
    s32 dx = targetX - baseX;
    s32 dy = targetY - baseY;
    s32 dh = targetH - baseH;
    s32 speed = 0x200;
    s32 len;

    dx /= 4;
    dy /= 4;
    dh /= 4;
    if (dx == 0 && dy == 0 && dh == 0)
    {
        *offY = 0;
        *offX = 0;
        *offZ = 0;
    }
    else
    {
        /* gMathRoutines starts with the integer square root */
        len = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy + dh * dh);
        *offX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed * dx, len);
        *offY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed * dy, len);
        *offZ = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(speed * dh, len);
    }
    if (obj->offX == 0 && *(s32 *)&obj->offY == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        ((struct PoseBits11 *)&obj->pose->flags11)->bit6 = 0;
        obj->field58 = 0;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
    else
    {
        if (obj->data->slot == -1
            && (obj->pose->unk16 | ((((u32)obj->pose->unk1E << 28) >> 16) + 0x1000)) != 0x2002)
            sprite_set_action(obj, 0, 0x2002, 0);
        if (obj->data->slot == -2
            && (obj->pose->unk16 | ((((u32)obj->pose->unk1E << 28) >> 16) + 0x1000)) != 0x204F)
            sprite_set_action(obj, 0, 0x204F, 0);
        if (obj->offX < 0)
            obj->pose->flags11 |= POSE_FLIPPED;
        obj->state = obj_arrive_check;
    }
}
END_NONMATCH

/* State run while an actor walks to its record's target (obj_track_target sets the step
   offX/offY/offZ): places it one step from its base, and once that step gets it no closer to the
   target (squared distances in 1/16 units, so they don't overflow) snaps it onto the target,
   stops its walk action, unflips its pose and returns to the state it had saved. */
void obj_arrive_check(struct Actor *obj)
{
    struct Rec *rec;
    s32 nextX;
    s32 nextY;
    s32 nextH;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    s32 nextDx;
    s32 nextDy;
    s32 nextDh;
    s32 baseDx;
    s32 baseDy;
    s32 baseDh;
    s32 nextDist2;
    s32 baseDist2;

    nextX = obj->baseX + obj->offX;
    obj->posX = nextX;
    nextY = obj->baseY + obj->offY;
    obj->posY = nextY;
    nextH = obj->baseH + obj->offZ;
    obj->posZ = nextH;
    rec = obj->data;
    targetX = rec->targetX;
    nextDx = (nextX - targetX) / 16;
    targetY = rec->targetY;
    nextDy = (nextY - targetY) / 16;
    targetH = rec->targetH;
    nextDh = (nextH - targetH) / 16;
    baseDx = (obj->baseX - targetX) / 16;
    baseDy = (obj->baseY - targetY) / 16;
    baseDh = (obj->baseH - targetH) / 16;
    nextDist2 = nextDx * nextDx + nextDy * nextDy + nextDh * nextDh;
    baseDist2 = baseDx * baseDx + baseDy * baseDy + baseDh * baseDh;
    if (nextDist2 >= baseDist2)
    {
        obj->posX = targetX;
        obj->posY = rec->targetY;
        obj->posZ = rec->targetH;
        sprite_set_action(obj, -1, -1, 0);
        /* bit 6: flipped horizontally (obj_track_target sets it when walking left) */
        ((struct PoseBits11 *)&obj->pose->flags11)->bit6 = 0;
        obj->field58 = 0;
        obj->state = obj->savedState;
        obj->savedState = NULL;
    }
}

/* Stops an actor that is attached to an owner record. Does nothing while the actor is in mode 2
   or 6, when it has no owner, or when the owner is busy (status bit 1). Otherwise switches the actor
   to its no-op state, queues obj_stop_step on the owner, sets the owner's status bit 0, releases the
   object and returns 1. */
s32 obj_stop(struct Actor *obj)
{
    s32 mode = obj->mode & 6;
    struct Rec *owner;
    u8 busy;

    if (mode == 6)
        return 0;
    if (mode == 2)
        return 0;
    owner = obj->data;
    if (owner == NULL)
        return 0;
    busy = owner->status111 & 2;
    if (busy != 0)
        return 0;
    obj->state = noop_state_08087c7c;
    obj->index = busy;
    task_create_list_4c(obj_stop_step, owner);
    {
        s32 status = owner->status111;

        owner->status111 = status | 1;
    }
    release_object(obj->data);
    return 1;
}

void obj_track_target(struct Actor *obj);
void start_placement(struct Actor *obj);
void obj_place_start(struct Actor *obj);
/* Starts a hero's placement and nudges its partner. The pair is (first, second) = the slot -2 hero
   and the slot -1 hero (data->slot); the partner is gWorld->slotTab[slot + 8] (the hero pointers at
   +0x70/+0x74, each one's actor at +8), or NULL while gWorld->unk84 is 0. If the partner is in
   mode 2 it walks to its target (obj_track_target) when unk48 <= 0, else starts its placement when
   gWorld->flags0C bit 6 is set. Then clears that bit and moves on to obj_place_start. */
void obj_slot_update(struct Actor *obj)
{
    s16 *slot = &obj->data->slot;
    struct Rec *first;
    struct Rec *second;

    if (*slot == -1)
    {
        second = obj->data;
        if (gWorld->unk84 != 0)
            first = gWorld->slotTab[*slot + 8];
        else
            first = NULL;
    }
    else
    {
        first = obj->data;
        if (gWorld->unk84 != 0)
            second = gWorld->slotTab[*slot + 8];
        else
            second = NULL;
    }
    // The partner is whichever of the two this actor isn't.
    if (obj->data == second)
    {
        if ((first->flags7E & 6) == 2)
        {
            if (first->unk48 <= 0)
                obj_track_target((struct Actor *)((u8 *)first + 8));
            else if (gWorld->flags0C & 0x40)
                ((struct Actor *)((u8 *)first + 8))->state = start_placement;
        }
    }
    else
    {
        if ((second->flags7E & 6) == 2)
        {
            if (second->unk48 <= 0)
                obj_track_target((struct Actor *)((u8 *)second + 8));
            else if (gWorld->flags0C & 0x40)
                ((struct Actor *)((u8 *)second + 8))->state = start_placement;
        }
    }
    ((struct PoseFlags11 *)&gWorld->flags0C)->bit6 = 0;
    obj->state = obj_place_start;
}

/*
 * Spawns a follower for obj from the gOffsetRows row at halfword `row`: the row's first 6 values go to
 * unk44-unk49, and after them come x/y/z offsets per animation frame. The follower stays at obj's
 * current position plus the offset for obj's frame (mirrored with obj's flip) while obj keeps playing
 * the same animation (effect_follow). It is placed right away, and obj takes its field58-field64.
 */
struct Actor *effect_from_table_obj(struct Actor *obj, s32 row)
{
    struct Actor *follower;
    void (*follow)(struct Actor *);
    const u16 *header;
    struct Pose *followerPose;

    follower = obj_spawn(obj->data, 0, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100, 0, 1);
    header = &((const u16 *)gOffsetRows)[row];
    ((struct HalfBit6 *)&follower->mode)->bit6 = 1;
    follower->unk44 = header[0];
    follower->unk45 = header[1];
    follower->unk46 = header[2];
    follower->unk47 = header[3];
    follower->unk48 = header[4];
    follower->unk49 = header[5];
    follower->owner = obj->owner;
    follower->targetX = obj->posX;
    follower->targetY = obj->posY;
    follower->targetH = obj->posZ;
    follower->motionSpeed = obj->pose->waitFlag21; /* the animation it follows */
    follower->child = obj;
    follower->motionStart = row;
    followerPose = follower->pose;
    {
        register u32 flags asm("r0") = obj->pose->flags11;
        ((struct PoseBits11 *)&followerPose->flags11)->bit6 = (flags << 25) >> 31;
    }
    ((struct HalfBit0 *)&follower->flags)->bit0 = 1;
    follower->link = obj->link;
    follow = effect_follow;
    follower->state = follow;
    obj_list_push_default(follower);
    follow(follower);
    follower->baseX = follower->posX;
    follower->baseY = follower->posY;
    follower->baseH = follower->posZ;
    obj->field58 = follower->field58;
    obj->field5C = follower->field5C;
    obj->field60 = follower->field60;
    obj->field64 = follower->field64;
    return follower;
}

/* State of a follower made by effect_from_table_obj: released once the object it follows
 * (child) is gone, plays another animation, or no other live object is left in
 * gWorld->list78. Otherwise placed at its anchor (targetX/Y/H) plus the gOffsetRows offset for
 * the followed pose's current frame (pose->unk23), mirrored in x when that pose is flipped. */
void effect_follow(struct Actor *obj)
{
    struct Pose *pose;
    struct Rec *cur;
    const s16 *offset;
    s32 anchorX;
    s32 x;
    s32 frameOff;
    const u8 *row;

    pose = obj->child->pose;
    if (pose == NULL || pose->waitFlag21 != obj->motionSpeed || (pose->flags12 & POSE_FREE) != 0)
    {
        obj_release(obj);
        return;
    }
    cur = gWorld->list78;
    for (;;)
    {
        if (cur == NULL)
        {
            obj_release(obj);
            return;
        }
        if (cur != (struct Rec *)obj && cur->state != NULL)
            break;
        cur = cur->ringNext;
    }
    /* the row starts with a 6-halfword header, then (x, y, z) per frame */
    row = (const u8 *)gOffsetRows + (obj->motionStart << 1);
    frameOff = pose->unk23 * 6 + 12;
    offset = (const s16 *)(row + frameOff);
    anchorX = obj->targetX;
    if ((pose->flags11 & POSE_FLIPPED) != 0)
        x = anchorX - (offset[0] << 8);
    else
        x = anchorX + (offset[0] << 8);
    obj->posX = x;
    obj->posY = obj->targetY + (offset[1] << 8);
    obj->posZ = obj->targetH + (offset[2] << 8);
}

/* Starts a hero's hop to its placement target (data->targetX/Y) in three jumps: plays action
   gActionCodes[5] (the next code for the slot -2 hero), aims the first jump a third of the way from
   base to target at speed 0x700 and 24 px above baseH, and leaves the other two to obj_place_step. */
void obj_place_start(struct Actor *obj)
{
    s32 action = gActionCodes[5];
    s32 x;
    s32 y;

    if (obj->data->slot == -2)
        action += 1;
    sprite_set_action(obj, 0, action, 0);
    ((struct PoseBits *)&obj->pose->flags12)->mode = 0;
    obj->waitCount = 3;
    x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((obj->data->targetX + obj->baseX * 2) / 0x100, 3);
    y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((obj->data->targetY + obj->baseY * 2) / 0x100, 3);
    place_targets(obj, x, y, 0, 0x100);
    set_step_and_offsets(obj, 0x700, (obj->baseH / 0x100) + 0x18);
    obj->waitCount--;
    obj->state = obj_place_step;
}

u8 step_motion(struct Actor *obj);
void timed_wait_step(struct Actor *obj);
/* One frame of the placement hops started by obj_place_start: when a jump lands and jumps are left,
   aims the next one 1/n of the way from base to data->targetX/Y (n = jumps left) at speed 0x700 and
   20 px above baseH; after the last one, waits 20 frames in timed_wait_step. */
void obj_place_step(struct Actor *obj)
{
    s32 jumpsLeft;
    s32 *count;
    s32 x;
    s32 y;

    if (step_motion(obj) == 0)
    {
        count = &obj->waitCount;
        jumpsLeft = *count;
        if (jumpsLeft != 0)
        {
            x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((obj->data->targetX + obj->baseX * (jumpsLeft - 1)) / 0x100, jumpsLeft);
            y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((obj->data->targetY + obj->baseY * (jumpsLeft - 1)) / 0x100, jumpsLeft);
            place_targets(obj, x, y, 0, 0x100);
            set_step_and_offsets(obj, 0x700, (obj->baseH / 0x100) + 0x14);
            *count = *count - 1;
        }
        else
        {
            *count = 0x14;
            obj->state = timed_wait_step;
        }
    }
}

/* State after the placement hops: once the pose's animation ends, sends the hero (speed 0x400) to its
   record's target point, plays its stand action (0x2002 for the slot -1 hero, else 0x204F) mirrored
   (PoseFlags11.bit6 is POSE_FLIPPED), and runs the move through enter_finish_rebuild with no state
   to return to. */
void obj_finish_placement(struct Actor *obj)
{
    struct Rec *hero;
    s32 action;

    if ((obj->pose->flags12 & 8) != 0)
    {
        hero = obj->data;
        place_targets(obj, hero->targetX / 0x100, hero->targetY / 0x100, hero->targetH / 0x100, 0x100);
        set_motion_start(obj, 0x400);
        action = (hero->slot == -1) ? 0x2002 : 0x204F;
        sprite_set_action(obj, 0, action, 0);
        ((struct PoseFlags11 *)&obj->pose->flags11)->bit6 = 1;
        ((struct PoseBits *)&obj->pose->flags12)->mode = 0;
        obj->state = NULL;
        enter_finish_rebuild(obj);
    }
}

/* inlined copy of query_contact (defined further down) */
static inline s32 query_contact_inline(struct Actor *obj, struct Actor *other, s32 kind)
{
    struct CandMgr *mgr;

    if (kind != 3)
        return 1;
    if ((obj->mode & 6) == 4 && obj->link != NULL && (((u8 *)obj->link)[9] & 0x80) == 0)
        return 1;
    set_slot_value(0x2A, -1);
    if (other->data->slot == -1)
    {
        mgr = gWorld;
        ((struct CandBits *)&mgr->status08)->low = 1;
    }
    if (other->data->slot == -2)
    {
        mgr = gWorld;
        ((struct CandBits *)&mgr->status08)->low = 4;
    }
    return 0;
}

/* Contact handler: when a partner touches the object with contact kind 3, records the contact
   (query_contact), resolves the partner's action (0x04021010 for slot -1, 0x04021011 otherwise)
   and, if the object is its record's main actor or one of the parts chained from it, links it to
   the partner (actor_init_linked), or makes it wait for its pose while gWorld->unk2F9 is 1.
   Returns query_contact's or the action's result when they handle it, -1 once linked, else 0. */
s32 lookup_part(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Rec *rec;
    struct Actor *part;
    s32 result;
    u8 isPart;

    result = query_contact_inline(obj, partner, kind);
    if (result != 0)
        return result;
    result = resolve_contact_action(partner, obj, 0, 0, (partner->data->slot == -1) ? 0x04021010 : 0x04021011);
    if (result > 0)
        return result;
    rec = obj->data;
    if (rec == NULL)
        return 0;
    isPart = 0;
    /* not the record's main actor (embedded at +8): look for it in the part chain */
    if ((void *)obj != (u8 *)rec + 8)
    {
        part = rec->field38;
        if (part != NULL)
        {
            if (obj == part)
                goto link;
            do
            {
                part = part->child;
                if (part == NULL)
                    goto check;
            } while (obj != part);
            isPart = 1;
        }
    check:
        if (!isPart)
            return 0;
    }
link:
    obj->index = 0;
    if (gWorld->unk2F9 == 1)
    {
        obj->state = wait_pose_flag;
        return 0;
    }
    obj->owner = partner;
    actor_init_linked(obj);
    return -1;
}

/* Contact check that only counts hits from the front: returns 1 when `partner` isn't its record's main
   actor, -1 when `obj` lies outside the half-turn in front of the partner's facing angle (partner->unkA0,
   degrees in 8.8; flipped by half a turn when the partner's pose is mirrored), and otherwise records the
   contact (slot value 0x7D, gWorld's status nibble 1 for slot -1, 4 for slot -2) and returns 0. */
s32 lookup_slot(struct Actor *obj, struct Actor *partner)
{
    s32 partnerX;
    s32 partnerH;
    s32 objX;
    s32 objH;
    s32 angle;
    s32 facing;
    s32 wrapped;
    struct CandMgr *mgr;

    if (partner != partner->data->field38)
        return 1;
    partnerX = partner->posX / 0x100;
    partnerH = (-partner->posZ) / 0x100;
    objX = obj->posX / 0x100;
    objH = (-obj->posZ) / 0x100;
    angle = (u16)arc_tan2((s16)(objX - partnerX), (s16)(objH - partnerH));
    /* degrees (8.8) to a 16-bit binary angle */
    wrapped = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((-partner->unkA0) << 8, 360);
    facing = wrapped & 0xFFFF;
    if ((partner->data->pose10->flags11 & 0x40) != 0)
        angle = (angle + 0x8000) & 0xFFFF;
    if (angle < facing)
        angle += 0xFFFF;
    if (angle - facing > 0x8000)
        return -1;
    set_slot_value(0x7D, -1);
    if (partner->data->slot == -1)
    {
        mgr = gWorld;
        ((struct CandBits *)&mgr->status08)->low = 1;
    }
    if (partner->data->slot == -2)
    {
        mgr = gWorld;
        ((struct CandBits *)&mgr->status08)->low = 4;
    }
    return 0;
}

/* Returns the pose with the lowest order (unkE) among the actor's visible children and
   those of every record in its ring; the actor's own pose is the starting candidate. */
void *find_lowest_order_pose(struct Actor *obj)
{
    struct Pose *lowest = obj->pose;
    struct Actor *child;
    struct Rec *head;
    struct Rec *rec;
    struct Rec *next;

    for (child = obj->child; child != NULL; child = child->child)
    {
        if ((child->flags & 8) && child->pose->unkE < lowest->unkE)
            lowest = child->pose;
    }
    head = obj->data;
    rec = head->ringNext;
    if (rec != NULL)
    {
        while (rec != head)
        {
            if (rec->pose10->unkE < lowest->unkE)
                lowest = rec->pose10;
            child = rec->field38;
            next = rec->ringNext;
            for (; child != NULL; child = child->child)
            {
                if ((child->flags & 8) && child->pose->unkE < lowest->unkE)
                    lowest = child->pose;
            }
            rec = next;
        }
    }
    return lowest;
}

/* Settles the two link candidates in the candidate manager (candA, candB). A candidate still waiting for a
   pose (mode bits 1-2 == 2) takes its pose order from the owner's; when both wait, the one with the lower
   score is moved one step ahead in the order. Unless a waiting candidate is still busy, both are cleared
   and the owner drops its routine. */
void arbitrate_candidates(struct Actor *owner)
{
    struct CandMgr *mgr;
    struct Pose *ownerPose;
    struct Actor *actorA;
    struct Actor *actorB;
    struct Rec *candA;
    struct Rec *candB;
    s32 scoreA;
    s32 scoreB;
    u32 zero;

    ownerPose = owner->pose;
    mgr = gWorld;
    candA = mgr->candA;
    actorA = (struct Actor *)((u8 *)candA + 8);
    candB = mgr->candB;
    actorB = (struct Actor *)((u8 *)candB + 8);
    if ((actorA->mode & 6) == 2)
        actorA->pose->unkE = ownerPose->unkE - 2;
    if ((actorB->mode & 6) == 2)
        actorB->pose->unkE = ownerPose->unkE - 2;
    if ((actorA->mode & 6) == 2)
    {
        if ((actorB->mode & 6) == 2)
        {
            scoreA = (s8)candA->unk7C + (s8)candA->unk7D;
            scoreB = (s8)candB->unk7C + (s8)candB->unk7D;
            if (scoreA < scoreB)
                actorB->pose->unkE++;
            else if (scoreB < scoreA)
                actorA->pose->unkE++;
            else if (actorA->posY < actorB->posY)
                actorA->pose->unkE++;
            else
                actorB->pose->unkE++;
        }
        if ((actorA->mode & 6) == 2 && actorA->state != NULL)
            return;
    }
    if ((actorB->mode & 6) == 2 && actorB->state != NULL)
        return;
    *((u8 *)actorA + 0x74) = zero = 0;
    *((u8 *)actorA + 0x75) = zero;
    *((u8 *)actorB + 0x74) = zero;
    *((u8 *)actorB + 0x75) = zero;
    ((struct FlagBits81 *)&actorA->flags)->bit2 = 0;
    ((struct FlagBits81 *)&actorB->flags)->bit2 = 0;
    owner->routine4 = NULL;
}

/* Ends the candidate pair (gWorld->candA and candB) that obj was waiting on: nothing changes while either
   record is still locked (mode 2) with an active actor; otherwise both records' counters and their mark bit
   (flags81 bit 2) are cleared and obj's routine is dropped. */
void clear_candidate_pair(struct Actor *obj)
{
    struct CandMgr *mgr = gWorld;
    struct Rec *recA = mgr->candA;
    struct Actor *actorA = (struct Actor *)((u8 *)recA + 8);
    struct Rec *recB = mgr->candB;
    struct Actor *actorB = (struct Actor *)((u8 *)recB + 8);

    if ((recA->flags7E & 6) == 2 && actorA->state != NULL)
        return;
    if ((recB->flags7E & 6) == 2 && actorB->state != NULL)
        return;
    recA->unk7C = 0;
    recA->unk7D = 0;
    recB->unk7C = 0;
    recB->unk7D = 0;
    ((struct FlagBits81 *)&recA->flags81)->bit2 = 0;
    ((struct FlagBits81 *)&recB->flags81)->bit2 = 0;
    obj->routine4 = NULL;
}

/* Queues the pose task for obj. idle bit 1 is set when the actor's record ring is empty, bit 2 when none of its
   children is active (flags 8). When both are idle there is nothing to wait for and the candidate pair is
   cleared; otherwise the lowest-order pose among the children and the ring is queued for marking. */
void schedule_pose_task(struct Actor *obj)
{
    struct Rec *ringHead;
    struct Actor *child;
    s32 idle;

    if (obj == NULL)
        return;
    idle = 0;
    ringHead = obj->data;
    if (ringHead->ringNext == NULL)
        idle = 1;
    else if (ringHead->ringNext == ringHead)
        idle = 1;
    child = obj->child;
    for (;;)
    {
        if (child == NULL)
        {
            idle |= 2;
            break;
        }
        if (child->flags & 8)
            break;
        child = child->child;
    }
    if (idle == 3)
        task_create_list_4c(clear_candidate_pair, obj);
    else
        task_create_list_4c(mark_candidate_pair, find_lowest_order_pose(obj));
}

/* A state step that clears the actor's state (state, 0x4C), so nothing runs next frame; returns 1. */
s32 state_clear_08087958(struct Actor *obj)
{
    obj->state = NULL;
    return 1;
}

s32 lookup_slot();
/* Looks up the slot linking actor a to b. Returns a found slot, or else the contact action's result
   when positive. Otherwise, if a is the record's head or one of its children, puts a back to
   wait_pose_flag. Returns 0 in every other case. */
s32 lookup_link_slot(struct Actor *a, struct Actor *b)
{
    struct Rec *rec;
    struct Actor *cur;
    s32 result;
    u8 found;

    result = lookup_slot(a, b);
    if (result != 0)
        return result;
    result = resolve_contact_action(b, a, 0, 0, (b->data->slot == -1) ? 0x8032012 : 0x8032013);
    if (result > 0)
        return result;
    rec = a->data;
    if (rec != NULL)
    {
        found = 0;
        if ((void *)a != (u8 *)rec + 8)
        {
            cur = rec->field38;
            if (cur != NULL)
            {
                if (a == cur)
                    goto set;
                do
                {
                    cur = cur->child;
                    if (cur == NULL)
                        goto check;
                } while (a != cur);
                found = 1;
            }
        check:
            if (!found)
                return 0;
        }
    set:
        a->index = 0;
        a->state = wait_pose_flag;
    }
    return 0;
}

// Contact check for other hitting obj. Only kind 3 counts: returns 1 (no contact) when obj is
// already linked to a live partner. Otherwise it plays the contact sound and marks the world's
// candidate status with the touched slot (-1 sets 1, -2 sets 4) and returns 0 (contact).
s32 query_contact(struct Actor *obj, struct Actor *other, s32 kind)
{
    struct CandMgr *cands;

    if (kind != 3)
        return 1;
    if ((obj->mode & 6) == 4 && obj->link != NULL && (((u8 *)obj->link)[9] & 0x80) == 0)
        return 1;
    set_slot_value(0x2A, -1);
    if (other->data->slot == -1)
    {
        cands = gWorld;
        ((struct CandBits *)&cands->status08)->low = 1;
    }
    if (other->data->slot == -2)
    {
        cands = gWorld;
        ((struct CandBits *)&cands->status08)->low = 4;
    }
    return 0;
}

/* Starts the placement jump of an actor that has come on to the field: it is placed 0x40 columns
   left of its base position and jumps with step 0x700, landing at its base height plus 0x18.
   It plays the action gActionCodes[0] + ~slot, sets bit 0x10 of the pose's flags12 and hands
   over to finish_step_and_place. */
void start_placement(struct Actor *obj)
{
    s32 flags;

    place_targets(obj, (obj->baseX / 0x100) - 0x40, obj->baseY / 0x100, 0, 0x100);
    set_step_and_offsets(obj, 0x700, (obj->baseH / 0x100) + 0x18);
    sprite_set_action(obj, 0, gActionCodes[0] + ~obj->data->slot, 0);
    flags = obj->pose->flags12;
    obj->pose->flags12 = flags | 0x10;
    obj->state = finish_step_and_place;
}

/*
 * Per-frame state that waits out a placement. With the record's timer at 0 it marks the record
 * done (status111 bit 0), queues its release and goes idle. Otherwise it counts waitCount down
 * one frame at a time; when that runs out it resets the sprite to action 0 (arg -1), clears the
 * pose's mode and drops the state.
 */
void timed_wait_step(struct Actor *obj)
{
    s32 timer = obj->data->timer;
    void (*nextState)(struct Actor *);

    if (timer == 0)
    {
        s32 status = obj->data->status111;

        obj->data->status111 = status | 1;
        task_create_list_4c(task_release_obj, obj);
        obj->waitCount = timer;
        nextState = noop_state_080883dc;
    }
    else
    {
        if (obj->waitCount > 0)
        {
            obj->waitCount--;
            return;
        }
        sprite_set_action(obj, 0, -1, 0);
        ((struct PoseBits *)&obj->pose->flags12)->mode = 0;
        nextState = NULL;
    }
    obj->state = nextState;
}

/* Puts the actor on its own base position (no movement), sets its height step and motion
 * offsets, clears its state and starts action 5. */
void place_and_start_action5(struct Actor *obj, s32 heightStep, s32 offsets)
{
    place_targets(obj, obj->baseX / 0x100, obj->baseY / 0x100, 0, 0x100);
    set_step_and_offsets(obj, offsets, heightStep);
    obj->state = NULL;
    start_action_5(obj);
}

/* Starts the pair setup for the chosen candidate: the second variant when flags0C bit 7 (pending joint move) is set. */
void candidate_dispatch(void)
{
    struct CandMgr *cands = gWorld;

    if (cands->flags0C & 0x80)
        pair_begin_setup_b((u8 *)cands->cand7C + 8);
    else
        pair_begin_setup((u8 *)cands->cand7C + 8);
}

/* Releases the actor's object and task-list entry, then clears its data pointer if its counter is 5 or less. */
void release_object_data(struct Actor *obj)
{
    if (obj != NULL)
    {
        release_object(obj);
        task_list_remove(obj);
        if (obj->counter <= 5)
            obj->dataPtr = NULL;
    }
}

/* Plays sprite action `action`, then sets the pose's blend amount from the
 * duration (duration << 4 over the actor's timer, clamped to 1..0x7F) in timed
 * mode; with duration 0 the pose is set to untimed mode. Then waits in
 * timed_motion_done. */
void motion_timed(struct Actor *obj, s32 action, s32 duration)
{
    struct Pose *pose;

    sprite_set_action(obj, action, 0, 0);
    pose = obj->pose;
    if (duration != 0)
    {
        duration = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(duration << 4, (s16)obj->timer);
        if (duration <= 0)
            duration = 1;
        if (duration > 0x7E)
            duration = 0x7F;
        pose->amount20 = duration;
        ((struct PoseBits *)&pose->flags12)->mode = 1;
    }
    else
    {
        ((struct PoseBits *)&pose->flags12)->mode = 0;
    }
    obj->state = timed_motion_done;
}

/* Queued by obj_stop on the owner: clears the pose's unkBA and hands the actor's routine over to place_part_sprite. */
void obj_stop_step(struct Actor *obj)
{
    obj->pose->unkBA = 0;
    obj->routine4 = place_part_sprite;
}

/* Empty state: the object does nothing each frame until another state replaces it. */
void noop_state_08087c7c(struct Actor *obj)
{
}

void obj_release(struct Actor *obj);
extern const s16 gOffsetRows[];
/* Stops every actor in the record ring that obj belongs to: each other record, then obj's own record.
   A record whose status111 bit 1 is set is stopped later through stop_unless_flagged (queued as a task);
   the rest are stopped right away. Returns 1. */
s32 process_record_ring(struct Actor *obj)
{
    register struct Rec *next asm("r1");
    struct Rec *head = obj->data;
    register struct Rec *cur asm("r4");
    if ((next = head->ringNext) != NULL)
    {
        do {
            cur = next;
            if (cur->status111 & 2)
                task_create_list_4c(stop_unless_flagged, cur);
            else
                obj_stop((struct Actor *)((u8 *)cur + 8));
        } while ((next = cur->ringNext) != head);
    }
    if (head->status111 & 2)
        task_create_list_4c(stop_unless_flagged, head);
    else
        obj_stop(obj);
    return 1;
}

/* Sets the actor's target to the position in its record, marks the target as absolute
 * (flags bit 0x20: start_motion reads it as a position, not an offset), and starts a
 * full-speed move there. The state then links the actor's index once it arrives. */
void set_targets_from_record(struct Actor *obj)
{
    obj->targetX = obj->data->targetX;
    obj->targetY = obj->data->targetY;
    obj->targetH = obj->data->targetH;
    {
        u8 *flagsPtr = &obj->flags;

        *flagsPtr |= 0x20;
    }
    obj->motionSpeed = 0x800;
    obj->motionStart = 0;
    start_motion(obj);
    obj->state = link_index_state;
}

/* Waits while the object's index is nonzero; once it reaches 0, the object moves on to set_targets_from_record. */
void wait_for_index(struct Actor *obj)
{
    if (obj->index == 0)
        obj->state = set_targets_from_record;
}

/* Waits while the pose's waitFlag21 is set; once it clears, obj moves on to set_targets_from_record. */
void wait_pose_flag(struct Actor *obj)
{
    if (obj->pose->waitFlag21 == 0)
        obj->state = set_targets_from_record;
}

/* Arrival at the end of an action: if this actor is the record's own actor (at +8) and has a pose,
 * clears the record's arrived flag and resets the pose. Then the actor leaves the active list,
 * drops its state, link and owner, and sets the flags for a mode-2 actor. */
void on_arrive(struct Actor *obj)
{
    struct Rec *rec = obj->data;

    if (rec != NULL && obj == (struct Actor *)((u8 *)rec + 8) && obj->pose != NULL)
    {
        rec->arrive78 = 0;
        sprite_set_action(obj, -1, -1, 0);
    }
    obj_list_remove(obj);
    obj->activeNext = NULL;
    obj->field54 = 0;
    obj->state = NULL;
    obj->link = NULL;
    obj->owner = NULL;
    if ((obj->mode & 6) == 2)
        set_cur_flags_both(0x40000);
}

/* Once the link is no longer busy, runs the link's routine4 on obj. */
void poll_link_routine(struct Actor *obj)
{
    if (is_state_busy() == 0)
        obj->link->routine4(obj);
}

/* Counts the timer down to zero, then moves on to obj_step_velocity. */
void candidates_countdown_then_state(struct Actor *obj)
{
    u16 timer = obj->timer;

    if ((s16)obj->timer > 0)
        obj->timer = timer - 1;
    else
        obj->state = obj_step_velocity;
}
