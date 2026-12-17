#include "global.h"
#include "structs.h"
#include "struct/pair_sprite.h"
#include "struct/bits2_a9.h"
#include "struct/bits35_b.h"
#include "struct/bits20_a.h"
#include "struct/sprite_bit4.h"
#include "field/map_loader.h"
#include "field/obj_entry_update.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "field/obj_settle_on_tiles.h"
#include "field/pair_steps.h"
#include "field/pair_sub_actions.h"
#include "field/pair_units.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "scene/pair_frame.h"
#include "text/text_window.h"
#include "field/obj_child_forward.h"
#include "field/obj_collision.h"
#include "scene/scene_modes.h"
#include "system/agb_main.h"

struct PairFrames
{
    u8 count;
    u8 filler1;
    u8 frame;
    u8 filler3;
    u16 keys4;
    u8 filler6[0x10 - 0x6];
    u8 cnt10;
    u8 cnt11;
    u8 filler12[0x16 - 0x12];
    u8 lo16 : 7;
    u8 bit16_7 : 1;
};

struct PairMethod
{
    s16 thisOffset;
    u16 filler2;
    void (*fn)(void *self, u32 arg);
};

struct PairVtbl
{
    u8 filler0[0x38];
    struct PairMethod step38;
};

struct PairSub
{
    u8 filler0[0x2 - 0x0];
    u8 byte2;
    u8 filler3;
    u16 state;
    u8 filler6[0xC - 0x6];
    s32 posX0C;
    s32 posY10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x24 - 0x1C];
    u8 lo3_24 : 3;
    u8 hi24 : 5;
    u8 filler25;
    u8 b0_26 : 1;
    u8 b1_26 : 1;
    u8 hi26 : 6;
    u8 filler27[0x40 - 0x27];
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 group54;
    u8 filler55[0x20D - 0x55];
    u8 lo3_20D : 3;
    u8 b3_20D : 1;
    u8 b4_20D : 1;
    u8 b5_20D : 1;
    u8 b6_20D : 1;
    u8 b7_20D : 1;
    u8 filler20E[0x210 - 0x20E];
    u8 flags210;
    u8 filler211[0x214 - 0x211];
    u8 stateWord214;
    u8 filler215[0x218 - 0x215];
    u16 half218;
    u8 filler21A[0x230 - 0x21A];
    s32 unk230;
    s32 unk234;
    s8 field238;
    u8 field239;
    u8 filler23A;
    u8 field23B;
    u8 filler23C[0x258 - 0x23C];
    s32 unk258;
    s32 unk25C;
    u8 filler260[0x283 - 0x260];
    u8 byte283;
    u8 filler284[0x294 - 0x284];
    struct PairSprite *sprite;
    u8 filler298[0x2B4 - 0x298];
    s8 field2B4;
    u8 filler2B5[0x338 - 0x2B5];
    struct SubTable338 *table338;
    u8 filler33C[0x351 - 0x33C];
    u8 flags351;
    u8 mode352;
    u8 filler353[0x355 - 0x353];
    s8 field355;
    u8 filler356[0x358 - 0x356];
    u8 ringFlags358;
    u8 field359;
    u8 filler35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct PairFrames *frames;
    struct PairCtl *ctl36C;
    u8 filler370[0x388 - 0x370];
    struct PairSub *part388;
};

struct PairObj
{
    u8 filler0[0x28 - 0x0];
    void *entries[32];
    void *oamBlocks[8];
    u8 fillerC8[0xD0 - 0xC8];
    u16 *keysD0;
    u8 fillerD4[0xF8 - 0xD4];
    u8 flagsF8; /* bit 0: object callbacks pending */
    u8 fillerF9;
    u8 maskFA;
    u8 fieldFB;
    u8 fillerFC[0x100 - 0xFC];
    s16 speed100;
    u8 filler102[0x10B - 0x102];
    u8 field10B;
    u8 filler10C[0x12A - 0x10C];
    u8 byte12A;
    u8 filler12B[0x1FC - 0x12B];
    void *block1FC;
    struct PairSub *subA;
    struct PairSub *subB;
    u32 word208;
    u8 filler20C[0x246 - 0x20C];
    u8 byte246;
    u8 filler247[0x28D - 0x247];
    u8 byte28D;
    u8 filler28E;
    u8 byte28F;
    u8 byte290;
    u8 flags291;
    u16 half292;
    u8 filler294[0x2A8 - 0x294];
    u8 flags2a8;
    u8 flags2a9;
    u8 filler2AA[0x2B6 - 0x2AA];
    u16 half2B6;
    u8 filler2B8[0x304 - 0x2B8];
    void *map304;
    u8 filler308[0x30C - 0x308];
    void *task30C;
    struct GfxTask *task310;
    void *menu314;
    u8 filler318[0x31C - 0x318];
    void **slotRef31C;
};

struct Bits208
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 rest : 3;
};

struct MaskBits
{
    u8 lo4 : 4;
    u8 hi4 : 4;
};

struct TileSrc
{
    u8 filler0[8];
    u8 *base;
};

struct TileCtxX
{
    u8 filler0[0x10];
    struct TileSrc *src;
};

struct TileCtx
{
    u8 filler0[0x1C];
    struct TileCtxX *x;
};

struct Flags2A9
{
    u8 lo2 : 2;
    u8 st : 3;
    u8 rest : 3;
};

/* PairObj.flags2a8 as bits at their own offset: the entry index of the unit's source and whether to
 * use that entry's f344.ptr instead */
struct PairFlagBits2A8
{
    u8 filler0[0x2A8];
    u8 srcIdx : 5;
    u8 srcLinked : 1;
    u8 hi : 2;
};

struct CtlBits12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct Flags291
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 mid : 3;
    u8 rest : 2;
};

extern const u8 gUnk_083A1538[];
extern const u16 gUnk_083A1544[];
extern const u8 gRomTileOfsA[];
extern const u8 gRomTileOfsB[];
extern const u8 gEntryValueRemap[];
extern u32 gUnk_03000FC0;

static inline u32 is_member_step_state(s32 s)
{
    switch (s)
    {
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 0xF:
    case 0x3A:
    case 0x3E:
    case 0x3F:
    case 0x46:
    case 0x47:
    case 0x48:
    case 0x6B:
        return 1;
    default:
        return 0;
    }
}

struct RecPair
{
    u16 frame;
    u16 rec;
};

extern const struct RecPair gRecPairs[];
extern const u8 gKindTable14a8[];
extern const u16 gIdTable14b4[];

extern const u8 gPairSpriteCodeTable[];
extern const u16 gPairSpriteIdTable[];

/* One frame of a scripted pose on `unit`: field355 / 4 picks a step of the byte script
 * gUnk_083A1538. The step's low 7 bits index the (object id, sprite half6) pairs of gUnk_083A1544,
 * moved on one pair for each step of field359's top 3 bits (the variant); the unit takes that id,
 * its sprite reloads its record and gets the half6 value. A step with bit 7 set is the last one:
 * it clears owner->byte290 and sets owner->byte246 bit 0; otherwise field355 counts on. */
void pair_sub_load_record(struct PairObj *owner, struct PairSub *unit)
{
    u8 step = gUnk_083A1538[unit->field355 / 4];
    u32 last = step & 0x80;
    u8 recA = unit->sprite->byte21;
    u8 recB = unit->sprite->unk23;
    u32 entry = step & 0x7F;
    u16 id = gUnk_083A1544[entry + ((unit->field359 >> 5) << 1)];
    obj_set_id((struct UnitObj *)unit, id);
    obj_load_record((struct RecObj *)unit->sprite, recA, recB, (void (*)(void *, s32))0, 0);
    unit->sprite->half6 = gUnk_083A1544[(entry + ((unit->field359 >> 5) << 1)) + 1];
    if (last != 0)
    {
        owner->byte290 = 0;
        ((struct Bit0Only *)&owner->byte246)->b0 = 1;
    }
    else
    {
        unit->field355++;
    }
}

/* Makes one brother of the pair jump (state 0x3E, like sub_08033BAC without the block check):
   stops the pair's movement, sets flags210 bits 1-2 and flags351 bit 6, clears field23B and
   mode352 bit 6, puts stateWord214 in mode 4, takes object id 0x1044 (the jump) with sprite mode 1
   and plays sound 0x38. */
void setup_sub_unit(struct PairObj *obj, struct PairSub *brother)
{
    update_pair_facing((struct FollowObj *)obj, 1, 1);
    ((struct Bits35B *)&brother->flags35B)->bit4 = 0;
    brother->flags210 |= 2;
    brother->flags210 |= 4;
    brother->state = 0x3E;
    ((struct Bits352 *)&brother->flags351)->bit6 = 1;
    brother->field23B = 0;
    ((struct Bits352 *)&brother->mode352)->bit6 = 0;
    ((struct StateLo3 *)&brother->stateWord214)->lo3 = 4;
    obj_set_id((struct UnitObj *)brother, 0x1044);
    ((struct ModeBits12 *)&brother->sprite->flags12)->mode = 1;
    set_slot_value(0x38, -1);
}
