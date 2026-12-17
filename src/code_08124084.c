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

extern const struct TileInfo gTileInfoTbl[];

extern const u8 gTimeTemplate[];
void *memcpy(void *dst, const void *src, unsigned long n);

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
u16 eeprom_read_block(u16 idx, void *dst);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
u8 save_data_verify(void)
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
      gSys.optA = save->opts.opt0;
      gSys.optB = save->opts.opt1;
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
 * promoted u8 parameter is stored as a byte (`strb` to its stack slot, read back with `ldr`). */
u32 save_game_flush_irq_off(u32 mode, u8 songs, u8 *out)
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
        save->slots[CUR_SAVE_SLOT].index = CUR_SAVE_SLOT & 3;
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
