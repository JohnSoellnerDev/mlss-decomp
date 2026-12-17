/* agbcc: -fno-builtin */
#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/party_member.h"
#include "struct/area_entry.h"
#include "struct/save_opts.h"
#include "struct/tile_info.h"
#include "struct/save_ctl.h"
#include "struct/party_state.h"
#include "menu/party_stats.h"
#include "script/party_rewards.h"
#include "system/agb_main.h"
#include "system/save_slot.h"
#include "menu/char_menu.h"
#include "system/save_game.h"

struct SysRam
{
    u8 filler0[0x24];
    u32 playTime;
    u16 keys28;
    u16 keys2A;
    u8 filler2C[0x88A - 0x2C];
    u8 opts88Alo : 4;
    u8 optA : 1;            /* save option bit 3 */
    u8 opts88Ahi : 3;
    u8 optB : 1;            /* save option bit 4 */
    u8 opts88Bhi : 7;
    u8 filler88C[0x898 - 0x88C];
    u16 songSlot[2];
    u8 filler89C[0x8C0 - 0x89C];
    u8 lang8C0;
};

#define PARTY ((struct PartyState *)gParty)

/* One save slot in the EEPROM image (gUnk_03000FFC + 0x10 + n * 0x6F8). */
struct SaveSlot
{
    u8 index;               /* slot number 0-2 */
    u8 sum;                 /* low byte of the sum of the 0x6F0 bytes from data */
    u8 tag[2];              /* "AD" once written */
    u8 data[0x20 - 0x4];
    u8 party[0x1BC];        /* copy of the gParty block */
    u8 data1DC[0x6F0 - 0x1DC];
    u32 playTime;           /* gSys.playTime when saved */
    u8 tail[4];
};

/* The selected save slot, from gUnk_03000D40. */
#define CUR_SAVE_SLOT (((struct SaveCtl *)&gUnk_03000D40)->slot)

static inline u32 save_checksum(u8 *data, s32 size)
{
    u32 sum = 0;
    s32 i;

    for (i = 0; i < size; i++)
        sum += data[i];
    return sum;
}

/* The EEPROM save image gUnk_03000FFC points at. */
struct SaveFile
{
    u8 magic[6];            /* "MALRPG" */
    u8 valid;               /* bit n: slot n holds a save */
    u8 unk7;                /* save_data_verify: bit 0 header bad, bit n + 1 slot n bad */
    struct SaveOpts opts;   /* bytes 8-14: options, byte 15: their checksum */
    struct SaveSlot slots[3];
};

/* SaveFile.unk7 as bits. */
struct SaveBadFlags
{
    u8 header : 1;          /* the header (magic) was bad */
    u8 slots : 3;           /* bit n: slot n was bad */
    u8 rest : 4;
};

extern struct SysRam gSys;
extern u8 *gParty;
extern u32 gUnk_03000D40;
extern u32 gUnk_03000FF8;
extern u32 gUnk_03000FFC;
extern const u8 gPartyStateTag[];
extern const u8 gPartyMenuObjTag[];
extern const u8 gMenuObjTagFlagged[];
extern const u32 gAreaPtrTable[];
extern const struct AreaEntry gAreaEntryTable[];
extern const struct PartyMember gPartyDefaultRecords[];
extern const struct RowEntry gRowTable[];
extern const struct RowEntry gRowTableC[];

void cpu_set(const void *src, void *dst, u32 ctl);
u16 eeprom_write_block_wait(u16 idx, void *data);
u32 eeprom_verify(u16 idx, void *data);
extern const u8 gTimeTemplate[];
void *memcpy(void *dst, const void *src, unsigned long n);

/* draw_sprite, inlined where it's called with constants: writes one OAM entry and returns the
 * next one, unless the sprite is entirely above the screen (y negative and below its height
 * from gTimeTemplate[shape][size]). */
static inline u16 *draw_sprite_inline(u16 *oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio, u8 palette, u8 flipH, u8 flipV)
{
    u8 heights[3][4];

    memcpy(heights, gTimeTemplate, sizeof(heights));
    if (y < 0 && y < heights[shape][size])
        return oam;
    oam[0] = (y & 0xFF) | (shape << 14 | mode << 10);
    oam[1] = (x & 0x1FF) | (size << 14 | (u8)(flipV << 4 | flipH << 3) << 9);
    oam[2] = (palette << 12 | prio << 10) | tile;
    oam += 4;
    return oam;
}

/* gRowTableC kinds of a gear bonus: 101 adds to the member's max BP, 102 to its unk1A stat. */
#define KEY_B 2
#define GEAR_KIND_BP_MAX 101
#define GEAR_KIND_STAT1A 102

/* Icons beside a number: the value is above, below or equal to the member's base. */
#define ICON_ABOVE_BASE 0x6C
#define ICON_BELOW_BASE 0x6E
#define ICON_EQUAL_BASE 0x4D

/*
 * Draws the BP and the second stat of a party member on the stats panel, adding the gear bonuses
 * of the member's gear row (gRowTableC) and marking the stat rows of the previous and current
 * gear. Each value is capped at 999; a value above or below the base gets an arrow icon. Nothing
 * is drawn when the other member wears the same gear and force is 0.
 */
u16 *draw_party_stats_2(u16 *oam, u8 member, u8 prevRow, u8 row, u8 force)
{
    s32 value;

    if (PARTY->unkBA[row] == 1 && PARTY->members[member ^ 1].unk31 == row && !force)
        return oam;

    if (gRowTableC[row].unk6 == GEAR_KIND_BP_MAX)
        value = PARTY->members[member].bpMaxBase + gRowTableC[row].unk8;
    else if (gRowTableC[row].unkA == GEAR_KIND_BP_MAX)
        value = PARTY->members[member].bpMaxBase + gRowTableC[row].unkC;
    else
        value = PARTY->members[member].bpMaxBase;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = (u16 *)draw_decimal_sprites(8, value, (u32)oam, 0x48, 100, 3, -1, -1);
        if (PARTY->members[member].bpMax < value)
            oam = draw_sprite_inline(oam, 0x40, 100, 0, 2, 0, ICON_ABOVE_BASE, 2, 2, 0, 0);
        else if (PARTY->members[member].bpMax > value)
            oam = draw_sprite_inline(oam, 0x40, 100, 0, 2, 0, ICON_BELOW_BASE, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0x40, 0x6C, 0, 0, 0, ICON_EQUAL_BASE, 2, 0, 0, 0);
    }

    if (gRowTableC[row].unk6 == GEAR_KIND_STAT1A)
        value = PARTY->members[member].unk1A + gRowTableC[row].unk8;
    else if (gRowTableC[row].unkA == GEAR_KIND_STAT1A)
        value = PARTY->members[member].unk1A + gRowTableC[row].unkC;
    else
        value = PARTY->members[member].unk1A;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = (u16 *)draw_decimal_sprites(8, value, (u32)oam, 0xB0, 100, 3, -1, -1);
        if (PARTY->members[member].unk1C < value)
            oam = draw_sprite_inline(oam, 0xA8, 100, 0, 2, 0, ICON_ABOVE_BASE, 2, 2, 0, 0);
        else if (PARTY->members[member].unk1C > value)
            oam = draw_sprite_inline(oam, 0xA8, 100, 0, 2, 0, ICON_BELOW_BASE, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0xA8, 0x6C, 0, 0, 0, ICON_EQUAL_BASE, 2, 0, 0, 0);
    }

    if (prevRow == 0xFF)
        oam = draw_markers(oam, 0xFF, gRowTableC[row].unkA);
    else
        oam = draw_markers(oam, gRowTableC[prevRow].unkA, gRowTableC[row].unkA);
    return oam;
}

extern const struct TileInfo gTileInfoTbl[];
/* Draws the gear markers of a stat row: the row being left (prev, 0xFF for none) gets its icon
 * and a cursor unless it is the current row (cur); the current row gets its icon too. An
 * index of 100 or more has no icon. */
u16 *draw_markers(u16 *oam, u8 prev, u8 cur)
{
    if (prev < 100)
    {
        if (prev != cur && prev != 0xFF)
            oam = draw_sprite_inline(oam, 0x20, 0x78, 0, 0, 1, 0x148, 0, 0, 0, 0);
        if (gTileInfoTbl[prev].unk4 != 0)
            oam = draw_sprite_inline(oam, 8, 0x74, 0, 1, 2, gTileInfoTbl[prev].unk4 * 8 - 0x260, 2, 2, 0, 0);
    }
    if (cur < 100 && prev != cur && gTileInfoTbl[cur].unk4 != 0)
        oam = draw_sprite_inline(oam, 0x70, 0x74, 0, 1, 2, gTileInfoTbl[cur].unk4 * 8 - 0x260, 2, 2, 0, 0);
    return oam;
}

/* Unpacks the HUD tile graphics for the current language (ROM table entry lang + 7) into the
   HUD context's tile buffer at +0x840. */
void refresh_hud_tiles(u32 ctx)
{
    void *tiles = (void *)rom_table_entry(gSys.lang8C0 + 7, 0);
    unpack_to_block(tiles, (u8 *)ctx + 0x840, 0);
}

extern const u8 gTimeTemplate[];
void *memcpy(void *dst, const void *src, unsigned long n);
/* Writes one OAM entry for a sprite at (x, y) and returns the next entry. Nothing is written when the
   sprite lies entirely above the screen: y is negative and above the limit gTimeTemplate[shape][size]
   (sprite heights, indexed by shape and size). */
u16 *draw_sprite(u16 *oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio, u8 palette, u8 flipH, u8 flipV)
{
    u8 heights[3][4];
    u16 attrY;
    u16 attrX;
    u8 flip;

    memcpy(heights, gTimeTemplate, sizeof(heights));
    if ((s16)y < 0 && (s16)y < heights[shape][size])
        return oam;
    attrY = y & 0xFF;
    attrX = x & 0x1FF;
    flip = flipV << 4 | flipH << 3;
    oam[0] = attrY | (shape << 14 | mode << 10);
    oam[1] = attrX | (size << 14 | flip << 9);
    oam[2] = (palette << 12 | prio << 10) | tile;
    oam += 4;
    return oam;
}

/* Packs one GBA OAM entry's three attributes into oam[0..2] and returns the next entry (oam + 4,
 * skipping the affine parameter halfword). Each field is ORed in as given, unmasked. */
u16 *oam_write_attrs(u16 *oam, u16 y, u8 affineMode, u8 objMode, u8 mosaic, u8 is8bpp, u8 shape, u16 x, u8 matrixOrFlip, u8 size, u16 tile, u8 priority, u8 palette)
{
    /* attr0: Y 0-7, affine/double-size 8-9, mode 10-11, mosaic 12, 256 colours 13, shape 14-15 */
    oam[0] = y | (shape << 14 | is8bpp << 13 | mosaic << 12 | objMode << 10 | affineMode << 8);
    /* attr1: X 0-8, affine matrix (or H/V flip in bits 12-13) 9-13, size 14-15 */
    oam[1] = x | (size << 14 | matrixOrFlip << 9);
    /* attr2: tile 0-9, priority 10-11, palette 12-15 */
    oam[2] = tile | (palette << 12 | priority << 10);
    return oam + 4;
}

/* Opens a menu on a new heap object: the party menu window (flag 0), or the flagged menu (flag 1).
 * slot is the cursor's entry index, or -1 when none is selected. */
void create_menu_object(u32 slot, u32 flag)
{
    if (flag == 0)
    {
        void *window = heap_alloc2(0x260, 0, gPartyMenuObjTag, 0);
        window_obj_init(window, 8, (u32)gPartyMenuObjTag, slot, -2, flag);
    }
    else
    {
        void *menu = heap_alloc2(0x128, 0, gMenuObjTagFlagged, 0);
        menu_obj_open(menu, 8, (void *)gMenuObjTagFlagged, -2);
    }
}

extern const u8 gSaveHeapTag[];
extern const u8 *gDefaultHeaderPtr;
extern u16 *gUnk_03001BD0;
u16 sub_081DB7B8(u32 a);
u16 eeprom_read_block(u16 idx, void *dst);
void cpu_fast_set(const void *src, void *dst, u32 ctl);

/* Stops both song slots and the sound DMAs, saving their song ids in dst[0..1];
 * returns which slots were playing (bit 0, bit 1). */
static inline u8 stop_song_slots(u8 *dst)
{
    u8 flags = 0;
    if ((u8)slot_bit_test(0) == 1)
        flags = 1;
    dst[0] = gSys.songSlot[0];
    slot_reset(0);
    if ((u8)slot_bit_test(1) == 1)
        flags |= 2;
    dst[1] = gSys.songSlot[1];
    slot_reset(1);
    sound_dma_reset();
    return flags;
}
