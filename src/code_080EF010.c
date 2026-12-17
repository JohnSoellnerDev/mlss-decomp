#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/lo3_bits.h"
#include "struct/flags8.h"
#include "struct/sub_obj.h"
#include "struct/record.h"
#include "struct/entity.h"
#include "struct/bits1.h"
#include "struct/mid3_bits.h"
#include "struct/flags20_c.h"
#include "struct/mid4_bits.h"
#include "struct/bits24.h"
#include "struct/method_entry.h"
#include "struct/owner_obj.h"
#include "effect/effect_state.h"
#include "field/obj_entry_update.h"
#include "field/obj_state.h"
#include "gfx/sprite_parts.h"
#include "script/entity_cmds.h"
#include "text/text_window.h"
#include "field/obj_move.h"
#include "scene/scene_modes.h"

/* View of the halfword parameter groups at Entity+0x100; fields are named by their Entity offset. */
struct EntityParams
{
    u16 unk100[4]; /* 8.8 fixed point */
    u16 unk108[4]; /* 12.4 fixed point */
    u16 unk110[4];
    u16 unk118[4];
    u16 unk120[4];
    u16 unk128[4];
    u8 filler130[0x136 - 0x130];
    u16 unk136[4];
    u16 unk13E[4];
};

/* Script arguments for a fixed-point group: either a whole number, or PARAM_FRACTION | n for n/16. */
#define PARAM_FRACTION 0x40
#define PARAM_FRACTION_MASK 0xF

struct MotionBody
{
    u32 flags;
    s32 x;
    s32 y;
    u32 z;
};

typedef void (*ObjMethod)(void *self, u32 arg);

/* Record.unkA0 flags */
#define REC_MOVE_RUNNING   0x02 /* a move started by a script command is running (set_flag_a0_2) */
#define REC_MOTION_RUNNING 0x40 /* a motion is running (obj_stop_motion ends it) */
#define REC_MODE_SET       0x400 /* unk140 holds a mode from gEntityModeDataTable (set_entity_mode) */
#define REC_ANIM_WAIT      0x20  /* the script waits for the animation to end (flags_vars_set_obj_state) */
#define REC_ANIM_THEN_IDLE 0x200 /* when that animation ends, the entity goes back to state 0 (update_obj_sub_state) */

/* Arguments of set_obj_via_ptr's script command (ListObjArgs without the slot). */
struct ObjStateArgs
{
    u8 methodArg;  /* passed to the entity's virtual method at vtable + 0x90 */
    u8 filler1[3];
    u32 cell;      /* frame index for obj_set_cell_coord */
    u8 flip;       /* XORed into the sprite's flip bit */
    u8 filler9[3];
    u32 wait;      /* nonzero: play the animation once and wait for it to end */
};

#define ENTITY_MODE_COUNT 0x34 /* entries of gEntityModeDataTable */

/* ObjList.unk208 bit 2: which of the two heroes (list entries 0 and 1) leads. */
#define LIST_LEAD_HERO(list) (((u32)(list)->unk208 << 29) >> 31)

/* A scripted camera or entity move. flags: bit 0 = x and y are whole pixels (shifted to 1/16 here);
 * bits 1-2 = move type (1 = z is a 1/16 fraction or a whole number of 1/256 units, see start_track_move). */
struct Track
{
    s32 flags;
    u32 mode;      /* which entity list index the camera follows (entity_camera_offset) */
    s32 x;         /* offset from the camera's position, 24.8 fixed point */
    s32 y;
    u32 z;         /* speed or z value, packed as described above */
};

extern void *const gEntityModeDataTable[];

struct ObjList
{
    u8 filler0[0x28 - 0x0];
    struct Entity *entries[120];
    u8 unk208;
    u8 filler209[0x25C - 0x209];
    u32 unk25C;
    u8 filler260[0x304 - 0x260];
    void *table304;
};

struct SubFlags
{
    u8 bit0 : 1;
    u8 mid : 2;
    u8 rest : 5;
};

/* Bitfield view of the Entity flag bytes at +0x130 and +0x137 (set_entity_field). */
struct EntityBits130
{
    u8 filler0[0x130];
    u8 lo2_130 : 2;
    u8 bit2_130 : 1;
    u8 rest_130 : 5;
    u8 filler131[0x137 - 0x131];
    u8 lo3_137 : 3;
    u8 rest_137 : 5;
};

struct Mid5Half
{
    u16 lo5 : 5;
    u16 mid5 : 5;
    u16 rest : 6;
};

struct MotionSlot
{
    u32 unk0[4];
    u16 unk10;
    u16 unk12;
    s32 unk14;
    s32 unk18;
    u8 unk1C;
};

struct SubBits11b
{
    u8 filler0[0x11];
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 rest : 4;
};

struct Flags20D
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 rest : 5;
} __attribute__((packed));

struct Sub11Bits
{
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 rest : 4;
} __attribute__((packed));

struct EntityFlagBits
{
    u8 filler0[0x20C];
    u32 lo4_20C : 4;
    u32 bit4_20C : 1;
    u32 bit5_20C : 1;
    u32 bit6_20C : 1;
    u32 bit7_20C : 1;
    u32 bit0_20D : 1;
    u32 bit1_20D : 1;
    u32 rest_20D : 6;
    u32 lo2_20E : 2;
    u32 bit2_20E : 1;
    u32 rest_20E : 13;
    u8 filler210[0x33D - 0x210];
    u8 lo4_33D : 4;
    u8 hi4_33D : 4;
};

struct CmdTestArgs
{
    u32 want : 1;
    s32 kind : 31;
    u32 value;
};

void obj_set_stage(void *obj, u32 stage);
u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
void set_half_23e(void *obj, s32 speed);
#define MOTION_BY_SPEED 3
#define MOTION_BY_TIME 4
extern u8 *gEffectState;
extern u8 *const gRecordPtrTable[];
struct FieldObj;
void obj_set_sprite_link(struct FieldObj *obj, u32 linked);

extern u8 *gEffectState;

/* Scene (owner->list) camera fields, read by offset. */
#define SCENE_CAMERA_FLAGS 0xF8  /* u8: bit 6 (SCENE_CAMERA_FOLLOW) makes the camera follow an entity */
#define SCENE_CAMERA_FOLLOW 0x40
#define SCENE_CAMERA_TARGET 0xFA /* u16: bits 5-9 are the index of the entity the camera follows */
#define SCENE_LEAD_FLAGS 0x208   /* u8: bit 2 is the index of the leading brother */

/* Camera-target argument meaning "follow the leading brother". */
#define CAMERA_TARGET_LEAD 0xFF

static inline void set_bit6_f8(void *host, u32 v)
{
    ((struct Flags8 *)((u8 *)host + 0xF8))->bit6 = v;
}

/* Arguments of set_list_obj_state's script command. */
struct ListObjArgs
{
    u32 slot;      /* entity of the owner's list */
    u8 methodArg;  /* passed to the entity's virtual method at vtable + 0x90 */
    u8 filler5[3];
    u32 cell;      /* frame index for obj_set_cell_coord */
    u8 flip;       /* XORed into the sprite's flip bit */
    u8 filler[3];
    u32 wait;      /* nonzero: play the animation once and wait for it to end */
};

/* One of the two 8-byte sprite records gUnk_03000FF8 points at (the party block's unk78). */
struct PartySpriteRec
{
    u16 spriteId;    /* bits 12-15: bank + 1, bits 0-11: index in that bank (decode_coord_mode) */
    u8 record;       /* the sprite record to show, decoded from a frame number */
    u8 unk3;
    u8 unk4;         /* nonzero: the HUD draws this one with tile 0x270 and palette 7 */
    u8 flipped : 1;  /* the sprite faces the other way */
    u8 bit1 : 1;
    u8 rest : 6;
};

extern u32 gUnk_03000FF8; /* -> struct PartySpriteRec[2] */

/* gEffectState's key filters (+0x554) and the flag byte after them (+0x55A). */
struct EffectKeyState
{
    u8 filler0[0x548];
    u8 unk548;
    u8 filler549[0x554 - 0x549];
    u16 keys[3];
    u8 bit0 : 1;
    u8 keySet : 1;  /* a key filter is set */
    u8 slot0 : 1;   /* the key was set for slot 0 */
    u8 mode : 3;
    u8 bros : 2;    /* bros 0 and 1 marked themselves */
    u8 bit0_55B : 1;
    u8 motionSlots : 4; /* motion slots (+0x2A0) in use, see set_motion_slot */
    u8 rest55B : 3;
};

/* Arguments of cmd_move_toward. */
struct MoveTowardArgs
{
    /* bit 0: arc sign +1 (else -1); bit 1: first/second are relative to the entity;
       bits 2-3: motion mode - MOTION_BY_SPEED; bit 4: first/second are in 16-pixel tiles */
    u32 flags;
    s32 fixed_axis; /* 0 x, 1 y, 2 z: the axis that keeps its value */
    s32 first;      /* target on the first other axis (y, or x) */
    s32 second;     /* target on the second other axis (z, or y) */
    u16 unk10;
    u16 filler12;
    u32 speed; /* MOTION_BY_SPEED: whole pixels or PARAM_FRACTION | n for n/16, 0 keeps the entity's */
};

/* Arguments of cmd_move_slot. */
struct MoveToSlotArgs
{
    /* bit 0: arc sign +1 (else -1); bits 1-2: motion mode - MOTION_BY_SPEED */
    u32 flags;
    s32 fixed_axis; /* 0 x, 1 y, 2 z: the axis on which the entity keeps its own position */
    u32 slot;       /* the entity of the owner's list to move to */
    u16 unkC;
    u16 fillerE;
    u32 speed; /* MOTION_BY_SPEED: whole pixels or PARAM_FRACTION | n for n/16, 0 keeps the entity's */
};

extern u8 gTextWidthTable[];
extern u8 *gUnk_03000FCC;
struct TextHolder;
void draw_text_prim(struct TextHolder *holder, s32 slotIndex, s32 left, s32 top, s32 width, s32 height, s32 a6, s32 flags, s32 sound, u8 **langTable);
/* Places a text box for a list script command above (or beside) the speaking entity: picks the side
 * the tail points to, keeps the box inside the screen, then draws it in the text holder gUnk_03000FCC. */
u32 place_list_text(struct OwnerObj *owner, void *unused, u32 *args)
{
    struct Entity *speaker;
    s32 tmp;
    s32 boxX;
    s32 boxY;
    s32 leadX;
    s32 leadY;
    u16 tailX;
    u8 boxH;
    u32 flags;
    u16 tiles;
    u8 width;
    s32 side;
    s16 shift;
    s32 tailPos;
    s32 wrapX;
    s32 span;
    s32 left;

    speaker = owner->list->entries[args[1]];
    entity_camera_offset((struct SceneObj *)owner->list, args[1], &boxX, &boxY);
    tailX = boxX;
    boxH = gTextWidthTable[(u8)args[2] << 1];
    flags = (u16)((args[3] & 0x1F) | ((args[3] << 1) & 0x3C0) | ((args[3] << 2) & 0x800));
    if ((flags & 3) == 2)
    {
        if (boxH <= 3)
            boxH = 4;
        else
            boxH = (boxH + 1) & ~1;
    }
    if ((flags & 0x300) == 0)
    {
        struct ObjList *list = owner->list;
        u32 leadIdx = LIST_LEAD_HERO(list);
        struct Entity *partner = *(struct Entity **)((u8 *)list + leadIdx * 4 + 0x28);

        entity_camera_offset((struct SceneObj *)list, leadIdx, &leadX, &leadY);
        if ((speaker->unk283 >> 1) + 0x50 < boxY)
        {
            side = 2;
            if (boxY - speaker->unk283 + partner->unk283 > leadY)
            {
                side = 0x82;
                if (0xA0 - boxY > (boxH + 3) << 3)
                    side = 1;
            }
        }
        else
        {
            side = 1;
            if (boxY < leadY)
            {
                side = 0x81;
                if (boxY - speaker->unk283 > (boxH + 3) << 3)
                    side = 2;
            }
        }
        if (side & 0x80)
        {
            s32 dx = leadX - boxX;

            if (dx >= 0)
            {
                if (dx <= 0xF)
                {
                    s32 v;

                    flags |= 0xC0;
                    v = (s16)tailX;
                    v -= 0x18;
                    tailX = v;
                }
            }
            else if (dx > -0x10)
            {
                s32 v;

                flags = (u16)(flags | 0x40);
                v = (s16)tailX;
                v += 0x18;
                tailX = v;
            }
        }
        flags |= (u16)((side << 8) & 0x300);
    }
    else if (flags & 0x40)
    {
        s32 v;

        shift = (flags & 0x80) ? -0x18 : 0x18;
        v = (s16)tailX;
        v += shift;
        tailX = v;
    }
    if ((flags & 0x300) == 0x200)
        boxY = boxY - ((((boxH + 2) << 3) + speaker->unk283) + 0xD);
    else
        boxY -= 2;
    if (boxY < 0)
    {
        boxY = 0;
        if (flags & 0x100)
        {
            boxY = 0x10;
            flags = (u16)(flags | 0x40);
        }
    }
    else if (boxY + (boxH << 3) + 0x14 > 0x9F)
    {
        boxY = 0x90 - (boxH << 3);
        if (flags & 0x200)
        {
            boxY -= 0x10;
            flags = (u16)(flags | 0x40);
        }
    }
    tiles = ((s32)args[2] >> 8) & 0xFF;
    if (tiles == 0)
        tiles = (lang_table_pair((u32)gUnk_03000FCC, (u8 **)args[5]) >> 16) & 0xFF;
    if ((flags & 3) == 2)
    {
        tiles = ((tiles + 2) / 3) * 3;
        if (tiles & 1)
            boxX += 4;
    }
    width = tiles;
    if (width == 0)
    {
        tiles = 2;
        width = 2;
    }
    if (boxX < 0)
    {
        tailX = 0x20;
        flags &= 0xFF7F;
        flags |= 0x40;
    }
    else if (boxX > 0xEF)
    {
        tailX = 0xD0;
        flags |= 0xC0;
    }
    boxX = boxX - ((tiles << 2) + 0x10);
    if (boxX + 0x18 > (s16)tailX)
        boxX = (s16)tailX - 0x18;
    else if (boxX + (tiles << 3) + 8 < (s16)tailX)
        boxX = (s16)tailX - ((tiles << 3) + 8);
    tailPos = (s16)tailX;
    if (tailPos <= 0x17)
    {
        if ((u16)(flags & 0xC0) == 0xC0)
            tailX = tailPos + 0x30;
        else
            tailX = 0x18;
        boxX = 0;
        flags &= 0xFF7F;
        flags |= 0x40;
        if (boxX < (s16)tailX - (tiles << 1) - 0x18)
            boxX = (s16)tailX - (tiles << 1) - 0x18;
    }
    else if (tailPos > 0xD7)
    {
        if ((u16)(flags & 0xC0) == 0x40)
            tailX = tailPos - 0x30;
        else
            tailX = 0xC8;
        boxX = 0xD0 - (tiles << 3);
        flags |= 0xC0;
        if (boxX > (s16)tailX - 0x18)
            boxX = (s16)tailX - 0x18;
    }
    if (boxX < 0)
    {
        if ((flags & 3) == 2)
            boxX = (s16)((s16)tailX % 8);
        else
            boxX = 0;
    }
    else
    {
        tmp = tiles << 3;
        if (boxX + tmp + 0x20 > 0xF0)
        {
            tmp = 0xD0 - tmp;
            if ((flags & 3) == 2)
                wrapX = tmp + ((s16)((s16)tailX % 8) - 8);
            else
                wrapX = tmp;
            boxX = wrapX;
        }
    }
    left = boxX;
    span = (s16)tailX - left;
    flags = (u16)(flags - 0x100);
    draw_text_prim((struct TextHolder *)gUnk_03000FCC, (u8)args[0], (s16)left, (s16)boxY, width, boxH, (u16)span, flags,
                   (u8)args[4], (u8 **)args[5]);
    return 1;
}
