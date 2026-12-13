/* agbcc: -fno-builtin */
#include "global.h"
#include "ram_routines.h"

struct SpriteNode;
struct SpriteObj;

struct OamRow
{
    u16 hw0;
    u16 hw2;
    u16 hw4;
    u16 hw6;
    u8 filler8[8];
    struct OamRow *next;
};

struct SpriteState
{
    u8 filler0[0x0A];
    u8 flags0A;
    u8 flags0B;
    u8 flags0C;
    u8 filler0D[0x0E - 0x0D];
    u8 poseSlot;
    u8 filler0F[0x1C - 0x0F];
    u8 *slotFlags;
    u8 filler20[0x54 - 0x20];
    struct SpriteObj *objs;
    u8 filler58[0x7C - 0x58];
    void *hero7C;
    u8 filler80[0x200 - 0x80];
    struct SpriteObj *partsByUnit[10];
    struct SpriteObj *partsB[2];
    struct SpriteObj *partsA[2];
    struct SpriteNode *nodeFree;
    struct SpriteNode *nodeUsed;
    struct SpriteNode *nodePool;
    u8 filler244[0x248 - 0x244];
    void *display;
    void *camera;
    u8 filler250[0x34C - 0x250];
    u8 modeA;
    u8 modeB;
};

struct SpriteNode
{
    struct SpriteNode *next;
    u32 unk4;
    u32 unk8;
    union
    {
        u8 flags0C;
        u32 unkC;
    } u0C;
};

struct SpriteRecord
{
    u16 x;
    u16 y;
    u8 filler4[0x0E - 0x04];
    u16 unkE;
    u8 filler10[0x12 - 0x10];
    u8 flags12;
    u8 filler13[0x1F - 0x13];
    u8 flags1F;
};

struct SpriteObj
{
    u16 x;
    u16 y;
    u8 filler4[0x08 - 0x04];
    struct SpriteRecord *record;
    u8 filler0C[0x0E - 0x0C];
    u16 unkE;
    u8 filler10[0x12 - 0x10];
    u8 flags12;
    u8 flags13;
    u8 filler14[0x16 - 0x14];
    u16 unk16;
    s32 unk18;
    u8 filler1C[0x1E - 0x1C];
    u8 flags1E;
    u8 flags1F;
    u8 filler20[0x21 - 0x20];
    u8 unk21;
    u8 filler22[0x28 - 0x22];
    void *ring;
    u8 filler2C[0x34 - 0x2C];
    struct SpriteObj *activeNext;
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    void *stateFn;
    u8 filler50[0x58 - 0x50];
    u32 slots58[4];
    u8 filler68[0x76 - 0x68];
    u8 flags76;
    u8 flags77;
};

/* The hero a body sprite belongs to, as an index into gWorld->partsA/partsB: the s16 hero index at
   ring + 0xEC (-1 Mario, -2 Luigi) + 2, so Luigi's parts are at 0 and Mario's at 1. */
#define HERO_PART_SLOT(obj) (*(s16 *)((u8 *)(obj)->ring + 0xEC) + 2)

struct TaskData
{
    u8 filler0[0x04];
    s32 posX;
    s32 posY;
    u8 filler0C[0x16 - 0x0C];
    u16 count;
    s16 posZ;
};

struct Task
{
    struct Task *next;
    void *fn;
    struct SpriteObj *obj;
    struct TaskData *data;
    s16 timer;
};

extern struct SpriteState *gWorld;
extern u8 *gWorkBuf;
extern u8 *gMemRoutines;
extern u16 gSys;
extern u8 *gParty;
void *memcpy(void *dst, const void *src, unsigned long n);

void sub_08115F54(void *display, u32 kind, u32 x, u32 y, u32 a, u32 b, u32 c, u32 d);
void sub_08117380(void *display);
void sub_0811733C(void *display, u32 value);
void write_screen_entry(void *camera, u32 value);
void obj_bind_slots(void *obj);
void list_remove_active(void *obj);
void list_push_active(void *obj);
void release_obj_131c(void *obj);
void offset_words_by_camera(void *camera, u32 a, u32 b, u32 d, u32 e);
void offset_three_words(void *camera, u32 a, u32 b, u32 d, u32 e);
void write_entry_offsets(void *camera, u32 a, u32 b, u32 d, u32 e, u32 f);
void partner_link_update(void);
void lookup_part(void);
void lookup_link_slot(void);
void sprite_set_action(void *obj, u32 a, u32 b, u32 c);
void place_targets(struct SpriteObj *obj, s32 col, s32 row, s32 z, s32 extra);
void set_step_and_offsets(struct SpriteObj *obj, s32 a, s32 b);
void obj_start_anim(struct SpriteObj *obj);
void oam_write_tiles(u32 tiles, u32 x, s32 y, u32 prio, u32 right);
void setup_obj_10bc(void *obj, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g);
void obj_load_record(void *obj, u32 a, u32 b, u32 c, u32 d);
s32 obj_step_z(void *obj);
void task_begin_obj(void *task);
void task_step_z(void);
void task_slide_step(void);
void popup_rise_step(void);
void popup_rise_step_b(void);
u8 step_motion(void *obj);
void effect_spawn_at(u32 kind, s32 x, s32 y, s32 z, void *obj);
void task_finish_anim(void);
void *spawn_obj_by_id(u32 id, u32 a, u32 b, u32 c);
void sprite_entry_update(void *obj);
u32 atan2_angle(s32 x, s32 y);
s32 number_right_edge(s32 a, s32 b);

struct Lo77
{
    u8 lo3 : 3;
    u8 hi5 : 5;
};

struct Lo5
{
    u8 lo5 : 5;
    u8 hi3 : 3;
};

struct Bits13
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 hi4 : 4;
};

struct Bits0C
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 hi6 : 6;
};

struct Bits76
{
    u8 lo3 : 3;
    u8 mid3 : 3;
    u8 hi2 : 2;
};

struct Bits12
{
    u8 bit0 : 1;
    u8 mid2 : 2;
    u8 hi5 : 5;
};

struct Bits1F
{
    u8 f0 : 2;
    u8 f1 : 2;
    u8 f2 : 2;
    u8 f3 : 2;
};

struct NodeDesc
{
    u32 unk0;
    struct SpriteNode *node;
    u32 value;
    u32 unkC;
};

struct DispObj
{
    u8 filler0[0x1C];
    u8 *rows;
    u8 filler20[0x30 - 0x20];
    u16 unk30;
    u8 filler32[0x34 - 0x32];
    u16 unk34;
    u16 unk36;
    u8 filler38[0x4A - 0x38];
    u16 unk4A;
};

struct SysHalves
{
    u16 w0;
    u16 w2;
};

/* gSys + 0x880: the next free OAM entry of the buffer being filled */
struct SysOam
{
    u8 filler0[0x880];
    u16 *oamPtr;
};

extern u8 gUnk_02000080[];
u8 sub_obj_running(void *obj);
void obj_draw_tile_rows(void *disp, void *rows, void *palette, u32 res, u32 height, u32 p30, u32 zero);

static inline __typeof__(gWorld->display) get_world_display(void)
{
    return gWorld->display;
}

/* Draws the world display's palette fade into the BG palette shadow for this frame. A fade that is running
   is reversed (resuming it with its remaining frames kept), an idle one is started, and the rows it covers
   are then drawn and marked for the next palette upload. Nothing happens unless the display is enabled. */
void sprite_objects_draw_obj_tiles(u32 tileCol, u32 tileRow)
{
    if (gWorld->flags0C & 4)
    {
        if (sub_obj_running(gWorld->display) == 1)
        {
            u16 savedFrames = ((struct DispObj *)gWorld->display)->unk34;

            sub_0811733C(gWorld->display, 1);
            ((struct DispObj *)gWorld->display)->unk34 = savedFrames;
        }
        else
        {
            u8 zero = sub_obj_running(gWorld->display);

            if (zero != 0)
                return;
            sub_08115F54(gWorld->display, 4, 0,
                         (u16)MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((tileRow << 8) + ((s32)tileCol / 2), tileCol),
                         0xFF, zero, zero, zero);
        }
        ((struct DispObj *)gWorld->display)->unk4A = tileRow;
        obj_draw_tile_rows(gWorld->display, ((struct DispObj *)gWorld->display)->rows, gUnk_02000080,
                           (u16)MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((struct DispObj *)gWorld->display)->unk4A << 5,
                                                                         ((struct DispObj *)gWorld->display)->unk34),
                           ((struct DispObj *)gWorld->display)->unk36, ((struct DispObj *)gWorld->display)->unk30, 0);
        ((struct SysHalves *)&gSys)->w2 |= ((struct DispObj *)gWorld->display)->unk36;
        sub_08117380(gWorld->display);
        ((struct Bits0C *)&gWorld->flags0C)->bit1 = 1;
    }
}

static inline u32 part_key(struct SpriteObj *part)
{
    return part->unk16 | ((((u32)part->flags1E << 28) >> 16) + 0x1000);
}

/* the same fields, read as a byte */
struct Bits1FP
{
    u8 f0 : 2;
    u8 f1 : 2;
    u8 f2 : 2;
    u8 f3 : 2;
} __attribute__((packed));

static inline void part_copy_flags(struct SpriteObj *body, struct SpriteObj *part)
{
    ((struct Bits1F *)&part->flags1F)->f0 = ((struct Bits1FP *)&body->record->flags1F)->f0;
    ((struct Bits1F *)&part->flags1F)->f1 = ((struct Bits1FP *)&body->record->flags1F)->f1;
    ((struct Bits1F *)&part->flags1F)->f2 = ((struct Bits1FP *)&body->record->flags1F)->f2;
    ((struct Bits1F *)&part->flags1F)->f3 = ((struct Bits1FP *)&body->record->flags1F)->f3;
    part->unkE = body->record->unkE + 0xFF;
}

/* Sets one of the hero's body-part sprites from a part kind, placed at the body's record plus (dx, dy).
   Kinds 1 and 2 pick the side sprite (gWorld->partsA, variant 0 or 1); kind -1 points the pose sprite
   (gWorld->partsB) in the 8-way direction of (dx, dy); other kinds pick a pose frame from a table, offset
   by step. A kind with 0xFF000000 set is chosen from the mode bits in gWorld->flags0A instead. */
void set_body_part(struct SpriteObj *body, s32 kind, s32 dx, s32 dy, s32 step)
{
    struct SpriteObj *pose_part;
    struct SpriteObj *side_part;
    s32 side;
    s32 pose_index;
    s32 aim_dir;
    s32 mode;

    side_part = gWorld->partsA[HERO_PART_SLOT(body)];
    if ((kind & 0xFF000000) == 0xFF000000)
    {
        s32 flags = gWorld->flags0A & 0xC0;

        if (flags == 0x80)
            kind &= 0x00FFFFFF;
        else
        {
            kind = -2;
            if (flags == 0x40)
                kind++;
        }
    }
    side = -1;
    if (kind != -1)
    {
        if (kind == 1)
            side = 0;
        else if (kind == 2)
            side = 1;
        if (side != -1)
        {
            if (side_part == NULL)
            {
                side_part = spawn_obj_by_id(0x20B1, side, 0, 1);
                sprite_entry_update(side_part);
                part_copy_flags(body, side_part);
            }
            else if (side_part->unk21 != side)
            {
                obj_load_record(side_part, side, -1, 0, 0);
                sprite_entry_update(side_part);
            }
        }
    }
    if (kind != -2)
    {
        side_part->x = body->record->x;
        side_part->y = body->record->y;
        gWorld->partsA[HERO_PART_SLOT(body)] = side_part;
    }
    if ((gWorld->flags0C & 0x10) == 0)
        return;
    pose_part = gWorld->partsB[HERO_PART_SLOT(body)];
    if ((kind & 0xFF000000) == 0xFF000000)
    {
        mode = gWorld->flags0A & 0xC0;
        if (mode == 0x80)
            kind &= 0x00FFFFFF;
        else
        {
            if (mode != 0x40)
                return;
            kind = -1;
        }
    }
    if (kind == -1)
    {
        s32 angle = atan2_angle(dx, dy);

        aim_dir = ((angle / 16 + 5) / 2) & 7;
        if (pose_part == NULL)
        {
            pose_part = spawn_obj_by_id(0x20B2, aim_dir, 0, 1);
            sprite_entry_update(pose_part);
            pose_part->unkE = 0;
        }
        else if (part_key(pose_part) != 0x20B2)
        {
            obj_bind_slots(pose_part);
            ((struct Bits13 *)&pose_part->flags13)->bit2 = 0;
            ((struct Bits13 *)&pose_part->flags13)->bit3 = 0;
            setup_obj_10bc(pose_part, 0, 0x20B2, 1, kind, kind, kind, kind);
            ((struct Bits13 *)&pose_part->flags13)->bit2 = 1;
            ((struct Bits13 *)&pose_part->flags13)->bit3 = 1;
            obj_load_record(pose_part, 0, kind, 0, 0);
            list_remove_active(pose_part);
            obj_load_record(pose_part, aim_dir, kind, 0, 0);
            sprite_entry_update(pose_part);
        }
        else if (pose_part->unk21 != aim_dir)
        {
            obj_load_record(pose_part, aim_dir, kind, 0, 0);
            sprite_entry_update(pose_part);
        }
    }
    else
    {
        pose_index = 0;
        switch (kind)
        {
        case 1:
            pose_index = 2;
            break;
        case 2:
            pose_index = 3;
            break;
        case 3:
            pose_index = 0x1A - (step << 1);
            break;
        case 0:
            pose_index = 0xA;
            break;
        case 0x40:
            pose_index = 0xB;
            break;
        case 0x10:
            pose_index = 0xC;
            break;
        case 0x80:
            pose_index = 0xD;
            break;
        case 0x20:
            pose_index = 0xE;
            break;
        case 0x50:
            pose_index = 0xF;
            break;
        case 0xC0:
            pose_index = 0x10;
            break;
        case 0x60:
            pose_index = 0x11;
            break;
        case 0x90:
            pose_index = 0x12;
            break;
        case 0x30:
            pose_index = 0x13;
            break;
        case 0xA0:
            pose_index = 0x14;
            break;
        case 0xD0:
            pose_index = 0x15;
            break;
        case 0x70:
            pose_index = 0x16;
            break;
        case 0xE0:
            pose_index = 0x17;
            break;
        case 0xB0:
            pose_index = 0x18;
            break;
        case 0xF0:
            pose_index = 0x19;
            break;
        }
        pose_index += step << 1;
        if (pose_part == NULL)
        {
            pose_part = spawn_obj_by_id(0x2083, pose_index, 0, 1);
            sprite_entry_update(pose_part);
            pose_part->unkE = 0;
        }
        else if (pose_part->unk21 != pose_index)
        {
            obj_load_record(pose_part, pose_index, -1, 0, 0);
            sprite_entry_update(pose_part);
        }
    }
    pose_part->x = body->record->x + dx;
    pose_part->y = body->record->y + dy;
    gWorld->partsB[HERO_PART_SLOT(body)] = pose_part;
}

/* Frees the part sprites set_body_part attached to obj's hero (gWorld->partsA and partsB at
   HERO_PART_SLOT), each with obj_bind_slots, flags13 bits 2-3 cleared, list_push_active and
   release_obj_131c, and clears their entries. */
void obj_free_parts(struct SpriteObj *obj)
{
    struct SpriteObj *part;

    part = gWorld->partsA[HERO_PART_SLOT(obj)];
    if (part != NULL)
    {
        obj_bind_slots(part);
        ((struct Bits13 *)&part->flags13)->bit2 = 0;
        ((struct Bits13 *)&part->flags13)->bit3 = 0;
        list_push_active(part);
        release_obj_131c(part);
        gWorld->partsA[HERO_PART_SLOT(obj)] = NULL;
    }
    part = gWorld->partsB[HERO_PART_SLOT(obj)];
    if (part != NULL)
    {
        obj_bind_slots(part);
        ((struct Bits13 *)&part->flags13)->bit2 = 0;
        ((struct Bits13 *)&part->flags13)->bit3 = 0;
        list_push_active(part);
        release_obj_131c(part);
        gWorld->partsB[HERO_PART_SLOT(obj)] = NULL;
    }
}

/* Per-hero flag groups in the party record: three 6-bit "open" sets and three
   "done" sets, packed without gaps (the fourth set crosses a word boundary). */
struct PartyHero
{
    u8 filler0[8];
    u32 lo : 12;
    u32 open0 : 6;
    u32 open1 : 6;
    u32 open2 : 6;
    u32 done0 : 6;
    u32 done1 : 6;
    u32 done2 : 6;
    u32 hi : 16;
    u8 filler10[0x3C - 0x10];
} __attribute__((packed, aligned(4)));

/* A hero's body object (body_set_pose): position in 1/256 pixels, and its hero data, whose byte
   at 0xF4 is the unit of its sprite in gWorld->partsByUnit. */
struct HeroBody
{
    u8 filler0[0x10];
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x28 - 0x1C];
    u8 *data;
};

extern const u8 gPartUnitByArt[];
extern const u16 gSlotIdByArt[];
extern const u8 gPoseXLimitByArt[];
extern const u16 gPoseKeyRows[];
void set_slot_value(u32 id, s32 value);

/* Places the hero body's sprite part for pose `art` at the body's screen position, clamped to the
   camera's edges. The part is rebound to its pose key row when the key for the current pose has
   changed; for art 2 the party's pose slot is also flagged done and cleared from open. */
void body_set_pose(u32 art, struct HeroBody *body, s32 x, s32 y)
{
    u8 unitByArt[8];
    u16 slotByArt[8];
    u8 limitByArt[8];
    u16 poseKeys[5][8];
    struct SpriteObj *part;
    s32 z;
    s32 xLimit;
    u8 *sys = (u8 *)&gSys;

    part = gWorld->partsByUnit[body->data[0xF4]];
    if (art == 6 && (part->flags12 & 0x20) == 0)
        return;
    memcpy(unitByArt, gPartUnitByArt, 8);
    memcpy(slotByArt, gSlotIdByArt, 0x10);
    memcpy(limitByArt, gPoseXLimitByArt, 8);
    memcpy(poseKeys, gPoseKeyRows, 0x50);
    z = body->z / 0x100 - y + 0x40;
    x += body->x / 0x100;
    y = body->y / 0x100 + 0x40;
    xLimit = limitByArt[art];
    offset_three_words(gWorld->camera, (u32)&x, (u32)&y, (u32)&z, 0);
    if (x < xLimit)
        x = xLimit;
    else if (0xF0 - xLimit < x)
        x = 0xF0 - xLimit;
    if (y < 0x1C)
        y = 0x1C;
    if (part_key(part) != poseKeys[MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(sys[0x8C0], 5)][art])
    {
        u16 key = poseKeys[sys[0x8C0]][art];

        obj_bind_slots(part);
        ((struct Bits13 *)&part->flags13)->bit2 = 0;
        ((struct Bits13 *)&part->flags13)->bit3 = 0;
        setup_obj_10bc(part, 0, key, 1, -1, -1, -1, -1);
        ((struct Bits13 *)&part->flags13)->bit2 = 1;
        ((struct Bits13 *)&part->flags13)->bit3 = 1;
        obj_load_record(part, 0, -1, 0, 0);
        list_remove_active(part);
    }
    obj_load_record(part, unitByArt[art], -1, 0, 0);
    sprite_entry_update(part);
    part->x = x;
    part->y = y;
    part->unkE = z;
    ((struct Bits12 *)&part->flags12)->mid2 = 1;
    set_slot_value(slotByArt[art], -1);
    if (art == 2)
    {
        ((struct Bits0C *)&gWorld->flags0B)->bit0 = 1;
        if ((gWorld->flags0A & 0xC0) == 0xC0)
        {
            switch (gWorld->poseSlot)
            {
            case 0:
                ((struct PartyHero *)gParty)->done0 |= 1;
                ((struct PartyHero *)gParty)->open0 &= ~1;
                break;
            case 1:
                ((struct PartyHero *)gParty)->done0 |= 2;
                ((struct PartyHero *)gParty)->open0 &= ~2;
                break;
            case 2:
                ((struct PartyHero *)gParty)->done1 |= 1;
                ((struct PartyHero *)gParty)->open1 &= ~1;
                break;
            case 3:
                ((struct PartyHero *)gParty)->done2 |= 1;
                ((struct PartyHero *)gParty)->open2 &= ~1;
                break;
            case 4:
                ((struct PartyHero *)gParty)[1].done0 |= 1;
                ((struct PartyHero *)gParty)[1].open0 &= ~1;
                break;
            case 5:
                ((struct PartyHero *)gParty)[1].done1 |= 1;
                ((struct PartyHero *)gParty)[1].open1 &= ~1;
                break;
            case 6:
                ((struct PartyHero *)gParty)[1].done1 |= 2;
                ((struct PartyHero *)gParty)[1].open1 &= ~2;
                break;
            case 7:
                ((struct PartyHero *)gParty)[1].done2 |= 1;
                ((struct PartyHero *)gParty)[1].open2 &= ~1;
                break;
            }
        }
    }
}


extern const u8 gHeroCounterTable[];
extern const u8 gHeroThresholdTable[];
extern const u8 gHeroIndexTable[];
extern u8 *gUnk_03000FC0;
u8 test_flag(u8 *table, u8 *tableB, u16 id);
u32 inc_counter(u16 id);

/* Bumps the hero counter for the current mode and returns the hero index of that mode once its
   counter has reached the threshold (flag 0x22F set, index nonzero, open and done bits clear),
   marking it open; 0 otherwise.
   NONMATCH: register allocation only. The original keeps the gWorld address in r6 and count in r7,
   here count takes r6 (it is allocated before the case temporaries) and the last case's pointer
   ends up in ip instead of r6. */
NONMATCH("asm/code_0807ED70/hero_select_index.s", u32 hero_select_index(void))
{
    s32 count;
    u8 counterIds[8];
    u8 thresholds[8];
    u8 indices[8];

    if (!(gWorld->flags0B & 1))
        return 0;
    memcpy(counterIds, gHeroCounterTable, 8);
    memcpy(thresholds, gHeroThresholdTable, 8);
    memcpy(indices, gHeroIndexTable, 8);
    count = 0;
    if (*(s16 *)((u8 *)gWorld->hero7C + 0xEC) == -1)
    {
        switch (gWorld->modeA)
        {
        case 0:
            count = (u16)inc_counter(counterIds[0] + 0x1CD8);
            break;
        case 1:
            count = (u16)inc_counter(counterIds[1] + 0x1CD8);
            break;
        case 3:
            count = (u16)inc_counter(counterIds[2] + 0x1CD8);
            break;
        case 6:
            count = (u16)inc_counter(counterIds[3] + 0x1CD8);
            break;
        }
    }
    else
    {
        switch (gWorld->modeB)
        {
        case 0:
            count = (u16)inc_counter(counterIds[4] + 0x1CD8);
            break;
        case 3:
            count = (u16)inc_counter(counterIds[5] + 0x1CD8);
            break;
        case 4:
            count = (u16)inc_counter(counterIds[6] + 0x1CD8);
            break;
        case 6:
            count = (u16)inc_counter(counterIds[7] + 0x1CD8);
            break;
        }
    }
    if (!test_flag(gUnk_03000FC0 + 0x38C, 0, 0x22F))
        return 0;
    if (*(s16 *)((u8 *)gWorld->hero7C + 0xEC) == -1)
    {
        switch (gWorld->modeA)
        {
        case 0:
            if (indices[0] != 0 && !(((struct PartyHero *)gParty)->open0 & 1)
                && !(((struct PartyHero *)gParty)->done0 & 1) && thresholds[0] <= count)
            {
                ((struct PartyHero *)gParty)->open0 |= 1;
                return indices[0];
            }
            break;
        case 1:
            if (indices[1] != 0 && !(((struct PartyHero *)gParty)->open0 & 2)
                && !(((struct PartyHero *)gParty)->done0 & 2) && thresholds[1] <= count)
            {
                ((struct PartyHero *)gParty)->open0 |= 2;
                return indices[1];
            }
            break;
        case 3:
            if (indices[2] != 0 && !(((struct PartyHero *)gParty)->open1 & 1)
                && !(((struct PartyHero *)gParty)->done1 & 1) && thresholds[2] <= count)
            {
                ((struct PartyHero *)gParty)->open1 |= 1;
                return indices[2];
            }
            break;
        case 6:
            if (indices[3] != 0 && !(((struct PartyHero *)gParty)->open2 & 1)
                && !(((struct PartyHero *)gParty)->done2 & 1) && thresholds[3] <= count)
            {
                ((struct PartyHero *)gParty)->open2 |= 1;
                return indices[3];
            }
            break;
        }
    }
    else
    {
        switch (gWorld->modeB)
        {
        case 0:
            if (indices[4] != 0 && !(((struct PartyHero *)gParty)[1].open0 & 1)
                && !(((struct PartyHero *)gParty)[1].done0 & 1) && thresholds[4] <= count)
            {
                ((struct PartyHero *)gParty)[1].open0 |= 1;
                return indices[4];
            }
            break;
        case 3:
            if (indices[5] != 0 && !(((struct PartyHero *)gParty)[1].open1 & 1)
                && !(((struct PartyHero *)gParty)[1].done1 & 1) && thresholds[5] <= count)
            {
                ((struct PartyHero *)gParty)[1].open1 |= 1;
                return indices[5];
            }
            break;
        case 4:
            if (indices[6] != 0 && !(((struct PartyHero *)gParty)[1].open1 & 2)
                && !(((struct PartyHero *)gParty)[1].done1 & 2) && thresholds[6] <= count)
            {
                ((struct PartyHero *)gParty)[1].open1 |= 2;
                return indices[6];
            }
            break;
        case 6:
            if (indices[7] != 0 && !(((struct PartyHero *)gParty)[1].open2 & 1)
                && !(((struct PartyHero *)gParty)[1].done2 & 1) && thresholds[7] <= count)
            {
                ((struct PartyHero *)gParty)[1].open2 |= 1;
                return indices[7];
            }
            break;
        }
    }
    return 0;
}
END_NONMATCH

/* A body as apply_partner_effect sees the one taking the hit. */
struct HitBody
{
    u8 filler0[0x10];
    s32 posX;
    u8 filler14[0x18 - 0x14];
    s32 posZ;
    u8 filler1C[0xB8 - 0x1C];
    u16 hitEffect;   /* effect shown for the hit; apply_partner_effect sets it from the attacker */
    u8 fillerBA[0xC3 - 0xBA];
    s8 hitOffsetX;   /* where on the body hits land, in pixels from posX/posZ */
    u8 fillerC4;
    s8 hitOffsetZ;
};

/* What a body's data pointer (+0x28) points at for something that can be defeated. */
struct HitOwner
{
    u8 filler0[0x08];
    struct HitBody body;  /* its main body */
    u8 fillerD0[0xF6 - 0xD0];
    s16 hp;               /* apply_partner_effect subtracts the damage, clamped to 0 */
    s16 maxHp;
    u8 fillerFA[0x111 - 0xFA];
    u8 status;            /* bit 1: already being stopped (obj_stop) */
};

#define HIT_EFFECT_DEFAULT 0x193

void obj_stop(void *obj);
/* Deals `strength` damage from a to b (scaled, subtracted from b's owner's HP) and records the hit on b. */
void apply_partner_effect(void *a, void *b, u32 strength, s32 c, s32 x, s32 z, s32 d);

/* Hits `victim` (or, when it has no sprite record, its owner's main body) for `damage` from
   `attacker` via apply_partner_effect, at the body's hit point. Once the owner's HP is down to 0
   and it isn't being stopped already, obj_stop()s it and returns -1; otherwise returns 0. */
s32 sprite_objects_obj_show_at(void *attacker, struct SpriteObj *victim, u32 damage)
{
    struct HitOwner *owner;
    struct HitBody *body;

    body = (struct HitBody *)victim;
    owner = victim->ring;
    if (owner == NULL)
        return 0;
    if (victim->record == NULL)
        body = &owner->body;
    apply_partner_effect(attacker, body, damage, 0, body->posX / 0x100 + body->hitOffsetX,
                         body->posZ / 0x100 + body->hitOffsetZ, 0);
    body->hitEffect = HIT_EFFECT_DEFAULT;
    if (owner->status & 2)
        return 0;
    if (owner->hp != 0)
        return 0;
    obj_stop(&owner->body);
    return -1;
}

/* Sends the display's queued update to the hardware (sub_0811733C with value 1) when a flush is requested
   (flags0C bit 1, set by sprite_objects_draw_obj_tiles), then clears the request. */
void display_flush(void)
{
    if (gWorld->flags0C & 2)
    {
        sub_0811733C(gWorld->display, 1);
        ((struct Bits0C *)&gWorld->flags0C)->bit1 = 0;
    }
}

/* Takes `obj` off the active object list (gWorld->objs, linked by activeNext) and clears its
   four slots58 handlers and its link. Does nothing if the object is not on the list. */
void obj_list_remove(struct SpriteObj *obj)
{
    struct SpriteObj *prev = NULL;
    struct SpriteObj *cur = gWorld->objs;

    while (cur != NULL)
    {
        struct SpriteObj *next = cur->activeNext;
        if (cur == obj)
        {
            if (prev != NULL)
                prev->activeNext = next;
            else
                gWorld->objs = next;
            obj->slots58[0] = 0;
            obj->slots58[1] = 0;
            obj->slots58[2] = 0;
            obj->slots58[3] = 0;
            obj->activeNext = NULL;
            return;
        }
        prev = cur;
        cur = next;
    }
}

/* Adds obj to the front of the world's object list (gWorld->objs) unless it is already on it. Its state handler
 * becomes partner_link_update, with arg in the three slots after it, and the low 3 bits of flags77 are cleared. */
void obj_list_push_arg(struct SpriteObj *obj, u32 arg)
{
    if (obj->activeNext == NULL)
    {
        obj->activeNext = gWorld->objs;
        gWorld->objs = obj;
        obj->slots58[0] = (u32)partner_link_update;
        obj->slots58[1] = arg;
        obj->slots58[2] = arg;
        obj->slots58[3] = arg;
        ((struct Lo77 *)&obj->flags77)->lo3 = 0;
    }
}

/* If obj isn't on the active object list yet (activeNext == NULL), puts it at the front of gWorld->objs,
 * sets its three default handlers (slots58) and clears the low 3 bits of flags77. */
void obj_list_push_default(struct SpriteObj *obj)
{
    if (obj->activeNext == NULL)
    {
        obj->activeNext = gWorld->objs;
        gWorld->objs = obj;
        obj->slots58[0] = (u32)partner_link_update;
        obj->slots58[1] = (u32)lookup_part;
        obj->slots58[2] = (u32)lookup_link_slot;
        ((struct Lo77 *)&obj->flags77)->lo3 = 0;
    }
}

/* Starts a hero body sprite's pose: action 0xB with the Mario pose (0x2039) when the hero index at ring+0xEC is
 * -1, otherwise the Luigi pose (0x2068). Marks its record as posed, places it 24 px left and 6 px down from its
 * position, sets its step, and hands over to obj_start_anim. */
void obj_start_pose(struct SpriteObj *obj)
{
    sprite_set_action(obj, 0xB, *(s16 *)((u8 *)obj->ring + 0xEC) == -1 ? 0x2039 : 0x2068, 0);
    ((struct Bits12 *)&obj->record->flags12)->mid2 = 1;
    place_targets(obj, obj->posX / 0x100 - 0x18, obj->posY / 0x100 + 6, 0, 0x100);
    set_step_and_offsets(obj, 0x400, 0x10);
    obj->stateFn = (void *)obj_start_anim;
}

/* Once the sprite's motion has finished, starts its pose animation (0x2039 when the
 * hero index at ring+0xEC is -1, otherwise 0x2068), marks its record as posed, spawns
 * effect 0x33 at its position and makes the task wait for the animation to finish. */
void obj_update_pose(struct Task *task)
{
    struct SpriteObj *obj = task->obj;

    if (step_motion(obj) == 0)
    {
        if (*(s16 *)((u8 *)obj->ring + 0xEC) == -1)
            sprite_set_action(obj, 0, 0x2039, 0);
        else
            sprite_set_action(obj, 0, 0x2068, 0);
        ((struct Bits12 *)&obj->record->flags12)->mid2 = 1;
        effect_spawn_at(0x33, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
        task->fn = (void *)task_finish_anim;
    }
}

/* Falls the object one step (obj_step_z). Once its record's flag 8 is set: on landing (not in the
 * air any more) the task goes on to task_begin_obj; while still in the air it keeps stepping in task_step_z. */
void obj_step_task(struct Task *task)
{
    struct SpriteObj *obj = task->obj;
    u8 inAir = obj_step_z(obj);

    if (obj->record->flags12 & 8)
    {
        if (inAir == 0)
            task_begin_obj(task);
        else
            task->fn = (void *)task_step_z;
    }
}

/* Counts the task's timer down; when it reaches zero, clears the object's mid3 bits. Once
   the timer has run out and the object is between its unk18 floor and 0xC00, it is set back
   to action 0 and the task is finished (fn = NULL). */
void obj_timer_task(struct Task *task)
{
    struct SpriteObj *obj = task->obj;
    u16 timer = task->timer;

    if (task->timer > 0)
    {
        s32 t = timer - 1;

        task->timer = t;
        if ((t << 16) == 0)
            ((struct Bits76 *)&obj->flags76)->mid3 = 0;
    }
    else if (obj->posZ >= obj->unk18 && obj->posZ <= 0xC00)
    {
        sprite_set_action(obj, 0, 0, 0);
        task->fn = NULL;
    }
}

/* Pauses the display: sub_08117380 saves the running counter (unk34) into unk44 and clears it. */
void display_pause(void)
{
    sub_08117380(gWorld->display);
}

/* Finishes the world display's pending update: hands `fade` to the display routine sub_0811733C. */
void display_finish(u32 fade)
{
    sub_0811733C(gWorld->display, fade);
}

/* Draws a sprite block (kind, origin x/y, size w x h) on the world's display through
 * sub_08115F54, with its last two arguments left at 0. */
void draw_sprite_block(u32 kind, u32 x, u32 y, u32 w, u32 h)
{
    u16 left = x;
    u16 width = w;
    u16 height = h;

    sub_08115F54(gWorld->display, (u8)kind, left, (u16)y, width, height, 0, 0);
}

/* Draws a small sprite of the given kind at (x, y) on the world's display (gWorld->display) through the display
 * routine sub_08115F54, with 0xFF as its fourth argument and gSys & 0x6000 as its fifth. */
void draw_sprite_small(u32 kind, u32 x, u32 y)
{
    u16 px = x;

    sub_08115F54(gWorld->display, (u8)kind, px, (u16)y, 0xFF, gSys & 0x6000, 0, 0);
}

/* Returns the DISPSTAT HBlank flag: nonzero while the LCD is in horizontal blank. */
u16 number_popup_raster(void)
{
    return REG_DISPSTAT & DISPSTAT_HBLANK_FLAG;
}

/* Default raster (HBlank) interrupt handler: does nothing. Used for nodes that have no handler of their own. */
void raster_irq_default(void)
{
}

/* Writes a BCD number as OBJ sprites into the OAM buffer, one 8-pixel digit per entry, least
 * significant digit first and moving left. With rightAlign set, x first becomes the number's
 * right edge. prio is the sprite priority. */
void oam_write_tiles(u32 digits, u32 x, s32 y, u32 prio, u32 rightAlign)
{
    u16 *oam;

    if (rightAlign != 0)
    {
        x = number_right_edge(digits, x);
    }
    y &= 0xFF;
    oam = ((struct SysOam *)&gSys)->oamPtr;
    do
    {
        s32 tile = (digits & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | (prio << 12);
        oam += 4;
        digits >>= 4;
    } while (digits != 0);
    ((struct SysOam *)&gSys)->oamPtr = oam;
}

/* Counts a number's frames down without drawing it: sets the world's pending flag (flags0B bit 1)
 * and decrements data->count. When the count runs out it resets it to 0x14 and hands the task to
 * task_slide_step. */
void task_anim_countdown(struct Task *task)
{
    struct TaskData *data = task->data;

    {
        int flags = gWorld->flags0B;

        flags |= 2;
        gWorld->flags0B = flags;
    }
    {
        s32 framesLeft = data->count - 1;

        data->count = framesLeft;
        if ((u16)framesLeft == 0)
        {
            data->count = 0x14;
            task->fn = (void *)task_slide_step;
        }
    }
}

/* Draws a number popup's digits at its position, sets the world's pending flag (flags0B bit 1)
 * and counts down data->count frames. When they run out it hands the task to popup_rise_step_b. */
void task_draw_step_a(struct Task *task)
{
    struct TaskData *data = task->data;
    struct SpriteObj *digits = task->obj;

    oam_write_tiles((u32)digits, data->posX / 0x100, data->posY / 0x100, data->posZ, 0);
    {
        int flags = gWorld->flags0B;

        flags |= 2;
        gWorld->flags0B = flags;
    }
    {
        s32 framesLeft = data->count - 1;

        data->count = framesLeft;
        if ((u16)framesLeft == 0)
        {
            data->count = 0xE;
            task->fn = (void *)(popup_rise_step_b);
        }
    }
}

/* One frame of a number before it rises: draws it at the task's position, sets the screen-dirty
   bit, and counts data->count down. When the count runs out it resets it and hands the task to
   popup_rise_step. */
void task_draw_step_b(struct Task *task)
{
    struct TaskData *data = task->data;
    struct SpriteObj *obj = task->obj;

    oam_write_tiles((u32)obj, data->posX / 0x100, data->posY / 0x100, data->posZ, 0);
    {
        int flags = gWorld->flags0B;

        flags |= 2;
        gWorld->flags0B = flags;
    }
    {
        s32 framesLeft = data->count - 1;

        data->count = framesLeft;
        if ((u16)framesLeft == 0)
        {
            data->count = 0xE;
            task->fn = (void *)(popup_rise_step);
        }
    }
}

/* Walks a list of OAM rows and writes each one's sprite point into the point buffer at
 * gWorkBuf + 0x37E8: five halfwords per row (y, attr0, x, attr1 with the layer bits, tile).
 * Sets row->hw6 to 1 so the row counts as emitted. count is the number of rows. */
void oam_list_rows_a(struct OamRow *row, s32 count, u32 layer)
{
    u16 *out;
    u32 layerBits;
    u16 yAttr;
    u16 xAttr;

    out = (u16 *)(gWorkBuf + 0x37E8);
    layerBits = layer << 9;
    while (--count != -1)
    {
        yAttr = row->hw0;
        *out++ = *(u8 *)row - 0x50;
        *out++ = (yAttr & 0xFF00) | 0x100;
        xAttr = row->hw2;
        *out++ = (xAttr & 0x1FF) - 0x78;
        *out++ = (xAttr & 0xC000) | layerBits;
        *out++ = row->hw4;
        row->hw6 = 1;
        row = row->next;
    }
}

/* Copies a list of sprite rows into the OAM shadow buffer (gWorkBuf + 0x37E8) as five halfwords per row:
   y and its shape bits, x and its flip/size bits, and the tile. Each row's hw6 is set to 1 once emitted.
   count is the number of rows. */
void oam_list_rows_b(struct OamRow *row, s32 count)
{
    u16 *dst;
    u16 attr;

    dst = (u16 *)(gWorkBuf + 0x37E8);
    while (--count != -1)
    {
        attr = row->hw0;
        *dst++ = (u8)attr - 0x50;
        *dst++ = attr & 0xFF00;
        attr = row->hw2;
        *dst++ = (attr & 0x1FF) - 0x78;
        *dst++ = attr & 0xFE00;
        *dst++ = row->hw4;
        row->hw6 = 1;
        row = row->next;
    }
}

struct SpriteNode *sprite_node_take_link(struct NodeDesc *desc)
{
    struct SpriteState *state;
    struct SpriteNode *node;

    /* Takes a node off the free list, moves it to the used list, and links it to desc and its value. */
    state = gWorld;
    node = state->nodeFree;
    state->nodeFree = node->next;
    node->next = state->nodeUsed;
    state->nodeUsed = node;
    ((struct Lo5 *)&node->u0C.flags0C)->lo5 = 0;
    desc->node = node;
    node->unk4 = desc->value;
    node->unk8 = (u32)&desc->unkC;
    return node;
}

/* Takes the first node off the free list, pushes it onto the used list, clears its low 5 flag bits and returns it. */
struct SpriteNode *sprite_node_take(void)
{
    struct SpriteState *state = gWorld;
    struct SpriteNode *node = state->nodeFree;

    state->nodeFree = node->next;
    node->next = state->nodeUsed;
    state->nodeUsed = node;
    ((struct Lo5 *)&node->u0C.flags0C)->lo5 = 0;
    return node;
}

/* Address of fixed pool slot `slot` (0xD0 bytes each) in gWorkBuf, which starts at gWorkBuf + 0x980. */
u8 *work_buf_entry_addr(u32 slot)
{
    u8 **workBuf = &gWorkBuf;
    u32 offset = slot * 0xD0;
    offset += 0x980;
    return *workBuf + offset;
}

/* Returns node to the front of the world's node pool. Hands back the link node carried, so a caller can
   walk on through a chain it was releasing. Does nothing for NULL. */
s32 sprite_node_release(struct SpriteNode *node)
{
    s32 rest;

    if (node == NULL)
        return 0;
    rest = (s32)node->next;
    node->next = gWorld->nodePool;
    gWorld->nodePool = node;
    return rest;
}

/* Takes a node from the world's free pool, clears its 0x1C-byte block through the RAM routine table, and stores the position (x, y, z) in it. */
struct SpriteNode *sprite_node_alloc(u32 x, u32 y, u32 z)
{
    struct SpriteNode *node = gWorld->nodePool;

    gWorld->nodePool = node->next;
    ((void (*)(u32, struct SpriteNode *, u32))gMemRoutines)(0, node, 0x1C);
    node->unk4 = x;
    node->unk8 = y;
    node->u0C.unkC = z;
    return node;
}

/* Takes a sprite node off the front of the world's node pool, clears its 0x1C bytes (the memory
 * routine's fill with 0), and returns it. */
struct SpriteNode *sprite_node_alloc_default(void)
{
    struct SpriteNode *node = gWorld->nodePool;

    gWorld->nodePool = node->next;
    ((void (*)(u32, struct SpriteNode *, u32))gMemRoutines)(0, node, 0x1C);
    return node;
}

/* Releases a sprite object: rebinds its slots, clears flags13 bits 2 and 3, pushes it onto the active
   list, then hands it back with release_obj_131c. Does nothing for NULL. */
void obj_release_node(struct SpriteObj *obj)
{
    if (obj != NULL)
    {
        obj_bind_slots(obj);
        ((struct Bits13 *)&obj->flags13)->bit2 = 0;
        ((struct Bits13 *)&obj->flags13)->bit3 = 0;
        list_push_active(obj);
        release_obj_131c(obj);
    }
}

void obj_detach_active(void *obj)
{
    // Frees the object's slots, then takes it off the active list.
    obj_bind_slots(obj);
    list_remove_active(obj);
}

/* Sets up a sprite object from the setup id: binds its slots, loads the setup's graphics record
 * with the two flags13 bits cleared and then set, and takes the object off the active list. */
void obj_setup_load(struct SpriteObj *obj, u32 spriteId)
{
    obj_bind_slots(obj);
    ((struct Bits13 *)&obj->flags13)->bit2 = 0;
    ((struct Bits13 *)&obj->flags13)->bit3 = 0;
    setup_obj_10bc(obj, 0, spriteId, 1, -1, -1, -1, -1);
    ((struct Bits13 *)&obj->flags13)->bit2 = 1;
    ((struct Bits13 *)&obj->flags13)->bit3 = 1;
    obj_load_record(obj, 0, -1, 0, 0);
    list_remove_active(obj);
}

/* Runs offset_words_by_camera on the words x, y, z and w with the world's camera (gWorld->camera). */
void offset_words_camera(u32 x, u32 y, u32 z, u32 w)
{
    offset_words_by_camera(gWorld->camera, x, y, z, w);
}

/* Runs offset_three_words on the three words at x, y and z (their addresses) with the world's camera (gWorld->camera); hide is passed through. */
void offset_three_words_camera(u32 x, u32 y, u32 z, u32 hide)
{
    offset_three_words(gWorld->camera, x, y, z, hide);
}

/* Writes value as a screen entry through the world's camera (gWorld->camera). */
void unknown_code_08080474(u32 value)
{
    write_screen_entry(gWorld->camera, value);
}

/* Writes the entry's screen offsets for the world camera (see write_entry_offsets). The fifth argument is
 * passed on unchanged: write_entry_offsets does not read it. */
void write_entry_offsets_camera(u32 entry, u32 x, u32 y, u32 z, u32 unused)
{
    write_entry_offsets(gWorld->camera, entry, x, y, z, unused);
}

struct SlotFlags
{
    u8 unk0 : 1;
    s8 kind : 3;
    u8 hi4 : 4;
};

struct SlotGroupFlags
{
    u8 filler0[2];
    u8 flagsA;
    u8 filler3[3];
    u8 flagsB;
    u8 filler7[3];
    u8 flagsC;
    u8 filler0B;
};

struct SlotGroupObjs
{
    u8 *a;
    u8 *b;
    u8 *c;
};

static inline struct SpriteRecord *slot_entry_record(u8 *ent)
{
    return *(struct SpriteRecord **)(ent + 0x10);
}

static inline s32 slot_entry_kind(u8 *ent)
{
    return *(s16 *)(ent + 0xEC);
}

/* Returns the index of the first of the world's 6 enemy parts (gWorld + 0x58) that is in use
   (slot mode 0-2 in the slot flags), whose sprite record has flag 0x20 set and whose kind (+0xEC)
   is `kind` (any kind when `kind` is negative), or -1 if there is none. */
s32 find_slot_by_kind(s32 kind)
{
    struct SpriteState *world;
    u8 **parts;
    u8 *slotFlags;
    u8 *part;
    s32 i;

    world = gWorld;
    i = 0;
    /* 4 bytes of flags per slot; the mode sits in byte 2 */
    slotFlags = world->slotFlags + 8;
    parts = (u8 **)((u8 *)world + 0x58);
    for (i = 0; i < 6; i++)
    {
        if ((u8)((struct SlotFlags *)&slotFlags[i * 4 + 2])->kind <= 2)
        {
            part = parts[i];
            if ((slot_entry_record(part)->flags12 & 0x20) != 0)
            {
                if (kind < 0)
                    return i;
                if (slot_entry_kind(part) == kind)
                    return i;
            }
        }
    }
    return -1;
}
