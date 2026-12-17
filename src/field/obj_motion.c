/* Field object class: constructor, jumps and motion, sprite refresh, screen placement, contacts
 * and the step toward a goal. */

#include "global.h"
#include "struct/lo3_bits.h"
#include "struct/byte_bits.h"
#include "struct/sub_bits12.h"
#include "struct/field_sub.h"
#include "struct/flags216_bits.h"
#include "struct/oam_node.h"
#include "struct/contact_bits.h"
#include "struct/tile.h"
#include "structs.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "gfx/sprite_parts.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "system/agb_main.h"
#include "field/map_loader.h"
#include "field/obj_move.h"
#include "field/obj_settle_on_tiles.h"

struct SubBits28
{
    u8 filler0[0x28];
    u16 width : 9;
    u16 hi7 : 7;
};

struct Flags213Bits
{
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 hi2 : 2;
};

struct SubBits1F
{
    u8 filler0[0x1F];
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 hi4 : 4;
};

struct Flags213Dirty
{
    u8 bit0 : 1;
    u8 dirty : 4;
    u8 hi3 : 3;
};

struct Flags298Bits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

struct Flags20EBits
{
    u8 lo3 : 3;
    u8 mid3 : 3;
    u8 hi2 : 2;
};

struct Word214Bits
{
    u32 lo3 : 3;
    u32 mid10 : 10;
    u32 f13 : 4;
    u32 hi15 : 15;
};

/* the sub sprite's state saved in its field object (obj_copy_sub_fields) so the sprite can
 * be rebuilt from it later; each comment names the FieldSub field it is saved from */
struct SubSpriteSave
{
    u8 filler0[0x298];
    u8 valid : 1;  /* the fields below hold a saved state */
    u8 mirror : 1; /* 0x11 bit 6 */
    u8 lo1F : 2;   /* 0x1F bits 0-1 */
    u8 mid1F : 2;  /* 0x1F bits 2-3 */
    u8 pair12 : 2; /* 0x12 bits 1-2 */
    u8 bit12_3 : 1; /* 0x12 bit 3 */
    u8 still : 1;   /* 0x12 bit 4: the object stands still */
    u8 rest299 : 6;
    u8 filler29A;
    u8 anim;       /* 0x21: the record obj_load_record loaded */
    u8 frame;      /* 0x23 */
    u8 filler29D;
    u16 unk2A;     /* 0x2A */
    u16 unk2C;     /* 0x2C */
    u16 unk04;     /* 0x04 */
    u16 unk06;     /* 0x06 */
};

struct FieldVtable
{
    u8 filler0[0x38];
    s16 off38;
    u8 filler3A[0x2];
    void (*fn3C)(u8 *, u32);
};

struct FieldObj
{
    u8 filler0[0x1];
    u8 unk01;
    u8 unk02;
    u8 filler3;
    s16 state4;
    s16 screenX; /* on screen, set by obj_update_screen_pos */
    s16 screenY;
    s16 unkA;
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 unk24;
    u8 filler25[0x28 - 0x25];
    u8 unk28;
    s8 unk29;
    u8 filler2A[0x2C - 0x2A];
    s16 unk2C;
    u8 filler2E[0x34 - 0x2E];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    u8 unk4C;
    u8 filler4D[0x50 - 0x4D];
    u16 unk50;
    u16 unk52;
    u8 filler54;
    u8 unk55;       /* the sub's default record (obj_create_sub) */
    u8 filler56[0x20C - 0x56];
    u8 flags20C;
    u8 flags20D;
    u8 flags20E;
    u8 flags20F;
    u8 flags210;
    u8 flags211;
    u8 flags212;    /* bit 5: obj_load_part_shape has run */
    u8 flags213;
    u8 state214;
    u8 filler215;
    u8 flags216;
    u8 flags217;
    u16 id218;
    u8 filler21A[0x21E - 0x21A];
    u16 extra21E;
    u8 filler220[0x222 - 0x220];
    u8 unk222;      /* index into ids2A8 (0xFF: use sprite 0x8006) */
    u8 unk223;      /* index into extras2AC */
    u8 filler224[0x230 - 0x224];
    s32 unk230;
    s32 unk234;
    s8 unk238;
    u8 unk239;
    s8 unk23A;
    s8 unk23B;
    u8 filler23C;
    u8 unk23D;
    u16 moveSpeed;           /* walking speed; the air speed while jumping */
    u16 savedMoveSpeed;      /* moveSpeed before the jump, restored on landing */
    s16 unk242;
    s16 unk244;
    u8 filler246[0x248 - 0x246];
    s32 gravity;             /* taken off velocityZ each frame of a jump */
    s32 jumpStartZ;          /* unk14 + unk18 when the jump started */
    s32 jumpStartHeight;     /* unk18 when the jump started */
    s32 jumpVelocity;        /* vertical speed the jump started with */
    s32 velocityZ;           /* current vertical speed, added to unk18 each frame */
    s32 jumpFrame;           /* frames since the jump started, -1 = not jumping */
    u8 filler260[0x262 - 0x260];
    u16 jumpMoveSpeed;       /* default air speed of a jump */
    s16 defaultJumpVelocity; /* default jumpVelocity (0x52C) */
    s16 defaultGravity;      /* default gravity (0x75) */
    s16 unk268;
    u8 filler26A[0x26C - 0x26A];
    u16 spriteId;   /* sprite graphics id, 0xFFFF = none */
    s8 spriteSlot;  /* slot from sprite_alloc, -1 (0xFF) = none */
    u8 filler26F[0x274 - 0x26F];
    u16 unk274;
    u8 filler276[0x282 - 0x276];
    u8 unk282;
    u8 unk283;
    u8 filler284[0x294 - 0x284];
    struct FieldSub *sub;
    u8 subSave[0x2A6 - 0x298]; /* struct SubSpriteSave */
    u8 filler2A6[0x2A8 - 0x2A6];
    const u16 *ids2A8;    /* sprite ids, picked by unk222 (obj_create_sub) */
    const u16 *extras2AC; /* extra21E values, picked by unk223 */
    u8 filler2B0[0x2B5 - 0x2B0];
    u8 flags2B5;
    u8 filler2B6;
    u8 flags2B7;
    u8 flags2B8;
    u8 filler2B9[0x334 - 0x2B9];
    void *table334;

    struct FieldVtable *vt338;
    u8 unk33C;
};

/* the word at flags20C: bits 15-17 pick the row of gMovementModeYOffsetTable */
struct Word20CBits
{
    u32 lo15 : 15;
    u32 moveMode : 3;
    u32 hi14 : 14;
};

extern const u32 gTableEntryRows[];
extern const u8 gFrameAttrTable[];

void cpu_set(const void *src, void *dst, u32 ctl);
extern const u8 gObjBaseClass[];
extern const u8 gSpriteFacingTable[];
extern u8 gUnk_02000001[];

/* Constructor of a field object (0x33C bytes): installs the base class's vtable, sets the
 * default flags, ids and motion parameters, then loads entry `index` of object def `def`
 * into it unless `def` is -1. */
struct FieldObj *obj_init(struct FieldObj *obj, s32 def, u32 index)
{
    obj->vt338 = (struct FieldVtable *)gObjBaseClass;
    obj->unk01 = 0xFF;
    obj->unk29 = -1;
    ((struct ByteBits *)&obj->flags20C)->b0 = 1;
    ((struct Flags20EBits *)&obj->flags20E)->mid3 = 1;
    ((struct ByteBits *)&obj->flags20F)->bit1 = 1;
    ((struct ByteBits *)&obj->flags210)->b0 = 0;
    ((struct ByteBits *)&obj->flags210)->bit1 = 1;
    ((struct ByteBits *)&obj->flags210)->b2 = 1;
    ((struct ByteBits *)&obj->flags210)->b3 = 1;
    ((struct ByteBits *)&obj->flags210)->b6 = 1;
    ((struct Lo3Bits *)&obj->flags2B5)->lo3 = 0;
    ((struct Lo3Bits *)&obj->flags2B7)->rest = 0x1F;
    ((struct Lo3Bits *)&obj->flags2B8)->lo3 = 7;
    ((struct Word214Bits *)&obj->state214)->lo3 = 3;
    ((struct Word214Bits *)&obj->state214)->f13 = 0xE;
    ((struct Flags298Bits *)&obj->flags216)->bit1 = 1;
    ((struct Flags298Bits *)&obj->flags216)->f2 = 0;
    obj->unk230 = -1;
    obj->unk234 = -1;
    obj->unk238 = -1;
    obj->unk239 = 0x10;
    obj->unk23D = 0;
    obj->spriteId = 0xFFFF;
    obj->spriteSlot = -1;
    obj->unk268 = -1;
    obj_set_motion_params(obj, 0x200, 0x200, 0x52C, 0x75);
    if (def != -1)
    {
        load_object_def(def, index, (struct DefObj *)obj);
    }
    return obj;
}

/* Unless flags216 bit 5 is set, copies the field object's sprite block with cpu_set, works out which
 * of its four tracked values changed (bit 0: unk34/unkC, bit 1: unk38/unk10, bit 2: unk3C/unk14,
 * bit 3: unk40/unk18) into flags213's dirty field, and copies the sub-object's position to unk50/unk52. */
void obj_refresh_dirty(struct FieldObj *obj)
{
    s32 dirty;

    if (!(obj->flags216 & 0x20))
    {
        cpu_set(obj, &obj->unk28, 0x0400000A);
        dirty = obj->unk34 != obj->unkC;
        if (obj->unk38 != obj->unk10)
        {
            dirty |= 2;
        }
        if (obj->unk3C != obj->unk14)
        {
            dirty |= 4;
        }
        if (obj->unk40 != obj->unk18)
        {
            dirty |= 8;
        }
        ((struct Flags213Dirty *)&obj->flags213)->dirty = dirty & 0xF;
        obj->unk50 = obj->sub->posX;
        obj->unk52 = obj->sub->posY;
    }
}

/* Starts a jump: height is in pixels (-1: the default jump velocity, 0: none, 30: velocity 0x52C,
   otherwise the starting speed that just reaches that height at this gravity), gravity -1 takes the
   default gravity and airSpeed -1 the default air speed; the walking speed is saved for the landing. */
void motion_obj_set_move_target(struct FieldObj *obj, s32 height, s32 gravity, s32 airSpeed)
{
    s32 *pGravity;
    u16 *pSpeed;
    s32 vel;
    s32 dist;
    s32 rising;

    pGravity = &obj->gravity;
    if (gravity == -1)
    {
        *pGravity = obj->defaultGravity;
    }
    else
    {
        *pGravity = gravity;
    }
    if (height == -1)
    {
        obj->jumpVelocity = obj->velocityZ = obj->defaultJumpVelocity;
    }
    else if (height == 0)
    {
        obj->jumpVelocity = obj->velocityZ = 0;
    }
    else if (height == 30)
    {
        obj->jumpVelocity = obj->velocityZ = 0x52C;
    }
    else
    {
        /* Add up the speeds of a fall from rest until it covers the height, then take off the
           part of the last frame that overshoots it. */
        height <<= 8;
        vel = 0;
        dist = 0;
        do
        {
            vel += obj->gravity;
            dist += vel;
        } while (dist < height);
        dist -= height;
        if (dist > 0)
        {
            dist <<= 8;
            dist /= vel;
            vel -= obj->gravity * dist / 0x100;
        }
        obj->jumpVelocity = vel;
        obj->velocityZ = vel;
    }
    rising = 0;
    if (obj->velocityZ > 0)
    {
        rising = 1;
    }
    ((struct Flags213Bits *)&obj->flags213)->bit5 = rising;
    obj->jumpFrame = 0;
    obj->jumpStartZ = obj->unk14 + obj->unk18;
    obj->jumpStartHeight = obj->unk18;
    pSpeed = &obj->moveSpeed;
    obj->savedMoveSpeed = *pSpeed;
    if (airSpeed == -1)
    {
        *pSpeed = obj->jumpMoveSpeed;
    }
    else
    {
        *pSpeed = airSpeed;
    }
}

/* Starts a jump with a given launch speed: sets gravity and jumpVelocity (-1 takes the object's
   defaults), starts velocityZ at jumpVelocity, records where the jump started, saves moveSpeed and
   switches it to airSpeed (-1: jumpMoveSpeed), and sets flags213 bit 5 while rising. */
void obj_init_motion(struct FieldObj *obj, u32 velocity, u32 gravity, s32 airSpeed)
{
    s32 *pGravity;
    s32 *pVelocity;
    u16 *pSpeed;
    s32 rising;

    pGravity = &obj->gravity;
    if (gravity == -1)
    {
        *pGravity = obj->defaultGravity;
    }
    else
    {
        *pGravity = gravity;
    }
    pVelocity = &obj->jumpVelocity;
    if (velocity == -1)
    {
        *pVelocity = obj->defaultJumpVelocity;
    }
    else
    {
        *pVelocity = velocity;
    }
    obj->velocityZ = obj->jumpVelocity;
    obj->jumpFrame = 0;
    obj->jumpStartZ = obj->unk14 + obj->unk18;
    obj->jumpStartHeight = obj->unk18;
    pSpeed = &obj->moveSpeed;
    obj->savedMoveSpeed = *pSpeed;
    if (airSpeed == -1)
    {
        *pSpeed = obj->jumpMoveSpeed;
    }
    else
    {
        *pSpeed = airSpeed;
    }
    rising = 0;
    if (obj->velocityZ > 0)
    {
        rising = 1;
    }
    ((struct Flags213Bits *)&obj->flags213)->bit5 = rising;
}

/* One frame of a jump (jumpFrame >= 0; -1 means not jumping): the height (unk18) rises by
   velocityZ and velocityZ drops by gravity. The jump ends when the height reaches the ground,
   or, with flag 0x20 set, when it is back at the height the jump started from (clamped so the
   object does not go below the ground); the move state is then reset. */
void motion_obj_step_motion(struct FieldObj *obj)
{
    s32 *frame;

    frame = &obj->jumpFrame;
    if (*frame >= 0)
    {
        obj->unk18 += obj->velocityZ;
        obj->velocityZ -= obj->gravity;
        if (!(obj->flags20D & 0x20))
        {
            if (obj->unk18 <= 0)
            {
                obj_reset_move_state(obj);
                obj->unk18 = 0;
                return;
            }
        }
        else
        {
            if (obj->unk14 + obj->unk18 <= obj->jumpStartZ)
            {
                obj_reset_move_state(obj);
                if (obj->unk14 + obj->unk18 < 0)
                {
                    obj->unk18 = -obj->unk14;
                }
                return;
            }
        }
        *frame += 1;
    }
}

/* Picks the object's animation state (state4) from its jump and movement:
 * 2 or 3 while jumping (rising or falling, by height against the landing level),
 * 1 while walking, and the stored value (0) when standing still. */
void obj_update_state(struct FieldObj *obj)
{
    s32 state;

    if ((obj->flags20C & 1) && !(obj->flags216 & 0x20))
    {
        if (obj->jumpFrame >= 0)
        {
            if (obj->unk14 + obj->unk18 >= obj->unk3C + obj->unk40)
                obj->state4 = 2;
            else
                obj->state4 = 3;
        }
        else if (obj->unk242 || (state = obj->unk244))
        {
            obj->state4 = 1;
        }
        else
        {
            obj->state4 = state;
        }
    }
}


void obj_create_sub(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table)
{
    struct FieldSub *sub;
    u32 special;
    u32 *entry;
    u8 record;
    s32 frame;
    u32 flip;
    u8 attr;
    u32 kind;
    u16 bits;
    u32 flags;

    obj->ids2A8 = ids;
    obj->extras2AC = extras;
    obj->table334 = table;
    if (((struct SubSpriteSave *)obj)->valid)
    {
        sub = (struct FieldSub *)create_obj_de4(0, obj->id218, ((flags = obj->flags216) >> 1) & 1, -1, -1, -1, obj->extra21E);
        obj->spriteId = find_entry_code((u32)table, obj->id218);
    }
    else if (obj->unk222 != 0xFF)
    {
        obj->id218 = ids[obj->unk222];
        obj->extra21E = extras[obj->unk223];
        sub = (struct FieldSub *)create_obj_de4(0, obj->id218, ((flags = obj->flags216) >> 1) & 1, -1, -1, -1, obj->extra21E);
        obj->spriteId = find_entry_code((u32)table, obj->id218);
    }
    else
    {
        sub = (struct FieldSub *)create_obj_de4(0, 0x8006, ((flags = obj->flags216) >> 1) & 1, -1, -1, -1, -1);
        obj->id218 = 0x8006;
        obj->extra21E = (((sub->unk1E >> 4) + 1) << 12) | sub->unk1C;
    }
    special = 0;
    if ((u16)(obj->id218 - 0x1001) <= 1 || obj->id218 == 0x1028)
        special = 1;
    ((struct Flags216Bits *)obj)->bit7 = special;
    ((struct Flags216Bits *)obj)->bit6 = 0;
    entry = (u32 *)(gTableEntryRows[((u32)sub->unk1E << 28) >> 28] + (sub->unk16 << 2));
    ((struct Flags216Bits *)obj)->dirMode = (*entry << 1) >> 30;
    ((struct Flags216Bits *)obj)->allDirsDrawn = (*entry << 3) >> 31;
    frame = -1;
    if (((struct SubSpriteSave *)obj)->valid)
    {
        record = ((struct SubSpriteSave *)obj)->anim;
        frame = ((struct SubSpriteSave *)obj)->frame;
        flip = ((struct SubSpriteSave *)obj)->mirror;
    }
    else if ((((u8 *)entry)[3] & 0x60) && obj->unk55 <= 7)
    {
        u32 dir = obj->unk55;

        ((struct Lo3Bits *)&obj->unk24)->lo3 = dir;
        obj->unk02 = obj->unk24 << 5;
        attr = gFrameAttrTable[(((struct Flags216Bits *)obj)->dirMode << 4)
                               + (((struct Flags216Bits *)obj)->allDirsDrawn << 3)
                               + (((u32)obj->unk24 << 29) >> 29)];
        record = attr & 0x7F;
        flip = attr >> 7;
    }
    else
    {
        record = obj->unk55;
        flip = 0;
    }
    obj_load_record((struct RecObj *)sub, record, -1, (void (*)(void *, s32))0, 0);
    if (frame != -1)
        obj_load_record((struct RecObj *)sub, record, frame, (void (*)(void *, s32))0, 0);
    if (sub->gfx48 != NULL)
    {
        s32 width = read_varlen_plus1(*(void **)(sub->gfx48 + 4)) >> 5;

        if (width > ((struct SubBits28 *)sub)->width)
            ((struct SubBits28 *)sub)->width = width;
    }
    ((struct SubBits11 *)sub)->bit6 = flip;
    if (((struct SubSpriteSave *)obj)->valid)
    {
        bits = ((struct SubSpriteSave *)obj)->lo1F;
        ((struct SubBits1F *)sub)->lo2 = bits;
        bits = ((struct SubSpriteSave *)obj)->mid1F;
        ((struct SubBits1F *)sub)->mid2 = bits;
        bits = ((struct SubSpriteSave *)obj)->pair12;
        ((struct SubBits12 *)sub)->pair12 = bits;
        bits = ((struct SubSpriteSave *)obj)->bit12_3;
        ((struct SubBits12 *)sub)->bit3 = bits;
        bits = ((struct SubSpriteSave *)obj)->still;
        ((struct SubBits12 *)sub)->bit4 = bits;
        sub->unk2A = ((struct SubSpriteSave *)obj)->unk2A;
        sub->unk2C = ((struct SubSpriteSave *)obj)->unk2C;
        sub->scaleX = ((struct SubSpriteSave *)obj)->unk04;
        sub->scaleY = ((struct SubSpriteSave *)obj)->unk06;
    }
    else
    {
        ((struct SubBits1F *)sub)->mid2 = 1;
        ((struct SubBits1F *)sub)->lo2 = 1;
    }
    sub->unk20 = obj->unk239;
    ((struct SubSpriteSave *)obj)->valid = 0;
    kind = obj->state214 & 7;
    if (kind == 0 || kind == 2 || kind == 3 || kind == 5)
        ((struct SubBits12 *)sub)->bit4 = 1;
    obj->sub = sub;
    if (!(obj->flags212 & 0x20))
    {
        obj_load_part_shape((struct ContactObj *)obj);
        ((struct ByteBits *)&obj->flags212)->b5 = 1;
    }
}

/* Sets flags216 bit 7 when the object's sprite id is one of the default sprites (0x1001, 0x1002,
 * 0x1028), then reloads the object's sub-sprite with that id, flags216 bit 1 and its extra value. */
void obj_update_special_flag(struct FieldObj *obj)
{
    u32 isDefault;
    u32 flags;
    u8 *pf;

    isDefault = 0;
    if ((u16)(obj->id218 - 0x1001) <= 1 || obj->id218 == 0x1028)
    {
        isDefault = 1;
    }
    pf = &obj->flags216;
    isDefault <<= 7;
    flags = (*pf & 0x7F) | isDefault;
    *pf = flags;
    setup_obj_10bc((struct ObjNode *)obj->sub, 0, obj->id218, (flags >> 1) & 1, -1, -1, -1, obj->extra21E);
}

/* Reloads obj's sub-sprite animation: refreshes the sprite id (mode 0), the direction bits from the
   entry table, picks record and flip from gFrameAttrTable when they are -1, loads the record, widens
   the sub's width field to the graphics size (mode 1), then sets flip, the still bit (kinds 0, 2, 3,
   5) and unk20, requeues the sprite when flags20F bit 1 is set and reloads the part shape. */
void obj_refresh_anim_state(struct FieldObj *obj, u8 mode, s32 record, s32 flip)
{
    u32 kind;
    u8 attr;

    if (mode == 0)
    {
        obj->spriteId = find_entry_code((u32)obj->table334, (u16)(((((u32)obj->sub->unk1E << 28) >> 16) + 0x1000) | obj->sub->unk16));
        ((struct Flags216Bits *)obj)->bit6 = 0;
    }
    {
        u32 *entry = (u32 *)(gTableEntryRows[((u32)obj->sub->unk1E << 28) >> 28] + (obj->sub->unk16 << 2));

        ((struct Flags216Bits *)obj)->dirMode = (*entry << 1) >> 30;
        ((struct Flags216Bits *)obj)->allDirsDrawn = (*entry << 3) >> 31;
    }
    attr = gFrameAttrTable[(((struct Flags216Bits *)obj)->dirMode << 4)
                           + (((struct Flags216Bits *)obj)->allDirsDrawn << 3)
                           + (((u32)obj->unk24 << 29) >> 29)];
    if (record == -1)
        record = attr & 0x7F;
    if (flip == -1)
        flip = attr >> 7;
    obj_load_record((struct RecObj *)obj->sub, record, mode == 1 ? -1 : 0, (void (*)(void *, s32))0, 0);
    if (mode == 1 && obj->sub->gfx48 != NULL)
    {
        s32 width = read_varlen_plus1(*(void **)(obj->sub->gfx48 + 4)) / 32;

        if (width > ((struct SubBits28 *)obj->sub)->width)
            ((struct SubBits28 *)obj->sub)->width = width;
    }
    ((struct SubBits11 *)obj->sub)->bit6 = flip;
    kind = obj->state214 & 7;
    if (kind == 0 || kind == 2 || kind == 3 || kind == 5)
        ((struct SubBits12 *)obj->sub)->bit4 = 1;
    obj->sub->unk20 = obj->unk239;
    if (obj->flags20F & 2)
    {
        u32 pair = ((struct SubBits12 *)obj->sub)->pair12;

        obj_queue_update((struct ObjNode *)obj->sub);
        ((struct SubBits12 *)obj->sub)->pair12 = pair;
        if (mode != 0 && (obj->flags20E & 0x40))
            obj_alloc_entry(obj, 0xFF);
    }
    obj_load_part_shape((struct ContactObj *)obj);
}

/* Saves the sub sprite's state (mirror and flag bits, animation, frame and fields) into the
 * object's SubSpriteSave at 0x298 and marks the save valid, so the sprite can be rebuilt later. */
void obj_copy_sub_fields(struct FieldObj *obj)
{
    struct SubSpriteSave *save;
    u32 bits;

    save = (struct SubSpriteSave *)obj;
    bits = ((struct SubBits11 *)obj->sub)->bit6;
    save->mirror = bits;
    bits = ((struct SubBits1F *)obj->sub)->lo2;
    save->lo1F = bits;
    bits = ((struct SubBits1F *)obj->sub)->mid2;
    save->mid1F = bits;
    bits = ((struct SubBits12 *)obj->sub)->pair12;
    save->pair12 = bits;
    bits = ((struct SubBits12 *)obj->sub)->bit3;
    save->bit12_3 = bits;
    bits = ((struct SubBits12 *)obj->sub)->bit4;
    save->still = bits;
    save->anim = obj->sub->unk21;
    save->frame = obj->sub->unk23;
    save->unk2A = obj->sub->unk2A;
    save->unk2C = obj->sub->unk2C;
    save->unk04 = obj->sub->scaleX;
    save->unk06 = obj->sub->scaleY;
    save->valid = 1;
}

/* state214 bits 0-2: how the object moves (0-1 and 4: on the ground, 2-3 and 5: free motion) */
#define FIELD_MOTION_KIND(obj) (((u32)(obj)->state214 << 29) >> 29)
/* unk24 / unk4C bits 0-2: the facing (one of 8) now / when the animation was last loaded */
#define FIELD_FACING_BITS(b) ((u32)(b) << 29)
#define FIELD_FLAG216_NO_UPDATE 0x20 /* obj_update_state and obj_refresh_motion_state skip it */
#define FIELD_FLAG216_FACING_MODE 0xC

/*
 * Keeps a field object's animation in step with how it moves: picks its facing from its angle,
 * reloads the animation (through the vtable, keeping the sub's pair12 bits) when the facing or
 * the move state changed or `force` is set, and tells the sprite whether the object stands still.
 * Only for objects whose flags20C bit 0 and flags20F bit 1 are both set (mask 0x02000001).
 */
void obj_refresh_motion_state(struct FieldObj *obj, u32 force)
{
    s32 reload;
    s32 still;
    u32 savedPair;
    u32 dir;
    u32 facing;
    u32 flags216;
    u32 facingMode;
    struct FieldVtable *vt;
    u8 *facingTable;

    if ((*(u32 *)((u8 *)obj + 0x20C) & (u32)gUnk_02000001) == (u32)gUnk_02000001)
    {
        flags216 = obj->flags216;
        if (!(flags216 & FIELD_FLAG216_NO_UPDATE))
        {
            if (FIELD_MOTION_KIND(obj) > 2)
            {
                /* 16 directions from the angle's high nibble; the second half of the table is
                   for every facing mode but 4 */
                facingTable = (u8 *)gSpriteFacingTable;
                dir = obj->unk02 >> 4;
                facingMode = FIELD_FLAG216_FACING_MODE;
                facingMode &= flags216;
                if (facingMode != 4)
                {
                    dir += 0x10;
                }
                facing = facingTable[dir];
                ((struct Lo3Bits *)&obj->unk24)->lo3 = facing;
            }
            reload = force;
            still = 0;
            switch (FIELD_MOTION_KIND(obj))
            {
            case 0:
            case 1:
            case 4:
                if (FIELD_FACING_BITS(obj->unk24) != FIELD_FACING_BITS(obj->unk4C))
                {
                    reload = 1;
                }
                if ((obj->state214 & 7) == 0)
                {
                    still = 1;
                }
                break;
            case 2:
            case 3:
            case 5:
                /* state4 is the move state obj_update_state picks; unk2C the one last shown */
                if (obj->state4 != obj->unk2C)
                {
                    reload = 1;
                }
                else if (FIELD_FACING_BITS(obj->unk24) != FIELD_FACING_BITS(obj->unk4C))
                {
                    reload = 1;
                }
                if (obj->unk242 == 0 && obj->unk244 == 0)
                {
                    still = 1;
                }
                else if ((obj->state214 & 7) == 5)
                {
                    still = 1;
                }
                break;
            }
            if (reload != 0)
            {
                savedPair = ((struct SubBits12 *)obj->sub)->pair12;
                vt = obj->vt338;
                vt->fn3C((u8 *)obj + vt->off38, 1);
                ((struct SubBits12 *)obj->sub)->pair12 = savedPair;
            }
            ((struct SubBits12 *)obj->sub)->bit4 = still;
        }
    }
}

/* Points the field object's sub sprite at the record for its facing: with a facing mode in
 * flags216 (bits 2-3: directions, bit 4: every direction drawn, as in decode_coord_mode) the
 * record and flip come from gFrameAttrTable for the facing in unk24 bits 0-2, else the sub keeps
 * its record, unflipped. Reloads the record when it or the flip changed, or when `force` is set. */
void obj_sync_sub_state(struct FieldObj *obj, u8 force)
{
    u32 flags;
    u8 record;
    u32 flip;
    u8 attr;

    flags = obj->flags216;
    if (!(flags & FIELD_FLAG216_FACING_MODE))
    {
        record = obj->sub->unk21;
        flip = 0;
    }
    else
    {
        /* [dirMode][allDirsDrawn][facing] */
        attr = gFrameAttrTable[((((flags << 28) >> 30) << 4)) + ((((flags << 27) >> 31) << 3)) + (((u32)obj->unk24 << 29) >> 29)];
        record = attr & 0x7F;
        flip = attr >> 7;
    }
    if (obj->sub->unk21 != record || ((struct SubBits11 *)obj->sub)->bit6 != flip || force != 0)
    {
        obj_load_record((struct RecObj *)obj->sub, record, 0, (void (*)(void *, s32))0, 0);
        ((struct SubBits11 *)obj->sub)->bit6 = flip;
    }
}

extern const s8 gMovementModeYOffsetTable[];
/* Places an object on screen from its world position minus the camera (camX, camY), with a y offset
   for its movement mode, and puts that position and depth on its sub. An object linked to another
   (unk238) takes its height from that object. An object still in view is queued for the sub update
   while its sub is linked; one out of view is unlinked from its sub (and its slot marked). */
void obj_update_screen_pos(struct FieldObj *obj, s16 camX, s16 camY, struct FieldObj **objs)
{
    s16 subX;
    s16 subY;
    struct FieldObj *linked;
    u32 pair;
    u8 unlinked;

    if (obj->unk222 == 0xFF)
        return;
    obj->screenX = obj->unkC / 256 - camX;
    obj->screenY = (obj->unk10 - obj->unk14) / 256 - camY
        - gMovementModeYOffsetTable[((struct Word20CBits *)&obj->flags20C)->moveMode];
    subX = obj->screenX + obj->unk23A;
    subY = obj->screenY - obj->unk18 / 256 + gMovementModeYOffsetTable[((struct Word20CBits *)&obj->flags20C)->moveMode]
        + (s16)(obj->unk23B + 1);
    obj->sub->posX = subX;
    obj->sub->posY = subY;
    obj->sub->depth = (((struct Word214Bits *)&obj->state214)->f13 << 12) | (0x800 - obj->unk10 / 256);
    if ((u32)((struct Word20CBits *)&obj->flags20C)->moveMode <= 2)
    {
        linked = obj->unk238 >= 0 ? objs[obj->unk238] : NULL;
        if (linked != NULL)
            obj->unkA = (linked->unk18 - (obj->unk14 - linked->unk14) + linked->unk274) / 256;
        else
            obj->unkA = 0;
    }
    else
    {
        obj->unkA = 0;
    }

    if ((obj->flags20E & 0x38) == 0x38 && (obj->unk33C & 4))
        return;
    if (!(obj->flags211 & 1))
    {
        if (subX < -16 - obj->unk282 || subX > obj->unk282 + 0x100 || subY > obj->unk283 + 0xD0
            || (obj->screenY > subY && obj->screenY < -16 - obj->unk283))
            goto offscreen;
    }
    ((struct Flags216Bits *)obj)->bit5 = 0;
    if (obj->flags20F & 2)
    {
        if (obj->sub->unk12 & 0x20)
        {
            ((struct ByteBits *)&obj->flags217)->b0 = 1;
            pair = ((struct SubBits12 *)obj->sub)->pair12;
            obj_queue_update((struct ObjNode *)obj->sub);
            ((struct SubBits12 *)obj->sub)->pair12 = pair;
            if ((u8)obj->spriteSlot != 0xFF)
                menu_entry_mark_1(obj->table334, obj->spriteSlot);
        }
    }
    return;

offscreen:
    ((struct Flags216Bits *)obj)->bit5 = (((u32)obj->flags20E << 29) >> 31) ^ 1;
    if (obj->flags20F & 2)
    {
        if ((unlinked = obj->sub->unk12 & 0x20) == 0)
        {
            if ((u8)obj->spriteSlot != 0xFF)
                menu_entry_mark_2(obj->table334, obj->spriteSlot);
            obj->unk23D = unlinked;
            unlink_d54((struct ObjNode *)obj->sub);
        }
    }
}

struct PartShapeSrc
{
    u8 filler0[0x16];
    u16 row16;
    u8 filler18[0x1E - 0x18];
    u8 table1E:4;
    u8 unk1E_4:4;
    u8 prio1F_0:2; /* the two OAM priority limits of a group's shape */
    u8 prio1F_2:2;
    u8 unk1F_4:4;
    u8 filler20[0x34 - 0x20];
    u32 *affine34; /* [2]: affine slot + 1 */
};

/* An overhead icon: offset from the object's screen position and its OAM attributes. */
struct OamTemplate
{
    s8 dx;
    u8 dy; /* signed, read as (s8) */
    u16 attr0;
    u16 attr1;
    u16 attr2;
};

extern const struct OamTemplate gOamEntryTemplateTable[];

extern const u8 *const gTablePartRows[];

struct ContactObj
{
    u8 id0;
    u8 link1;
    u8 filler2[0x06 - 0x02];
    u16 scrX;  /* screen position in pixels */
    u16 scrY;
    u16 scrH;  /* height above the ground in pixels */
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 posZB;
    u8 filler1C[0x24 - 0x1C];
    u8 dir24;
    u8 moveBits25;
    u8 flags26;         /* bit 1: on the upper level (obj_update_cell_levels reads LevelTile.lvlB) */
    u8 filler27[0x29 - 0x27];
    s8 listIndex29;
    u8 filler2A[0x34 - 0x2A];
    s32 tgtX;
    s32 tgtY;
    s32 tgtZ;
    s32 tgtZB;
    u8 filler44[0x4C - 0x44];
    u16 h4C;
    u8 filler4E[0x54 - 0x4E];
    u8 group54;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 flags20E;
    u8 flags20F;
    u8 flags210;
    u8 flags211;
    u8 flags212;
    u8 change213;
    u8 filler214[0x216 - 0x214];
    u8 flags216;
    u8 flags217;        /* bit 0: recompute the cell levels even when not moving */
    u8 filler218[0x224 - 0x218];
    u8 *hitTile224;     /* the map cell obj_step_toward_goal was last stopped by */
    u8 filler228[0x230 - 0x228];
    s32 cellX230;       /* the position obj_update_cell_levels reads the cell at (unused when < 0) */
    s32 cellY234;
    u8 touchGroup238;
    u8 filler239[0x23C - 0x239];
    u8 prio23C;  /* OAM priority of the overhead icon */
    u8 icon23D;  /* overhead icon: 0 none, else gOamEntryTemplateTable index + 1 */
    u16 h23E;
    u16 h240;
    u8 filler242[0x24C - 0x242];
    s32 v24C;
    s32 v250;
    u8 filler254[0x258 - 0x254];
    s32 speed258;
    s32 counter25C;
    u8 filler260[0x270 - 0x260];
    s16 partOff270;    /* collision box Y offset from posY (8.8 fixed point px) */
    u16 size272;       /* collision box (8.8 fixed point px): X width */
    u16 zExt274;       /* collision box: Z height */
    u16 size276;       /* collision box: Y depth */
    u16 box2W278;      /* second box (8.8 fixed point px): X width */
    u16 box2H27A;      /* second box: Z height */
    u16 box2D27C;      /* second box: Y depth */
    u16 box2InnerW27E; /* second box width, 8 px narrower unless flags20E & 0x38 */
    u16 box2InnerD280; /* second box depth, 2 px shallower unless flags20E & 0x38 */
    u8 pxW282;         /* width in whole pixels */
    u8 pxH283;         /* height in whole pixels */
    u8 filler284[0x290 - 0x284];
    u8 *layer290;       /* the map its cells are read from (tile_ptr_at) */
    struct PartShapeSrc *shape294;
    u8 filler298[0x2B5 - 0x298];
    u8 moveFlags2B5;
    u8 axisFlags2B6;
};

#define CONTACT_BITS(obj) ((struct ContactBits *)(obj))

/* ContactObj.moveBits25: the sides obj_step_toward_goal found blocked (1, 2, 4, 8). */
struct MoveBits25
{
    u8 b0 : 1;
    u8 contactLow : 1; /* bit 1: touches an object whose flags20E & 0x38 is clear (obj_resolve_contacts) */
    u8 contact : 1;    /* bit 2: touches another object */
    u8 sides : 4;
    u8 b7 : 1;
};

#define MOVE_BITS(obj) ((struct MoveBits25 *)&(obj)->moveBits25)

/* The height of the object's base: posZ, plus posZB when it is raised or sinking below a target that is too */
static inline s32 contact_base_z(struct ContactObj *obj)
{
    s32 z = obj->posZ;

    if (obj->posZB > 0 || (obj->posZB < 0 && obj->tgtZB < 0))
        z += obj->posZB;
    return z;
}


extern u8 gUnk_02001000[];

void obj_update_cell_levels(struct ContactObj *obj)
{
    u16 w;
    s32 d;
    s32 px;
    s32 py;
    s32 x;
    s32 y;
    s32 i;
    s32 end;
    s32 yEnd;
    s32 hi;
    s32 lo;
    s32 v;
    u8 *tile;

    if ((*(u32 *)&obj->flags20C & (u32)gUnk_02001000) != (u32)gUnk_02001000)
        return;
    if (obj->flags216 & 0x20)
        return;
    if (!(obj->flags217 & 1) && obj->posX == obj->tgtX && obj->posY == obj->tgtY && obj->posZ == obj->tgtZ
        && obj->posZB == obj->tgtZB)
        return;

    w = obj->box2W278 >> 8;
    d = obj->box2D27C >> 8;
    if (obj->flags210 & 0x80)
    {
        px = obj->posX / 0x100;
        py = obj->posY / 0x100;
        end = (px + ((w >> 1) - 1)) / 16;
        yEnd = (py - d) / 16;
        for (y = py / 16; y >= yEnd; y--)
        {
            for (x = (px - (w >> 1)) / 16; x <= end; x++)
            {
                tile = (u8 *)tile_ptr_at(obj->layer290, x, y);
                if (tile[3] & 0x10)
                {
                    obj->shape294->prio1F_0 = obj->shape294->prio1F_2 = obj->prio23C
                        = (obj->flags26 & 2) ? (*(u32 *)tile << 4) >> 30 : (*(u32 *)tile << 6) >> 30;
                    return;
                }
            }
        }
    }

    if (obj->cellX230 >= 0)
    {
        x = obj->cellX230;
        y = obj->cellY234;
    }
    else
    {
        x = obj->posX;
        y = obj->posY;
    }
    x /= 0x1000;
    y /= 0x1000;
    tile = (u8 *)tile_ptr_at(obj->layer290, x, y);
    if (obj->flags26 & 2)
    {
        hi = (*(u32 *)tile << 4) >> 30;
        lo = hi;
        obj->prio23C = hi;
    }
    else
    {
        hi = (*(u32 *)tile << 6) >> 30;
        lo = hi;
        i = (obj->posX - ((w >> 1) << 8)) / 0x1000;
        end = (obj->posX + (((w >> 1) - 1) << 8)) / 0x1000;
        for (; i <= end; i++)
        {
            tile = (u8 *)tile_ptr_at(obj->layer290, i, y);
            if (!(tile[2] & 0xF0) && (*(u32 *)tile << 6) >> 30 > lo)
            {
                hi = (*(u32 *)tile << 6) >> 30;
                lo = hi;
                x = i;
                if (tile[3] & 0x10)
                    break;
            }
        }
        obj->prio23C = hi;
        y = obj->posY / 0x1000;
        end = (obj->posY - obj->posZB) / 0x1000 - 1;
        for (;;)
        {
            y--;
            tile = (u8 *)tile_ptr_at(obj->layer290, x, y);
            v = (*(u32 *)tile << 6) >> 30;
            if (lo > v)
                lo = v;
            if (y <= end)
                break;
            if (hi > v)
                hi = v;
        }
    }
    obj->shape294->prio1F_0 = lo > 0 ? lo : 2;
    obj->shape294->prio1F_2 = hi > 0 ? hi : 2;
    if (obj->prio23C < obj->shape294->prio1F_2)
        obj->prio23C = obj->shape294->prio1F_2;
    ((struct Bit0Byte *)&obj->flags217)->bit0 = 0;
}

/*
 * Writes the OAM entry of an object's status icon (its icon23D kind: 1-3 for a height band, 4-6 for the
 * same bands in the other colour, 7 and 8 for the two special icons) at its screen position, if the
 * icon is on screen, and returns the next free OAM entry. The icon takes its priority from the shape of
 * the object it touches, if any.
 */
struct OamNode *obj_emit_entry(struct ContactObj *obj, struct OamNode *oam, struct ContactObj **list)
{
    u32 flags;
    s16 rise;
    s16 x;
    s16 y;
    struct PartShapeSrc *shape;
    s32 prio;

    flags = *(u32 *)&obj->flags20C;
    if ((flags & (u32)gUnk_02000001) != (u32)gUnk_02000001 || (obj->flags216 & 0x20))
        return oam;

    if ((flags & 0x38000) && (obj->flags20F & 4)
        && (((obj->flags212 & 0x40) && obj->posZB >= 0)
            || (obj->posZB > 0 && (((flags << 14) >> 29) > 2 || (s8)obj->link1 == -1))))
    {
        switch ((*(u32 *)&obj->flags20C << 14) >> 29)
        {
        case 1:
        case 2:
            rise = obj->posZB / 0x100 - obj->scrH;
            if (rise <= 10)
                obj->icon23D = 1;
            else if (rise <= 20)
                obj->icon23D = 2;
            else
                obj->icon23D = 3;
            if ((*(u32 *)&obj->flags20C & 0x38000) == 0x10000)
                obj->icon23D += 3;
            break;
        case 3:
            obj->icon23D = 7;
            break;
        case 4:
            obj->icon23D = 8;
            break;
        }
    }
    else
    {
        obj->icon23D = 0;
    }

    if (obj->icon23D != 0)
    {
        x = (u16)(gOamEntryTemplateTable[obj->icon23D - 1].dx + obj->scrX);
        y = (u16)(obj->scrY - obj->scrH + (s8)gOamEntryTemplateTable[obj->icon23D - 1].dy);
        if (x >= -16 && x <= 256 && y >= -16 && y <= 0xB0)
        {
            if ((s8)obj->touchGroup238 >= 0)
                shape = list[(s8)obj->touchGroup238]->shape294;
            else
                shape = NULL;
            prio = obj->prio23C;
            if (shape != NULL)
            {
                if (prio > shape->prio1F_0)
                    prio = shape->prio1F_0;
                if (prio > shape->prio1F_2)
                    prio = shape->prio1F_2;
                oam->key = shape->affine34[2] - 1;
            }
            else
            {
                oam->key = (prio << 30) | 0x3FFFC000;
            }
            oam->attr0 = gOamEntryTemplateTable[obj->icon23D - 1].attr0 | (y & 0xFF);
            oam->attr1 = gOamEntryTemplateTable[obj->icon23D - 1].attr1 | (x & 0x1FF);
            oam->attr2 = (prio << 10) | 0xF000 | gOamEntryTemplateTable[obj->icon23D - 1].attr2;
            oam->attr3 = 0;
            oam = oam->next;
        }
    }
    return oam;
}

/*
 * Loads the object's two collision boxes from its row in gTablePartRows: 7 bytes
 * of packed 5- and 6-bit fields giving sizes in pixels, stored here as 8.8 fixed
 * point. Without a table, both boxes default to 16 x 32 x 8 px. The inner box is
 * the second box shrunk by 8 px in X and 2 px in Y unless flags20E & 0x38 is set.
 * (The sign extension of partOff270 tests the already scaled value, so it never
 * fires.)
 */
void obj_load_part_shape(struct ContactObj *obj)
{
    const u8 *row = gTablePartRows[obj->shape294->table1E];

    if (row != NULL)
    {
        row += obj->shape294->row16 * 7;
        obj->size272 = ((((row[0] >> 3) << 1) & 0x3F) + 2) * 0x100;
        obj->zExt274 = ((((row[0] << 3) | (row[1] >> 5)) & 0x3F) + 1) * 0x100;
        obj->size276 = ((((row[1] << 1) | (row[2] >> 7)) & 0x3F) + 1) * 0x100;
        obj->box2W278 = ((((row[2] >> 2) << 1) & 0x3F) + 2) * 0x100;
        obj->box2H27A = ((((row[2] << 4) | (row[3] >> 4)) & 0x3F) + 1) * 0x100;
        obj->box2D27C = ((((row[3] << 2) | (row[4] >> 6)) & 0x3F) + 1) * 0x100;
        obj->partOff270 = (row[4] & 0x3F) * 0x100;
        obj->pxW282 = (((row[5] >> 3) << 1) & 0x3F) + 2;
        obj->pxH283 = (((row[5] << 3) | (row[6] >> 5)) & 0x3F) + 1;
        if (obj->partOff270 & 0x20)
            obj->partOff270 |= 0xC0;
    }
    else
    {
        obj->size272 = 16 << 8;
        obj->zExt274 = 32 << 8;
        obj->size276 = 8 << 8;
        obj->box2W278 = 16 << 8;
        obj->box2H27A = 32 << 8;
        obj->box2D27C = 8 << 8;
        obj->partOff270 = 0;
        obj->pxW282 = 16;
        obj->pxH283 = 32;
    }
    obj->box2InnerW27E = obj->box2W278;
    obj->box2InnerD280 = obj->box2D27C;
    if (!(obj->flags20E & 0x38))
    {
        obj->box2InnerW27E = obj->box2W278 - (8 << 8);
        obj->box2InnerD280 = obj->box2D27C - (2 << 8);
    }
}

/* Sets the size (8.8 fixed point) of the contact object's first box (boxNo 0) or its second. A nonzero width,
 * depth or height is in pixels; zero takes the size from the object's part shape row, or from the 16 x 32 x 8 px
 * default when the object has no table. */
void obj_set_part_sizes(struct ContactObj *obj, u32 boxNo, u8 width, u8 depth, u8 height)
{
    const u8 *sizeRow = gTablePartRows[obj->shape294->table1E];

    if (sizeRow != NULL)
    {
        sizeRow += obj->shape294->row16 * 7;
        if (boxNo == 0)
        {
            obj->size272 = width ? width << 8 : ((((sizeRow[0] >> 3) << 1) & 0x3F) + 2) * 0x100;
            obj->zExt274 = height ? height << 8 : ((((sizeRow[0] << 3) | (sizeRow[1] >> 5)) & 0x3F) + 1) * 0x100;
            obj->size276 = depth ? depth << 8 : ((((sizeRow[1] << 1) | (sizeRow[2] >> 7)) & 0x3F) + 1) * 0x100;
        }
        else
        {
            obj->box2W278 = width ? width << 8 : ((((sizeRow[2] >> 2) << 1) & 0x3F) + 2) * 0x100;
            obj->box2H27A = height ? height << 8 : ((((sizeRow[2] << 4) | (sizeRow[3] >> 4)) & 0x3F) + 1) * 0x100;
            obj->box2D27C = depth ? depth << 8 : ((((sizeRow[3] << 2) | (sizeRow[4] >> 6)) & 0x3F) + 1) * 0x100;
        }
    }
    else
    {
        if (boxNo == 0)
        {
            obj->size272 = width ? width << 8 : 16 << 8;
            obj->zExt274 = height ? height << 8 : 32 << 8;
            obj->size276 = depth ? depth << 8 : 8 << 8;
        }
        else
        {
            obj->box2W278 = width ? width << 8 : 16 << 8;
            obj->box2H27A = height ? height << 8 : 32 << 8;
            obj->box2D27C = depth ? depth << 8 : 8 << 8;
        }
    }
}

/*
 * Carries an object along with the platform it stands on (list[obj->listIndex29]): when the
 * object is enabled, may ride (flags20D & 0x40), is not rising and is no higher than its target
 * height, it moves by the platform's offset from its target position and is set on the
 * platform's top. If their collision boxes then overlap in X and Y and the object has no link
 * yet, the platform becomes its link (link1) and counter25C is set to -1.
 */
void obj_try_ride_platform(struct ContactObj *obj, struct ContactObj **list)
{
    struct ContactObj *platform;
    s32 objLeft;
    s32 platformLeft;
    s32 overlap;
    s32 objY;
    s32 platformY;
    u16 objWidth;
    u16 platformWidth;
    u16 objDepth;
    u16 platformDepth;

    if (!(obj->flags20C & 1))
        return;
    if (obj->flags216 & 0x20)
        return;
    if (obj->listIndex29 == -1)
        return;
    if (!(obj->flags20D & 0x40))
        return;
    if (obj->counter25C > 0)
        return;
    if (obj->posZ + obj->posZB > obj->tgtZ + obj->tgtZB)
        return;
    if (obj->speed258 > 0)
        return;

    platform = list[obj->listIndex29];
    if (!(platform->flags20C & 1))
        return;

    obj->posX += platform->posX - platform->tgtX;
    obj->posY += platform->posY - platform->tgtY;
    obj->posZ = platform->posZ;
    obj->posZB = platform->posZB + platform->zExt274;

    objWidth = obj->size272;
    platformWidth = platform->size272;
    objLeft = obj->posX - (objWidth >> 1);
    platformLeft = platform->posX - (platformWidth >> 1);
    if (platformLeft < objLeft)
        overlap = platformLeft + platformWidth - objLeft;
    else
        overlap = objLeft + objWidth - platformLeft;
    if (overlap <= 0)
        return;

    objDepth = obj->size276;
    platformDepth = platform->size276;
    objY = obj->posY + obj->partOff270;
    platformY = platform->posY + platform->partOff270;
    if (platformY > objY)
        overlap = objY - (platformY - platformDepth);
    else
        overlap = platformY - (objY - objDepth);
    if (overlap <= 0)
        return;

    if ((s8)obj->link1 == -1)
    {
        obj->link1 = obj->listIndex29;
        obj->counter25C = -1;
    }
}

void obj_resolve_contacts(struct ContactObj *obj, struct ContactObj **list, u32 count, u8 flag)
{
  struct ContactObj *other;
  s32 objLeft;
  s32 objPosY;
  s32 objTopZ;
  s32 remain;
  if (!(obj->flags20C & 1))
  {
    return;
  }
  if (obj->flags216 & 0x20)
  {
    return;
  }
  if (!(CONTACT_BITS(obj)->blockedLow | CONTACT_BITS(obj)->blocked))
  {
    return;
  }
  objLeft = obj->posX - (obj->size272 >> 1);
  objPosY = obj->posY;
  objTopZ = obj->posZ;
  if ((obj->posZB > 0) || ((obj->posZB < 0) && (obj->tgtZB < 0)))
  {
    objTopZ += obj->posZB;
  }
  if (obj->flags20D & 1)
  {
    remain = count;
  }
  else
  {
    remain = 2;
  }
  for (; remain != 0; remain--, list++)
  {
    other = *list;
    if (((((obj->group54 != other->group54) && ((flag == 0) || (other->flags210 & 0x20))) && (other->flags20C & 1)) && ((!(other->flags216 & 0x20)) || (other->group54 == obj->listIndex29))) && (other->listIndex29 != obj->group54))
    {
      u8 touch;
      u16 otherW;
      u16 otherH;
      u16 objW;
      u16 objH;
      u32 sideOther;
      u32 kind;
      u32 kindOther;
      u8 ctact;
      u32 side;
      u32 dir;
      s32 otherLeft;
      s32 otherTopZ;
      s32 objY;
      s32 otherY;
      s32 objCoord; /* first the Y of the box (posY + partOff270), later tgtZ + tgtZB */
      s32 ov;
      s32 ovZ;
      s32 tgtX;
      s32 otherTgtX;
      s32 otherTgtY;
      s32 objPart;
      s32 otherPart;
      s32 v;
      if (!(other->flags20E & 0x38))
      {
        ctact = CONTACT_BITS(obj)->blockedLow & CONTACT_BITS(other)->pushes;
        touch = CONTACT_BITS(other)->blocked & CONTACT_BITS(obj)->pushesLow;
      }
      else
      {
        ctact = CONTACT_BITS(obj)->blocked & CONTACT_BITS(other)->pushes;
        touch = CONTACT_BITS(other)->blocked & CONTACT_BITS(obj)->pushes;
      }
      if (!ctact)
      {
        continue;
      }
      otherW = other->size272;
      otherLeft = other->posX - (otherW >> 1);
      objW = obj->size272;
      if (otherLeft < objLeft)
      {
        ov = (otherLeft + otherW) - objLeft;
      }
      else
      {
        ov = (objLeft + objW) - otherLeft;
      }
      if (ov <= 0)
      {
        break;
      }
      otherPart = other->partOff270;
      otherH = other->size276;
      otherY = other->posY + otherPart;
      objPart = obj->partOff270;
      objH = obj->size276;
      objCoord = objPosY + objPart;
      if (otherY > objCoord)
      {
        ov = objCoord - (otherY - otherH);
      }
      else
      {
        ov = otherY - (objCoord - objH);
      }
      if (ov <= 0)
      {
        break;
      }
      ovZ = objTopZ;
      otherTopZ = contact_base_z(other);
      if (otherTopZ <= ovZ)
      {
        ovZ = (otherTopZ + other->zExt274) - ovZ;
      }
      else
      {
        ovZ = (ovZ + obj->zExt274) - otherTopZ;
      }
      if (ovZ < 0)
      {
        break;
      }
      side = 0;
      sideOther = 0;
      kind = 0;
      kindOther = 0;
      if (obj->listIndex29 == other->group54)
      {
        kind = 2;
        kindOther = 1;
      }
      else
      {
        objCoord = obj->tgtZ + obj->tgtZB;
        if ((objCoord + obj->zExt274) <= otherTopZ)
        {
          kind = 1;
          kindOther = 2;
        }
        else
          if (objCoord >= (otherTopZ + other->zExt274))
        {
          kind = 2;
          kindOther = 1;
        }
      }
      if (kind == 2)
      {
        if (obj->listIndex29 != other->group54)
        {
          obj->posZB = (obj->posZB + ovZ) & 0xFFFFFF00;
        }
        obj->touchGroup238 = other->group54;
        obj->link1 = other->group54;
        if (obj->moveFlags2B5 & 8)
        {
          obj_stop_motion((struct FieldObj *)obj);
        }
        else
          if (obj->counter25C >= 0)
        {
          obj->counter25C = -1;
          CONTACT_BITS(obj)->change213_5 = 0;
          obj->v24C = (obj->v250 = -1);
          obj->h23E = obj->h240;
        }
      }
      else
        if (kind == 1)
      {
        if (((obj->h4C & 0x180) != 0x80) && (other->listIndex29 != obj->group54))
        {
          obj->posZB -= ovZ;
          if ((obj->counter25C >= 0) && (obj->speed258 > 0))
          {
            obj->speed258 = -obj->speed258;
          }
        }
      }
      else
      {
        s32 y = obj->tgtY;
        s32 oy = other->tgtY;
        tgtX = obj->tgtX;
        otherTgtX = other->tgtX;
        ovZ = y;
        otherTgtY = oy;
        if ((tgtX == otherTgtX) && (ovZ == otherTgtY))
        {
          dir = (u8)CONTACT_BITS(obj)->dir & 7;
          if (dir <= 1)
          {
            side = 1;
            sideOther = 4;
          }
          else
            if (dir <= 2)
          {
            side = 8;
            sideOther = 2;
          }
          else
            if (dir <= 5)
          {
            side = 4;
            sideOther = 1;
          }
          else
            if (dir <= 6)
          {
            side = 2;
            sideOther = 8;
          }
          else
          {
            side = 1;
            sideOther = 4;
          }
        }
        else
        {
          objY = y + objPart;
          if (((objY - objH) < (oy += otherPart)) && (objY > (oy - otherH)))
          {
            if (tgtX < otherTgtX)
            {
              side = 2;
              sideOther = 8;
            }
            else
            {
              side = 8;
              sideOther = 2;
            }
          }
          else
            if (ovZ > otherTgtY)
          {
            side = 1;
            sideOther = 4;
          }
          else
          {
            side = 4;
            sideOther = 1;
          }
        }
        if (side == 8)
        {
          if (obj->posX < tgtX)
          {
            v = other->posX + ((otherW + objW) >> 1);
            if (v > tgtX)
            {
              v = tgtX;
            }
            if (v > obj->posX)
            {
              obj->posX = v;
            }
          }
        }
        else
          if (side == 2)
        {
          if (obj->posX > tgtX)
          {
            v = other->posX - ((otherW + objW) >> 1);
            if (v < tgtX)
            {
              v = tgtX;
            }
            if (v < obj->posX)
            {
              obj->posX = v;
            }
          }
        }
        else
          if (side == 1)
        {
          if (obj->posY < ovZ)
          {
            v = other->posY + ((objH + otherPart) - objPart);
            if (v > ovZ)
            {
              v = ovZ;
            }
            if (v > obj->posY)
            {
              obj->posY = v;
            }
          }
        }
        else
          if (obj->posY > ovZ)
        {
          v = other->posY + ((otherPart - otherH) - objPart);
          if (v < ovZ)
          {
            v = ovZ;
          }
          if (v < obj->posY)
          {
            obj->posY = v;
          }
        }
      }
      if (ctact)
      {
        CONTACT_BITS(obj)->sides |= side;
        CONTACT_BITS(obj)->kind |= kind;
        if (((s8) obj->id0) == (-1))
        {
          obj->id0 = other->group54;
        }
        if (!(other->flags20E & 0x38))
        {
          MOVE_BITS(obj)->contactLow = 1;
        }
        else
        {
          MOVE_BITS(obj)->contact = 1;
        }
      }
      if (touch)
      {
        CONTACT_BITS(other)->sides |= sideOther;
        CONTACT_BITS(other)->kind |= kindOther;
        if (((s8) obj->id0) == (-1))
        {
          obj->id0 = other->group54;
        }
        MOVE_BITS(other)->contact = 1;
      }
    }
  }

  if (CONTACT_BITS(obj)->sides)
  {
    if (obj->moveFlags2B5 & 7)
    {
      if (obj->axisFlags2B6 & 0x40)
      {
        obj_finish_move_step((struct FieldObj *)obj);
        obj_stop_motion((struct FieldObj *)obj);
      }
    }
  }
}

u32 arc_tan2(s32 x, s32 y);

/* ContactObj.moveBits25 and flags26 as bit fields, laid over a ContactObj. */
struct StepBits
{
    u8 filler0[0x25];
    u8 b0 : 1;      /* moveBits25 */
    u8 contactLow : 1;
    u8 contact : 1;
    u8 sides : 4;   /* the sides obj_step_toward_goal found blocked: 1, 2, 4, 8 */
    u8 b7 : 1;
    u8 bit0 : 1;    /* flags26 */
    u8 onTile : 1;
    u8 side : 2;
    u8 art : 2;
    u8 hi : 2;
};

#define STEP_BITS(obj) ((struct StepBits *)(obj))

/* The same blocked-sides field as a 32-bit bit field, the way obj_step_toward_goal sets it. */
struct StepSides
{
    u8 filler0[0x25];
    u32 low : 3;
    u32 sides : 4;
    u32 b7 : 1;
};

#define STEP_SIDES(obj) ((struct StepSides *)(obj))

extern const s8 gDirStepLists[][4];

/*
 * Moves obj from posX/posY toward tgtX/tgtY and stops it at blocking map cells: for each step of
 * the direction's list it probes the cells along the edge it crosses, keeps the nearest blocking
 * edge in newX/newY, slides along the slanted corner cells (kindC 12..15) and records the blocked
 * sides in moveBits25.
 */
u32 obj_step_toward_goal(struct ContactObj *obj)
{
    s32 hBase;
    s32 hLow;
    s32 hHigh;
    s32 dir;
    s32 tgtLeft;
    s32 tgtRight;
    s32 tgtFront;
    s32 tgtBack;
    s32 tgtTop;
    s32 curLeft;
    s32 curRight;
    s32 curFront;
    s32 curBack;
    s32 curBase;
    s32 curTop;
    u32 w;
    u32 halfW;
    u32 h;
    s32 x;
    s32 y;
    s32 z;
    s32 tx;
    s32 ty;
    s32 idx;
    u32 climb;
    s32 i;

    if (!(obj->flags20C & 1))
        goto done;
    if (obj->flags216 & 0x20)
        goto done;
    if (!(obj->flags20D & 8))
        goto done;
    x = obj->posX;
    tx = obj->tgtX;
    y = obj->posY;
    ty = obj->tgtY;
    if (x == tx && y == ty)
        goto done;
    if (y == ty && x == tx)
        dir = -1;
    else
        dir = (u16)arc_tan2((s16)(ty - y), (s16)(x - tx));
    if (dir == -1)
        goto done;

    w = obj->box2W278;
    halfW = w >> 1;
    tgtLeft = obj->tgtX - halfW;
    tgtRight = tgtLeft + w;
    tgtFront = obj->tgtY - (obj->box2D27C - 0x100);
    tgtBack = obj->tgtY + 0x100;
    z = obj->tgtZ;
    climb = obj->flags20D & 0x20;
    h = obj->box2H27A;
    tgtTop = z + obj->tgtZB + h;
    curLeft = obj->posX - halfW;
    curRight = curLeft + w;
    curFront = obj->posY - (obj->box2D27C - 0x100);
    curBack = curFront + obj->box2D27C;
    curBase = obj->posZ;
    if (!climb)
        curBase += obj->posZB;
    curTop = curBase + h;
    obj->hitTile224 = NULL;
    idx = dir >> 13;
    if (dir & 0x3FFF)
        idx |= 1;
    dir = idx;

    {
    s32 pass;
    const s8 *list;
    s32 newX;
    s32 newY;
    u32 flags;
    s32 step;

    for (pass = 0; pass < 2; pass++)
    {
        list = gDirStepLists[dir];
        for (;;)
        {
            newX = obj->posX;
            newY = obj->posY;
            flags = 0;
            step = *list++;
            if (step > 3 && (pass == 0 || STEP_BITS(obj)->sides))
                break;
            switch (step)
            {
            case 0:
            {
                s32 row;
                s32 end;
                struct Tile *tile;
                s32 sub;
                s32 x0;
                s32 x1;
                s32 y1;
                s32 ok;

                i = tgtLeft / 0x1000;
                row = tgtFront / 0x1000 - pass;
                end = (tgtRight - 1) / 0x1000;
                for (; i <= end; i++)
                {
                    tile = (struct Tile *)obj_probe_tile_heights((struct LedgeObj *)obj, i, row, &hBase, &hLow, &hHigh);
                    if (pass != 0)
                    {
                        sub = 0;
                        if ((u16)tile->kindA > 3u)
                        {
                            if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                hBase += 0x400;
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                            else if ((i << 12) <= obj->posX && ((i + 1) << 12) > obj->posX)
                            {
                                if ((u16)tile->kindA == 4)
                                    hBase += obj->posX & 0xF00;
                                else if ((u16)tile->kindA == 5)
                                    hBase += 0x1000 - (obj->posX & 0xF00);
                            }
                            else
                                sub = obj->box2W278 >> 1;
                        }
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                        if ((hBase - sub > obj->tgtZ && hBase - sub > curBase)
                            || (!(obj->flags210 & 2) && hBase == obj->tgtZ && tile->kindA == 1 && tile->shape == 1))
                        {
                            s32 edge;

                            edge = (row + 1) << 12;
                            if (edge > curFront)
                            {
                                newY = edge + (obj->box2D27C - 0x100);
                                flags |= 2;
                                obj->hitTile224 = (u8 *)tile;
                                STEP_SIDES(obj)->sides |= 1;
                                break;
                            }
                        }
                    }
                    if (obj->flags210 & 0x40)
                    {
                        sub = 0;
                        if (pass != 0)
                        {
                            if ((u32)tile->kindC - 4 <= 2)
                            {
                                if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                    hHigh += 0x400;
                                else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                    sub = 0x1000;
                                else if ((i << 12) <= obj->posX && ((i + 1) << 12) > obj->posX)
                                {
                                    if ((u16)tile->kindC == 4)
                                        hHigh += obj->posX & 0xF00;
                                    else if ((u16)tile->kindC == 5)
                                        hHigh += 0x1000 - (obj->posX & 0xF00);
                                }
                                else
                                    sub = obj->box2W278 >> 1;
                            }
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                        }
                        if ((pass != 0 || tile->kindC > 7)
                            && ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase && hLow < tgtTop
                                 && hHigh - sub > obj->tgtZ)
                                || (!(obj->flags210 & 2) && hHigh == obj->tgtZ && tile->shape == 1 && tile->kindC == 1)))
                        {
                            x0 = i << 12;
                            x1 = (i + 1) << 12;
                            y1 = (row + 1) << 12;
                            if ((u16)tile->kindC == 14 && i == tgtLeft / 0x1000)
                            {
                                if (y1 - curFront - (curLeft - x0) > 0)
                                {
                                    s32 y0;
                                    s32 a;
                                    s32 b;

                                    a = curLeft - x0;
                                    y0 = y1 - 0x1000;
                                    b = curFront - y0;
                                    newX = a + (0x1000 - a - b) / 2 + x0 + (obj->box2W278 >> 1);
                                    newY = b + (0x1000 - b - a) / 2 + y0 + (obj->box2D27C - 0x100);
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 1;
                                }
                            }
                            else if ((u16)tile->kindC == 12 && i == end)
                            {
                                if (y1 - curFront - (x1 - curRight) > 0)
                                {
                                    s32 y0;
                                    s32 a;
                                    s32 b;

                                    y0 = y1 - 0x1000;
                                    a = curRight - x0;
                                    b = curFront - y0;
                                    newX = b + (a - b) / 2 + x0 - (obj->box2W278 >> 1);
                                    newY = a + (b - a) / 2 + y0 + (obj->box2D27C - 0x100);
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 1;
                                }
                            }
                            else if ((obj->flags210 & 4) || (tile->shape != 5 && tile->shape != 7))
                            {
                                ok = pass;
                                switch ((u32)tile->kindC)
                                {
                                case 8:
                                    y1 -= 0x800;
                                    ok = 1;
                                    break;
                                case 9:
                                    break;
                                case 10:
                                    x0 += 0x800;
                                    ok = 1;
                                    break;
                                case 11:
                                    x1 -= 0x800;
                                    ok = 1;
                                    break;
                                }
                                if (ok && ((x0 < tgtRight && x1 > curLeft) || (x1 > tgtLeft && x0 < curRight))
                                    && y1 <= tgtFront && y1 > curFront)
                                {
                                    newY = y1 + (obj->box2D27C - 0x100);
                                    flags |= 2;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 1;
                                }
                            }
                        }
                    }
                    if ((obj->flags20D & 0x20) && hBase < obj->tgtZ
                        && !((obj->flags210 & 1) && tile->mode & STEP_BITS(obj)->art))
                    {
                        if (hLow == -1 || hHigh != obj->tgtZ)
                        {
                            s32 edge;

                            edge = (row + 1) << 12;
                            if (edge > curFront)
                            {
                                newY = edge + (obj->box2D27C - 0x100);
                                flags |= 2;
                                obj->hitTile224 = (u8 *)tile;
                                STEP_SIDES(obj)->sides |= 1;
                                break;
                            }
                        }
                        else if (obj->flags210 & 0x40)
                        {
                            x0 = i << 12;
                            x1 = (i + 1) << 12;
                            y1 = (row + 1) << 12;
                            if ((u16)tile->kindC == 13 && i == tgtLeft / 0x1000)
                            {
                                if (y1 - curFront - (curLeft - x0) > 0)
                                {
                                    s32 y0;
                                    s32 a;
                                    s32 b;

                                    a = curLeft - x0;
                                    y0 = y1 - 0x1000;
                                    b = curFront - y0;
                                    newX = a + (0x1000 - a - b) / 2 + x0 + (obj->box2W278 >> 1);
                                    newY = b + (0x1000 - b - a) / 2 + y0 + (obj->box2D27C - 0x100);
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 1;
                                }
                            }
                            else if ((u16)tile->kindC == 15 && i == end)
                            {
                                if (y1 - curFront - (x1 - curRight) > 0)
                                {
                                    s32 y0;
                                    s32 a;
                                    s32 b;

                                    y0 = y1 - 0x1000;
                                    a = curRight - x0;
                                    b = curFront - y0;
                                    newX = b + (a - b) / 2 + x0 - (obj->box2W278 >> 1);
                                    newY = a + (b - a) / 2 + y0 + (obj->box2D27C - 0x100);
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 1;
                                }
                            }
                            else
                            {
                                switch ((u32)tile->kindC)
                                {
                                case 9:
                                    y1 -= 0x800;
                                    break;
                                case 10:
                                    x1 -= 0x800;
                                    break;
                                case 11:
                                    x0 += 0x800;
                                    break;
                                default:
                                    continue;
                                }
                                if (((x0 < tgtRight && x1 > curLeft) || (x1 > tgtLeft && x0 < curRight))
                                    && y1 <= tgtFront && y1 > curFront)
                                {
                                    newY = y1 + (obj->box2D27C - 0x100);
                                    flags |= 2;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 1;
                                }
                            }
                        }
                    }
                }
                break;
            }
            case 1:
            {
                s32 row;
                s32 end;
                struct Tile *tile;
                s32 sub;
                s32 x0;
                s32 x1;
                s32 y0;
                s32 ok;

                i = tgtLeft / 0x1000;
                row = (tgtBack - 1) / 0x1000 + pass;
                end = (tgtRight - 1) / 0x1000;
                for (; i <= end; i++)
                {
                    tile = (struct Tile *)obj_probe_tile_heights((struct LedgeObj *)obj, i, row, &hBase, &hLow, &hHigh);
                    if (pass != 0)
                    {
                        sub = 0;
                        if ((u16)tile->kindA > 3u)
                        {
                            if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                hBase += 0x400;
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                            else if ((i << 12) <= obj->posX && ((i + 1) << 12) > obj->posX)
                            {
                                if ((u16)tile->kindA == 4)
                                    hBase += obj->posX & 0xF00;
                                else if ((u16)tile->kindA == 5)
                                    hBase += 0x1000 - (obj->posX & 0xF00);
                            }
                            else
                                sub = obj->box2W278 >> 1;
                        }
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                        if ((hBase - sub > obj->tgtZ && hBase - sub > curBase)
                            || (!(obj->flags210 & 2) && hBase == obj->tgtZ && tile->kindA == 1 && tile->shape == 1))
                        {
                            s32 edge;

                            edge = row << 12;
                            if (edge < curBack)
                            {
                                newY = edge - 0x100;
                                flags |= 2;
                                obj->hitTile224 = (u8 *)tile;
                                STEP_SIDES(obj)->sides |= 4;
                                break;
                            }
                        }
                    }
                    if (obj->flags210 & 0x40)
                    {
                        sub = 0;
                        if (pass != 0)
                        {
                            if ((u32)tile->kindC - 4 <= 2)
                            {
                                if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                    hHigh += 0x400;
                                else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                    sub = 0x1000;
                                else if ((i << 12) <= obj->posX && ((i + 1) << 12) > obj->posX)
                                {
                                    if ((u16)tile->kindC == 4)
                                        hHigh += obj->posX & 0xF00;
                                    else if ((u16)tile->kindC == 5)
                                        hHigh += 0x1000 - (obj->posX & 0xF00);
                                }
                                else
                                    sub = obj->box2W278 >> 1;
                            }
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                        }
                        if ((pass != 0 || tile->kindC > 7)
                            && ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase && hLow < tgtTop
                                 && hHigh - sub > obj->tgtZ)
                                || (!(obj->flags210 & 2) && hHigh == obj->tgtZ && tile->shape == 1 && tile->kindC == 1)))
                        {
                            x0 = i << 12;
                            x1 = (i + 1) << 12;
                            y0 = row << 12;
                            if ((u16)tile->kindC == 15 && i == tgtLeft / 0x1000)
                            {
                                if ((curBack - y0) - (curLeft - x0) > 0)
                                {
                                    s32 a;
                                    s32 b;

                                    a = curBack - y0;
                                    b = curLeft - x0;
                                    newX = a + (b - a) / 2 + x0 + (obj->box2W278 >> 1);
                                    newY = b + (a - b) / 2 + y0 - 0x100;
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 4;
                                }
                            }
                            else if ((u16)tile->kindC == 13 && i == end)
                            {
                                if ((curBack - y0) - (x1 - curRight) > 0)
                                {
                                    s32 a;
                                    s32 b;

                                    a = curBack - y0;
                                    b = curRight - x0;
                                    newX = b + (0x1000 - b - a) / 2 + x0 - (obj->box2W278 >> 1);
                                    newY = a + (0x1000 - a - b) / 2 + y0 - 0x100;
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 4;
                                }
                            }
                            else if ((obj->flags210 & 4) || (tile->shape != 5 && tile->shape != 7))
                            {
                                ok = pass;
                                switch ((u32)tile->kindC)
                                {
                                case 8:
                                    break;
                                case 9:
                                    y0 += 0x800;
                                    ok = 1;
                                    break;
                                case 10:
                                    x0 += 0x800;
                                    ok = 1;
                                    break;
                                case 11:
                                    x1 -= 0x800;
                                    ok = 1;
                                    break;
                                }
                                if (ok && ((x0 < tgtRight && x1 > curLeft) || (x1 > tgtLeft && x0 < curRight))
                                    && y0 >= tgtBack && y0 < curBack)
                                {
                                    newY = y0 - 0x100;
                                    flags |= 2;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 4;
                                }
                            }
                        }
                    }
                    if ((obj->flags20D & 0x20) && hBase < obj->tgtZ
                        && !((obj->flags210 & 1) && tile->mode & STEP_BITS(obj)->art))
                    {
                        if (hLow == -1 || hHigh != obj->tgtZ)
                        {
                            s32 edge;

                            edge = row << 12;
                            if (edge < curBack)
                            {
                                newY = edge - 0x100;
                                flags |= 2;
                                obj->hitTile224 = (u8 *)tile;
                                STEP_SIDES(obj)->sides |= 4;
                                break;
                            }
                        }
                        else if (obj->flags210 & 0x40)
                        {
                            x0 = i << 12;
                            x1 = (i + 1) << 12;
                            y0 = row << 12;
                            if ((u16)tile->kindC == 12 && i == tgtLeft / 0x1000)
                            {
                                if ((curBack - y0) - (curLeft - x0) > 0)
                                {
                                    s32 a;
                                    s32 b;

                                    a = curBack - y0;
                                    b = curLeft - x0;
                                    newX = a + (b - a) / 2 + x0 + (obj->box2W278 >> 1);
                                    newY = b + (a - b) / 2 + y0 - 0x100;
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 4;
                                }
                            }
                            else if ((u16)tile->kindC == 14 && i == end)
                            {
                                if ((curBack - y0) - (x1 - curRight) > 0)
                                {
                                    s32 a;
                                    s32 b;

                                    a = curBack - y0;
                                    b = curRight - x0;
                                    newX = b + (0x1000 - b - a) / 2 + x0 - (obj->box2W278 >> 1);
                                    newY = a + (0x1000 - a - b) / 2 + y0 - 0x100;
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 4;
                                }
                            }
                            else
                            {
                                switch ((u32)tile->kindC)
                                {
                                case 8:
                                    y0 += 0x800;
                                    break;
                                case 10:
                                    x1 -= 0x800;
                                    break;
                                case 11:
                                    x0 += 0x800;
                                    break;
                                default:
                                    continue;
                                }
                                if (((x0 < tgtRight && x1 > curLeft) || (x1 > tgtLeft && x0 < curRight))
                                    && y0 >= tgtBack && y0 < curBack)
                                {
                                    newY = y0 - 0x100;
                                    flags |= 2;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 4;
                                }
                            }
                        }
                    }
                }
                break;
            }
            case 2:
            {
                s32 col;
                s32 end;
                struct Tile *tile;
                s32 sub;
                s32 x1;
                s32 y0;
                s32 y1;
                s32 ok;

                col = tgtLeft / 0x1000 - pass;
                i = tgtFront / 0x1000;
                end = (tgtBack - 1) / 0x1000;
                for (; i <= end; i++)
                {
                    tile = (struct Tile *)obj_probe_tile_heights((struct LedgeObj *)obj, col, i, &hBase, &hLow, &hHigh);
                    if (pass != 0)
                    {
                        sub = 0;
                        if ((u16)tile->kindA > 3u)
                        {
                            if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                hBase += 0x400;
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                            else if ((i << 12) <= obj->posY && ((i + 1) << 12) >= (obj->posY & ~0xFF))
                            {
                                if ((u16)tile->kindA == 6)
                                    hBase += 0x1000 - (obj->posY & 0xF00);
                                else if ((u16)tile->kindA == 4)
                                    hBase += 0x1000;
                            }
                            else
                                sub = obj->box2D27C;
                        }
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                        if ((hBase - sub > obj->tgtZ && hBase - sub > curBase)
                            || (!(obj->flags210 & 2) && hBase == obj->tgtZ && tile->kindA == 1 && tile->shape == 1))
                        {
                            s32 edge;

                            edge = (col + 1) << 12;
                            if (edge > curLeft)
                            {
                                newX = edge + (obj->box2W278 >> 1);
                                flags |= 1;
                                obj->hitTile224 = (u8 *)tile;
                                STEP_SIDES(obj)->sides |= 8;
                                break;
                            }
                        }
                    }
                    if (obj->flags210 & 0x40)
                    {
                        sub = 0;
                        if (pass != 0)
                        {
                            if ((u32)tile->kindC - 4 <= 2)
                            {
                                if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                    hHigh += 0x400;
                                else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                    sub = 0x1000;
                                else if ((i << 12) <= obj->posY && ((i + 1) << 12) >= (obj->posY & ~0xFF))
                                {
                                    if ((u16)tile->kindC == 6)
                                        hHigh += 0x1000 - (obj->posY & 0xF00);
                                    else if ((u16)tile->kindC == 4)
                                        hHigh += 0x1000;
                                }
                                else
                                    sub = obj->box2D27C;
                            }
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                        }
                        if ((pass != 0 || tile->kindC > 7)
                            && ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase && hLow < tgtTop
                                 && hHigh - sub > obj->tgtZ)
                                || (!(obj->flags210 & 2) && hHigh == obj->tgtZ && tile->shape == 1 && tile->kindC == 1)))
                        {
                            y0 = i << 12;
                            y1 = (i + 1) << 12;
                            x1 = (col + 1) << 12;
                            if ((u16)tile->kindC == 14 && i == tgtFront / 0x1000)
                            {
                                if ((x1 - curLeft) - (curFront - y0) > 0)
                                {
                                    s32 x0;
                                    s32 a;
                                    s32 b;

                                    a = curFront - y0;
                                    x0 = x1 - 0x1000;
                                    b = curLeft - x0;
                                    newX = b + (0x1000 - b - a) / 2 + (obj->box2W278 >> 1) + x0;
                                    newY = a + (0x1000 - a - b) / 2 + (obj->box2D27C - 0x100) + y0;
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 8;
                                }
                            }
                            else if ((u16)tile->kindC == 15 && i == end)
                            {
                                if ((x1 - curLeft) - (y1 - curBack) > 0)
                                {
                                    s32 x0;
                                    s32 a;
                                    s32 b;

                                    x0 = x1 - 0x1000;
                                    b = curLeft - x0;
                                    a = curBack - y0;
                                    newX = a + (b - a) / 2 + x0 + (obj->box2W278 >> 1);
                                    newY = b + (a - b) / 2 + y0 - 0x100;
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 8;
                                }
                            }
                            else if ((obj->flags210 & 4) || (tile->shape != 5 && tile->shape != 7))
                            {
                                ok = pass;
                                switch ((u32)tile->kindC)
                                {
                                case 8:
                                    y1 -= 0x800;
                                    ok = 1;
                                    break;
                                case 9:
                                    y0 += 0x800;
                                    ok = 1;
                                    break;
                                case 10:
                                    break;
                                case 11:
                                    x1 -= 0x800;
                                    ok = 1;
                                    break;
                                }
                                if (ok && ((y0 < tgtBack && y1 > curFront) || (y1 > tgtFront && y0 < curBack))
                                    && x1 <= tgtLeft && x1 > curLeft)
                                {
                                    newX = x1 + (obj->box2W278 >> 1);
                                    flags |= 1;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 8;
                                }
                            }
                        }
                    }
                    if ((obj->flags20D & 0x20) && hBase < obj->tgtZ
                        && !((obj->flags210 & 1) && tile->mode & STEP_BITS(obj)->art))
                    {
                        if (hLow == -1 || hHigh != obj->tgtZ)
                        {
                            s32 edge;

                            edge = (col + 1) << 12;
                            if (edge > curLeft)
                            {
                                newX = edge + (obj->box2W278 >> 1);
                                flags |= 1;
                                obj->hitTile224 = (u8 *)tile;
                                STEP_SIDES(obj)->sides |= 8;
                                break;
                            }
                        }
                        else if (obj->flags210 & 0x40)
                        {
                            y0 = i << 12;
                            y1 = (i + 1) << 12;
                            x1 = (col + 1) << 12;
                            if ((u16)tile->kindC == 13 && i == tgtFront / 0x1000)
                            {
                                if ((x1 - curLeft) - (curFront - y0) > 0)
                                {
                                    s32 x0;
                                    s32 a;
                                    s32 b;

                                    a = curFront - y0;
                                    x0 = x1 - 0x1000;
                                    b = curLeft - x0;
                                    newX = b + (0x1000 - b - a) / 2 + (obj->box2W278 >> 1) + x0;
                                    newY = a + (0x1000 - a - b) / 2 + (obj->box2D27C - 0x100) + y0;
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 8;
                                }
                            }
                            else if ((u16)tile->kindC == 12 && i == end)
                            {
                                if ((x1 - curLeft) - (y1 - curBack) > 0)
                                {
                                    s32 x0;
                                    s32 a;
                                    s32 b;

                                    x0 = x1 - 0x1000;
                                    b = curLeft - x0;
                                    a = curBack - y0;
                                    newX = a + (b - a) / 2 + x0 + (obj->box2W278 >> 1);
                                    newY = b + (a - b) / 2 + y0 - 0x100;
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 8;
                                }
                            }
                            else
                            {
                                switch ((u32)tile->kindC)
                                {
                                case 8:
                                    y0 += 0x800;
                                    break;
                                case 9:
                                    y1 -= 0x800;
                                    break;
                                case 10:
                                    x1 -= 0x800;
                                    break;
                                default:
                                    continue;
                                }
                                if (((y0 < tgtBack && y1 > curFront) || (y1 > tgtFront && y0 < curBack))
                                    && x1 <= tgtLeft && x1 > curLeft)
                                {
                                    newX = x1 + (obj->box2W278 >> 1);
                                    flags |= 1;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 8;
                                }
                            }
                        }
                    }
                }
                break;
            }
            case 3:
            {
                s32 col;
                s32 end;
                struct Tile *tile;
                s32 sub;
                s32 x0;
                s32 y0;
                s32 y1;
                s32 ok;

                col = (tgtRight - 1) / 0x1000 + pass;
                i = tgtFront / 0x1000;
                end = (tgtBack - 1) / 0x1000;
                for (; i <= end; i++)
                {
                    tile = (struct Tile *)obj_probe_tile_heights((struct LedgeObj *)obj, col, i, &hBase, &hLow, &hHigh);
                    if (pass != 0)
                    {
                        sub = 0;
                        if ((u16)tile->kindA > 3u)
                        {
                            if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                hBase += 0x400;
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                            else if ((i << 12) <= obj->posY && ((i + 1) << 12) >= (obj->posY & ~0xFF))
                            {
                                if ((u16)tile->kindA == 6)
                                    hBase += 0x1000 - (obj->posY & 0xF00);
                                else if ((u16)tile->kindA == 5)
                                    hBase += 0x1000;
                            }
                            else
                                sub = obj->box2D27C;
                        }
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                        if ((hBase - sub > obj->tgtZ && hBase - sub > curBase)
                            || (!(obj->flags210 & 2) && hBase == obj->tgtZ && tile->kindA == 1 && tile->shape == 1))
                        {
                            s32 edge;

                            edge = col << 12;
                            if (edge < curRight)
                            {
                                newX = edge - (obj->box2W278 >> 1);
                                flags |= 1;
                                obj->hitTile224 = (u8 *)tile;
                                STEP_SIDES(obj)->sides |= 2;
                                break;
                            }
                        }
                    }
                    if (obj->flags210 & 0x40)
                    {
                        sub = 0;
                        if (pass != 0)
                        {
                            if ((u32)tile->kindC - 4 <= 2)
                            {
                                if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                    hHigh += 0x400;
                                else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                    sub = 0x1000;
                                else if ((i << 12) <= obj->posY && ((i + 1) << 12) >= (obj->posY & ~0xFF))
                                {
                                    if ((u16)tile->kindC == 6)
                                        hHigh += 0x1000 - (obj->posY & 0xF00);
                                    else if ((u16)tile->kindC == 5)
                                        hHigh += 0x1000;
                                }
                                else
                                    sub = obj->box2D27C;
                            }
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                        }
                        if ((pass != 0 || tile->kindC > 7)
                            && ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase && hLow < tgtTop
                                 && hHigh - sub > obj->tgtZ)
                                || (!(obj->flags210 & 2) && hHigh == obj->tgtZ && tile->shape == 1 && tile->kindC == 1)))
                        {
                            y0 = i << 12;
                            y1 = (i + 1) << 12;
                            x0 = col << 12;
                            if ((u16)tile->kindC == 12 && i == tgtFront / 0x1000)
                            {
                                if ((curRight - x0) - (curFront - y0) > 0)
                                {
                                    s32 a;
                                    s32 b;

                                    a = curRight - x0;
                                    b = curFront - y0;
                                    newX = b + (a - b) / 2 + x0 - (obj->box2W278 >> 1);
                                    newY = a + (b - a) / 2 + y0 + (obj->box2D27C - 0x100);
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 2;
                                }
                            }
                            else if ((u16)tile->kindC == 13 && i == end)
                            {
                                if ((curRight - x0) - (y1 - curBack) > 0)
                                {
                                    s32 a;
                                    s32 b;

                                    a = curRight - x0;
                                    b = curBack - y0;
                                    newX = a + (0x1000 - a - b) / 2 + x0 - (obj->box2W278 >> 1);
                                    newY = b + (0x1000 - b - a) / 2 + y0 - 0x100;
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 2;
                                }
                            }
                            else if ((obj->flags210 & 4) || (tile->shape != 5 && tile->shape != 7))
                            {
                                ok = pass;
                                switch ((u32)tile->kindC)
                                {
                                case 8:
                                    y1 -= 0x800;
                                    ok = 1;
                                    break;
                                case 9:
                                    y0 += 0x800;
                                    ok = 1;
                                    break;
                                case 10:
                                    x0 += 0x800;
                                    ok = 1;
                                    break;
                                case 11:
                                    break;
                                }
                                if (ok && ((y0 < tgtBack && y1 > curFront) || (y1 > tgtFront && y0 < curBack))
                                    && x0 >= tgtRight && x0 < curRight)
                                {
                                    newX = x0 - (obj->box2W278 >> 1);
                                    flags |= 1;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 2;
                                }
                            }
                        }
                    }
                    if ((obj->flags20D & 0x20) && hBase < obj->tgtZ
                        && !((obj->flags210 & 1) && tile->mode & STEP_BITS(obj)->art))
                    {
                        if (hLow == -1 || hHigh != obj->tgtZ)
                        {
                            s32 edge;

                            edge = col << 12;
                            if (edge < curRight)
                            {
                                newX = edge - (obj->box2W278 >> 1);
                                flags |= 1;
                                obj->hitTile224 = (u8 *)tile;
                                STEP_SIDES(obj)->sides |= 2;
                                break;
                            }
                        }
                        else if (obj->flags210 & 0x40)
                        {
                            y0 = i << 12;
                            y1 = (i + 1) << 12;
                            x0 = col << 12;
                            if ((u16)tile->kindC == 15 && i == tgtFront / 0x1000)
                            {
                                if ((curRight - x0) - (curFront - y0) > 0)
                                {
                                    s32 a;
                                    s32 b;

                                    a = curRight - x0;
                                    b = curFront - y0;
                                    newX = b + (a - b) / 2 + x0 - (obj->box2W278 >> 1);
                                    newY = a + (b - a) / 2 + y0 + (obj->box2D27C - 0x100);
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 2;
                                }
                            }
                            else if ((u16)tile->kindC == 14 && i == end)
                            {
                                if ((curRight - x0) - (y1 - curBack) > 0)
                                {
                                    s32 a;
                                    s32 b;

                                    a = curRight - x0;
                                    b = curBack - y0;
                                    newX = a + (0x1000 - a - b) / 2 + x0 - (obj->box2W278 >> 1);
                                    newY = b + (0x1000 - b - a) / 2 + y0 - 0x100;
                                    flags = 3;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 2;
                                }
                            }
                            else
                            {
                                switch ((u32)tile->kindC)
                                {
                                case 8:
                                    y0 += 0x800;
                                    break;
                                case 9:
                                    y1 -= 0x800;
                                    break;
                                case 11:
                                    x0 += 0x800;
                                    break;
                                default:
                                    continue;
                                }
                                if (((y0 < tgtBack && y1 > curFront) || (y1 > tgtFront && y0 < curBack))
                                    && x0 >= tgtRight && x0 < curRight)
                                {
                                    newX = x0 - (obj->box2W278 >> 1);
                                    flags |= 1;
                                    obj->hitTile224 = (u8 *)tile;
                                    STEP_SIDES(obj)->sides |= 2;
                                }
                            }
                        }
                    }
                }
                break;
            }
            case 4:
            {
                s32 cx;
                s32 cy;
                struct Tile *tile;
                s32 sub;

                cx = tgtLeft / 0x1000 - 1;
                cy = tgtFront / 0x1000 - 1;
                if (((cx + 1) << 12) > curLeft && ((cy + 1) << 12) > curFront)
                {
                    tile = (struct Tile *)obj_probe_tile_heights((struct LedgeObj *)obj, cx, cy, &hBase, &hLow, &hHigh);
                    sub = 0;
                    if ((u16)tile->kindA > 3u)
                    {
                        if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                            hBase += 0x400;
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                    }
                    else if ((u32)tile->mode & STEP_BITS(obj)->art)
                        sub = 0x1000;
                    if (hBase - sub > obj->tgtZ && hBase - sub > curBase && ((cy + 1) << 12) > curFront)
                    {
                        newY = ((cy + 1) << 12) + (obj->box2D27C - 0x100);
                        flags |= 2;
                        obj->hitTile224 = (u8 *)tile;
                        STEP_SIDES(obj)->sides |= 1;
                        break;
                    }
                    if (obj->flags210 & 0x40)
                    {
                        sub = 0;
                        if ((u32)tile->kindC - 4 <= 2)
                        {
                            if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                hHigh += 0x400;
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                        }
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                        if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->tgtZ && hLow < curTop
                            && hHigh - sub > curBase && ((cy + 1) << 12) > curFront)
                        {
                            newY = ((cy + 1) << 12) + (obj->box2D27C - 0x100);
                            flags |= 2;
                            obj->hitTile224 = (u8 *)tile;
                            STEP_SIDES(obj)->sides |= 1;
                        }
                    }
                }
                break;
            }
            case 5:
            {
                s32 cx;
                s32 cy;
                struct Tile *tile;
                s32 sub;

                cx = (tgtRight - 0x100) / 0x1000 + 1;
                cy = tgtFront / 0x1000 - 1;
                if ((cx << 12) < curRight && ((cy + 1) << 12) > curFront)
                {
                    tile = (struct Tile *)obj_probe_tile_heights((struct LedgeObj *)obj, cx, cy, &hBase, &hLow, &hHigh);
                    sub = 0;
                    if ((u16)tile->kindA > 3u)
                    {
                        if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                            hBase += 0x400;
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                    }
                    else if ((u32)tile->mode & STEP_BITS(obj)->art)
                        sub = 0x1000;
                    if (hBase - sub > obj->tgtZ && hBase - sub > curBase && ((cy + 1) << 12) > curFront)
                    {
                        newY = ((cy + 1) << 12) + (obj->box2D27C - 0x100);
                        flags |= 2;
                        obj->hitTile224 = (u8 *)tile;
                        STEP_SIDES(obj)->sides |= 1;
                        break;
                    }
                    if (obj->flags210 & 0x40)
                    {
                        sub = 0;
                        if ((u32)tile->kindC - 4 <= 2)
                        {
                            if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                hHigh += 0x400;
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                        }
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                        if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->tgtZ && hLow < curTop
                            && hHigh - sub > curBase && ((cy + 1) << 12) > curFront)
                        {
                            newY = ((cy + 1) << 12) + (obj->box2D27C - 0x100);
                            flags |= 2;
                            obj->hitTile224 = (u8 *)tile;
                            STEP_SIDES(obj)->sides |= 1;
                        }
                    }
                }
                break;
            }
            case 6:
            {
                s32 cx;
                s32 cy;
                struct Tile *tile;
                s32 sub;

                cx = tgtLeft / 0x1000 - 1;
                cy = (tgtBack - 0x100) / 0x1000 + 1;
                if (((cx + 1) << 12) > curLeft && (cy << 12) < curBack)
                {
                    tile = (struct Tile *)obj_probe_tile_heights((struct LedgeObj *)obj, cx, cy, &hBase, &hLow, &hHigh);
                    sub = 0;
                    if ((u16)tile->kindA > 3u)
                    {
                        if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                            hBase += 0x400;
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                    }
                    else if ((u32)tile->mode & STEP_BITS(obj)->art)
                        sub = 0x1000;
                    if (hBase - sub > obj->tgtZ && hBase - sub > curBase && (cy << 12) < curBack)
                    {
                        newY = (cy << 12) - 0x100;
                        flags |= 2;
                        obj->hitTile224 = (u8 *)tile;
                        STEP_SIDES(obj)->sides |= 4;
                        break;
                    }
                    if (obj->flags210 & 0x40)
                    {
                        sub = 0;
                        if ((u32)tile->kindC - 4 <= 2)
                        {
                            if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                hHigh += 0x400;
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                        }
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                        if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->tgtZ && hLow < curTop
                            && hHigh - sub > curBase && (cy << 12) < curBack)
                        {
                            newY = (cy << 12) - 0x100;
                            flags |= 2;
                            obj->hitTile224 = (u8 *)tile;
                            STEP_SIDES(obj)->sides |= 4;
                        }
                    }
                }
                break;
            }
            case 7:
            {
                s32 cx;
                s32 cy;
                struct Tile *tile;
                s32 sub;

                cx = (tgtRight - 0x100) / 0x1000 + 1;
                cy = (tgtBack - 0x100) / 0x1000 + 1;
                if ((cx << 12) < curRight && (cy << 12) < curBack)
                {
                    tile = (struct Tile *)obj_probe_tile_heights((struct LedgeObj *)obj, cx, cy, &hBase, &hLow, &hHigh);
                    sub = 0;
                    if ((u16)tile->kindA > 3u)
                    {
                        if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                            hBase += 0x400;
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                    }
                    else if ((u32)tile->mode & STEP_BITS(obj)->art)
                        sub = 0x1000;
                    if (hBase - sub > obj->tgtZ && hBase - sub > curBase && (cy << 12) < curBack)
                    {
                        newY = (cy << 12) - 0x100;
                        flags |= 2;
                        obj->hitTile224 = (u8 *)tile;
                        STEP_SIDES(obj)->sides |= 4;
                        break;
                    }
                    if (obj->flags210 & 0x40)
                    {
                        sub = 0;
                        if ((u32)tile->kindC - 4 <= 2)
                        {
                            if ((obj->flags20D & 0x20) && !(obj->flags210 & 1))
                                hHigh += 0x400;
                            else if ((u32)tile->mode & STEP_BITS(obj)->art)
                                sub = 0x1000;
                        }
                        else if ((u32)tile->mode & STEP_BITS(obj)->art)
                            sub = 0x1000;
                        if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->tgtZ && hLow < curTop
                            && hHigh - sub > curBase && (cy << 12) < curBack)
                        {
                            newY = (cy << 12) - 0x100;
                            flags |= 2;
                            obj->hitTile224 = (u8 *)tile;
                            STEP_SIDES(obj)->sides |= 4;
                        }
                    }
                }
                break;
            }
            }
            if (flags & 1)
            {
                u32 width;

                obj->posX = newX;
                width = obj->box2W278;
                curLeft = newX - (width >> 1);
                curRight = curLeft + width;
            }
            if (flags & 2)
            {
                obj->posY = newY;
                curFront = newY - (obj->box2D27C - 0x100);
                curBack = curFront + obj->box2D27C;
            }
            if (*list == -1)
                break;
        }
    }
    }
    if (STEP_BITS(obj)->sides && (obj->moveFlags2B5 & 7) && (obj->axisFlags2B6 & 0x80))
        obj_finish_move_step((struct FieldObj *)obj);
done:
    return STEP_BITS(obj)->sides;
}
