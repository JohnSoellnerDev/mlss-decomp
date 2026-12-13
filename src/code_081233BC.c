/* agbcc: -fno-builtin */
#include "global.h"
#include "ram_routines.h"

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

struct AreaEntry
{
    u8 area;
    u8 unk1;
    u8 filler2[22];
};

struct PartyMember
{
    u8 filler0[0xE];
    u16 hp;         /* never above hpMax */
    u16 hpMaxBase;  /* hpMax without gear */
    u16 hpMax;
    u16 bp;         /* never above bpMax */
    u16 bpMaxBase;  /* bpMax without gear */
    u16 bpMax;
    u16 unk1A;      /* unk1C without gear */
    u16 unk1C;
    u16 unk1E;      /* unk20 without gear */
    u16 unk20;
    u16 unk22;      /* unk24 without gear */
    u16 unk24;
    u16 unk26;      /* unk28 without gear */
    u16 unk28;
    u8 filler2A[0x31 - 0x2A];
    u8 unk31;       /* a gRowTableC row, or 0xFF */
    u8 unk32;
    u8 filler33[0x36 - 0x33];
    u8 unk36;
    u8 unk37;
    u8 filler38[0x3C - 0x38];
};

struct PartyState
{
    struct PartyMember members[2];
    u16 unk78[8];
    u16 unk88;
    u8 unk8A[0x20];
    u8 unkAA[8];
    u8 unkB2[8];
    u8 unkBA[0x38];
    u8 unkF2[0x38];
    u8 unk12A[0x10];
    u8 unk13A[0x38];
    u8 unk172[0x38];
    u8 unk1AA[0x10];
};

struct RowEntry
{
    u8 filler0[6];
    u8 unk6;        /* stat kind of the first bonus (0x64-0x67) */
    u8 filler7;
    u16 unk8;       /* amount of the first bonus */
    u8 unkA;        /* stat kind of the second bonus */
    u8 fillerB;
    u16 unkC;       /* amount of the second bonus */
    u8 fillerE[0x14 - 0xE];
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

/* gUnk_03000D40: save/session state bits. */
struct SaveCtl
{
    u8 lo2 : 2;             /* bit 0: serial buffers allocated, bit 1: game loaded from a save */
    u8 slot : 2;            /* selected save slot */
    u8 rest : 4;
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

/* Save image bytes 8-15: the option settings and their checksum. */
struct SaveOpts
{
    u8 lang : 3;            /* gSys.lang8C0 */
    u8 optA : 1;            /* gSys.optA */
    u8 optB : 1;            /* gSys.optB */
    u8 rest : 3;
    u8 data[6];
    u8 sum;                 /* low byte of the sum of bytes 8-14 */
};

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

void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void heap_free_a(void *p);
void cpu_set(const void *src, void *dst, u32 ctl);
void *rom_table_entry(u32 idx, u32 flag);
void unpack_to_block(void *src, void *dst, u32 mode);
void window_obj_init(void *obj, u32 a, const void *tag, u32 ctx, s32 b, u32 flag);
void menu_obj_open(void *obj, u32 a, const void *tag, s32 b);
void save_slot_store(void);
void sound_dma_reset(void);
void slot_reset(u32 id);
u32 slot_bit_test(u32 a);
void slot_set_mode(u32 i, u32 v, u8 flag);
u16 eeprom_write_block_wait(u16 idx, void *data);
u32 eeprom_verify(u16 idx, void *data);
void recalc_char_stats(u8 idx);
void set_sys24_request(u32 value);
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

struct TileInfo
{
    u8 filler0[4];
    u8 unk4;
    u8 filler5[3];
};

u32 draw_decimal_sprites(u32 flags, u32 value, u32 oam, u32 x, u32 y, u32 width, s32 palette, s32 spacing);
u16 *draw_markers(u16 *oam, u8 cur, u8 other);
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
    void *tiles = rom_table_entry(gSys.lang8C0 + 7, 0);
    unpack_to_block(tiles, (u8 *)ctx + 0x840, 0);
}

extern const u8 gTimeTemplate[];
void *memcpy(void *dst, const void *src, unsigned long n);
/* Writes one OAM entry for a sprite at (x, y) and returns the next entry. Nothing is written when the
   sprite lies entirely above the screen: y is negative and above the limit gTimeTemplate[shape][size]
   (sprite heights, indexed by shape and size). */
u16 *draw_sprite(u16 *oam, s16 x, u16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio, u8 palette, u8 flipH, u8 flipV)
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
        window_obj_init(window, 8, gPartyMenuObjTag, slot, -2, flag);
    }
    else
    {
        void *menu = heap_alloc2(0x128, 0, gMenuObjTagFlagged, 0);
        menu_obj_open(menu, 8, gMenuObjTagFlagged, -2);
    }
}

/*
 * Resets the party block for a new game: copies both members' default
 * records (0x1E halfwords each), and for each member whose id (unk32) is set
 * (bit 7 clear) takes two bytes from that id's gRowTable row and recalculates
 * the member's stats. Then clears the 8 halfwords at unk78 (and points
 * gUnk_03000FF8 at them), marks every slot of the party's tables empty
 * (0xFF, unkB2 zero), flags both member ids in unkF2 and lists them first in
 * unk172.
 */
void init_party_state(void)
{
    u8 i;
    vu16 zero;

    for (i = 0; i < 2; i++)
        cpu_set(&gPartyDefaultRecords[i], &PARTY->members[i], 0x1E);
    if (!(PARTY->members[0].unk32 & 0x80))
    {
        const struct RowEntry *rowTable = gRowTable;

        PARTY->members[0].unk36 = rowTable[PARTY->members[0].unk32].unk6;
        PARTY->members[0].unk37 = rowTable[PARTY->members[0].unk32].unkA;
        recalc_char_stats(0);
    }
    if (!(PARTY->members[1].unk32 & 0x80))
    {
        const struct RowEntry *rowTable = gRowTable;

        PARTY->members[1].unk36 = rowTable[PARTY->members[1].unk32].unk6;
        PARTY->members[1].unk37 = rowTable[PARTY->members[1].unk32].unkA;
        recalc_char_stats(1);
    }

    /* fill mode (bit 24), 8 halfwords */
    zero = 0;
    cpu_set((void *)&zero, PARTY->unk78, 0x1000008);
    gUnk_03000FF8 = (u32)PARTY->unk78;
    PARTY->unk88 = 0;

    /* every table entry starts empty */
    for (i = 0; i < 0x20; i++)
        PARTY->unk8A[i] |= 0xFF;
    for (i = 0; i < 8; i++)
        PARTY->unkB2[i] = 0;
    for (i = 0; i < 8; i++)
        PARTY->unkAA[i] |= 0xFF;
    for (i = 0; i < 0x38; i++)
        PARTY->unkBA[i] |= 0xFF;
    for (i = 0; i < 0x38; i++)
        PARTY->unkF2[i] |= 0xFF;
    for (i = 0; i < 0x10; i++)
        PARTY->unk12A[i] |= 0xFF;
    for (i = 0; i < 0x38; i++)
        PARTY->unk13A[i] |= 0xFF;
    for (i = 0; i < 0x38; i++)
        PARTY->unk172[i] |= 0xFF;
    for (i = 0; i < 0x10; i++)
        PARTY->unk1AA[i] |= 0xFF;

    /* the members' own ids are flagged and listed first */
    PARTY->unkF2[PARTY->members[0].unk32] = 1;
    PARTY->unkF2[PARTY->members[1].unk32] = 1;
    PARTY->unk172[0] = PARTY->members[0].unk32;
    PARTY->unk172[1] = PARTY->members[1].unk32;
    set_sys24_request(0);
}

/* Grants a reward of the given kind to the party: kinds 8, 9 and 12 add to the party's money (x1, x5, x10
   of amount, capped at 9999); kinds 2, 1 and 6 put item id into the first free slot of their list and add
   amount to its count (max 9); kinds 4 and 3 add to a counter capped at 99; kind 5 sets a flag bit.
   Returns 1 if the reward was granted, 0 if it did not fit. */
u32 give_reward(u8 kind, u8 id, u8 amount)
{
    u32 result = 0;
    u8 idx;
    u8 slot;

    switch (kind)
    {
    case 8:
        PARTY->unk88 += amount;
        if (PARTY->unk88 > 9999)
        {
            PARTY->unk88 -= amount;
            break;
        }
        result = 1;
        break;
    case 9:
        PARTY->unk88 += amount * 5;
        if (PARTY->unk88 > 9999)
        {
            PARTY->unk88 = 9999;
            break;
        }
        result = 1;
        break;
    case 12:
        PARTY->unk88 += amount * 10;
        if (PARTY->unk88 > 9999)
        {
            PARTY->unk88 = 9999;
            break;
        }
        result = 1;
        break;
    case 2:
        for (idx = 0; idx < 0x2E; idx++)
        {
            slot = PARTY->unk172[idx];
            if (slot == 0xFF || slot == id)
            {
                if (slot == 0xFF)
                {
                    PARTY->unk172[idx] = id;
                    PARTY->unkF2[id] = 0;
                }
                PARTY->unkF2[id] += amount;
                if (PARTY->unkF2[id] > 9)
                    PARTY->unkF2[id] = 9;
                result = 1;
                break;
            }
        }
        break;
    case 1:
        for (idx = 0; idx < 0x2C; idx++)
        {
            slot = PARTY->unk13A[idx];
            if (slot == 0xFF || slot == id)
            {
                if (slot == 0xFF)
                {
                    PARTY->unk13A[idx] = id;
                    PARTY->unkBA[id] = 0;
                }
                PARTY->unkBA[id] += amount;
                if (PARTY->unkBA[id] > 9)
                    PARTY->unkBA[id] = 9;
                result = 1;
                break;
            }
        }
        break;
    case 6:
        for (idx = 0; idx < 7; idx++)
        {
            slot = PARTY->unk1AA[idx];
            if (slot == 0xFF || slot == id)
            {
                if (slot == 0xFF)
                {
                    PARTY->unk1AA[idx] = id;
                    PARTY->unk12A[id] = 0;
                }
                PARTY->unk12A[id] += amount;
                if (PARTY->unk12A[id] > 9)
                    PARTY->unk12A[id] = 9;
                result = 1;
                break;
            }
        }
        break;
    case 4:
        if (PARTY->unk8A[id] == 0xFF)
            PARTY->unk8A[id] = 0;
        PARTY->unk8A[id] += amount;
        if (PARTY->unk8A[id] > 99)
        {
            PARTY->unk8A[id] = 99;
            break;
        }
        result = 1;
        break;
    case 5:
        if (PARTY->unkB2[id >> 8] >> MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(id, 8))
            break;
        PARTY->unkB2[id >> 8] |= 1 << MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(id, 8);
        result = 1;
        break;
    case 3:
        if (PARTY->unkAA[id] == 0xFF)
            PARTY->unkAA[id] = 0;
        PARTY->unkAA[id] += amount;
        if (PARTY->unkAA[id] > 99)
        {
            PARTY->unkAA[id] = 99;
            break;
        }
        result = 1;
        break;
    }
    return result;
}

/* Recomputes one hero's stats from their base values plus the stat bonuses of the two worn gear rows
   (gRowTable and gRowTableC; 0xFF means none). Bonus kinds 0x64-0x67 raise max HP, max BP and the
   unk1C and unk24 stats, each capped at 999; current HP and BP are then clamped to the new maxima. */
void recalc_char_stats(u8 heroIdx)
{
    u8 bonusKind[4];
    u16 bonusAmount[4];
    s32 i;

    bonusKind[0] = gRowTable[PARTY->members[heroIdx].unk32].unk6;
    bonusKind[1] = gRowTable[PARTY->members[heroIdx].unk32].unkA;
    if (PARTY->members[heroIdx].unk31 != 0xFF)
    {
        bonusKind[2] = gRowTableC[PARTY->members[heroIdx].unk31].unk6;
        bonusKind[3] = gRowTableC[PARTY->members[heroIdx].unk31].unkA;
    }
    else
    {
        bonusKind[2] = 0xFF;
        bonusKind[3] = 0xFF;
    }
    bonusAmount[0] = gRowTable[PARTY->members[heroIdx].unk32].unk8;
    bonusAmount[1] = gRowTable[PARTY->members[heroIdx].unk32].unkC;
    if (PARTY->members[heroIdx].unk31 != 0xFF)
    {
        bonusAmount[2] = gRowTableC[PARTY->members[heroIdx].unk31].unk8;
        bonusAmount[3] = gRowTableC[PARTY->members[heroIdx].unk31].unkC;
    }
    else
    {
        bonusAmount[2] = 0xFF;
        bonusAmount[3] = 0xFF;
    }
    PARTY->members[heroIdx].hpMax = PARTY->members[heroIdx].hpMaxBase;
    PARTY->members[heroIdx].unk1C = PARTY->members[heroIdx].unk1A;
    PARTY->members[heroIdx].unk20 = PARTY->members[heroIdx].unk1E;
    PARTY->members[heroIdx].unk24 = PARTY->members[heroIdx].unk22;
    PARTY->members[heroIdx].unk28 = PARTY->members[heroIdx].unk26;
    PARTY->members[heroIdx].bpMax = PARTY->members[heroIdx].bpMaxBase;
    for (i = 0; i < 4; i++)
    {
        if (bonusKind[i] > 0x63 && bonusKind[i] != 0xFF)
        {
            switch (bonusKind[i])
            {
            case 0x64:
                PARTY->members[heroIdx].hpMax = PARTY->members[heroIdx].hpMaxBase + bonusAmount[i];
                if (PARTY->members[heroIdx].hpMax > 999)
                    PARTY->members[heroIdx].hpMax = 999;
                break;
            case 0x65:
                PARTY->members[heroIdx].bpMax = PARTY->members[heroIdx].bpMaxBase + bonusAmount[i];
                if (PARTY->members[heroIdx].bpMax > 999)
                    PARTY->members[heroIdx].bpMax = 999;
                break;
            case 0x66:
                PARTY->members[heroIdx].unk1C = PARTY->members[heroIdx].unk1A + bonusAmount[i];
                if (PARTY->members[heroIdx].unk1C > 999)
                    PARTY->members[heroIdx].unk1C = 999;
                break;
            case 0x67:
                PARTY->members[heroIdx].unk24 = PARTY->members[heroIdx].unk22 + bonusAmount[i];
                if (PARTY->members[heroIdx].unk24 > 999)
                    PARTY->members[heroIdx].unk24 = 999;
                break;
            }
        }
    }
    if (PARTY->members[heroIdx].hpMax < PARTY->members[heroIdx].hp)
        PARTY->members[heroIdx].hp = PARTY->members[heroIdx].hpMax;
    if (PARTY->members[heroIdx].bpMax < PARTY->members[heroIdx].bp)
        PARTY->members[heroIdx].bp = PARTY->members[heroIdx].bpMax;
}

/* Clears the byte at flag when the B key bit is set in gSys.keys2A; otherwise leaves it alone. */
void clear_byte_if_sys_flag(u8 *flag)
{
    if ((gSys.keys2A & KEY_B) != 0)
    {
        *flag = 0;
    }
}

/* Returns the 32-bit value of area idx for the language set in gSys (lang8C0): gAreaPtrTable[idx]
 * points at a list of per-language pointers, and the one for the current language is followed. */
u32 area_ptr_lookup(u16 idx)
{
    const u32 *areaPtrs = gAreaPtrTable;
    const u32 *row = &areaPtrs[idx];
    u32 lang = gSys.lang8C0;
    u32 *langPtrs = (u32 *)*row;
    return *(u32 *)*(lang + langPtrs);
}

/* Returns the 32-bit value of area `entry` (an index into gAreaEntryTable) for the language set in gSys. */
u32 area_table_lookup_081240AC(u16 entry)
{
    const u32 *areaPtrs = gAreaPtrTable;
    const struct AreaEntry *areaEntries = gAreaEntryTable;
    const u32 *row = &areaPtrs[areaEntries[entry].area];
    u32 lang = gSys.lang8C0;
    u32 *langPtrs = (u32 *)*row;
    return *(u32 *)*(lang + langPtrs);
}

/* Frees the party block (gParty) if it is allocated, and clears the pointer. */
void state_free(void)
{
    if (gParty != 0)
    {
        heap_free_a(gParty);
    }
    gParty = 0;
}

/* Loads the party for the selected save slot: allocates gParty (0x1BC bytes) and copies the
   slot's party block into it, then points gUnk_03000FF8 at gParty's unk78 table. */
void state_load(void)
{
    struct SaveFile *saveFile = (struct SaveFile *)gUnk_03000FFC;

    gParty = heap_alloc2(0x1BC, 1, gPartyStateTag, 0);
    cpu_set(saveFile->slots[CUR_SAVE_SLOT].party, gParty, 0xDE);
    gUnk_03000FF8 = (u32)(gParty + 0x78);
}

extern const u8 gSaveHeapTag[];
extern const u8 *gDefaultHeaderPtr;
extern u16 *gUnk_03001BD0;
u16 sub_081DB7B8(u32 a);
void *heap_alloc(u32 size, u32 pool, const u8 *tag, u32 clear);
u16 eeprom_read_block(u16 idx, void *dst);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
u32 save_to_eeprom(void);
u8 *ptr_03000ffc_plus_1ff8(void);
void eeprom_save_slots(u8 *hdr, u32 n);
u16 eeprom_store_blocks(u16 first, u16 size);
u32 save_data_verify(void)
{
  vu16 savedIe;
  u8 spare[4];
  u32 zero;
  struct SaveFile *save;
  u8 *p;
  u8 *hdr;
  s32 i;
  s32 tries;
  if (sub_081DB7B8(0x40) != 0)
  {
    return 0;
  }
  if (gUnk_03000FFC != 0)
  {
    return 0;
  }
  gUnk_03000FFC = (u32) heap_alloc(0x2000, 1, gSaveHeapTag, 1);
  savedIe = REG_IE;
  REG_IME = 0;
  REG_IE = 0;
  p = (u8 *) gUnk_03000FFC;
  for (i = 0; i < gUnk_03001BD0[2]; i++)
  {
    for (tries = 0; tries < 5; tries++)
    {
      if (eeprom_read_block(i, p) == 0)
      {
        break;
      }
    }

    if (tries == 5)
    {
      break;
    }
    p += 8;
  }

  save = (struct SaveFile *) gUnk_03000FFC;
  for (i = 0; i < 6; i++)
  {
    if (save->magic[i] != gDefaultHeaderPtr[i])
    {
      save->unk7 |= 1;
      save->magic[i] = gDefaultHeaderPtr[i];
    }
  }

  for (i = 0; i < 3; i++)
  {
    if ((save->valid >> i) & 1)
    {
      u8 *slot = ((u8 *) save) + (i * 0x6F8);
      if (((slot[0x10] == i) && (slot[0x12] == 'A')) && (slot[0x13] == 'D'))
      {
        u8 *s = ((u8 *) save) + (i * 0x6F8);
        if (s[0x11] == ((u8) save_checksum(s + 0x14, 0x6F0)))
        {
          continue;
        }
      }
      save->unk7 |= 1 << (i + 1);
    }
    else
    {
      zero = 0;
      cpu_set(&zero, &save->slots[i], 0x050001BE);
    }
  }

  REG_IE = savedIe;
  if (save->unk7 & 1)
  {
    zero = 0;
    cpu_fast_set(&zero, save, 0x01000800);
    save->magic[0] = 'M';
    save->magic[1] = 'A';
    save->magic[2] = 'L';
    save->magic[3] = 'R';
    save->magic[4] = 'P';
    save->magic[5] = 'G';
    save->valid = 0;
    save->unk7 = 0;
    if (tries != 5)
    {
      eeprom_store_blocks(0, 8);
      save_to_eeprom();
    }
    hdr = ptr_03000ffc_plus_1ff8();
    ((u32 *) hdr)[0] = 20000;
    ((u32 *) hdr)[1] = 3;
    if (tries == 5)
    {
      eeprom_save_slots(hdr, 1);
    }
    gSys.lang8C0 = 7;
    gSys.optA = 0;
    gSys.optB = 0;
  }
  else
  {
    if (save->unk7 != 0)
    {
      for (i = 0; i < 3; i++)
      {
        if ((save->unk7 >> (i + 1)) & 1)
        {
          u32 clear = 0;

          save->valid &= ~(1 << i);
          zero = clear;
          cpu_set(&zero, &save->slots[i], 0x050001BE);
        }
      }

    }
    hdr = ptr_03000ffc_plus_1ff8();
    if (hdr[7] != ((u8) save_checksum(hdr, 7)))
    {
      ((u32 *) hdr)[0] = 20000;
      ((u32 *) hdr)[1] = 3;
    }
    if (save->opts.sum == ((u8) save_checksum((u8 *) (&save->opts), 7)))
    {
      gSys.lang8C0 = save->opts.lang;
      gSys.optA = save->opts.optA;
      gSys.optB = save->opts.optB;
    }
    else
    {
      gSys.lang8C0 = 0;
      gSys.optA = 0;
      gSys.optB = 0;
    }
  }
  save->unk7 = 0;
  if (tries == 5)
  {
    return 0;
  }
  return 1;
}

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

/* songs reuses the second parameter, which the original never reads: a call result assigned to a
 * promoted u8 parameter is stored as a byte (`strb` to its stack slot, read back with `ldr`).
 * Only remaining diff: the original computes the slot index in r1 and copies it to r2 right
 * before `strb r2, [r0, #0x10]`; only register variables (as in save_slot) reproduce that. */
NONMATCH("asm/code_081233BC/save_game_flush_irq_off.s", u32 save_game_flush_irq_off(u32 mode, u8 songs, u8 *out))
{
    struct SaveFile *save;
    vu16 savedIe;
    s32 i;
    s32 attempt;
    s32 wc;
    s32 vc;
    s32 n;
    s32 blocks;
    u32 blk;
    u8 *ptr;
    u16 res;

    save = (struct SaveFile *)gUnk_03000FFC;
    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    songs = stop_song_slots(out);
    save->magic[0] = 'M';
    save->magic[1] = 'A';
    save->magic[2] = 'L';
    save->magic[3] = 'R';
    save->magic[4] = 'P';
    save->magic[5] = 'G';
    save->unk7 = 0;
    if (mode != 1)
    {
        if (mode == 0)
        {
            save_slot_store();
            save->slots[CUR_SAVE_SLOT].playTime = gSys.playTime;
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(gParty, save->slots[CUR_SAVE_SLOT].party, 0x1BC);
        }
        save->valid |= 1 << CUR_SAVE_SLOT;
        save->slots[CUR_SAVE_SLOT].index = CUR_SAVE_SLOT;
        save->slots[CUR_SAVE_SLOT].sum = save_checksum(save->slots[CUR_SAVE_SLOT].data, 0x6F0);
        save->slots[CUR_SAVE_SLOT].tag[0] = 'A';
        save->slots[CUR_SAVE_SLOT].tag[1] = 'D';
        for (i = 0; i < 4; i++)
            save->slots[CUR_SAVE_SLOT].tail[i] = 0;
    }
    blk = 0;
    attempt = 0;
    vc = 1;
    wc = 1;
    while (attempt < 5)
    {
        res = 0;
        for (ptr = (u8 *)gUnk_03000FFC, i = 0; i < wc && (res = eeprom_write_block_wait(blk + i, ptr)) == 0; i++)
            ptr += 8;
        if (res == 0)
        {
            for (ptr = (u8 *)gUnk_03000FFC, i = 0, n = vc; i < (short)n && (res = eeprom_verify(blk + i, ptr)) == 0; i++)
                ptr += 8;
            if (res == 0)
                break;
        }
        attempt++;
    }
    if (attempt == 5)
    {
        if (songs != 0)
        {
            if (songs & 1)
                slot_set_mode(0, 0xFF, 0x1E);
            if (songs & 2)
                slot_set_mode(1, 0xFF, 0x1E);
        }
        REG_IE = savedIe;
        return 0;
    }
    blk = CUR_SAVE_SLOT * 223 + 2;
    attempt = 0;
    blocks = 0xDF;
    while (attempt < 5)
    {
        res = 0;
        for (ptr = (u8 *)&((struct SaveFile *)gUnk_03000FFC)->slots[CUR_SAVE_SLOT], i = 0, vc = 0xDF; i < blocks && (res = eeprom_write_block_wait(blk + i, ptr)) == 0; i++)
            ptr += 8;
        if (res == 0)
        {
            for (ptr = (u8 *)&((struct SaveFile *)gUnk_03000FFC)->slots[CUR_SAVE_SLOT], i = 0, n = vc; i < n && (res = eeprom_verify(blk + i, ptr)) == 0; i++)
                ptr += 8;
            if (res == 0)
                break;
        }
        attempt++;
    }
    REG_IE = savedIe;
    if (attempt == 5)
        return 0;
    return 1;
}
END_NONMATCH

/*
 * Fills the EEPROM save image's header and the selected save slot before it is
 * written out. mode 0 stores the current game (play time and party) into the
 * slot, 1 erases the slot; any other mode only refreshes its checksum and tags.
 */
void save_slot(u32 mode)
{
    struct SaveFile *save;
    u32 zero;
    s32 i;

    save = (struct SaveFile *)gUnk_03000FFC;
    save->magic[0] = 'M';
    save->magic[1] = 'A';
    save->magic[2] = 'L';
    save->magic[3] = 'R';
    save->magic[4] = 'P';
    save->magic[5] = 'G';
    save->unk7 = 0;
    if (mode != 1)
    {
        if (mode == 0)
        {
            save_slot_store();
            save->slots[CUR_SAVE_SLOT].playTime = gSys.playTime;
            /* 0xDE halfwords: the whole 0x1BC-byte party block */
            cpu_set(gParty, save->slots[CUR_SAVE_SLOT].party, 0xDE);
        }
        save->valid |= 1 << CUR_SAVE_SLOT;
        {
            register u32 bits asm("r2") = gUnk_03000D40 << 0x1C;
            register u32 slot asm("r1") = bits >> 0x1E;
            save->slots[slot].index = bits = slot;
        }
        save->slots[CUR_SAVE_SLOT].sum = save_checksum(save->slots[CUR_SAVE_SLOT].data, 0x6F0);
        save->slots[CUR_SAVE_SLOT].tag[0] = 'A';
        save->slots[CUR_SAVE_SLOT].tag[1] = 'D';
        for (i = 0; i < 4; i++)
            save->slots[CUR_SAVE_SLOT].tail[i] = 0;
    }
    else
    {
        /* 32-bit fill of 0x1BE words: the whole 0x6F8-byte slot */
        zero = 0;
        cpu_set(&zero, &save->slots[CUR_SAVE_SLOT], 0x050001BE);
        save->valid &= ~(1 << CUR_SAVE_SLOT);
    }
}

/* Writes sizeBytes of the save buffer (gUnk_03000FFC, 8-byte blocks) to EEPROM from block firstBlock,
 * then reads each written block back and checks it. Block 0 is the 8-byte header. Interrupts, DMA and
 * timers are paused meanwhile, and each block gets up to 5 tries. A write stops at the end of the
 * current save slot. Returns the next block to write, or 0xFFFF if a block never verified. */
u16 eeprom_store_blocks(u16 firstBlock, u16 sizeBytes)
{
    u8 stop = 0xFF;
    vu16 savedIe;
    vu16 savedDispstat;
    u8 *src;
    s32 blk;
    s32 tries;
    u16 err;

    if (firstBlock == 0)
        sizeBytes = 8;
    savedIe = REG_IE;
    savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_DISPSTAT = 0;
    REG_DMA0CNT_H &= 0x3FFF;
    REG_DMA1CNT_H &= 0x3FFF;
    REG_DMA2CNT_H &= 0x3FFF;
    REG_DMA3CNT_H &= 0x3FFF;
    REG_TM0CNT_H &= 0xFFBF;
    REG_TM1CNT_H &= 0xFFBF;
    REG_TM2CNT_H &= 0xFFBF;
    REG_TM3CNT_H &= 0xFFBF;
    REG_KEYCNT &= 0xBFFF;
    REG_JOYCNT &= 0xFFBF;
    REG_IF = savedIe;
    src = (u8 *)gUnk_03000FFC + firstBlock * 8;
    for (blk = 0; blk < sizeBytes >> 3; blk++)
    {
        for (tries = 0; tries < 5; tries++)
        {
            err = eeprom_write_block_wait(blk + firstBlock, src);
            if (err == 0)
                break;
        }
        if (tries == 5)
            break;
        src += 8;
        if (blk + firstBlock + 1 == (((gUnk_03000D40 << 28) >> 30) + 1) * 223 + 2)
        {
            stop = blk + 1;
            break;
        }
    }
    if (tries != 5)
    {
        s32 vblk;

        src = (u8 *)gUnk_03000FFC + firstBlock * 8;
        for (vblk = 0; vblk < sizeBytes >> 3; vblk++)
        {
            for (tries = 0; tries < 5; tries++)
            {
                err = eeprom_verify(vblk + firstBlock, src);
                if (err == 0)
                    break;
            }
            if (tries == 5)
                break;
            src += 8;
            if (vblk + firstBlock + 1 == (((gUnk_03000D40 << 28) >> 30) + 1) * 223 + 2)
                break;
        }
    }
    REG_DISPSTAT = savedDispstat;
    REG_IME = 0;
    REG_IE = savedIe;
    REG_IF = savedIe;
    REG_IME = 1;
    if (tries == 5)
    {
        firstBlock = 0xFFFF;
    }
    else if (firstBlock == 0)
    {
        firstBlock = ((gUnk_03000D40 << 28) >> 30) * 223 + 2;
    }
    else if (stop != 0xFF)
    {
        firstBlock = stop + firstBlock;
    }
    else
    {
        firstBlock += sizeBytes >> 3;
        if (firstBlock > 0x400)
            firstBlock = 0x400;
    }
    return firstBlock;
}
