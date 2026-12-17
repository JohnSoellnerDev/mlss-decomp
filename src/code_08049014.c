#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/bits1_f.h"
#include "struct/stage_bits.h"
#include "struct/bit2_byte.h"
#include "struct/bit6_byte.h"
#include "field/obj_boxes.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "gfx/sprite_parts.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"

struct SlotBuf
{
    u8 value;
    u8 prev;
    u8 filler2[0x0E];
    u8 pair[2];
    u8 unk12;
    s8 unk13;
    u8 filler14[2];
    u8 unk16;
};

struct Flag7Byte
{
    u8 lo7 : 7;
    u8 bit7 : 1;
};

// UnitObj.state4: what the unit is doing; picks its animation.
enum UnitState
{
    UNIT_STATE_STAND = 0,
    UNIT_STATE_WALK = 1, // velocity unk242/unk244 not zero
    UNIT_STATE_AIR_UP = 2, // in the air (counter25C >= 0), unk14 + unk18 >= unk3C + unk40
    UNIT_STATE_AIR_DOWN = 3, // in the air, below that
    UNIT_STATE_4 = 4, // stage 4 (obj_enter_stage4), sprite 0x103B/0x103C/0x1052
    UNIT_STATE_5 = 5, // obj_enter_stage4_slot
    UNIT_STATE_A = 0xA, // obj_enter_stage4_aux
};

struct Bit4Byte
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct Bits350
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Lo6Byte
{
    u8 lo6 : 6;
    u8 rest : 2;
};

struct Lo3Byte
{
    u8 lo3 : 3;
    u8 rest : 5;
};

struct Mode12Byte
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct Bits6Low
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 rest : 2;
};

struct Lo4Hi2Byte
{
    u8 lo4 : 4;
    u8 hi2 : 2;
    u8 rest : 2;
};

struct SpriteObj
{
    u16 posX;
    u16 posY;
    u8 filler4[0xA];
    u16 unkE;
    u8 filler10;
    u8 flags11;
    u8 flags12;
    u8 filler13[0x1C - 0x13];
    u16 unk1C;
    u8 unk1E;
    u8 flags1F;
};

/* SpriteObj.flags1F as sync_levels_with_list reads it: two 2-bit layer levels, byte-wide. */
struct LevelBits
{
    u8 lo : 2;
    u8 hi : 2;
    u8 rest : 4;
} __attribute__((packed));
#define SPRITE_LEVELS(sprite) ((struct LevelBits *)&(sprite)->flags1F)

struct UnitObj
{
    s8 unk0;            /* variant54 of the first unit it touched (-1: none), see obj_resolve_entry_contacts */
    u8 unk1;            /* variant54 of the unit it stands on */
    u8 filler2[4 - 2];
    s16 state4;
    s16 unk6;           /* x in pixels (sync_levels_with_list compares it) */
    u8 filler8[0xC - 8];
    s32 x;
    s32 y;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 flags24;
    u8 flags25;
    u8 flags26;         /* bit 1: the layer the unit is on (find_zone_offset) */
    u8 filler27[0x29 - 0x27];
    s8 unk29;
    u8 filler2A[0x2C - 0x2A];
    s16 unk2C;
    u8 filler2E[0x34 - 0x2E];
    s32 unk34;          /* where it is heading (x, y) */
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
    u8 flags216;        /* bit 7: id218 is one of the default sprites (0x1001, 0x1002, 0x1028) */
    u8 flags217;        /* bit 0: sync_levels_with_list changed its sub's layer bits */
    u16 id218;          /* body sprite id, loaded into sub by obj_set_id */
    u8 filler21A[0x21E - 0x21A];
    u16 pos21E;
    u8 filler220[0x238 - 0x220];
    s8 link238;         /* list index of the unit it stands on (-1: none) */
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
    u16 entryKey;       /* 0xFFFF while entry26E is free */
    u8 entry26E;        /* palette slot in entryTable the sprite holds (0xFF: none) */
    u8 filler26F;
    s16 unk270;         /* box: y offset, width, height and depth (8.8) */
    u16 width272;
    u16 unk274;         /* height added to unk14 + unk18 when comparing levels */
    u16 unk276;
    u16 unk278;
    u8 filler27A[2];
    u16 unk27C;
    u8 filler27E[0x282 - 0x27E];
    u8 width282;        /* overlap box width in pixels (sync_levels_with_list) */
    u8 depth283;        /* overlap box depth in pixels */
    u8 filler284[0x290 - 0x284];
    u8 *layer290;       /* the map its tiles are read from (tile_query) */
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
    u8 width346;        /* box size in pixels (positions are 8.8) */
    u8 depth347;
    u8 filler348[0x350 - 0x348];
    u8 flags350;
    u8 flags351;
    u8 flags352;        /* bits 0-5: the state's code from gAttachedSpriteCodePtrTable; bit 7: which of the pair */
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
};

extern u8 *gAttachedSpriteCodePtrTable[];
extern u8 gAuxOffsetTable[];

/* UnitObj.flags20C: bit 0 set while the unit takes part in contacts, bit 5 when it pushes the
   units it runs into, bit 6 when they can push it. */
struct PushBits
{
    u8 active : 1;
    u8 lo4 : 4;
    u8 pushes : 1;
    u8 pushable : 1;
    u8 bit7 : 1;
} __attribute__((packed));

/* UnitObj.flags20D bits 0 and 1: pushed by and pushing the units of flags20E bits 3-5. */
struct PushBits20D
{
    u8 pushable : 1;
    u8 pushes : 1;
    u8 rest : 6;
} __attribute__((packed));

/* The same bits as obj_resolve_entry_contacts' entry check reads them: can anything push the
   unit at all (flags20C bit 6 or flags20D bit 0)? */
struct Pushable20C
{
    u32 lo6 : 6;
    u32 pushable : 1;
    u32 bit7 : 1;
} __attribute__((packed));

struct Pushable20D
{
    u32 pushable : 1;
    u32 rest : 7;
} __attribute__((packed));

/* UnitObj.flags24: bits 0-2 the facing, bits 3-6 the sides it was pushed from (1, 2, 4, 8). */
struct SideBits24
{
    u32 dir : 3;
    u32 side : 4;
    u32 hi1 : 1;
} __attribute__((packed));

/* UnitObj.flags25: bit 1 set when it touched another unit, bit 2 when that one was an object
   with flags20E bits 3-5 set. */
struct TouchBits25
{
    u8 lo1 : 1;
    u8 touched : 1;
    u8 touchedObj : 1;
    u8 rest : 5;
} __attribute__((packed));

/* UnitObj.flags24 read as a halfword: bits 7-8 how it touches the unit above or below it
   (1: from below, 2: on top of it). */
struct VertBits24
{
    u32 lo : 7;
    u32 vert : 2;
    u32 hi : 7;
} __attribute__((packed, aligned(2)));

/* UnitObj.flags24 as a halfword: bits 0-2 the facing, bits 3-6 the sides it was pushed from
   (1, 2, 4, 8), bits 7-8 how it touches the unit above or below it (1: from below, 2: on top). */
struct ContactSides
{
    u16 dir : 3;
    u16 side : 4;
    u16 vert : 2;
    u16 rest : 7;
};

/* The bottom of the unit's box: unk14, moved by unk18 while that is above 0 (or below 0 while
   unk40 is too). */
static inline s32 obj_box_bottom(struct UnitObj *obj)
{
    s32 z = obj->unk14;

    if (obj->unk18 > 0 || (obj->unk18 < 0 && obj->unk40 < 0))
        z += obj->unk18;
    return z;
}

/* The objects in obj_resolve_entry_contacts' list: one with flags20E bits 3-5 == 3 carries
   another one at 0x344. */
struct ContactLink
{
    u8 filler0[0x344];
    struct UnitObj *next;
};

typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
typedef union __attribute__((packed)) { struct SlotFlag flag; u8 value; } SlotFlagArg __attribute__((transparent_union));
void *tile_query(u8 *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC, SlotFlagArg adjust, ByteArg flag);

/* One zone of a table find_zone_offset searches: a box in tiles, the layer it is on and the
   direction class it wants; flagsA bit 1 marks the table's last entry. */
struct ZoneEntry
{
    u8 x0;
    u8 y0;
    u8 x1;
    u8 y1;
    u8 bit0 : 1;
    u8 dir : 3;
    u8 layer : 1;
    u8 rest : 3;
    u8 filler5[5];
    u8 flagsA;
    u8 fillerB;
};

extern const u16 gTableCornerMask;
extern const u8 gTableDirClass[];

/* Switches the unit's body sprite to `spriteId` (nothing to do when it already has it): gives back
   the palette slot the old sprite held, flags the default sprites (0x1001, 0x1002, 0x1028) in
   flags216 bit 7, loads the sprite into obj->sub, packs its unk1E/unk1C into pos21E and refreshes
   the animation state. */
void obj_set_id(struct UnitObj *obj, u16 spriteId)
{
    u32 isDefault;

    if (obj->id218 != spriteId)
    {
        obj->id218 = spriteId;
        if (obj->entry26E != 0xFF)
        {
            menu_entry_refresh(obj->entryTable, obj->entry26E, 0);
            obj->entryKey = 0xFFFF;
            obj->entry26E = 0xFF;
        }
        isDefault = (u16)(obj->id218 - 0x1001) <= 1 || obj->id218 == 0x1028;
        ((struct Flag7Byte *)&obj->flags216)->bit7 = isDefault;
        setup_obj_10bc((struct ObjNode *)obj->sub, 0, obj->id218, 1, -1, -1, -1, -1);
        obj->pos21E = ((obj->sub->unk1E >> 4) + 1) << 12 | obj->sub->unk1C;
        obj_refresh_anim_state((struct FieldObj *)obj, 1, -1, -1);
    }
}

// Picks the unit's state from its motion: standing or walking on the ground, rising or coming down
// in the air. With switchStage set (and flags2B5's low nibble clear) a unit in the air goes to
// state 4 and stage 5 instead, and one with unk2C == 4 gets its default sprite set and stage 3.
void flags_obj_update_stage(struct UnitObj *obj, u8 switchStage)
{
    u32 spriteId;

    if (!(obj->flags20C & 1))
        return;
    if (obj->flags216 & 0x20)
        return;
    if (obj->counter25C >= 0)
    {
        if (switchStage != 0 && (obj->flags2B5 & 0xF) == 0)
        {
            obj->state4 = UNIT_STATE_4;
            if (obj->variant54 == 0)
                spriteId = (obj->flags35B & 8) ? 0x103C : 0x103B;
            else
                spriteId = 0x1052;
            obj_set_id(obj, spriteId);
            if (((struct StageBits *)&obj->bits214)->stage != 4)
                ((struct StageBits *)&obj->bits214)->stage = 5;
        }
        else
        {
            if (obj->unk14 + obj->unk18 >= obj->unk3C + obj->unk40)
                obj->state4 = UNIT_STATE_AIR_UP;
            else
                obj->state4 = UNIT_STATE_AIR_DOWN;
        }
    }
    else
    {
        if (obj->unk242 != 0)
            obj->state4 = UNIT_STATE_WALK;
        else if (obj->unk244 != 0)
            obj->state4 = UNIT_STATE_WALK;
        else
            obj->state4 = UNIT_STATE_STAND;
    }
    if (switchStage == 0)
        return;
    if (obj->flags2B5 & 0xF)
        return;
    if (obj->unk2C != 4)
        return;
    if (obj->state4 == UNIT_STATE_4)
        return;
    if (obj->variant54 == 0)
        spriteId = (obj->flags35B & 8) ? 0x1028 : 0x1001;
    else
        spriteId = 0x1002;
    obj_set_id(obj, spriteId);
    ((struct StageBits *)&obj->bits214)->stage = 3;
}

// Puts the bro in stage 4 and state UNIT_STATE_4: on entering it, body sprite 0x103B for Mario
// (variant54 0; 0x103C with flags35B bit 3) or 0x1052 for Luigi; already in it, the animation
// state is refreshed if the sprite's flags12 bit 4 is set. Then starts the motion toward
// (unk264, unk266), sets flags355 and queues sound 0xD7 (set_slot_value).
void obj_enter_stage4(struct UnitObj *obj)
{
    u32 spriteId;

    ((struct StageBits *)&obj->bits214)->stage = 4;
    if (obj->state4 != UNIT_STATE_4)
    {
        if (obj->variant54 == 0)
            spriteId = (obj->flags35B & 8) ? 0x103C : 0x103B;
        else
            spriteId = 0x1052;
        obj_set_id(obj, spriteId);
    }
    else
    {
        if (obj->sub->flags12 & 0x10)
            obj_refresh_anim_state((struct FieldObj *)obj, 1, -1, -1);
    }
    obj_init_motion((struct FieldObj *)obj, obj->unk264, obj->unk266, -1);
    obj->flags355 = 1;
    obj->state4 = UNIT_STATE_4;
    set_slot_value(0xD7, -1);
}

// Called for a unit whose flags35A bit 2 is set. If it is a stage-3 body sprite already (0x103E for
// Mario, 0x1053 for Luigi), it goes to stage 3 with the default sprite for its variant (0x1028 or
// 0x1001 for Mario by flags35B bit 3, 0x1002 for Luigi). Either way the flag is cleared.
void obj_update_stage3_id(struct UnitObj *obj)
{
    u32 spriteId;

    if (obj->variant54 == 0)
    {
        if (obj->id218 == 0x103E)
            goto setDefault;
    }
    if (obj->variant54 != 1)
        goto done;
    if (obj->id218 != 0x1053)
        goto done;
setDefault:
    ((struct StageBits *)&obj->bits214)->stage = 3;
    if (obj->variant54 == 0)
        spriteId = (obj->flags35B & 8) ? 0x1028 : 0x1001;
    else
        spriteId = 0x1002;
    obj_set_id(obj, spriteId);
done:
    ((struct Bit2Byte *)&obj->flags35A)->bit2 = 0;
}

// Puts the bro in stage 4 and state 5 (UNIT_STATE_5): body sprite 0x1025 for Mario (variant54 0;
// 0x1029 with flags35B bit 3) or 0x103F for Luigi, sprite mode 1, sound 0x3C (set_slot_value
// queues the song; both branches of `flag` play the same one), then sets flags212 bit 6 and
// clears flags359 bit 4 and flags353 bit 2.
void obj_enter_stage4_slot(struct UnitObj *obj, u8 flag)
{
    u32 spriteId;
    struct SpriteObj *sub;

    ((struct StageBits *)&obj->bits214)->stage = 4;
    if (obj->variant54 == 0)
        spriteId = (obj->flags35B & 8) ? 0x1029 : 0x1025;
    else
        spriteId = 0x103F;
    obj_set_id(obj, spriteId);
    sub = obj->sub;
    ((struct Mode12Byte *)&sub->flags12)->mode = 1;
    if (flag == 0)
        set_slot_value(0x3C, -1);
    else
        set_slot_value(0x3C, -1);
    obj->state4 = UNIT_STATE_5;
    ((struct Bit6Byte *)&obj->flags212)->bit6 = 1;
    ((struct Bit4Byte *)&obj->flags359)->bit4 = 0;
    ((struct Bit2Byte *)&obj->flags353)->bit2 = 0;
}

// Puts the bro in stage 4 and state UNIT_STATE_A: body sprite 0x1026 for Mario (variant54 0;
// 0x102A with flags35B bit 3) or 0x1040 for Luigi, and shows the attached sprite (0x1059 / 0x105A,
// offset set 1 when the unit's slot value is 0xB, else 0). Queues the looping sound 0x157 for
// Mario or 0x87 for Luigi (obj_enter_stage3_unlink stops it), clears flags355 and flags359 bit 4.
void obj_enter_stage4_aux(struct UnitObj *obj)
{
    u32 spriteId;
    u32 offsetSet;
    u32 song;
    u8 *variant;
    u32 isLuigi;

    ((struct StageBits *)&obj->bits214)->stage = 4;
    if (obj->variant54 == 0)
        spriteId = (obj->flags35B & 8) ? 0x102A : 0x1026;
    else
        spriteId = 0x1040;
    obj_set_id(obj, spriteId);
    offsetSet = 0;
    if (obj->slots->value == 0xB)
        offsetSet = 1;
    obj_setup_aux_sprite(obj, offsetSet);
    variant = &obj->variant54;
    isLuigi = *variant;
    song = 0x87;
    if (isLuigi == 0)
        song += 0xD0;
    set_slot_value(song, -1);
    obj->state4 = UNIT_STATE_A;
    obj->flags355 = 0;
    ((struct Bit4Byte *)&obj->flags359)->bit4 = 0;
}

/* Moves obj to stage 3: sets the stage bits, unlinks its aux sprite from the sprite list, picks the
   sprite id (0x1028 for a flagged unit with variant 0, 0x1001 for the rest of variant 0, 0x1002
   otherwise), stops the two sounds that belong to its variant and resets its state to UNIT_STATE_STAND. */
void obj_enter_stage3_unlink(struct UnitObj *obj)
{
    u32 spriteId;
    u32 songFirst;
    u32 songSecond;
    u8 *variant;
    u32 v;

    ((struct StageBits *)&obj->bits214)->stage = 3;
    unlink_d54((struct ObjNode *)obj->aux36C);
    if (obj->variant54 == 0)
        spriteId = (obj->flags35B & 8) ? 0x1028 : 0x1001;
    else
        spriteId = 0x1002;
    obj_set_id(obj, spriteId);
    variant = &obj->variant54;
    v = *variant;
    songFirst = 0x87;
    if (v == 0)
        songFirst += 0xD0;
    sound_stop_song(songFirst);
    if (*variant == 0)
        songSecond = 0x158;
    else
        songSecond = 0x156;
    sound_stop_song(songSecond);
    obj->state4 = UNIT_STATE_STAND;
}

/* Sets up the unit's attached sprite (aux36C) as the aux sprite for its variant (0x1059 or 0x105A),
 * places it at the unit sprite's position plus the offset for the unit's facing from the offset set
 * offsetSet in gAuxOffsetTable, and starts it in animation mode 0. */
void obj_setup_aux_sprite(struct UnitObj *obj, u32 offsetSet)
{
    u8 *offsets;

    obj->auxId370 = obj->variant54 == 0 ? 0x1059 : 0x105A;
    setup_obj_10bc((struct ObjNode *)obj->aux36C, 0, obj->auxId370, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->aux36C, 0, -1, (void (*)(void *, s32))0, 0);
    obj_queue_update((struct ObjNode *)obj->aux36C);
    offsets = gAuxOffsetTable + offsetSet * 24;
    ((struct Bit0Byte *)&obj->flags353)->bit0 = 1;
    obj->auxOfs372 = offsets[((u32)obj->flags24 << 29 >> 29) * 3];
    obj->auxOfs373 = offsets[((u32)obj->flags24 << 29 >> 29) * 3 + 1];
    obj->auxOfs374 = offsets[((u32)obj->flags24 << 29 >> 29) * 3 + 2];
    ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
    ((struct Bits1F *)&obj->aux36C->flags1F)->b01 = ((u32)obj->sub->flags1F << 30) >> 30;
    ((struct Bits1F *)&obj->aux36C->flags1F)->b23 = (obj->sub->flags1F & 0xC) >> 2;
    obj->aux36C->posX = obj->auxOfs372 + obj->sub->posX;
    obj->aux36C->posY = obj->auxOfs373 + obj->sub->posY;
    obj->aux36C->unkE = obj->auxOfs374 + obj->sub->unkE;
    ((struct Mode12Byte *)&obj->aux36C->flags12)->mode = 0;
}

/* Shows sprite 0x1045 (animation 1) as the unit's attached sprite (aux36C): it takes bits 0-3 of the
 * unit's sprite's flags1F and sits at the unit sprite's position, offset by (0, 0, -4), animation
 * mode 2 (stop at the end). */
void obj_setup_aux_1045(struct UnitObj *obj)
{
    struct SpriteObj *aux;
    u32 bits01;
    u32 bits23;

    obj->auxId370 = 0x1045;
    setup_obj_10bc((struct ObjNode *)obj->aux36C, 0, 0x1045, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->aux36C, 1, -1, (void (*)(void *, s32))0, 0);
    obj_queue_update((struct ObjNode *)obj->aux36C);
    ((struct Bit0Byte *)&obj->flags353)->bit0 = 1;
    obj->auxOfs372 = 0;
    obj->auxOfs373 = 0;
    obj->auxOfs374 = -4;
    ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
    aux = obj->aux36C;
    bits01 = ((u32)obj->sub->flags1F << 30) >> 30;
    aux->flags1F = (aux->flags1F & ~3) | bits01;
    aux = obj->aux36C;
    bits23 = obj->sub->flags1F & 0xC;
    ((struct Bits1F *)&aux->flags1F)->b23 = bits23 >> 2;
    /* the offsets aren't added here: the sprite starts right on the unit's sprite */
    obj->aux36C->posX = obj->sub->posX;
    obj->aux36C->posY = obj->sub->posY;
    obj->aux36C->unkE = obj->sub->unkE;
    ((struct Mode12Byte *)&obj->aux36C->flags12)->mode = 2;
}

/* Shows sprite 0x1054 as the unit's attached sprite (aux36C): it takes bits 0-3 of the unit's sprite's
 * flags1F and sits at the unit sprite's position, offset by (0, -16, -4). */
void obj_setup_aux_1054(struct UnitObj *obj)
{
    struct SpriteObj *aux;
    u32 bits01;
    u32 bits23;
    u32 flags;

    obj->auxId370 = 0x1054;
    setup_obj_10bc((struct ObjNode *)obj->aux36C, 0, 0x1054, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->aux36C, 0, -1, (void (*)(void *, s32))0, 0);
    obj_queue_update((struct ObjNode *)obj->aux36C);
    ((struct Bit0Byte *)&obj->flags353)->bit0 = 1;
    obj->auxOfs372 = 0;
    obj->auxOfs373 = -16;
    obj->auxOfs374 = -4;
    ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
    aux = obj->aux36C;
    bits01 = ((u32)obj->sub->flags1F << 30) >> 30;
    aux->flags1F = (aux->flags1F & ~3) | bits01;
    aux = obj->aux36C;
    bits23 = obj->sub->flags1F & 0xC;
    flags = aux->flags1F;
    flags = (flags & ~0xC) | bits23;
    aux->flags1F = flags;
    obj->aux36C->posX = obj->auxOfs372 + obj->sub->posX;
    obj->aux36C->posY = obj->auxOfs373 + obj->sub->posY;
    obj->aux36C->unkE = obj->auxOfs374 + obj->sub->unkE;
    ((struct Mode12Byte *)&obj->aux36C->flags12)->mode = 0;
}

/* Shows sprite 0x8004 as the unit's attached sprite (aux36C): it takes bits 0-3 of the unit's sprite's
 * flags1F and sits at the unit sprite's position, offset by (0, -32, -4). */
void obj_setup_aux_8004(struct UnitObj *obj)
{
    struct SpriteObj *aux;
    u32 bits01;
    u32 bits23;
    u32 flags;

    obj->auxId370 = 0x8004;
    setup_obj_10bc((struct ObjNode *)obj->aux36C, 0, 0x8004, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->aux36C, 0, -1, (void (*)(void *, s32))0, 0);
    obj_queue_update((struct ObjNode *)obj->aux36C);
    ((struct Bit0Byte *)&obj->flags353)->bit0 = 1;
    obj->auxOfs372 = 0;
    obj->auxOfs373 = -32;
    obj->auxOfs374 = -4;
    ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
    aux = obj->aux36C;
    bits01 = ((u32)obj->sub->flags1F << 30) >> 30;
    aux->flags1F = (aux->flags1F & ~3) | bits01;
    aux = obj->aux36C;
    bits23 = obj->sub->flags1F & 0xC;
    flags = aux->flags1F;
    flags = (flags & ~0xC) | bits23;
    aux->flags1F = flags;
    obj->aux36C->posX = obj->auxOfs372 + obj->sub->posX;
    obj->aux36C->posY = obj->auxOfs373 + obj->sub->posY;
    obj->aux36C->unkE = obj->auxOfs374 + obj->sub->unkE;
    ((struct Mode12Byte *)&obj->aux36C->flags12)->mode = 0;
}

/* Shows sprite 0x800B (bank 2, animation 2) as the unit's attached sprite (aux36C), unlinked from the
 * body (flags353 bit 0 clear) and with no offset: it takes bits 0-3 of the unit's sprite's flags1F and
 * sits at the unit sprite's position, animation mode 2 (stop at the end). */
void attach_sprite_setup(struct UnitObj *obj)
{
    struct SpriteObj *aux;
    u32 bits01;
    u32 bits23;

    obj->auxId370 = 0x800B;
    setup_obj_10bc((struct ObjNode *)obj->aux36C, 2, 0x800B, 1, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->aux36C, 2, -1, (void (*)(void *, s32))0, 0);
    obj_queue_update((struct ObjNode *)obj->aux36C);
    ((struct Bit0Byte *)&obj->flags353)->bit0 = 0;
    obj->auxOfs372 = 0;
    obj->auxOfs373 = 0;
    obj->auxOfs374 = 0;
    ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
    aux = obj->aux36C;
    bits01 = ((u32)obj->sub->flags1F << 30) >> 30;
    ((struct Bits1F *)&aux->flags1F)->b01 = bits01;
    aux = obj->aux36C;
    bits23 = obj->sub->flags1F & 0xC;
    ((struct Bits1F *)&aux->flags1F)->b23 = bits23 >> 2;
    obj->aux36C->posX = obj->sub->posX;
    obj->aux36C->posY = obj->sub->posY;
    obj->aux36C->unkE = obj->sub->unkE;
    ((struct Mode12Byte *)&obj->aux36C->flags12)->mode = 2;
}

/* Mode 0: shows the attached sprite 0x800B (bank 2) with animation `anim`, unlinked from the body
   (flags353 bit 0 clear), copying the body sprite's flags1F bits 0-3 and unkE. Mode 1: copies the
   body sprite's fields back (obj_copy_sub_fields), restores unk356 from id218 and the facing from
   flags24, and sets the unit's own sprite id (0x104B for variant units, else 0x103D or 0x1032 by
   flags35B bit 3). */
void attach_sprite_mode(struct UnitObj *obj, u32 mode, u32 anim)
{
    struct SpriteObj *aux;
    u32 bits23;
    u32 facing;
    u32 spriteId;

    switch (mode)
    {
    case 0:
        obj->auxId370 = 0x800B;
        setup_obj_10bc((struct ObjNode *)obj->aux36C, 2, 0x800B, 1, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)obj->aux36C, anim, -1, (void (*)(void *, s32))0, mode);
        obj_queue_update((struct ObjNode *)obj->aux36C);
        ((struct Bit0Byte *)&obj->flags353)->bit0 = 0;
        ((struct Bit6Byte *)&obj->aux36C->flags11)->bit6 = 0;
        aux = obj->aux36C;
        ((struct Bits1F *)&aux->flags1F)->b01 = ((u32)obj->sub->flags1F << 30) >> 30;
        aux = obj->aux36C;
        bits23 = obj->sub->flags1F & 0xC;
        ((struct Bits1F *)&aux->flags1F)->b23 = bits23 >> 2;
        obj->aux36C->unkE = obj->sub->unkE;
        break;
    case 1:
    {
        obj_copy_sub_fields((struct FieldObj *)obj);
        obj->unk356 = obj->id218;
        facing = ((u32)obj->flags24 << 29) >> 29;
        ((struct Lo3Byte *)&obj->flags358)->lo3 = facing;
        if (obj->variant54 == 0)
            spriteId = (obj->flags35B & 8) ? 0x103D : 0x1032;
        else
            spriteId = 0x104B;
        obj_set_id(obj, spriteId);
    }
        break;
    }
}

/* Sets the unit's current slot value. The first change from the old value saves it in prev and
   takes the pending count from pair[] for the side the unit is on; the new value then clears that pair entry. */
void obj_set_slot_value(struct UnitObj *unit, u32 value)
{
    struct SlotBuf **slots = &unit->slots;
    u8 old = (*slots)->value;
    if (old != value)
    {
        if ((*slots)->unk13 == -1)
        {
            (*slots)->prev = old;
            (*slots)->unk13 = (*slots)->pair[(unit->flags352 >> 7) ^ 1];
        }
        (*slots)->value = value;
        (*slots)->pair[(unit->flags352 >> 7) ^ 1] = 0;
    }
}

extern u8 gUnk_02001000[];
