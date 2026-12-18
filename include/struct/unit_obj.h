#ifndef GUARD_STRUCT_UNIT_OBJ_H
#define GUARD_STRUCT_UNIT_OBJ_H

#include "global.h"

struct UnitObj
{
    s8 unk0; /* variant54 of the first unit it touched (-1: none), see obj_resolve_entry_contacts */
    u8 unk1; /* variant54 of the unit it stands on */
    u8 filler2[0x4 - 0x2];
    s16 state4;
    s16 unk6; /* x in pixels (sync_levels_with_list compares it) */
    u8 filler8[0xC - 0x8];
    s32 x;
    s32 y;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 flags24;
    u8 flags25;
    u8 flags26; /* bit 1: the layer the unit is on (find_zone_offset) */
    u8 filler27[0x29 - 0x27];
    s8 unk29;
    u8 filler2A[0x2C - 0x2A];
    s16 unk2C;
    u8 filler2E[0x34 - 0x2E];
    s32 unk34; /* where it is heading (x, y) */
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    u16 unk4C;
    u8 filler4E[0x54 - 0x4E];
    u8 variant54;
    u8 filler55[0x20C - 0x55];
    u8 flags20C;
    u8 flags20D;
    u8 flags20E;
    u8 filler20F;
    u8 flags210;
    u8 filler211;
    u8 flags212;
    u8 filler213;
    u8 bits214;
    u8 filler215;
    u8 flags216; /* bit 7: id218 is one of the default sprites (0x1001, 0x1002, 0x1028) */
    u8 flags217; /* bit 0: sync_levels_with_list changed its sub's layer bits */
    u16 id218; /* body sprite id, loaded into sub by obj_set_id */
    u8 filler21A[0x21E - 0x21A];
    u16 pos21E;
    u8 filler220[0x238 - 0x220];
    s8 link238; /* list index of the unit it stands on (-1: none) */
    u8 filler239[0x242 - 0x239];
    s16 unk242;
    s16 unk244;
    u8 filler246[0x258 - 0x246];
    s32 unk258;
    s32 counter25C;
    u8 filler260[0x264 - 0x260];
    s16 unk264;
    s16 unk266;
    u8 filler268[0x26C - 0x268];
    u16 entryKey; /* 0xFFFF while entry26E is free */
    u8 entry26E; /* palette slot in entryTable the sprite holds (0xFF: none) */
    u8 filler26F;
    s16 unk270; /* box: y offset, width, height and depth (8.8) */
    u16 width272;
    u16 unk274; /* height added to unk14 + unk18 when comparing levels */
    u16 unk276;
    u16 unk278;
    u8 filler27A[0x27C - 0x27A];
    u16 unk27C;
    u8 filler27E[0x282 - 0x27E];
    u8 width282; /* overlap box width in pixels (sync_levels_with_list) */
    u8 depth283; /* overlap box depth in pixels */
    u8 filler284[0x290 - 0x284];
    u8 *layer290; /* the map its tiles are read from (tile_query) */
    struct SpriteObj *sub;
    u8 filler298[0x2B5 - 0x298];
    u8 flags2B5;
    u8 flags2B6;
    u8 filler2B7[0x334 - 0x2B7];
    void *entryTable;
    u8 filler338[0x33C - 0x338];
    u8 unk33C;
    u8 filler33D;
    u8 unk33E;
    u8 filler33F;
    u8 unk340;
    u8 filler341;
    u8 unk342;
    u8 filler343[0x346 - 0x343];
    u8 width346; /* box size in pixels (positions are 8.8) */
    u8 depth347;
    u8 filler348[0x350 - 0x348];
    u8 flags350;
    u8 flags351;
    u8 flags352; /* bits 0-5: the state's code from gAttachedSpriteCodePtrTable; bit 7: which of the pair */
    u8 flags353;
    u8 filler354;
    u8 flags355;
    u16 unk356;
    u8 flags358;
    u8 flags359;
    u8 flags35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct SlotBuf *slots;
    struct SpriteObj *aux36C;
    u16 auxId370;
    s8 auxOfs372;
    s8 auxOfs373;
    s8 auxOfs374;
    u8 filler375[0x378 - 0x375];
};

#endif // GUARD_STRUCT_UNIT_OBJ_H
