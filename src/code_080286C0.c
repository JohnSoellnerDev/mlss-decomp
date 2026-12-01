#include "global.h"
#include "ram_routines.h"

struct ByteBit5
{
    u8 lo : 5;
    u8 bit5 : 1;
    u8 hi : 2;
};

struct EntrySlot
{
    struct SpriteEntry *sprite;
    u16 x;
    u16 y;
};

/* What a pair unit's sprite (SubObjA.sprite) holds at 4 and 6. */
struct SubSprite
{
    u8 filler0[4];
    u16 scale4; /* 0x100: 1.0 */
    u16 scale6;
};

/* SubObjA.anim368. */
struct SubAnim
{
    u8 state;
    u8 nextState; /* set instead of state while state is 1 or 2 */
    u8 filler2[0x10 - 0x2];
    s8 unk10;
    u8 filler11;
    s8 unk12;
    u8 filler13;
    s8 unk14;
};

/* One of the pair's two units (SceneObj.subA / subB). */
struct SubObjA
{
    u8 filler0[4];
    s16 unk4;
    u8 filler6[0xC - 0x6];
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x34 - 0x1C];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 unk54; /* 0 for the first of the pair */
    u8 filler55[0x20D - 0x55];
    u8 flags20D;
    u8 filler20E[0x210 - 0x20E];
    u8 flags210;
    u8 filler211;
    u8 flags212;
    u8 filler213;
    u8 flags214;
    u8 filler215[0x23B - 0x215];
    u8 unk23B;
    u8 filler23C[0x23E - 0x23C];
    u16 half23E;
    u16 half240;
    u8 filler242[0x260 - 0x242];
    u16 half260;
    u8 filler262[0x294 - 0x262];
    struct SubSprite *sprite;
    u8 filler298[0x351 - 0x298];
    u8 flags351;
    u8 flags352;
    u8 filler353[0x358 - 0x353];
    u8 flags358;
    u8 filler359;
    u8 flags35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct SubAnim *anim368;
    void *aux36C;
};

struct DmaSource
{
    u8 filler0[8];
    void *data;
};

struct SceneTable
{
    /* 0x00-0x28: the 11 tile blocks of gLookup13b4Ids (load_table_13b4) */
    struct DmaSource *unk0;
    u8 filler4[0x0C - 0x04];
    struct DmaSource *unk0C;
    u8 filler10[0x2C - 0x10];
    void *ids2C[12];
    void *ids5C[64];
    void *ids15C[64];
    struct EntrySlot entries25C[4];
};

struct ObjSlot
{
    u8 unk0;
    u8 filler1;
    u8 unk2;
    u8 filler3[8 - 3];
    void *ptrA;
    void *ptrB;
    u8 unk10;
    u8 unk11;
    u8 unk12[4];
    u8 unk16 : 7;
    u8 flag16 : 1;
    u8 filler17;
};

struct SceneObj
{
    u8 state;
    u8 filler1[0x1C - 0x01];
    struct SceneTable *table;
    u8 filler20[0x24 - 0x20];
    u8 *blocks;
    void *entities[32];
    void *heapBufs[8];
    u16 *idTable;
    u8 filler0CC[0xF0 - 0xCC];
    u32 dirtyMask;
    u16 unkF4;
    u16 unkF6;
    u8 keyFlags;
    u8 pending;
    u8 filler0FA;
    u8 flagsFB;
    u16 fc;
    u8 filler0FE[0x100 - 0xFE];
    u16 half100;
    u8 filler102[0x10B - 0x102];
    u8 childCount;
    u8 idCount;
    u8 filler10D[0x112 - 0x10D];
    u8 itemFlag;
    u8 itemCount;
    u8 filler114[0x12B - 0x114];
                s8 slot; // 0x12B: the object's scene slot (set_scene_slot)
      u8 state12C;
    u8 flags12D;
    u8 filler12E[0x200 - 0x12E];
    struct SubObjA *subA;
    struct SubObjA *subB;
    u8 flags208;
    u8 flags209;
    u8 flags20A;
    u8 flags20B;
    struct ObjSlot slots[2];
    u8 filler23C[0x246 - 0x23C];
    u8 mode246;
    u8 filler247[0x26B - 0x247];
    u8 flags26B;
    u8 filler26C[0x274 - 0x26C];
    s16 unk274;
    s16 unk276;
    s16 unk278;
    u16 scrollX;        // view's top-left corner on the map, pixels
    u16 scrollY;
    s16 camX;
    s16 camY;
    u8 filler282[0x286 - 0x282];
    u16 mapWidth;       // pixels
    u16 mapHeight;
    u8 unk28A;
    u8 unk28B;
    u8 unk28C;
    u8 unk28D;
    u8 unk28E;
    u8 unk28F;
    u8 filler290[0x2AC - 0x290];
    u16 saved2AC;
    u8 filler2AE[0x2B4 - 0x2AE];
    u16 half2B4;
    u8 filler2B6[0x2D8 - 0x2B6];
    u8 flags2D8;
    u8 filler2D9[0x2EC - 0x2D9];
    u16 scrollFromX;    // a scroll move (see sprites_obj_set_move_target): start,
    u16 scrollFromY;
    u8 filler2F0[0x2F2 - 0x2F0];
    u16 scrollToX;      // target,
    u16 scrollToY;
    u8 filler2F6[0x2F8 - 0x2F6];
    u16 unk2F8;
    u16 scrollTime;     // frames done,
    u16 scrollDuration; // frames in all,
    u8 scrollAngle;     // direction (256 to a turn)
    u8 filler2FF[0x304 - 0x2FF];
    void *resource;
    u8 filler308[0x314 - 0x308];
    void *child;
};

struct PendingBits
{
    u8 low2 : 2;
    u8 unk2 : 6;
};

struct KeyFlagBits
{
    u8 unk0 : 6;
    u8 bit6 : 1;
    u8 unk7 : 1;
};

struct Bit1Bits
{
    u8 unk0 : 1;
    u8 bit1 : 1;
    u8 unk2 : 6;
};

struct SceneStateBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 mode : 2;
    u8 unk4 : 4;
};

struct StateByteBits
{
    u8 low2 : 2;
    u8 field : 6;
};

struct FcByteBits
{
    u8 unk0 : 3;
    u8 mode : 4;
    u8 unk7 : 1;
};

struct FcHalfBits
{
    u16 unk0 : 7;
    u16 field : 4;
    u16 unk11 : 5;
};

/* A flag byte bit by bit (packed, so it is read and written with ldrb/strb). */
struct PairBits8
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

/* SceneObj.mode246: bits 2-4 hold the pair's mode (pair_set_mode). */
struct Mode246Bits
{
    u8 lo2 : 2;
    u8 mode : 3;
    u8 hi3 : 3;
} __attribute__((packed));

struct Hi3Bits
{
    u8 lo5 : 5;
    u8 hi3 : 3;
} __attribute__((packed));

struct Lo3Bits
{
    u8 lo3 : 3;
    u8 hi5 : 5;
} __attribute__((packed));

/* Sets the unit's animation state, or the state that follows while it is in state 1 or 2. */
#define SUB_ANIM_SET_STATE(anim, s)                       \
    if ((anim)->state == 1 || (anim)->state == 2)         \
        (anim)->nextState = (s);                          \
    else                                                  \
        (anim)->state = (s)

/* Gives the unit the pair's base speed (SceneObj.half100). */
static inline void unit_reset_speed(struct SceneObj *obj, struct SubObjA *sub)
{
    sub->half240 = obj->half100;
    sub->half23E = obj->half100;
    sub->half260 = obj->half100;
}

static inline void unit_set_speed(struct SubObjA *sub, s32 speed)
{
    sub->half240 = speed;
    sub->half23E = speed;
    sub->half260 = speed;
}

/* Puts the unit's sprite back to its normal size. */
static inline void unit_reset_scale(struct SubSprite *sprite)
{
    sprite->scale6 = 0x100;
    sprite->scale4 = 0x100;
}


struct KeyRegs
{
    u8 filler0[0x28];
    u16 raw28;
    u16 raw2A;
    u16 raw2C;
    u16 raw2E;
    u8 filler30[0x3C - 0x30];
    u16 held3C;
    u16 held3E;
    u16 held40;
    u16 held42;
    u8 filler44[0x78 - 0x44];
    u16 enable78 : 10;
};

extern void (*gUnk_03000D80[])(void);
void set_slot_value(u32 id, s32 value);
void map_obj_init_display(void *p);
void map_obj_init_display_b(void *p);
void obj_stop_line_scroll(void *p);
void sub_08117380(void *child);

struct EntryProc
{
    u8 filler0[8];
    s16 offset;
    u8 fillerA[0xC - 0xA];
    void (*fn)(void *, u32);
};

struct Entity
{
    u8 filler0[0xC];
    s32 x;
    s32 y;
    s32 yAdj1;
    s32 yAdj2;
    u8 filler1C[0x38 - 0x1C];
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x24C - 0x44];
    s32 unk24C;
    u8 filler250[0x25C - 0x250];
    s32 unk25C;
    u8 filler260[0x282 - 0x260];
    u8 width;
    u8 height;
    u8 filler284[0x338 - 0x284];
    struct EntryProc *proc;
};

struct SpriteEntry
{
    u16 posX;       // on screen, pixels
    u16 posY;
    u8 filler4[0x12 - 0x4];
    u8 flags12;
};

#define SPRITE_ENTRY_UNLINKED 0x20 // SpriteEntry.flags12: taken off the sprite list (unlink_d54)

extern u8 gFlowState;
/* Load mode of table_register: sub_0800063C (the end of the RAM decompress routine) queues the
   blocks it gets for loading later; 0 decompresses each one at once. */
extern u32 gUnk_03000C78;
void sub_0800063C(void);
extern u8 gUnk_02000080[];
extern const u8 gTagBtl[];
extern const u8 gTagEndd[];
extern const u16 gLookup13b4Ids[];
extern u8 gSys[];
extern u16 gUnk_02000008;
extern u32 gUnk_03000E00;
extern u32 gUnk_03000E04;
void sub_08115F54(void *child, u32 a1, u32 a2, u32 a3, u32 a4, u32 a5, u32 a6, u32 a7);
void poll_keys(void);
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
void obj_draw_desc_entries(void *a0, u8 *p1, u32 p2, u32 p3, u32 x5, u32 p6, ByteArg p7, ByteArg p8);
extern void *gSlotInitPtrPairs[];
extern const u16 gLookup14b8Ids[];
void serial_link_disable(void);
void set_flag_2_2(struct SceneObj *obj);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void cpu_fast_set(const void *src, void *dst, u32 control);
void free_matching_slots_1930(s32 slot);
void find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, u32 *out, s32 slot);
void obj_teardown_subs(struct SceneObj *obj, u32 mode);
void status_obj_init(void *p, u32 size, const void *tag);
void effect_start(void *p, u32 size, const void *tag, void *arg);
void slot_reset(u32 id);
void object_teardown(struct SceneObj *obj);
void text_window_close(void);
void obj_release_parts(void *parts, u32 mode);
void set_irq_callback(u32 kind, void *cb);
void scene_setup(s32 slot);
u8 *bank_data_6bit(u16 bank, u8 *out);
u32 lookup_or_alloc_13b4(u32 a, u16 id, s32 b, u32 c);
void unlink_d54(void *e);
void heap_free_b(void *p);
void sub_0811733C(void *child, u32 value);
u32 arc_tan2(s32 x, s32 y);
void create_menu_object(s32 a, u32 b);

/* Scroll the map so the focus entity stays inside the camera's dead zone (the window's edges, set per scene): the view moves only when the entity crosses an edge, and is clamped to the map. */
void camera_update(struct SceneObj *obj, s32 focus_idx)
{
    struct Entity *focus;
    s16 prev_cell_x;
    s32 prev_y;
    u16 rel_x;
    u16 rel_right;
    u8 dead_left;
    u8 dead_right;
    s32 top_y;
    s32 base_y;
    s32 low_y;
    u16 rel_y;
    u16 dead_top;
    u16 dead_bottom;
    s32 scrolled_y;

    if (focus_idx >= 0)
    {
        focus = obj->entities[focus_idx];
        prev_cell_x = obj->unk274;
        obj->unk274 = focus->x / 256;
        rel_x = obj->unk274 - obj->scrollX - focus->width / 2;
        rel_right = focus->width;
        rel_right += rel_x;
        dead_left = (obj->pending & 4) == 0 ? obj->unk28A : 0x78;
        dead_right = (obj->pending & 4) == 0 ? obj->unk28B : 0x78;
        if ((s16)rel_x < dead_left)
        {
            if (obj->unk274 < prev_cell_x)
                obj->scrollX -= prev_cell_x - obj->unk274;
        }
        else if ((s16)rel_right > dead_right)
        {
            if (obj->unk274 > prev_cell_x)
                obj->scrollX += obj->unk274 - prev_cell_x;
        }

        prev_y = obj->unk276;
        top_y = focus->unk25C >= 0 ? focus->unk24C : focus->yAdj1 + focus->yAdj2;
        base_y = focus->unk25C >= 0 ? focus->unk24C : focus->unk3C + focus->unk40;
        low_y = (focus->unk38 - base_y) / 256;
        obj->unk278 = (focus->y - top_y) / 256;
        obj->unk276 = obj->unk278 - (focus->yAdj1 + focus->yAdj2 - top_y) / 256;
        rel_y = obj->unk276 - obj->scrollY;
        if (focus->unk25C >= 0)
        {
            dead_top = obj->unk28E;
            dead_bottom = obj->unk28F;
            rel_y -= focus->height;
        }
        else
        {
            dead_top = (obj->pending & 4) == 0 ? obj->unk28C : 100;
            dead_bottom = (obj->pending & 4) == 0 ? obj->unk28D : 100;
        }
        scrolled_y = 0;
        if ((s16)rel_y < (s16)dead_top && obj->unk276 < prev_y)
        {
            obj->scrollY -= prev_y - obj->unk276;
            scrolled_y = 1;
        }
        if (!scrolled_y)
        {
            if (focus->y > focus->unk38)
            {
                rel_y = obj->unk276 - obj->scrollY;
                if ((s16)rel_y > (s16)dead_bottom)
                {
                    if (focus->yAdj2 > 0)
                        obj->scrollY += obj->unk276 - prev_y;
                    else
                        obj->scrollY += obj->unk278 - low_y;
                }
                else if (focus->unk25C >= 0 && focus->yAdj1 == focus->unk24C)
                {
                    if ((s16)(obj->unk278 - obj->scrollY) > (s16)dead_bottom)
                        obj->scrollY += obj->unk278 - low_y;
                }
            }
            else if (focus->yAdj1 + focus->yAdj2 < focus->unk3C + focus->unk40)
            {
                rel_y = obj->unk276 - obj->scrollY;
                if ((s16)rel_y > (s16)dead_bottom)
                    obj->scrollY += obj->unk276 - prev_y;
            }
        }
    }
    if ((s16)obj->scrollX < 0)
        obj->scrollX = 0;
    else if ((s16)obj->scrollX > obj->mapWidth - 240)
        obj->scrollX = obj->mapWidth - 240;
    if ((s16)obj->scrollY < 0)
        obj->scrollY = 0;
    else if ((s16)obj->scrollY > obj->mapHeight - 160)
        obj->scrollY = obj->mapHeight - 160;
}

struct AnimActor
{
    u8 filler0[0x31C];
    u32 anim;
};

struct AnimSrc
{
    u8 filler0[0x22C];
    u32 word;
};

struct AnimObj
{
    u8 filler0[0x33C];
    u8 animC;
    u8 filler33D[0x342 - 0x33D];
    s8 animA;
    u8 filler343;
    u8 animB;
    u8 filler345[0x350 - 0x345];
    u8 mode;
};

/* Sets effect vars 0x2F (index) and 0x31 (facing, or altFacing + 7 when altFacing isn't 0) for
 * the owner's object `index`, turning it to `facing` if `turn` and it allows that, then registers
 * the slot with `arg` and keeps `action`. */
void register_effect_entry(u32 owner, u32 index, u32 arg, u32 facing, u32 altFacing, u32 turn, u32 action);

/* Starts an effect entry for `obj` through register_effect_entry: the entry index is the signed
 * 7-bit field in animC, the one-hot direction in mode's low 4 bits (1, 2, 4, 8) becomes facing 4,
 * 6, 0 or 2 (obj_set_stage's 0-7), and mode's bits 4-5 (1, 2) become the alternative 2 or 1. animB
 * is passed along as the action: when animA is 3 it becomes 0x19, and when animA is -1 actions 7,
 * 9 and 10 become 0, and 12 and 14 become 11. Action 0x10 doesn't turn the entry's object. */
void apply_anim_state(struct AnimActor *actor, struct AnimObj *obj, struct AnimSrc *src)
{
    u32 facing = 0;
    u32 altFacing = 0;

    switch (((u32)obj->mode << 28) >> 28)
    {
    case 1:
        facing = 4;
        break;
    case 2:
        facing = 6;
        break;
    case 4:
        break;
    case 8:
        facing = 2;
        break;
    }

    switch (((u32)obj->mode << 26) >> 30)
    {
    case 1:
        altFacing = 2;
        break;
    case 2:
        altFacing = 1;
        break;
    }

    if (obj->animA == 3)
    {
        obj->animB = 0x19;
    }
    else
    {
        switch ((s8)(obj->animB - 7))
        {
        case 0:
        case 2:
        case 3:
            if (obj->animA == -1)
                obj->animB = 0;
            break;
        case 5:
        case 7:
            if (obj->animA == -1)
                obj->animB = 0xB;
            break;
        }
    }

    register_effect_entry(actor->anim, ((u32)(((s32)((u32)obj->animC << 25)) >> 1)) >> 24, src->word, facing, altFacing, (s8)obj->animB != 0x10, (u16)(s8)obj->animB);
}

/* Starts scrolling the view to (targetX, targetY), relative to the current scroll when relative is 1,
   clamped so the screen stays on the map. Mode 1 moves at `speed` (8.8 pixels a frame, so the
   duration is distance / speed + 1 frames); other modes take `speed` as the duration itself. */
void sprites_obj_set_move_target(struct SceneObj *obj, u32 mode, u32 relative, s32 targetX, s32 targetY, u32 speed)
{
    u16 spd = speed;

    if (relative == 1)
    {
        targetX += (s16)obj->scrollX;
        targetY += (s16)obj->scrollY;
    }
    if (targetX < 0)
    {
        targetX = 0;
    }
    else if (targetX > obj->mapWidth - SCREEN_WIDTH)
    {
        targetX = obj->mapWidth - SCREEN_WIDTH;
    }
    if (targetY < 0)
    {
        targetY = 0;
    }
    else if (targetY > obj->mapHeight - SCREEN_HEIGHT)
    {
        targetY = obj->mapHeight - SCREEN_HEIGHT;
    }
    obj->scrollFromX = obj->scrollX;
    obj->scrollFromY = obj->scrollY;
    obj->scrollToX = targetX;
    obj->scrollToY = targetY;
    if (mode == 1)
    {
        s32 dx = (s16)obj->scrollToX - (s16)obj->scrollFromX;
        s32 dy = (s16)obj->scrollToY - (s16)obj->scrollFromY;
        s32 dist = ((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy); /* square root */
        s32 frames;
        u16 *duration;

        frames = (dist << 8) / (s16)spd;
        duration = &obj->scrollDuration;
        *duration = (u16)(frames + 1);
    }
    else
    {
        obj->scrollDuration = spd;
    }
    obj->scrollTime = 0;
    obj->scrollAngle = arc_tan2((s16)(obj->scrollFromY - obj->scrollToY), (s16)(obj->scrollToX - obj->scrollFromX)) >> 8;
    ((struct PendingBits *)&obj->pending)->low2 = mode;
}

void clear_obj_state_2f8(struct SceneObj *obj);
static inline s32 move_reached(s32 end, s32 start, s32 cur)
{
    if (end >= start)
    {
        if (end <= cur)
            return 1;
        if (end > start)
            return 0;
    }
    return !(end < cur);
}

/* Advances the object's scroll one frame while either axis is pending (bits 0-1 of pending).
 * Each axis is interpolated from scrollFrom to scrollTo over scrollDuration frames and snaps
 * to its target once it passes it. arrived gets bit 0 for X and bit 1 for Y; when both have
 * arrived the scroll state is cleared. */
void sprites_obj_step_move(struct SceneObj *obj)
{
    u32 arrived;

    if (obj->pending & 3)
    {
        obj->scrollTime++;
        obj->scrollX = obj->scrollFromX + ((s16)obj->scrollToX - (s16)obj->scrollFromX) * obj->scrollTime / obj->scrollDuration;
        obj->scrollY = obj->scrollFromY + ((s16)obj->scrollToY - (s16)obj->scrollFromY) * obj->scrollTime / obj->scrollDuration;
        arrived = 0;
        if (((s16)obj->scrollToX >= (s16)obj->scrollFromX && (s16)obj->scrollToX <= (s16)obj->scrollX)
         || ((s16)obj->scrollToX <= (s16)obj->scrollFromX && (s16)obj->scrollToX >= (s16)obj->scrollX))
        {
            obj->scrollX = obj->scrollToX;
            arrived = 1;
        }
        if (((s16)obj->scrollToY >= (s16)obj->scrollFromY && (s16)obj->scrollToY <= (s16)obj->scrollY)
         || ((s16)obj->scrollToY <= (s16)obj->scrollFromY && (s16)obj->scrollToY >= (s16)obj->scrollY))
        {
            obj->scrollY = obj->scrollToY;
            arrived |= 2;
        }
        if (arrived == 3)
            clear_obj_state_2f8(obj);
    }
}

/* Sets the pad keys this object keeps: enable78 becomes the blocked keys (the ones not in keepMask).
   Without the object's keyFlags bit 5, the kept keys are added to the held state and the keys are
   polled; the held words 3E-42 then keep only the keys that were enabled and are blocked now.
   With bit 5 set, the held words are copied from the raw key state for the blocked keys. Sets bit 5. */
void apply_key_filter(struct SceneObj *obj, u16 keepMask)
{
  u16 blockMask;
  u16 oldEnableBlocked;
  struct KeyRegs *keys;
  blockMask = (~keepMask) & 0x3FF;
  keys = (struct KeyRegs *) gSys;
  oldEnableBlocked = keys->enable78 & blockMask;
  keys->enable78 = (~keepMask) & 0x3FF;
  if ((obj->keyFlags & 0x20) == 0)
  {
    keys->held3C |= keepMask;
    poll_keys();
    keys->held3E &= oldEnableBlocked;
    keys->held40 &= oldEnableBlocked;
    keys->held42 &= oldEnableBlocked;
  }
  else
  {
    keys->held3C = keys->raw28 & blockMask;
    keys->held3E = keys->raw2A & blockMask;
    keys->held40 = keys->raw2C & blockMask;
    keys->held42 = keys->raw2E & blockMask;
  }
  ((struct ByteBit5 *) (&obj->keyFlags))->bit5 = 1;
}

/* Frees the given slot if there is one (slot != -1), then finds or allocates the object slots for bank and index. */
void free_slot_and_call_1588(s32 unused, u32 bank, u32 index, s32 slot)
{
    u32 slotMask;

    if (slot != -1)
        free_matching_slots_1930(slot);
    find_or_alloc_obj_slots(bank, index, 0, 0, 0, &slotMask, slot);
}

/* Clears the object's scroll state: unk2F8, the scroll duration, and the scroll mode in the low 2 bits of pending. */
void clear_obj_state_2f8(struct SceneObj *obj)
{
    obj->unk2F8 = 0;
    obj->scrollDuration = 0;
    ((struct PendingBits *)&obj->pending)->low2 = 0;
}

/* Returns 1 when the object's scroll is still pending on an axis (bits 0-1 of pending), else 0. */
s32 obj_has_pending_bits(struct SceneObj *obj)
{
    u32 pendingAxes = obj->pending & 0x3;
    s32 result = (u8)pendingAxes;
    while (pendingAxes != 0)
    {
        result = 1;
        break;
    }
    return result;
}

/* Gives the entity's position on screen: its x and y (8.8 fixed point, rounded toward zero for negatives,
   with yAdj1 and yAdj2 taken off y) minus the camera position. */
void entity_camera_offset(struct SceneObj *obj, u32 index, s32 *screenX, s32 *screenY)
{
    struct Entity *entity = (struct Entity *)obj->entities[index];
    s32 x = entity->x;
    s32 y;

    if (x < 0)
        x += 0xFF;
    *screenX = (x >> 8) - obj->camX;
    y = entity->y - entity->yAdj1 - entity->yAdj2;
    if (y < 0)
        y += 0xFF;
    *screenY = (y >> 8) - obj->camY;
}

/* Clears bit 6 of obj->keyFlags (the scene object's keyFlags byte, at +0xF8). */
void clear_flags_f8_41(struct SceneObj *obj)
{
    ((struct KeyFlagBits *)&obj->keyFlags)->bit6 = 0;
}

/* Sets bit 6 (0x40) of the scene object's keyFlags (KeyFlagBits.bit6). */
void set_flag_f8_40(struct SceneObj *obj)
{
    s32 v = obj->keyFlags;
    v |= 0x40;
    obj->keyFlags = v;
}

/* Starts the ending: turns the serial link off, tears down the scene object that is running (if any),
 * and makes the end-screen status object (tag gTagEndd, 0x4AC bytes) that takes over. */
void scene_end_begin(struct SceneObj *scene)
{
    void *endObj;

    serial_link_disable();
    if (scene != 0)
        obj_teardown_subs(scene, 3);
    endObj = heap_alloc2(0x4AC, 0, gTagEndd, 0);
    status_obj_init(endObj, 8, gTagEndd);
}

/* Sets bit 5 (0x20) of the scene object's flags12D byte. Other bits of the byte are left as they are. */
void set_scene_flag_20(struct SceneObj *obj)
{
    s32 flags = obj->flags12D;
    flags |= 0x20;
    obj->flags12D = flags;
}

/* Marks the scene as loaded: sets bit 4 (0x10) of its flags12D byte. */
void set_scene_loaded(struct SceneObj *obj)
{
    s32 v = obj->flags12D;
    v |= 0x10;
    obj->flags12D = v;
}

/* Starts a battle block: saves the scene's pending value (half2B4) into saved2AC and clears half2B4, sets
 * up the scene's 2-2 flag, switches the scene to state 2 and the flow to battle (gFlowState 1), makes sure
 * block loads are queued, and starts the battle tag's effect with the saved value. */
void start_battle_block(struct SceneObj *obj)
{
    obj->saved2AC = obj->half2B4;
    obj->half2B4 = 0xFFFF;
    set_flag_2_2(obj);
    obj->state = 2;
    gFlowState = 1;
    if (gUnk_03000C78 == 0)
        gUnk_03000C78 = (u32)sub_0800063C;
    {
        void *effect = heap_alloc2(0x1C, 0, gTagBtl, 0);
        effect_start(effect, 8, gTagBtl, &obj->saved2AC);
    }
}

/* Unloads the scene in obj: disables the serial link, resets slot 0, tears down the object and its
 * text window, releases its resource parts, clears the IRQ callback, and switches the decompression
 * unpack mode (gUnk_03000C78) back to queuing jobs. The object is left in state 1; scene_setup is
 * given its old slot, then the slot is cleared to -1. */
void unload_scene(struct SceneObj *obj)
{
    serial_link_disable();
    slot_reset(0);
    object_teardown(obj);
    text_window_close();
    if (obj->resource != 0)
    {
        obj_release_parts(obj->resource, 3);
        obj->resource = 0;
    }
    set_irq_callback(2, 0);
    obj->state = 1;
    if (gUnk_03000C78 == 0)
        gUnk_03000C78 = (u32)sub_0800063C;
    scene_setup(obj->slot);
    obj->slot = -1;
}

/* Stores the scene slot (-1 when none) in the object's slot byte (0x12B). */
void set_scene_slot(struct SceneObj *obj, s32 slot)
{
    obj->slot = slot;
}

/* Stores a scene state in the object's flags12D byte: sets its bit0 (active), writes the flag to
   bit1 and the mode to its 2-bit field. */
void set_scene_state(struct SceneObj *obj, u32 flag, u32 mode)
{
    struct SceneStateBits *bits = (struct SceneStateBits *)&obj->flags12D;

    bits->bit0 = 1;
    bits->bit1 = flag;
    bits->mode = mode;
}

/* Sets bit 1 (0x2) of the object's state12C byte, the flag script command 156 raises. The menu id in the top six bits is kept. */
void set_obj_flags_12c_bit1(struct SceneObj *obj)
{
    s32 state = obj->state12C;
    state |= 2;
    obj->state12C = state;
}

/* Sets bit 0 of the object's state12C flags, leaving the other bits as they are. */
void set_obj_flags_12c_bit0(struct SceneObj *obj)
{
    s32 flags = obj->state12C;
    flags |= 1;
    obj->state12C = flags;
}

/* Enters scene mode 2: sets the scene's 2-2 flag, switches the scene to state 2 and the flow to
 * gFlowState 2, makes sure block loads are queued (gUnk_03000C78 = sub_0800063C), opens the menu
 * object for state12C >> 2, and stores 0xF8 in the top bits of state12C (its low two bits kept). */
void enter_scene_mode2(struct SceneObj *obj)
{
    set_flag_2_2(obj);
    obj->state = 2;
    gFlowState = 2;
    if (gUnk_03000C78 == 0)
        gUnk_03000C78 = (u32)sub_0800063C;
    create_menu_object((s8)obj->state12C >> 2, 0);
    obj->state12C = (obj->state12C & 3) | 0xF8;
}

/* Sets the menu id (the top six bits of state12C, read back as state12C >> 2 by create_menu_object); the two low flag bits are kept. */
void set_obj_12c_field(struct SceneObj *obj, u32 menuId)
{
    ((struct StateByteBits *)&obj->state12C)->field = menuId;
}

/* Copies each palette block whose bit is set in obj->dirtyMask (bit n is block n, 0x20 bytes each)
   into the palette shadow, shifting the mask down as it goes. */
void flush_dirty_blocks(struct SceneObj *obj)
{
    if (obj->dirtyMask != 0)
    {
        u8 *block = obj->blocks;
        u8 *shadow = gUnk_02000080;

        do
        {
            if (obj->dirtyMask & 1)
                cpu_fast_set(block, shadow, 8);
            block += 0x20;
            shadow += 0x20;
            obj->dirtyMask >>= 1;
        } while (obj->dirtyMask != 0);
    }
}

/* Copies each 32-byte block whose bit is set in the 32-bit mask (maskLo | maskHi << 16) from the palette shadow
 * (gUnk_02000080) into obj->blocks, and marks that block dirty in obj->dirtyMask. */
void load_dirty_blocks(struct SceneObj *obj, u32 maskHi, u16 maskLo)
{
    u32 mask = maskLo;
    u8 *shadow;
    u8 *blocks;
    u32 bit;

    mask |= maskHi << 16;
    shadow = gUnk_02000080;
    blocks = obj->blocks;
    bit = 1;

    while (mask != 0)
    {
        if (mask & 1)
        {
            cpu_fast_set(shadow, blocks, 8);
            obj->dirtyMask |= bit;
        }
        shadow += 0x20;
        blocks += 0x20;
        bit <<= 1;
        mask >>= 1;
    }
}

/* Set the object's fc mode from its current one: in mode 1 it goes to value + 1, in mode 2 to
   2 - value, and the child display is faded with the same value first. */
void set_obj_fc_state(struct SceneObj *obj, s32 value)
{
    struct FcByteBits *fcBits = (struct FcByteBits *)&obj->fc;

    switch ((u32)(*(u8 *)fcBits << 25) >> 28)
    {
    case 1:
        sub_0811733C(obj->child, value);
        fcBits->mode = value + 1;
        break;
    case 2:
        sub_0811733C(obj->child, value);
        fcBits->mode = 2 - value;
        break;
    }
}

void call_0d80_handlers(void);
/* Runs the child's sub_08117380 step for an object whose fc mode (bits 3-6 of fc's low byte, see
   set_obj_fc_state) is 1 or 2. Other modes do nothing. */
void call_7380_for_state(struct SceneObj *obj)
{
    s32 mode = ((u32)(*(u8 *)&obj->fc) << 25) >> 28;

    switch (mode)
    {
    case 1:
    case 2:
        sub_08117380(obj->child);
        break;
    }
}

/*
 * Syncs the object's dirty blocks and draws its child. The two halves of p5 and p6 go into the palette-control word in
 * gSys (+0x884) and into unkF4 / unkF6. load != 0 loads the dirty blocks, otherwise they are flushed when any is
 * marked. The child gets the pair gUnk_03000E00 / E04 when p5 is odd.
 */
void sync_and_draw_obj(struct SceneObj *obj, u32 loadBlocks, u32 p2, u16 p3, u16 p5, u16 p6)
{
    u8 *palReg;

    palReg = gSys;
    palReg += 0x884;
    *(u32 *)palReg |= (p6 << 16) | p5;
    if (loadBlocks == 0)
    {
        if (obj->dirtyMask != 0)
            flush_dirty_blocks(obj);
    }
    else
    {
        load_dirty_blocks(obj, p6, p5);
    }
    obj->unkF4 = p5;
    obj->unkF6 = p6;
    sub_08115F54(obj->child, (u8)loadBlocks, (u16)p3, (u16)p2, p5, p6,
        (p5 & 1) ? gUnk_03000E00 : 0, (p5 & 1) ? gUnk_03000E04 : 0);
}

struct BdObj
{
    u8 filler0[6];
    s16 unk6;
};

/* Clears bit 6 of the system flags byte (gSys + 0x888). For an object in state 6 it also blanks the
 * 32-byte tile at VRAM 0x0600C000 and sets the BG0CNT shadow to 0x1508. */
void clear_bd4_bit6(struct BdObj *obj)
{
    u8 *flags = gSys;

    flags += 0x888;
    ((struct KeyFlagBits *)flags)->bit6 = 0;
    if (obj->unk6 == 6)
    {
        MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x0600C000, 0x20);
        gUnk_02000008 = 0x1508;
    }
}

/* Destroys an object's children: each entity in entities[] gets its proc called with code 3, then the
 * object's eight heap buffers are freed. */
void destroy_obj_children(struct SceneObj *obj)
{
    s32 i;

    for (i = 0; i < obj->childCount; i++)
    {
        struct Entity *e = (struct Entity *)obj->entities[i];

        if (e != 0)
        {
            struct EntryProc *p = e->proc;

            p->fn((u8 *)e + p->offset, 3);
        }
    }
    heap_free_b(obj->heapBufs[0]);
    heap_free_b(obj->heapBufs[1]);
    heap_free_b(obj->heapBufs[2]);
    heap_free_b(obj->heapBufs[3]);
    heap_free_b(obj->heapBufs[4]);
    heap_free_b(obj->heapBufs[5]);
    heap_free_b(obj->heapBufs[6]);
    heap_free_b(obj->heapBufs[7]);
}

void obj_update_child(void *obj);

/* Updates the item children of a scene object: when itemFlag is set, each of the itemCount objects
 * stored from entities[2] on gets obj_update_child. */
void process_obj_item_list(struct SceneObj *obj)
{
    void **child;
    s32 i;

    if (obj->itemFlag != 0)
    {
        child = &obj->entities[2];
        for (i = 0; i < obj->itemCount; i++)
            obj_update_child(*child++);
    }
}

u32 lookup_or_alloc_14b8(u32 a, u16 id, s32 b, u32 c);

/* Resolves each id in obj->idTable to its tile block (found or decompressed by lookup_or_alloc_14b8)
 * and stores the block pointers in obj->table->ids15C. The counterpart of load_id_table_13b4, which
 * fills ids5C for the other table. */
void resolve_ids_14b8(struct SceneObj *obj)
{
    u16 *p;
    s32 i;

    p = obj->idTable;
    for (i = 0; i < obj->idCount; i++, p++)
        obj->table->ids15C[i] = (void *)lookup_or_alloc_14b8(0, *p, -1, 1);
}

/* Loads the id table of the given bank into obj: reads the bank's id list, then finds or decompresses
 * the tile block of each id into obj->table->ids5C. The decompression queue is off while the blocks
 * are looked up, so they are unpacked at once, and it is switched back on afterwards. */
void load_id_table_13b4(struct SceneObj *obj, u16 bank)
{
    u16 *idPtr;
    s32 i;

    obj->idTable = (u16 *)bank_data_6bit(bank, &obj->idCount);
    gUnk_03000C78 = 0;
    idPtr = obj->idTable;
    for (i = 0; i < obj->idCount; i++, idPtr++)
        obj->table->ids5C[i] = (void *)lookup_or_alloc_13b4(0, *idPtr, -1, 1);
    gUnk_03000C78 = (u32)sub_0800063C;
}

void dma_copy_or_queue(const void *src, void *dst, u32 size, u32 a, u32 b);

/* Queues the DMA of the scene's two OBJ tile blocks (table->unk0 and table->unk0C, set by
   load_table_13b4) into OBJ VRAM at 0x06010400 and 0x060108C0. */
void queue_tile_dmas(struct SceneObj *obj)
{
    dma_copy_or_queue(obj->table->unk0->data, (void *)0x06010400, 0x4C0, 0x20, 0);
    dma_copy_or_queue(obj->table->unk0C->data, (void *)0x060108C0, 0x500, 0x20, 0);
}

/* Finds or decodes the records of the 11 ids in gLookup14b8Ids (bank 0, reused when already
 * loaded) with lookup_or_alloc_14b8 and keeps them in obj->table->ids2C. */
void load_table_14b8(struct SceneObj *obj)
{
    const u16 *id = gLookup14b8Ids;
    s32 i;

    for (i = 0; i < 11; id++, i++)
        obj->table->ids2C[i] = (void *)lookup_or_alloc_14b8(0, *id, -1, 1);
}

/* Finds or makes the tile blocks of the 11 ids in gLookup13b4Ids (bank 0, reused when already
 * there) and keeps them as the first 11 pointers of obj->table. table_register decompresses them
 * at once meanwhile (gUnk_03000C78 = 0), then goes back to queuing loads. */
void load_table_13b4(struct SceneObj *obj)
{
    const u16 *id;
    s32 i;
    u8 *table;

    gUnk_03000C78 = 0;
    id = gLookup13b4Ids;
    for (i = 0; i < 11; id++, i++)
    {
        void *block = (void *)lookup_or_alloc_13b4(0, *id, -1, 1);

        table = (u8 *)obj->table;
        *(void **)(table + (i << 2)) = block;
    }
    gUnk_03000C78 = (u32)sub_0800063C;
}

/* Moves the scene's four entry sprites that are still on the sprite list to their map positions
   seen from the camera (camX, camY). */
void update_entry_sprites(struct SceneObj *obj)
{
    struct SceneTable *table = obj->table;
    struct EntrySlot *entry = table->entries25C;
    s32 i;

    for (i = 0; i < 4; i++, entry++)
    {
        if ((entry->sprite->flags12 & SPRITE_ENTRY_UNLINKED) == 0)
        {
            entry->sprite->posX = entry->x - *(u16 *)&obj->camX;
            entry->sprite->posY = entry->y - *(u16 *)&obj->camY;
        }
    }
}

/* Takes the object's four table sprites off the sprite list, skipping any that already are off it. */
void unlink_entry_sprites(struct SceneObj *obj)
{
    struct SceneTable *table = obj->table;
    struct SpriteEntry *sprite;

    sprite = table->entries25C[0].sprite;
    if ((sprite->flags12 & SPRITE_ENTRY_UNLINKED) == 0)
        unlink_d54(sprite);
    sprite = table->entries25C[1].sprite;
    if ((sprite->flags12 & SPRITE_ENTRY_UNLINKED) == 0)
        unlink_d54(sprite);
    sprite = table->entries25C[2].sprite;
    if ((sprite->flags12 & SPRITE_ENTRY_UNLINKED) == 0)
        unlink_d54(sprite);
    sprite = table->entries25C[3].sprite;
    if ((sprite->flags12 & SPRITE_ENTRY_UNLINKED) == 0)
        unlink_d54(sprite);
}

struct DrawDesc
{
    u8 filler0[0xC];
    u8 *p0C;
    u32 p10;
    u32 p14;
    u32 p18;
};

/* Draws descriptor desc through obj_draw_desc_entries. Words 3-6 of desc give the entry's data and position;
   word 6's pointer is moved by (offset << 8) + 0xF00 before the call. */
void draw_desc_with_offset(void *obj, u32 *desc, u32 count, ByteArg flag, s32 offset, ByteArg flagB)
{
    obj_draw_desc_entries(obj, (u8 *)desc[3], desc[4], desc[5], (u32)((u8 *)desc[6] + ((offset << 8) + 0xF00)), count, flag, flagB);
}

/* Ends the object's fc mode (its 4-bit field): if the mode is 0 (idle) the resource stops its
   line scroll, then the mode is set to 0xF. */
void finish_obj_fc(struct SceneObj *obj)
{
    if (((obj->fc << 21) >> 28) == 0)
        obj_stop_line_scroll(obj->resource);
    ((struct FcHalfBits *)&obj->fc)->field = 0xF;
}

/* If the object's fc mode (its 4-bit field) is 0 (idle), re-initialises its display resource (map_obj_init_display_b). */
void release_obj_resource_if_idle(struct SceneObj *obj)
{
    if (((obj->fc << 21) >> 28) == 0)
        map_obj_init_display_b(obj->resource);
}

/* When flag is 0, re-initialises the object's display resource (map_obj_init_display) and clears the
   4-bit field of fc, the sprite's display mode. */
void reset_obj_fc(struct SceneObj *obj, s32 flag)
{
    if (flag == 0)
    {
        map_obj_init_display(obj->resource);
        ((struct FcHalfBits *)&obj->fc)->field = 0;
    }
}

/* Takes sub A back: clears bit 1 of flags208 and sets sub A's busy bit (flags351 bit 6). */
void clear_208_bit1_set_351_bit6(struct SceneObj *obj)
{
    ((struct Bit1Bits *)&obj->flags208)->bit1 = 0;
    ((struct KeyFlagBits *)&obj->subA->flags351)->bit6 = 1;
}

/* Releases sub A of the pair: sets bit 1 of flags208, copies the pair's base speed (half100) into sub A's
 * half23E, and clears sub A's busy bit (flags351 bit 6). clear_208_bit1_set_351_bit6 is the opposite. */
void set_208_bit1_copy_100(struct SceneObj *obj)
{
    ((struct Bit1Bits *)&obj->flags208)->bit1 = 1;
    obj->subA->half23E = obj->half100;
    ((struct KeyFlagBits *)&obj->subA->flags351)->bit6 = 0;
}

/* Plays sound 0x50 (set_slot_value with -1 queues it). */
void reset_slot_50(void)
{
    set_slot_value(0x50, -1);
}

/* Stores handler in frame-handler slot `slot` of gUnk_03000D80 (run each frame by call_0d80_handlers),
 * with interrupts off. Nothing is written when the slot already holds that handler. */
void set_0d80_slot(void (*handler)(void), u32 slot)
{
    if (gUnk_03000D80[slot] != handler)
    {
        REG_IME = 0;
        gUnk_03000D80[slot] = handler;
        REG_IME = 1;
    }
}

/* Clears the two per-frame handler slots in gUnk_03000D80, then points IRQ slot 2 at
 * call_0d80_handlers so the slots run on each frame. */
void reset_0d80_table(void)
{
    void (*frameHandler)(void) = call_0d80_handlers;
    void (**slots)(void) = gUnk_03000D80;
    s32 i;

    for (i = 0; i < 2; i++)
        slots[i] = 0;
    set_irq_callback(2, frameHandler);
}

/* Per-frame IRQ callback: runs each frame-handler slot of gUnk_03000D80 (0, then 1) that is set. */
void call_0d80_handlers(void)
{
    if (gUnk_03000D80[0] != 0)
        gUnk_03000D80[0]();
    if (gUnk_03000D80[1] != 0)
        gUnk_03000D80[1]();
}

/* Clears the scene's object slot table, then sets up its two slots: each takes its pointer pair from
 * gSlotInitPtrPairs and has its 4 unk12 bytes set to 0xFF. */
void init_obj_slots(struct SceneObj *obj)
{
    s32 slot;

    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, obj->slots, sizeof(obj->slots));
    for (slot = 0; slot < 2; slot++)
    {
        obj->slots[slot].unk0 = 0;
        obj->slots[slot].ptrA = gSlotInitPtrPairs[slot * 2];
        obj->slots[slot].ptrB = gSlotInitPtrPairs[slot * 2 + 1];
        obj->slots[slot].unk10 = 0;
        obj->slots[slot].unk11 = 0;
        obj->slots[slot].unk12[0] |= 0xFF;
        obj->slots[slot].unk12[1] |= 0xFF;
        obj->slots[slot].unk12[2] |= 0xFF;
        obj->slots[slot].unk12[3] |= 0xFF;
        obj->slots[slot].unk2 = 0;
        obj->slots[slot].unk16 = 0;
    }
}

void reset_pair_slots(struct SceneObj *obj);
u8 overlaps_entry_lists(struct SceneObj *obj, struct SubObjA *sub);
void obj_update_stage3_id(struct SubObjA *sub);
void obj_set_id(struct SubObjA *sub, u32 id);
void follow_anchor(struct SceneObj *obj, u32 mode);
void advance_anim_frame(struct SceneObj *obj, struct SubObjA *sub, u32 a, u32 b);
void pair_turn_and_sample(struct SceneObj *obj, u32 mode);
NONMATCH("asm/code_080286C0/pair_set_mode.s", void pair_set_mode(struct SceneObj *obj, u32 mode, u32 flag))
{
    struct SubObjA *unit0;
    struct SubObjA *unit1;
    s32 speed;
    u32 slots;

    ((struct Mode246Bits *)&obj->mode246)->mode = mode;
    ((struct PairBits8 *)&obj->flags208)->b0 = ((struct PairBits8 *)&obj->flags208)->b4 ^ 1;
    ((struct PairBits8 *)&obj->flags20B)->b7 = 0;
    ((struct PairBits8 *)&obj->flags209)->b5 = 0;
    ((struct PairBits8 *)&obj->subA->flags352)->b6 = 0;
    if (obj->subA->unk54 == 0)
    {
        unit0 = obj->subA;
        unit1 = obj->subB;
    }
    else
    {
        unit1 = obj->subA;
        unit0 = obj->subB;
    }
    ((struct Hi3Bits *)&obj->flags26B)->hi3 = 0;
    reset_pair_slots(obj);
    switch (mode)
    {
    case 0:
        if (flag != 0 && overlaps_entry_lists(obj, obj->subB))
        {
            obj->subB->unkC = obj->subA->unkC;
            obj->subB->unk10 = obj->subA->unk10;
            obj->subB->unk14 = obj->subA->unk14;
            obj->subB->unk18 = obj->subA->unk18;
            obj->subB->unk34 = obj->subA->unk34;
            obj->subB->unk38 = obj->subA->unk38;
            obj->subB->unk3C = obj->subA->unk3C;
            obj->subB->unk40 = obj->subA->unk40;
        }
        SUB_ANIM_SET_STATE(obj->subA->anim368, 0);
        unit_reset_speed(obj, obj->subA);
        ((struct PairBits8 *)&obj->subA->flags358)->b3 = 0;
        ((struct PairBits8 *)&obj->subA->flags351)->b6 = 0;
        ((struct PairBits8 *)&obj->subA->flags210)->b1 = 1;
        ((struct PairBits8 *)&obj->subA->flags210)->b2 = 1;
        ((struct PairBits8 *)&obj->subA->flags20D)->b5 = 0;
        ((struct PairBits8 *)&obj->subA->flags20D)->b6 = 1;
        obj_set_id(obj->subA, obj->subA->unk54 == 0 ? 0x1001 : 0x1002);
        unit_reset_scale(obj->subA->sprite);
        ((struct PairBits8 *)&obj->subA->flags212)->b6 = 0;
        obj->subA->unk23B = 0;
        ((struct PairBits8 *)&obj->subA->flags35B)->b3 = 0;
        ((struct PairBits8 *)&obj->subA->flags35B)->b4 = 0;
        ((struct PairBits8 *)&obj->subA->flags35B)->b5 = 0;
        ((struct PairBits8 *)&obj->subA->flags35B)->b6 = 0;
        ((struct PairBits8 *)&obj->subA->flags351)->b7 = 0;
        ((struct PairBits8 *)&obj->subB->flags35A)->b0 = 0;
        ((struct PairBits8 *)&obj->subB->flags35A)->b1 = 0;
        if (obj->subA->anim368->unk12 != -1)
        {
            obj->subA->anim368->unk10 = obj->subA->anim368->unk12;
            obj->subA->anim368->unk12 = -1;
        }
        ((struct PairBits8 *)&obj->flags208)->b0 = 1;
        ((struct PairBits8 *)&obj->flags20B)->b4 = 0;
        SUB_ANIM_SET_STATE(obj->subB->anim368, 0);
        ((struct PairBits8 *)&obj->subB->flags358)->b3 = 0;
        ((struct PairBits8 *)&obj->subB->flags351)->b6 = 0;
        ((struct PairBits8 *)&obj->subB->flags20D)->b5 = 0;
        ((struct PairBits8 *)&obj->subB->flags20D)->b6 = 1;
        obj_set_id(obj->subB, obj->subB->unk54 == 0 ? 0x1001 : 0x1002);
        unit_reset_scale(obj->subB->sprite);
        ((struct PairBits8 *)&obj->subB->flags212)->b6 = 0;
        obj->subB->unk23B = 0;
        ((struct PairBits8 *)&obj->subB->flags35A)->b1 = 0;
        if (obj->flags208 & 0x10)
        {
            if (obj->subB->anim368->unk12 != -1)
            {
                obj->subB->anim368->unk10 = obj->subB->anim368->unk12;
                obj->subB->anim368->unk12 = -1;
            }
        }
        else
        {
            if (obj->subB->anim368->unk12 != -1)
            {
                obj->subB->anim368->unk14 = obj->subB->anim368->unk12;
                obj->subB->anim368->unk12 = -1;
            }
        }
        ((struct PairBits8 *)&obj->subB->flags35B)->b3 = 0;
        ((struct PairBits8 *)&obj->subB->flags35B)->b4 = 0;
        ((struct PairBits8 *)&obj->subB->flags35B)->b5 = 0;
        ((struct PairBits8 *)&obj->subB->flags35B)->b6 = 0;
        ((struct PairBits8 *)&obj->subB->flags351)->b7 = 0;
        if (obj->flags208 & 0x10)
            unit_reset_speed(obj, obj->subB);
        break;
    case 1:
        if (unit0->flags35A & 4)
            obj_update_stage3_id(unit0);
        find_or_alloc_obj_slots(0, 0x1004, 0, 0, 0, &slots, 0xC);
        SUB_ANIM_SET_STATE(unit0->anim368, 5);
        speed = 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2;
        unit0->half240 = speed;
        unit0->half23E = speed;
        unit0->half260 = speed;
        ((struct PairBits8 *)&unit0->flags35B)->b3 = 0;
        ((struct PairBits8 *)&unit0->flags35B)->b5 = 1;
        obj_set_id(unit0, 0x102E);
        if (((struct Hi3Bits *)&obj->flags26B)->hi3 == 0)
            ((struct Hi3Bits *)&obj->flags26B)->hi3 = 3;
        if (!(obj->flags208 & 0x10) && (obj->flags2D8 & 0x1F) == 0x1F)
            follow_anchor(obj, 0);
        if (unit0->anim368->unk12 == -1)
            unit0->anim368->unk12 = unit0->anim368->unk10;
        unit0->anim368->unk10 = 0;
        SUB_ANIM_SET_STATE(unit1->anim368, 5);
        ((struct PairBits8 *)&unit1->flags35B)->b4 = 0;
        ((struct PairBits8 *)&unit1->flags35B)->b6 = 0;
        ((struct PairBits8 *)&unit1->flags351)->b7 = 0;
        if (obj->flags208 & 0x10)
        {
            speed = 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2;
            unit1->half240 = speed;
            unit1->half23E = speed;
            unit1->half260 = speed;
        }
        break;
    case 2:
        if (unit0->flags35A & 4)
            obj_update_stage3_id(unit0);
        SUB_ANIM_SET_STATE(unit0->anim368, 0xB);
        speed = 0x200 >> ((struct PairBits8 *)&obj->flagsFB)->b2;
        unit0->half240 = speed;
        unit0->half23E = speed;
        unit0->half260 = speed;
        ((struct PairBits8 *)&unit0->flags35B)->b3 = 1;
        ((struct PairBits8 *)&unit0->flags35B)->b5 = 0;
        obj_set_id(unit0, 0x1028);
        SUB_ANIM_SET_STATE(unit1->anim368, 0xB);
        ((struct PairBits8 *)&unit1->flags35B)->b4 = 0;
        ((struct PairBits8 *)&unit1->flags35B)->b6 = 0;
        ((struct PairBits8 *)&unit1->flags351)->b7 = 0;
        if (obj->flags208 & 0x10)
        {
            speed = 0x200 >> ((struct PairBits8 *)&obj->flagsFB)->b2;
            unit1->half240 = speed;
            unit1->half23E = speed;
            unit1->half260 = speed;
        }
        break;
    case 3:
        if (unit1->flags35A & 4)
            obj_update_stage3_id(unit1);
        SUB_ANIM_SET_STATE(unit1->anim368, 6);
        speed = 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2;
        unit1->half240 = speed;
        unit1->half23E = speed;
        unit1->half260 = speed;
        obj_set_id(unit1, 0x1043);
        ((struct PairBits8 *)&unit1->flags35B)->b4 = 1;
        ((struct PairBits8 *)&unit1->flags35B)->b6 = 0;
        ((struct PairBits8 *)&unit1->flags20D)->b5 = 1;
        ((struct PairBits8 *)&unit1->flags210)->b1 = 0;
        ((struct PairBits8 *)&unit1->flags210)->b2 = 0;
        ((struct PairBits8 *)&unit1->flags352)->b6 = 1;
        ((struct PairBits8 *)&unit1->flags351)->b7 = 0;
        if ((obj->flags208 & 0x10) || (unit1->flags352 & 0x80))
        {
            if (unit1->anim368->unk12 == -1)
                unit1->anim368->unk12 = unit1->anim368->unk10;
        }
        else
        {
            if (unit1->anim368->unk14 != -1)
                unit1->anim368->unk12 = unit1->anim368->unk14;
            unit1->anim368->unk14 = unit1->anim368->unk10;
        }
        unit1->anim368->unk10 = 0;
        SUB_ANIM_SET_STATE(unit0->anim368, 6);
        ((struct PairBits8 *)&unit0->flags35B)->b3 = 0;
        ((struct PairBits8 *)&unit0->flags35B)->b5 = 0;
        if (obj->flags208 & 0x10)
        {
            speed = 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2;
            unit0->half240 = speed;
            unit0->half23E = speed;
            unit0->half260 = speed;
        }
        break;
    case 4:
        if (unit1->flags35A & 4)
            obj_update_stage3_id(unit1);
        SUB_ANIM_SET_STATE(unit1->anim368, 9);
        speed = 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2;
        unit1->half240 = speed;
        unit1->half23E = speed;
        unit1->half260 = speed;
        ((struct PairBits8 *)&unit1->flags35B)->b4 = 0;
        ((struct PairBits8 *)&unit1->flags35B)->b6 = 1;
        ((struct PairBits8 *)&unit1->flags351)->b7 = 1;
        obj_set_id(unit1, 0x1046);
        if ((obj->flags208 & 0x10) || (unit1->flags352 & 0x80))
        {
            if (unit1->anim368->unk12 == -1)
                unit1->anim368->unk12 = unit1->anim368->unk10;
        }
        else
        {
            if (unit1->anim368->unk14 != -1)
                unit1->anim368->unk12 = unit1->anim368->unk14;
            unit1->anim368->unk14 = unit1->anim368->unk10;
        }
        unit1->anim368->unk10 = 0;
        SUB_ANIM_SET_STATE(unit0->anim368, 9);
        ((struct PairBits8 *)&unit0->flags35B)->b3 = 0;
        ((struct PairBits8 *)&unit0->flags35B)->b5 = 0;
        if (obj->flags208 & 0x10)
        {
            speed = 0x100 >> ((struct PairBits8 *)&obj->flagsFB)->b2;
            unit0->half240 = speed;
            unit0->half23E = speed;
            unit0->half260 = speed;
        }
        break;
    }
    ((struct PairBits8 *)&obj->flags20A)->b3 = 0;
    obj->subA->unk4 = 0;
    ((struct Lo3Bits *)&obj->subA->flags214)->lo3 = 3;
    if ((obj->flags208 & 0x10) || obj->subB->unk4 > 12)
    {
        obj->subB->unk4 = 0;
        ((struct Lo3Bits *)&obj->subB->flags214)->lo3 = 3;
    }
    unlink_d54(obj->subA->aux36C);
    unlink_d54(obj->subB->aux36C);
    advance_anim_frame(obj, obj->subA, 0, 0);
    advance_anim_frame(obj, obj->subB, ((struct PairBits8 *)&obj->flags208)->b4, 0);
    pair_turn_and_sample(obj, 0);
}
END_NONMATCH
