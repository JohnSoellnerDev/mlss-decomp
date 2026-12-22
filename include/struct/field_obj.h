#ifndef GUARD_STRUCT_FIELD_OBJ_H
#define GUARD_STRUCT_FIELD_OBJ_H

#include "global.h"

struct Sprite;

/* FieldObj.flags210 as bits */
struct FieldObjFlags210Bits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 unused4 : 2;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

union FieldObjFlags210Byte
{
    u8 byte;
    struct FieldObjFlags210Bits bits;
} __attribute__((packed));

/* FieldObj.flags20D as bits */
struct FieldObjFlags20DBits
{
    u8 unused0 : 4;
    u8 bit4 : 1;
    u8 b5 : 1;
    u8 unused6 : 2;
} __attribute__((packed));

union FieldObjFlags20DByte
{
    u8 byte;
    struct FieldObjFlags20DBits bits;
} __attribute__((packed));

/* A field object. Positions are fixed point (1/256 px), 0x1000 is one map cell. */
struct FieldObj
{
    u8 unk00;
    u8 unk01;
    u8 unk02; /* bits 5-7: facing */
    u8 filler3;
    s16 action; /* 1 walking, 2/3 jumping (rising, falling), else unk242/unk244's value (obj_update_state) */
    s16 screenX; /* screen position in px, from x and the camera */
    s16 screenY; /* px, from y and posZ and the camera */
    s16 unkA; /* height above the ground in px */
    s32 posX; /* x, 1/256 px */
    s32 posY; /* y, 1/256 px */
    s32 posZ; /* z (height), 1/256 px; unk18 is the jump height above it */
    s32 unk18;
    s32 unk1C;
    u32 *ptr20;
    u8 unk24; /* bits 0-2: facing direction 0-7 (unk02 = direction * 32) */
    u8 unk25;
    u8 flags26; /* bit 1: on the upper level (obj_update_cell_levels reads LevelTile.lvlB) */
    u8 filler27;
    u8 unk28;
    s8 unk29;
    u8 unk2A;
    u8 filler2B;
    s16 unk2C;
    u8 flags2E;
    u8 filler2F;
    struct StepVt *table;
    s32 tgtX;
    s32 tgtY;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    u8 unk4C; /* bits 0-2: facing direction too */
    u8 filler4D;
    u8 flags4E;
    u8 filler4F;
    u16 unk50;
    u16 unk52;
    u8 unk54;
    u8 unk55; /* the sub's default record (obj_create_sub) */
    u8 filler56[0x7E - 0x56];
    u8 flags7E;
    u8 filler7F[0xF5 - 0x7F];
    s8 unkF5;
    u8 fillerF6[0x106 - 0xF6];
    s16 unk106;
    s16 unk108;
    u8 filler10A[0x1D6 - 0x10A];
    u8 unk1D6; /* bit 0: lined up (slot_obj_flag_1d6); bits 2 and 3: see slot_obj_not_bits_2_3 */
    u8 filler1D7[0x1EC - 0x1D7];
    s32 vec1EC[3];
    u8 filler1F8[0x20C - 0x1F8];
    u8 flags20C;
    union FieldObjFlags20DByte flags20D;
    u8 flags20E;
    u8 flags20F;
    union FieldObjFlags210Byte flags210;
    u8 flags211;
    u8 flags212; /* bit 5: obj_load_part_shape has run */
    u8 flags213;
    u8 state214; /* struct StateBits214; bit 7: id218 was overridden, the old id is in nextId21A */
    u8 flags215; /* struct SlotBits; bit 0: id218 was overridden, the old id is in prevId21C */
    u8 flags216;
    u8 flags217; /* bit 0: recompute the cell levels even when not moving */
    u16 id218;
    u16 nextId21A; /* id218 to restore when state214 bit 7 is undone */
    u16 prevId21C; /* id218 to restore when flags215 bit 0 is undone */
    u16 extra21E;
    u8 anim220; /* sprite animation saved in slot 0 (obj_sync_sub_slot) */
    u8 anim221; /* sprite animation saved in slot 1 */
    u8 unk222; /* index into idTable (0xFF: use sprite 0x8006) */
    u8 unk223; /* index into extras2AC */
    u8 *hitTile; /* the map cell obj_step_toward_goal was last stopped by */
    u8 filler228[0x230 - 0x228];
    s32 unk230; /* the position obj_update_cell_levels reads the cell at (unused when < 0) */
    s32 unk234;
    s8 linkIndex;
    u8 unk239;
    s8 unk23A; /* px added to the main sprite's position (obj_update_mode wobbles it) */
    s8 unk23B;
    u8 unk23C; /* OAM priority of the overhead icon */
    u8 unk23D; /* overhead icon: 0 none, else gOamEntryTemplateTable index + 1 */
    s16 moveSpeed; /* walking speed; the air speed while jumping */
    u16 savedMoveSpeed; /* moveSpeed before the jump, restored on landing */
    s16 unk242; /* x speed per frame */
    s16 unk244; /* y speed per frame */
    u8 filler246[0x248 - 0x246];
    s32 gravity; /* taken off velocityZ each frame of a jump */
    s32 jumpStartZ; /* posZ + unk18 when the jump started */
    s32 jumpStartHeight; /* unk18 when the jump started */
    s32 jumpVelocity; /* vertical speed the jump started with */
    s32 velocityZ; /* current vertical speed, added to unk18 each frame */
    s32 jumpFrame; /* frames since the jump started, -1 = not jumping */
    u16 unk260;
    u16 jumpMoveSpeed; /* default air speed of a jump */
    s16 defaultJumpVelocity; /* default jumpVelocity (0x52C) */
    s16 defaultGravity; /* default gravity (0x75) */
    u16 pending268; /* defaultGravity to restore (obj_set_limit) */
    u8 filler26A[0x26C - 0x26A];
    u16 spriteId; /* sprite key for entry: 0xFFFF while the entry is free */
    u8 entry; /* sprite entry from sprite_alloc (see obj_alloc_entry), 0xFF = none */
    u8 filler26F;
    s16 boxOfsY; /* collision box Y offset from posY (8.8 fixed point px) */
    u16 boxWidth; /* collision box (8.8 fixed point px): X width */
    u16 boxHeight; /* collision box: Z height */
    u16 boxDepth; /* collision box: Y depth */
    u16 width; /* second box (8.8 fixed point px): X width; used for the ceiling probes */
    u16 box2Height; /* second box: Z height */
    u16 height; /* second box: Y depth */
    /* second box width, 8 px narrower unless flags20E & 0x38; used for the floor probes */
    u16 box2InnerWidth;
    u16 box2InnerDepth; /* second box depth, 2 px shallower unless flags20E & 0x38 */
    u8 unk282; /* width in whole px */
    u8 unk283; /* height in whole px */
    u8 filler284[0x290 - 0x284];
    void *owner; /* the map its cells are read from (tile_ptr_at) */
    struct Sprite *sub;
    u8 subSave[14]; /* struct SubSpriteSave */
    u8 filler2A6[0x2A8 - 0x2A6];
    const u16 *idTable; /* sprite ids, picked by unk222 (obj_create_sub) */
    const u16 *extras2AC; /* extra21E values, picked by unk223 */
    u8 *moveTable;
    u8 unk2B4;
    u8 moveFlags2B5;
    u8 flags2B6;
    u8 flags2B7;
    u8 flags2B8;
    u8 filler2B9[0x2BC - 0x2B9];
    s32 moveStartX;
    s32 moveStartY;
    s32 moveStartZ;
    u8 filler2C8[0x2CC - 0x2C8];
    s32 moveDestX;
    s32 moveDestY;
    s32 moveDestZ;
    s16 moveStepX;
    s16 moveStepY;
    s16 moveStepZ;
    u16 moveTime;
    u16 moveDuration;
    u8 filler2E2[0x2E4 - 0x2E2];
    s32 pivotX;
    s32 pivotY;
    s32 pivotZ;
    s32 arcAngle; /* how far to swing, 8.8 angle units */
    s32 arcPos; /* how far it has swung */
    s16 arcStep;
    u16 axisACur;
    u16 axisBCur;
    u16 axisCCur;
    u16 axisDCur;
    u16 axisATarget;
    u16 axisBTarget;
    u16 axisCTarget;
    u16 axisDTarget;
    u16 axisAStep;
    u16 axisBStep;
    u16 axisCStep;
    u16 axisDStep;
    u16 axisACount;
    u16 axisBCount;
    u16 axisCCount;
    u16 axisDCount;
    u16 axisASpeed;
    u16 axisBSpeed;
    u16 axisCSpeed;
    u16 axisDSpeed;
    /* rotation tween (axis E of field/obj_move.c's tweens, mode in flags2B6 bits 4-5) base: sub->unk0C
     * (rotation) when it started */
    s16 axisEBase;
    s16 axisEStep; /* step per frame (TWEEN_STEP) */
    u8 filler326[0x328 - 0x326];
    s32 axisETarget; /* target offset from the base, 8.8 */
    s32 axisEOffset; /* current offset */
    u16 axisECount; /* frames run */
    u16 axisESpeed; /* frames to take (TWEEN_TIMED) */
    void *table334; /* menu table holding the sprite entry states (menu_entry_mark_1 / _2) */
    struct FieldData *data;
    u8 unk33C;
    u8 unk33D;
    u8 unk33E;
    u8 unk33F;
    u8 unk340;
    u8 unk341;
    u8 unk342;
    s8 unk343;
    u8 unk344;
    s8 unk345;
    u8 unk346;
    u8 unk347;
    u8 filler348[0x350 - 0x348];
    u8 unk350;
    u8 unk351;
    u8 unk352;
    u8 unk353;
    u8 unk354;
    u8 unk355;
    u16 unk356;
    u8 unk358;
    u8 unk359;
    u8 unk35A;
    u8 unk35B;
    u8 filler35C[0x362 - 0x35C];
    u16 unk362;
    u16 unk364;
    u8 filler366[0x368 - 0x366];
    struct FieldSpr16 *unk368;
    struct Sprite *attr;
    u16 attrSpriteId;
    u8 attrOfsX; /* s8: attr sprite's x, y and depth relative to the main sprite */
    u8 attrOfsY;
    u8 attrOfsDepth;
    u8 filler375[0x378 - 0x375];
    /* attr sprite state kept while the sprite is gone (obj_copy_sprite_attrs saves it) bit 0 valid, 1 attr
     * 0x11 bit 6, 2-3/4-5 attr 0x1F bits 0-1/2-3, 6-7 attr 0x12 bits 1-2 */
    u8 savedAttrFlags;
    u8 savedAttrFlags2; /* bits 0-1: attr 0x12 bits 3-4 */
    u8 filler37A;
    u8 savedAnim;
    u8 savedFrame;
    u8 filler37D;
    u16 savedAttr2A;
    u16 savedAttr2C;
    u16 savedAttr04;
    u16 savedAttr06;
    u8 filler386[0x388 - 0x386];
};

#endif // GUARD_STRUCT_FIELD_OBJ_H
