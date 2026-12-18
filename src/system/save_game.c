/* agbcc: -fno-builtin */
/* EEPROM save data, save slots, and the save screen and menu with their status views (one large
 * atom). */

#include <string.h>
#include "global.h"
#include "struct/save_file.h"
#include "struct/eeprom_type.h"
#include "struct/area_entry.h"
#include "struct/save_ctl.h"
#include "struct/sys.h"
#include "struct/party.h"
#include "struct/save_slot.h"
#include "struct/save_opts.h"
#include "struct/party_sprite_rec.h"
#include "struct/key_state.h"
#include "struct/dma_channel.h"
#include "struct/obj_list.h"
#include "struct/bits12.h"
#include "struct/task_obj.h"
#include "struct/bits1_f.h"
#include "struct/anim_obj.h"
#include "struct/save_screen.h"
#include "struct/save_entry.h"
#include "struct/sys_keys78.h"
#include "struct/sys_bits888.h"
#include "struct/obj_lists.h"
#include "struct/menu_sprite.h"
#include "struct/sub_obj.h"
#include "struct/sys_view.h"
#include "system/ram_routines.h"
#include "system/agb_main.h"
#include "system/save_slot.h"
#include "system/save_game.h"
#include "structs.h"
#include "menu/menu_objects.h"
#include "menu/party_stats.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/scene_overlay.h"
#include "scene/script_owner.h"
#include "scene/sprite_nodes.h"
#include "script/party_rewards.h"
#include "system/link_window.h"
#include "system/save_slots.h"
#include "text/text_window.h"
#include "gfx/sprite_parts.h"
#include "gfx/model_parts.h"
#include "system/driver_params.h"
#include "scene/scene_sprites.h"
#include "text/text_printer.h"
#include "sound/mixer.h"
#include "agb/eeprom.h"
#include "agb/libagbsyscall.h"
#include "globals.h"


/* The selected save slot, from gSaveSlotCtl. */
#define CUR_SAVE_SLOT (((struct SaveCtl *)&gSaveSlotCtl)->slot)

static inline u32 save_checksum(u8 *data, s32 size)
{
    u32 sum = 0;
    s32 i;

    for (i = 0; i < size; i++)
        sum += data[i];
    return sum;
}

extern u8 *gParty;
extern u32 gSaveSlotCtl;
extern struct PartySpriteRec *gPartySpriteRecs;
extern u8 *gSaveImageBuf;
extern const u8 gPartyStateTag[];
extern const u32 gAreaPtrTable[];
extern const struct AreaEntry gAreaEntryTable[];


/* Returns the 32-bit value of area idx for the language set in gSys (lang8C0): gAreaPtrTable[idx]
 * points at a list of per-language pointers, and the one for the current language is followed. */
u32 area_ptr_lookup(u16 idx)
{
    const u32 *areaPtrs = gAreaPtrTable;
    const u32 *row = &areaPtrs[idx];
    u32 lang = gSys.lang;
    u32 *langPtrs = (u32 *)*row;
    return *(u32 *)*(lang + langPtrs);
}

/* Returns the 32-bit value of area `entry` (an index into gAreaEntryTable) for the language set in gSys. */
u32 area_table_lookup_081240AC(u16 entry)
{
    const u32 *areaPtrs = gAreaPtrTable;
    const struct AreaEntry *areaEntries = gAreaEntryTable;
    const u32 *row = &areaPtrs[areaEntries[entry].area];
    u32 lang = gSys.lang;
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
   slot's party block into it, then points gPartySpriteRecs at gParty's unk78 table. */
void state_load(void)
{
    struct SaveFile *saveFile = (struct SaveFile *)gSaveImageBuf;

    gParty = heap_alloc2(0x1BC, 1, gPartyStateTag, 0);
    cpu_set(&saveFile->slots[CUR_SAVE_SLOT].data.fields.party, gParty, 0xDE);
    gPartySpriteRecs = (struct PartySpriteRec *)(gParty + 0x78);
}

extern const u8 gSaveHeapTag[];
extern const u8 *gDefaultHeaderPtr;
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
  if (eeprom_select_type_kbits(0x40) != 0)
  {
    return 0;
  }
  if (gSaveImageBuf != 0)
  {
    return 0;
  }
  gSaveImageBuf = (u8 *) heap_alloc(0x2000, 1, gSaveHeapTag, 1);
  savedIe = REG_IE;
  REG_IME = 0;
  REG_IE = 0;
  p = gSaveImageBuf;
  for (i = 0; i < gSaveLayoutCurrent->blocks; i++)
  {
    for (tries = 0; tries < 5; tries++)
    {
      if (eeprom_read_block(i, (u16 *)p) == 0)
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

  save = (struct SaveFile *) gSaveImageBuf;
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
    gSys.lang = 7;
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
      gSys.lang = save->opts.lang;
      gSys.optA = save->opts.opt0;
      gSys.optB = save->opts.opt1;
    }
    else
    {
      gSys.lang = 0;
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

    save = (struct SaveFile *)gSaveImageBuf;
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
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(gParty, &save->slots[CUR_SAVE_SLOT].data.fields.party, 0x1BC);
        }
        save->valid |= 1 << CUR_SAVE_SLOT;
        save->slots[CUR_SAVE_SLOT].index = CUR_SAVE_SLOT & 3;
        save->slots[CUR_SAVE_SLOT].sum = save_checksum(save->slots[CUR_SAVE_SLOT].data.bytes, 0x6F0);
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
        for (ptr = gSaveImageBuf, i = 0; i < wc && (res = eeprom_write_block_wait(blk + i, (u16 *)ptr)) == 0; i++)
            ptr += 8;
        if (res == 0)
        {
            for (ptr = gSaveImageBuf, i = 0, n = vc; i < (short)n && (res = eeprom_verify(blk + i, (u16 *)ptr)) == 0; i++)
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
        for (ptr = (u8 *)&((struct SaveFile *)gSaveImageBuf)->slots[CUR_SAVE_SLOT], i = 0, vc = 0xDF; i < blocks && (res = eeprom_write_block_wait(blk + i, (u16 *)ptr)) == 0; i++)
            ptr += 8;
        if (res == 0)
        {
            for (ptr = (u8 *)&((struct SaveFile *)gSaveImageBuf)->slots[CUR_SAVE_SLOT], i = 0, n = vc; i < n && (res = eeprom_verify(blk + i, (u16 *)ptr)) == 0; i++)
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

    save = (struct SaveFile *)gSaveImageBuf;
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
            cpu_set(gParty, &save->slots[CUR_SAVE_SLOT].data.fields.party, 0xDE);
        }
        save->valid |= 1 << CUR_SAVE_SLOT;
        {
            register u32 bits asm("r2") = gSaveSlotCtl << 0x1C;
            register u32 slot asm("r1") = bits >> 0x1E;
            save->slots[slot].index = bits = slot;
        }
        save->slots[CUR_SAVE_SLOT].sum = save_checksum(save->slots[CUR_SAVE_SLOT].data.bytes, 0x6F0);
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

/* Writes sizeBytes of the save buffer (gSaveImageBuf, 8-byte blocks) to EEPROM from block firstBlock,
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
    src = gSaveImageBuf + firstBlock * 8;
    for (blk = 0; blk < sizeBytes >> 3; blk++)
    {
        for (tries = 0; tries < 5; tries++)
        {
            err = eeprom_write_block_wait(blk + firstBlock, (u16 *)src);
            if (err == 0)
                break;
        }
        if (tries == 5)
            break;
        src += 8;
        if (blk + firstBlock + 1 == (((gSaveSlotCtl << 28) >> 30) + 1) * 223 + 2)
        {
            stop = blk + 1;
            break;
        }
    }
    if (tries != 5)
    {
        s32 vblk;

        src = gSaveImageBuf + firstBlock * 8;
        for (vblk = 0; vblk < sizeBytes >> 3; vblk++)
        {
            for (tries = 0; tries < 5; tries++)
            {
                err = eeprom_verify(vblk + firstBlock, (u16 *)src);
                if (err == 0)
                    break;
            }
            if (tries == 5)
                break;
            src += 8;
            if (vblk + firstBlock + 1 == (((gSaveSlotCtl << 28) >> 30) + 1) * 223 + 2)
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
        firstBlock = ((gSaveSlotCtl << 28) >> 30) * 223 + 2;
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

struct SaveHdrBits
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 hi : 2;
};

/* A sprite of the save screen (the cursor and the party members shown per slot). */
struct SlotSprite
{
    s16 x;
    s16 y;
    u8 filler4[0xE - 0x4];
    u16 attr2;
    u8 b0_10 : 1;
    u8 b1_5_10 : 5;
    u8 b6_7_10 : 2;
    u8 filler11;
    u8 b0_12 : 1;
    u8 b1_2_12 : 2;
    u8 b3_12 : 1;
    u8 b4_12 : 1;
    u8 b5_7_12 : 3;
    u8 filler13[0x1F - 0x13];
    u8 f0_1F : 2;
    u8 f2_1F : 2;
    u8 f4_1F : 2;
    u8 f6_1F : 2;
    u8 filler20[0x29 - 0x20];
    u8 b0_29 : 1;
    u8 b1_29 : 1;
    u8 b2_4_29 : 3;
    u8 b5_29 : 1;
    u8 b6_7_29 : 2;
};

struct ScreenObj
{
    u8 state;
    u8 filler1[0x14 - 0x1];
    struct ScreenObj *unk14;
    const void *cls18;
    struct SlotSprite *cursor1C;
    struct SlotSprite *slotSprites20[6]; /* two per save slot */
    u8 filler38[0x48 - 0x38];
    u8 *save48;         /* the EEPROM image (gSaveImageBuf) */
    u32 palMask4C;
    u8 *settings50;     /* gKeySettings: KEY_REPEAT_DELAY, KEY_REPEAT_RATE */
    void *heapBlock54;
    u8 *tiles58;
    u8 filler5C[0x60 - 0x5C];
    u32 entry60;
    u8 filler64[0xC8 - 0x64];
    u8 *dataC8;
    u8 *bufCC;
    s32 sizeD0;
    s32 sizeD4;
    u16 vramD8;
    u16 vramDA;
    u16 vramDC;
    u16 vramDE;
    u8 fillerE0[0xE4 - 0xE0];
    u16 flagsE4;
    u16 dispcntE6;
    u16 blockE8;
    u16 unkEA;
    u16 timerEC;
    u8 unkEE;
    u8 unkEF;
    u8 modeF0;
    u8 slotsUsedF1;
    u8 busyF2;
    u8 unkF3;
    u8 songMaskF4;
    u8 songsF5[2];
    u8 unkF7;           /* the key repeat delay from before open_screen */
    u8 unkF8;           /* the key repeat rate from before open_screen */
    u8 unkF9;
    s8 slotFA;
    s8 unkFB;
    u8 fillerFC[0x100 - 0xFC];
    struct SpriteListRow rows100[3];
    u8 order154[3];
    u8 filler157;
    struct ScreenObj *childTask158;
    struct ScreenObj *childObj15C;
    void *auxObj160;
};
extern const u8 gSaveScreenClass[];
extern const u8 gOpenScreenTaskTag[];
extern const u8 gOpenScreenObjTag[];
/* Bytes of gKeySettings: frames before a held key repeats, and frames between repeats. */
#define KEY_REPEAT_DELAY 8
#define KEY_REPEAT_RATE 9


#define EEPROM_BLOCK_COUNT 0x400 // 8-byte blocks in the 8 KiB EEPROM

extern u8 gEraseSongMask; // song slots playing (bit 0, bit 1) when an EEPROM erase started
extern u8 gEraseSongIds[]; // both slots' song ids, saved when an EEPROM erase started

/* Stops both song slots and the sound DMAs, saving their song ids in dst[0..1];
 * returns which slots were playing (bit 0, bit 1). Same as sound_slots_save_reset. */
static inline u32 stop_sound_slots(u8 *dst)
{
    u32 flags = 0;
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

/* Starts a blank save: clears the 8 KiB EEPROM image at gSaveImageBuf and writes its header
 * ("MALRPG", no save slots in use, the default option bits and their checksum at byte 15) and the
 * record in its last 8 bytes that check_warm_reset_counter uses (20000 and 3, checksummed in byte
 * 7). Then stops both song slots and the sound FIFO DMAs 1 and 2. */
void init_save_buffer(void)
{
    s32 trailerSum;
    s32 headerSum;
    u8 *save;
    u8 *trailer;
    u32 zero;
    s32 i;
    struct DmaChannel *dma1;
    struct DmaChannel *dma2;

    save = gSaveImageBuf;
    zero = 0;
    cpu_fast_set(&zero, save, 0x01000800); /* fill 0x800 words */
    save[0] = 'M';
    save[1] = 'A';
    save[2] = 'L';
    save[3] = 'R';
    save[4] = 'P';
    save[5] = 'G';
    save[6] = 0; /* save slots in use (save_slot_in_use) */
    save[7] = 0;
    ((struct SaveHdrBits *)&save[8])->lo3 = 7;
    ((struct SaveHdrBits *)&save[8])->bit3 = 0;
    ((struct SaveHdrBits *)&save[8])->bit4 = 0;
    ((struct SaveHdrBits *)&save[8])->bit5 = 0;
    headerSum = 0;
    for (i = 8; i <= 0xE; i++)
        headerSum += save[i];
    save[0xF] = headerSum;
    trailer = ptr_03000ffc_plus_1ff8();
    *(u32 *)trailer = 20000;
    *(u32 *)(trailer + 4) = 3;
    trailerSum = 0;
    for (i = 0; i <= 6; i++)
        trailerSum += trailer[i];
    trailer[7] = trailerSum;
    slot_reset(0);
    slot_reset(1);
    /* clear repeat and start timing, then the enable bit */
    dma1 = (struct DmaChannel *)0x040000BC;
    *(u16 *)&dma1->cntH = dma1->cntH & 0xC5FF;
    *(u16 *)&dma1->cntH = dma1->cntH & 0x7FFF;
    dma1->cntH;
    dma2 = (struct DmaChannel *)0x040000C8;
    *(u16 *)&dma2->cntH = dma2->cntH & 0xC5FF;
    *(u16 *)&dma2->cntH = dma2->cntH & 0x7FFF;
    dma2->cntH;
}

/* Writes sizeBytes of the save buffer (gSaveImageBuf, 8-byte blocks) to EEPROM from firstBlock, then
 * reads each written block back and checks it. Interrupts, DMA and timers are paused meanwhile, and
 * each block gets up to 5 tries. Returns the next block to write, or 0xFFFF if a block never verified. */
u16 save_blocks_write(u16 firstBlock, u16 sizeBytes)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u8 *src;
    s32 blk;
    s32 vblk;
    s32 tries;
    u16 err;

    savedIe = REG_IE;
    savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_IF = savedIe;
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
    err = 0;
    src = gSaveImageBuf + firstBlock * 8;
    for (blk = 0; blk < sizeBytes >> 3; blk++)
    {
        for (tries = 0; tries < 5; tries++)
        {
            err = eeprom_write_block_wait(blk + firstBlock, (u16 *)src);
            if (err == 0)
                break;
        }
        if (tries == 5)
            break;
        src += 8;
        if (blk + firstBlock + 1 == EEPROM_BLOCK_COUNT)
            break;
    }
    if (tries == 5)
    {
        src = gSaveImageBuf + firstBlock * 8;
        for (vblk = 0; vblk < sizeBytes >> 3; vblk++)
        {
            for (tries = 0; tries < 5; tries++)
            {
                err = eeprom_verify(vblk + firstBlock, (u16 *)src);
                if (err == 0)
                    break;
            }
            if (tries == 5)
                break;
            src += 8;
            if (vblk + firstBlock + 1 == EEPROM_BLOCK_COUNT)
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
    else
    {
        firstBlock += sizeBytes >> 3;
        if (firstBlock > EEPROM_BLOCK_COUNT)
            firstBlock = EEPROM_BLOCK_COUNT;
    }
    return firstBlock;
}

/* Writes the save block to EEPROM with interrupts, DMA and timers switched off, retrying each
   write up to 5 times and verifying it when a write fails. The checksum of bytes 8..14 goes into
   byte 15 first. The registers are restored and sound is reinitialised afterwards.
   Returns 1 on success, 0 if the write could not be made good. */
u32 save_to_eeprom(void)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u8 soundSlots[2];
    u8 *saveBuf;
    u8 *block;
    s32 firstBlock;
    u32 i;
    s32 tries;
    s32 checksum;

    saveBuf = gSaveImageBuf;
    checksum = stop_sound_slots(soundSlots);
    savedIe = REG_IE;
    savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_IF = savedIe;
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
    checksum = 0;
    for (i = 8; i <= 0xE; i++)
        checksum += saveBuf[i];
    saveBuf[0xF] = checksum;
    firstBlock = 1;
    block = gSaveImageBuf + 8;
    for (i = 0; i < 1; i++)
    {
        for (tries = 0; tries < 5; tries++)
        {
            if (eeprom_write_block_wait(i + firstBlock, (u16 *)block) == 0)
                break;
        }
        if (tries == 5)
            break;
        block += 8;
    }
    if (tries == 5)
    {
        block = gSaveImageBuf + 8;
        for (i = 0; i < 1; i++)
        {
            for (tries = 0; tries < 5; tries++)
            {
                if ((u16)eeprom_verify(i + firstBlock, (u16 *)block) == 0)
                    break;
            }
            if (tries == 5)
                break;
            block += 8;
        }
    }
    REG_DISPSTAT = savedDispstat;
    REG_IME = 0;
    REG_IE = savedIe;
    REG_IF = savedIe;
    REG_IME = 1;
    sound_driver_init();
    if (tries == 5)
        return 0;
    return 1;
}

/* Saves the 8-byte save slot in buf to EEPROM block 0x3FF (checksum in byte 7, written and then
 * verified, up to 5 tries each), with interrupts, DMA, timers and keypad stopped meanwhile. Unless
 * keepSound is set, the sound is stopped and its slots restarted afterwards. Returns 1 on success. */
u32 eeprom_save_slots(u8 *buf, u8 keepSound)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u8 slots[2];
    u8 *blockPtr;
    s32 eepromBlock;
    s32 i;
    s32 tries;
    s32 sum;
    u32 mask;

    if (keepSound == 0)
        mask = stop_sound_slots(slots);
    savedIe = REG_IE;
    savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_IE = 0;
    REG_IF = savedIe;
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
    sum = 0;
    for (i = 0; i <= 6; i++)
        sum += buf[i];
    buf[7] = sum;
    eepromBlock = 0x3FF;
    blockPtr = buf;
    for (i = 0; i < 1; i++)
    {
        for (tries = 0; tries < 5; tries++)
        {
            if (eeprom_write_block_wait(i + eepromBlock, (u16 *)blockPtr) == 0)
                break;
        }
        if (tries == 5)
            break;
        blockPtr += 8;
    }
    if (tries == 5)
    {
        blockPtr = buf;
        for (i = 0; i < 1; i++)
        {
            for (tries = 0; tries < 5; tries++)
            {
                if ((u16)eeprom_verify(i + eepromBlock, (u16 *)blockPtr) == 0)
                    break;
            }
            if (tries == 5)
                break;
            blockPtr += 8;
        }
    }
    REG_DISPSTAT = savedDispstat;
    REG_IME = 0;
    REG_IE = savedIe;
    REG_IF = savedIe;
    REG_IME = 1;
    if (keepSound == 0)
    {
        sound_driver_init();
        if (mask != 0)
        {
            if (mask & 1)
                slot_set_mode(0, 0xFF, 0x1E);
            if (mask & 2)
                slot_set_mode(1, 0xFF, 0x1E);
        }
    }
    if (tries == 5)
        return 0;
    return 1;
}
u32 save_game_flush_dma_off(u32 mode, u8 fill)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u16 data[4];
    u8 slots[2];
    u32 zero;
    u32 mask;
    u16 *p;
    u16 pattern;
    s32 count;
    s32 start;
    s32 tries;
    s32 i;
    u16 err;

    savedIe = REG_IE;
    savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_IF = savedIe;
    REG_DISPSTAT = 0;
    mask = stop_sound_slots(slots);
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
    pattern = (fill << 8) | fill;
    p = data;
    for (i = 0; i < 8; i += 2)
        *p++ = pattern;
    switch (mode)
    {
    case 0:
        start = 0;
        count = 0x2A0;
        break;
    case 1:
        start = 0;
        count = gSaveLayoutCurrent->blocks;
        break;
    }
    for (tries = 0; tries < 5; tries++)
    {
        err = 0;
        p = data;
        for (i = start; i < count; i++)
        {
            err = eeprom_write_block_wait(i, p);
            if (err != 0)
                break;
            p += 4;
        }
        if (err == 0)
        {
            p = data;
            for (i = start; i < count; i++)
            {
                err = eeprom_verify(i, p);
                if (err != 0)
                    break;
                p += 4;
            }
            if (err == 0)
                break;
        }
    }
    if (tries != 5)
    {
        zero = 0;
        cpu_set(&zero, (void *)gSaveImageBuf, 0x05000800);
    }
    if (mask != 0)
    {
        if (mask & 1)
            slot_set_mode(0, 0xFF, 0x1E);
        if (mask & 2)
            slot_set_mode(1, 0xFF, 0x1E);
    }
    REG_DISPSTAT = savedDispstat;
    REG_IME = 0;
    REG_IE = savedIe;
    REG_IF = savedIe;
    {
        register u32 ret asm("r0") = 1;
        REG_IME = ret;
        if (tries == 5)
            ret = 0;
        return ret;
    }
}

// Writes buf (8-byte blocks) to the EEPROM from block `offset` counted back from the end of the save
// area to its last block, then reads each block back and checks it. Runs with interrupts off:
// stops the song slots, resets the sound driver and restarts the slots that were playing.
void save_game_flush_sound_off(u8 *buf, u16 offset)
{
    vu16 savedIe;
    u8 unused[8];
    u8 songIds[2];
    s32 blk;
    s32 first;
    u8 *p;
    u32 playing;

    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    playing = stop_sound_slots(songIds);
    first = EEPROM_BLOCK_COUNT;
    if ((offset & 7) != 0)
        first = first - ((offset >> 3) + 1);
    else
        first -= (offset >> 3);
    p = buf;
    for (blk = first; blk < gSaveLayoutCurrent->blocks; blk++)
    {
        eeprom_write_block_wait(blk, (u16 *)p);
        p += 8;
    }
    p = buf;
    for (blk = first; blk < gSaveLayoutCurrent->blocks; blk++)
    {
        eeprom_verify(blk, (u16 *)p);
        p += 8;
    }
    sound_driver_init();
    if (playing != 0)
    {
        if (playing & 1)
            slot_set_mode(0, 0xFF, 0x1E);
        if (playing & 2)
            slot_set_mode(1, 0xFF, 0x1E);
    }
    REG_IE = savedIe;
}

// One step of wiping the save EEPROM: writes 8 zero bytes to `block` and verifies them,
// with interrupts off. Block 0 stops both song slots (remembering which were playing);
// after the last block they are started again.
u16 eeprom_write_block_muted(u32 unused0, u32 unused1, u16 block)
{
    vu16 savedIe;
    u16 zeros[4];
    s32 ofs;
    u32 playingMask;
    u32 savedMask;
    u8 mask;
    struct Sys *sys;
    u8 *songs;
    u16 *fill;
    u16 *start;
    s32 nextBlock;

    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    if (block == 0)
    {
        sys = &gSys;
        sys->cpuCopy = 1;
        songs = gEraseSongIds;
        playingMask = 0;
        if ((u8)slot_bit_test(0) == 1)
            playingMask = 1;
        songs[0] = sys->songSlot[0];
        slot_reset(0);
        if ((u8)slot_bit_test(1) == 1)
            playingMask |= 2;
        songs[1] = sys->songSlot[1];
        slot_reset(1);
        sound_dma_reset();
        gEraseSongMask = playingMask;
    }
    fill = zeros;
    start = fill;
    nextBlock = block + 1;
    for (ofs = 0; ofs < 8; ofs += 2)
        *fill++ = 0;
    fill = zeros;
    fill = start;
    eeprom_write_block_wait(block, fill);
    eeprom_verify(block, zeros);
    if (nextBlock == EEPROM_BLOCK_COUNT)
    {
        gSys.cpuCopy = 0;
        savedMask = gEraseSongMask;
        mask = savedMask;
        if (mask != 0)
        {
            if (mask & 1)
                slot_set_mode(0, 0xFF, 0x1E);
            if (mask & 2)
                slot_set_mode(1, 0xFF, 0x1E);
        }
    }
    REG_IE = savedIe;
    return nextBlock;
}

/* Reads the whole EEPROM save image into buf, one 8-byte block at a time, retrying the whole
 * read up to 5 times. Interrupts are off meanwhile, and the song slots that were playing are
 * restarted afterwards. Returns 1. */
u32 eeprom_read_slots_setup(u8 *buf)
{
    vu16 savedIe;
    u8 songIds[2];
    s32 attempt;
    s32 block;
    u8 *cursor;
    u16 err;
    u32 playingSlots;

    playingSlots = stop_sound_slots(songIds);
    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    for (attempt = 0; attempt < 5; attempt++)
    {
        err = 0;
        cursor = buf;
        for (block = 0; block < gSaveLayoutCurrent->blocks; block++)
        {
            err = eeprom_read_block(block, (u16 *)cursor);
            if (err != 0)
                break;
            cursor += 8;
        }
        if (err == 0)
            break;
    }
    if (playingSlots != 0)
    {
        if (playingSlots & 1)
            slot_set_mode(0, 0xFF, 0x1E);
        if (playingSlots & 2)
            slot_set_mode(1, 0xFF, 0x1E);
    }
    REG_IE = savedIe;
    return 1;
}

/* Writes the save data in buf to every EEPROM block, reads it back to verify, and retries the whole
 * write up to 5 times. The song slots are stopped meanwhile and restarted afterward. Returns 1 when
 * a pass verified, 0 when all 5 passes failed. */
u32 eeprom_write_slots_setup(u8 *buf)
{
    vu16 savedIe;
    u8 songIds[2];
    s32 attempt;
    s32 block;
    s32 firstBlock;
    s32 blockCount;
    u8 *cursor;
    u16 err;
    u32 playingSlots;

    playingSlots = stop_sound_slots(songIds);
    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    firstBlock = 0;
    blockCount = gSaveLayoutCurrent->blocks;
    for (attempt = 0; attempt < 5; attempt++)
    {
        err = 0;
        cursor = buf;
        for (block = firstBlock; block < blockCount; block++)
        {
            err = eeprom_write_block_wait(block, (u16 *)cursor);
            if (err != 0)
                break;
            cursor += 8;
        }
        if (err == 0)
        {
            cursor = buf;
            for (block = firstBlock; block < blockCount; block++)
            {
                err = eeprom_verify(block, (u16 *)cursor);
                if (err != 0)
                    break;
                cursor += 8;
            }
            if (err == 0)
                break;
        }
    }
    REG_IE = savedIe;
    if (playingSlots != 0)
    {
        if (playingSlots & 1)
            slot_set_mode(0, 0xFF, 0x1E);
        if (playingSlots & 2)
            slot_set_mode(1, 0xFF, 0x1E);
    }
    if (attempt == 5)
        return 0;
    return 1;
}

/* Returns the save image's 8-byte trailer, the last block of the EEPROM save buffer at gSaveImageBuf (+0x1FF8). */
u8 *ptr_03000ffc_plus_1ff8(void)
{
    return gSaveImageBuf + 0x1FF8;
}

/* Returns 1 when the selected save slot (gSaveSlotCtl bits 2-3) has its bit set in byte 6 of the
   save image (gSaveImageBuf), one bit per slot; 0 otherwise. */
u8 save_slot_in_use(void)
{
    s32 flags = (gSaveImageBuf)[6];
    if (((flags >> ((gSaveSlotCtl << 0x1C) >> 0x1E)) & 1) != 0)
        return 1;
    return 0;
}

/* Sets the volume of each song slot picked by slotMask (bit 0 = slot 0, bit 1 = slot 1), fading over 30 frames.
 * songs is not used here. */
void set_sound_slot_modes(u8 slotMask, u8 *songs, u8 volume)
{
    if (slotMask != 0)
    {
        if (slotMask & 1)
            slot_set_mode(0, volume, 0x1E);
        if (slotMask & 2)
            slot_set_mode(1, volume, 0x1E);
    }
}

/* Stops both song slots and the sound DMAs, saving their song ids in saved_songs[0..1]. Returns which
 * slots were playing: bit 0 for slot 0, bit 1 for slot 1. */
u32 sound_slots_save_reset(u8 *saved_songs)
{
    u32 playing = 0;
    if ((u8)slot_bit_test(0) == 1)
        playing = 1;
    saved_songs[0] = gSys.songSlot[0];
    slot_reset(0);
    if ((u8)slot_bit_test(1) == 1)
        playing |= 2;
    saved_songs[1] = gSys.songSlot[1];
    slot_reset(1);
    sound_dma_reset();
    return playing;
}

/* Copies the songs of players 1 and 2 into dst[0] and dst[1] and resets both slots' fields to
 * (0, value & 0xFF). Returns a mask: bit 0 if player 1's slot is active, bit 1 if player 2's is. */
u32 stash_sound_slots(u8 *dst, u32 value)
{
    u32 active = 0;
    if ((u8)slot_bit_test(0) == 1)
        active = 1;
    dst[0] = gSys.songSlot[0];
    value = (u8)value;
    set_slot_fields(0, 0, value);
    if ((u8)slot_bit_test(1) == 1)
        active |= 2;
    dst[1] = gSys.songSlot[1];
    set_slot_fields(1, 0, value);
    return active;
}

/* Save checksum: the sum of the len bytes at data. The save files keep only its low byte. */
u32 checksum_bytes_sum(u8 *data, u16 len)
{
    s32 i;
    s32 sum = 0;

    for (i = 0; i < len; i++)
        sum += data[i];
    return sum;
}

/* Opens the save screen: inserts obj as a task of the given kind, saves the key repeat delay and rate
 * and sets them to 10 and 8 frames, creates its child task and menu object (both pointing back at obj),
 * then runs a frame and sets bits 5 and 6 of byte 0x84C of gKeySettings. */
struct ScreenObj *open_screen(struct ScreenObj *obj, u8 kind, u8 *arg, u16 flags)
{
    struct ScreenObj *menu;
    struct ScreenObj **taskSlot;
    struct ScreenObj **menuSlot;

    task_insert((struct ListNode *)obj, kind, arg);
    obj->cls18 = gSaveScreenClass;
    obj->flagsE4 = flags;
    obj->settings50 = gKeySettings;
    obj->unkF7 = gKeySettings[KEY_REPEAT_DELAY];
    obj->unkF8 = obj->settings50[KEY_REPEAT_RATE];
    obj->settings50[KEY_REPEAT_DELAY] = 10;
    obj->settings50[KEY_REPEAT_RATE] = 8;
    taskSlot = &obj->childTask158;
    *taskSlot = create_child_task(heap_alloc2(0x1C, 0, gOpenScreenTaskTag, 0), 8, (u8 *)gOpenScreenTaskTag);
    menuSlot = &obj->childObj15C;
    menu = (struct ScreenObj *)menu_obj_init(heap_alloc2(0x5C, 0, gOpenScreenObjTag, 1), 8, gOpenScreenObjTag, 8);
    *menuSlot = menu;
    (*taskSlot)->unk14 = obj;
    menu->unk14 = obj;
    frame_update();
    gKeySettings[0x84C] |= 0x20;
    gKeySettings[0x84C] |= 0x40;
    *(u16 *)0x02000000 = 0;
    return obj;
}

/* Closes the save screen: resets its class and the shadow registers and system flags it set,
 * destroys the owner, child menu and task objects it opened and frees its heap block, then
 * removes its own task with the given kind. */
void close_screen(struct ScreenObj *screen, u32 kind)
{
    screen->cls18 = gSaveScreenClass;
    *(u16 *)0x02000000 = 0;
    *(u16 *)0x02000048 = 0;
    *(u16 *)0x0200004A = 0;
    *(u16 *)0x02000050 = 0;
    gSys.oamSwap = 0;
    gSys.oamBank = 0;
    gSys.cpuCopy = 0;
    if (screen->auxObj160 != 0)
        owner_destroy(screen->auxObj160, 3);
    run_pending_obj_callbacks();
    if (screen->heapBlock54 != 0)
        heap_free_a(screen->heapBlock54);
    if (screen->childObj15C != 0)
        menu_obj_free((struct MenuTable *)screen->childObj15C, 3);
    if (screen->childTask158 != 0)
        task_remove((struct ListNode *)screen->childTask158, 3);
    task_remove((struct ListNode *)screen, kind);
}

extern const u8 gSaveTileBufTag[];
extern const u8 gSaveUnpackBufTag[];
extern const u8 gSaveScreenOwnerTag[];
extern const u8 gSaveFinishSceneTag[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern u8 gUnpackQueueCount;
extern u16 gBgPaletteShadow;
void decompress_routine_tail(void);


/* The tile heap base of the save screen's text owner. */
#define OWNER_VRAM_BASE(obj) (*(u32 *)(*(u8 **)(*(u8 **)((u8 *)(obj)->auxObj160 + 0x28) + 4) + 0x194))

extern u16 gBg2CntShadow;
extern u16 gBg0VOfsShadow;
extern u16 gBg2HOfsShadow;
extern u16 gBg3VOfsShadow;
void save_screen_task(struct ScreenObj *obj)
{
    s32 i;
    u8 result;

    switch (obj->state)
    {
    case 0:
        obj->save48 = gSaveImageBuf;
        obj->unkF9 = 0;
        obj->slotFA = 0;
        obj->unkFB = 0;
        obj->unkEA = 0;
        obj->modeF0 = 0;
        obj->timerEC = 0;
        obj->unkEE = 0;
        obj->busyF2 = 0;
        obj->slotsUsedF1 = obj->save48[6];
        update_entry_flags((struct SaveScreen *)obj);
        obj->heapBlock54 = heap_alloc(0x800, 1, gSaveTileBufTag, 1);
        obj->state = 1;
        break;
    case 1:
    {
        struct Sys *sys;

        gUnpackTailRoutine = 0;
        sys = &gSys;
        sys->palMask = 0;
        obj->dataC8 = (u8 *)rom_table_entry(6, 0);
        obj->sizeD0 = read_varlen_plus1(obj->dataC8);
        obj->bufCC = heap_alloc_raw(1, obj->sizeD0, gSaveUnpackBufTag);
        gRamDecompressRoutine(obj->dataC8, obj->bufCC);
        obj->state = 2;
        break;
    }
    case 2:
        refresh_hud_tiles(obj->bufCC);
        cpu_set(obj->bufCC, (void *)0x06010400, (obj->sizeD0 / 4 & 0x1FFFFF) | 0x04000000);
        heap_free(obj->bufCC);
        obj->state = 3;
        break;
    case 3:
        init_obj_09a8(obj->sizeD0 + 0x400, 0, 0, 0);
        lookup_or_alloc_13b4(5, 0x6005, -1, 1);
        obj->state = 4;
        break;
    case 4:
        obj_build_sprite_list((struct SpriteListObj *)obj);
        if (obj->busyF2 == 0)
            obj->state = 6;
        break;
    case 6:
    {
        struct Sys *sys;
        vu16 *ofs;

        obj->vramD8 = 0;
        ofs = &gBg0VOfsShadow;
        *ofs = 0;
        ofs -= 1;
        *ofs = 0;
        ofs += 2;
        *ofs = 0;
        ofs += 1;
        *ofs = 0;
        *(vu16 *)&gBg2HOfsShadow = *(ofs += 2) = 0;
        ofs = &gBg3VOfsShadow;
        *ofs = 0;
        ofs -= 1;
        *ofs = 0;
        obj->dataC8 = (u8 *)rom_table_entry(0x25, 0);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->vramD8 + 0x06000000), 0x8000);
        obj->sizeD4 = unpack_to_block(obj->dataC8, (void *)(obj->vramD8 + 0x06000000), 0);
        sys = &gSys;
        obj->dataC8 = (u8 *)rom_table_entry(sys->lang + 0x26, 0);
        unpack_to_block(obj->dataC8, (void *)(obj->vramD8 + 0x06001400), 0);
        obj->vramD8 += obj->sizeD4;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->vramD8, 0x800) != 0)
            obj->vramD8 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->vramD8, 0x800) * 0x800 + 0x800;
        obj->state = 8;
        break;
    }
    case 8:
        obj->dataC8 = (u8 *)rom_table_entry(0x2F, 0);
        obj->vramDA = obj->vramD8;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->vramD8 + 0x06000000), 0x800);
        obj->sizeD4 = unpack_to_block(obj->dataC8, (void *)(obj->vramD8 + 0x06000000), 0);
        obj->vramD8 += obj->sizeD4;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->vramD8, 0x800) != 0)
            obj->vramD8 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->vramD8, 0x800) * 0x800 + 0x800;
        obj->dataC8 = (u8 *)rom_table_entry(0x2E, 0);
        obj->vramDC = obj->vramD8;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->vramD8 + 0x06000000), 0x800);
        obj->sizeD4 = unpack_to_block(obj->dataC8, (void *)(obj->vramD8 + 0x06000000), 0);
        obj->vramD8 += obj->sizeD4;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->vramD8, 0x800) != 0)
            obj->vramD8 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->vramD8, 0x800) * 0x800 + 0x800;
        obj->dataC8 = (u8 *)rom_table_entry(0x2E, 0);
        obj->vramDE = obj->vramD8;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->vramD8 + 0x06000000), 0x800);
        obj->sizeD4 = unpack_to_block(obj->dataC8, (void *)(obj->vramD8 + 0x06000000), 0);
        obj->vramD8 += obj->sizeD4;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->vramD8, 0x800) != 0)
            obj->vramD8 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->vramD8, 0x800) * 0x800 + 0x800;
        fill_tile_rect((void *)(obj->vramDE + 0x06000000), 0xA8, 0x40, 5, 7, 0, 0);
        obj->state = 9;
        break;
    case 9:
    {
        struct Sys *sys;
        vu16 *bg;

        sys = &gSys;
        if (sys->linkMode == 0)
            obj->dataC8 = (u8 *)rom_table_entry(0x2B, &obj->sizeD4);
        else
            obj->dataC8 = (u8 *)rom_table_entry(0x2C, &obj->sizeD4);
        cpu_set(obj->dataC8, (void *)0x02000080, (obj->sizeD4 / 4 & 0x1FFFFF) | 0x04000000);
        {
            struct Sys *sys2 = &gSys;
            s32 all = 0xFFFF;

            sys2->bgPalDirty = all;
        }
        bg = &gBg0CntShadow;
        *bg = 0x1A08;
        bg += 3;
        *bg = ((obj->vramDA >> 11) & 0x1F) << 8 | 2;
        gBg2CntShadow = ((obj->vramDC >> 11) & 0x1F) << 8 | 2;
        if (!(obj->slotsUsedF1 & 1))
            obj->dispcntE6 = 0x1D40;
        else if (obj->unkF3 & 1)
        {
            gBg2CntShadow = ((obj->vramDE >> 11) & 0x1F) << 8 | 2;
            obj->dispcntE6 = 0x1D40;
        }
        else
            obj->dispcntE6 = 0x1940;
        obj->state = 5;
        break;
    }
    case 5:
    {
        void **owner;

        if (obj->busyF2 == 0)
        {
            text_window_open();
            obj->busyF2 = 1;
            break;
        }
        owner = &obj->auxObj160;
        *owner = owner_create(heap_alloc2(0x2C, 0, gSaveScreenOwnerTag, 0), 7, (u8 *)gSaveScreenOwnerTag);
        ((struct ScreenObj *)*owner)->unk14 = obj;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)0x06008000, 0x20);
        obj->entry60 = owner_init_entry(*owner, 0, 0xF, 0x06008000, 0x4B00, obj->heapBlock54, 0, 0x7000, 0xF, 1);
        obj->unkEE = 3;
        obj_redraw_box((struct SaveScreen *)obj);
        obj->busyF2 = 0;
        obj->state = 10;
        break;
    }
    case 10:
        if (gUnpackQueueCount != 0)
            break;
        obj->state = 11;
        obj->unkEE = 1;
        break;
    case 11:
        if (obj->unkEF != 1)
            reset_child_anim((struct SaveScreen *)obj);
        obj->state = 12;
        break;
    case 12:
        if (child_busy((struct SaveScreen *)obj))
            break;
        obj->state = 13;
        break;
    case 13:
        if (obj->modeF0 != 0)
        {
            if (obj->timerEC == 0)
            {
                struct Sys *sys = &gSys;

                sys->unk88C_0 = 1;
            }
            if (++obj->timerEC > 0x14)
            {
                set_sound_slot_modes(obj->songMaskF4, obj->songsF5, 0xFF);
                obj->modeF0 = 0;
                obj->timerEC = 0;
            }
        }
        result = obj_anim_step((struct AnimObj *)obj);
        if (result == 1)
            obj->state = 14;
        else if (result == 2)
            obj->state = 0x13;
        break;
    case 14:
        if (obj->timerEC == 0xFFFF)
        {
            obj->blockE8 = eeprom_store_blocks(obj->blockE8, 8);
            if (obj->blockE8 == 0xFFFF)
            {
                struct Sys *sys;

                if (obj->modeF0 == 3)
                {
                    for (i = 0; i < 2; i++)
                        release_obj_131c((struct ObjNode *)obj->slotSprites20[obj->slotFA * 2 + i]);
                }
                if (obj->modeF0 == 2)
                {
                    ((struct SaveCtl *)&gSaveSlotCtl)->slot = obj->order154[obj->unkFB - 1];
                    obj->slotFA = obj->order154[obj->unkFB - 1];
                    save_slot(1);
                }
                ((struct SaveCtl *)&gSaveSlotCtl)->slot = 0;
                obj->slotsUsedF1 = obj->save48[6];
                ((struct SaveFile *)obj->save48)->slots[obj->slotFA].index = 0xFF;
                obj->unkF9 = 0;
                obj->unkFB = 0;
                obj->unkEE = 1;
                update_entry_flags((struct SaveScreen *)obj);
                obj->dispcntE6 = 0x1D40;
                REG_BUF_DISPCNT = 0x1D40;
                sound_driver_init();
                sys = &gSys;
                sys->unk88A_5 = 1;
                sys->resetCombo = 1;
                obj->modeF0 = 0;
                obj->timerEC = 0;
                obj->state = 15;
                break;
            }
            if (obj->blockE8 != (((gSaveSlotCtl << 28) >> 30) + 1) * 0xDF + 2)
                break;
            if (obj->modeF0 == 3)
            {
                struct Sys *sys;

                for (i = 0; i < 2; i++)
                    release_obj_131c((struct ObjNode *)obj->slotSprites20[obj->slotFA * 2 + i]);
                ((struct SaveCtl *)&gSaveSlotCtl)->slot = 0;
                obj->slotsUsedF1 = obj->save48[6];
                obj->unkF9 = 0;
                obj->unkFB = 0;
                sprite_update_cd0((struct ObjNode *)obj->cursor1C);
                obj->cursor1C->x = obj->slotFA * 32 + 32;
                obj->cursor1C->y = 0x16;
                obj->unkEE = 1;
                update_entry_flags((struct SaveScreen *)obj);
                gBg2CntShadow = ((obj->vramDC >> 11) & 0x1F) << 8 | 2;
                obj->dispcntE6 = 0x1D40;
                REG_BUF_DISPCNT = 0x1D40;
                sound_driver_init();
                sys = &gSys;
                sys->unk88A_5 = 1;
                sys->resetCombo = 1;
                obj->modeF0 = 1;
                obj->timerEC = 0;
            }
            else if (obj->modeF0 == 2)
            {
                struct Sys *sys;

                cpu_set(&obj->rows100[obj->slotFA], &obj->rows100[obj->order154[obj->unkFB - 1]], 0x04000007);
                for (i = 0; i < 2; i++)
                {
                    if (obj->rows100[obj->order154[obj->unkFB - 1]].ent[i].kind != 0
                        && (obj->rows100[obj->order154[obj->unkFB - 1]].mode == 2
                            || obj->rows100[obj->order154[obj->unkFB - 1]].mode == i))
                    {
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]
                            = (struct SlotSprite *)create_obj_de4(0, obj->rows100[obj->order154[obj->unkFB - 1]].ent[i].kind, 1, -1, -1, -1, -1);
                        obj_load_record((struct RecObj *)obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i],
                            obj->rows100[obj->order154[obj->unkFB - 1]].ent[i].record, -1, (void (*)(void *, s32))0, 0);
                        obj_load_record((struct RecObj *)obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i],
                            obj->rows100[obj->order154[obj->unkFB - 1]].ent[i].record,
                            obj->rows100[obj->order154[obj->unkFB - 1]].ent[i].frame, (void (*)(void *, s32))0, 0);
                        sprite_update_cd0((struct ObjNode *)obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]);
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->x = 0xBC - i * 0x28;
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->y = 0xB4;
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->b4_12 = 1;
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->b1_2_12 = 1;
                    }
                    else
                    {
                        find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, &obj->palMask4C, -1);
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i] = (struct SlotSprite *)create_obj_de4(5, 0x6006, 1, -1, -1, -1, -1);
                        obj_load_record((struct RecObj *)obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i], i, -1, (void (*)(void *, s32))0, 0);
                        sprite_update_cd0((struct ObjNode *)obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]);
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->x = 0xBC - i * 0x28;
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->y = 0xB4;
                    }
                    obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->attr2 = 0xEFFF;
                    obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->f0_1F = 3;
                    obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->f2_1F = 3;
                    obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->f4_1F = 3;
                    obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->f6_1F = 3;
                    obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->b1_5_10 = 0;
                    obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->b1_29 = 0;
                    obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->b5_29 = 0;
                }
                ((struct SaveCtl *)&gSaveSlotCtl)->slot = 0;
                obj->slotsUsedF1 = obj->save48[6];
                obj->unkF9 = 0;
                obj->unkFB = 0;
                sprite_update_cd0((struct ObjNode *)obj->cursor1C);
                obj->cursor1C->x = obj->slotFA * 32 + 32;
                obj->cursor1C->y = 0x16;
                obj->unkEE = 1;
                update_entry_flags((struct SaveScreen *)obj);
                sound_driver_init();
                sys = &gSys;
                sys->unk88A_5 = 1;
                sys->resetCombo = 1;
                obj->modeF0 = 1;
                obj->timerEC = 0;
            }
            else
                break;
            obj->state = 13;
            break;
        }
        if (++obj->timerEC > 0x2A)
        {
            struct Sys *sys;

            if (obj->modeF0 == 3)
            {
                obj->timerEC |= 0xFFFF;
                ((struct SaveCtl *)&gSaveSlotCtl)->slot = obj->slotFA;
                save_slot(1);
                obj->blockE8 = 0;
                sound_dma_reset();
            }
            else if (obj->modeF0 == 2)
            {
                obj->timerEC |= 0xFFFF;
                ((struct SaveCtl *)&gSaveSlotCtl)->slot = obj->order154[obj->unkFB - 1];
                cpu_set(((struct SaveFile *)obj->save48)->slots[obj->slotFA].data.bytes,
                    ((struct SaveFile *)obj->save48)->slots[obj->order154[obj->unkFB - 1]].data.bytes, 0x378);
                save_slot(2);
                obj->blockE8 = 0;
                sound_dma_reset();
            }
            sys = &gSys;
            sys->unk88C_0 = 0;
        }
        break;
    case 15:
        if (obj->modeF0 == 0)
        {
            struct Sys *sys;

            obj->modeF0 = 1;
            sys = &gSys;
            sys->unk88C_0 = 1;
        }
        else if (obj->timerEC == 0x14)
            set_sound_slot_modes(obj->songMaskF4, obj->songsF5, 0xFF);
        if (++obj->timerEC <= 0xB4)
            break;
        if (!(((struct KeyState *)obj->settings50)->pressed & 3))
            break;
        obj->blockE8 = 0;
        obj->timerEC = 0;
        obj->modeF0 = 0;
        obj->unkEE = 1;
        sprite_update_cd0((struct ObjNode *)obj->cursor1C);
        obj->cursor1C->x = obj->slotFA * 32 + 32;
        obj->cursor1C->y = 0x16;
        obj->state = 13;
        break;
    case 19:
        if (obj->modeF0 != 0)
            start_child_anim((struct SaveScreen *)obj, 0xFFFF);
        else
            start_child_anim((struct SaveScreen *)obj, 0);
        obj->state = 20;
        break;
    case 20:
    {
        u32 zero;
        vu32 *dma;
        struct Sys *sys;
        s32 dirty;

        if (child_busy((struct SaveScreen *)obj))
            break;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->tiles58, 0xF20);
        free_list_move((void *)obj->entry60, (u32)(obj->tiles58 - OWNER_VRAM_BASE(obj)));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->heapBlock54, 0x800);
        gBgPaletteShadow = 0;
        sys = &gSys;
        dirty = 1;
        sys->bgPalDirty = dirty;
        obj->settings50[KEY_REPEAT_DELAY] = obj->unkF7;
        obj->settings50[KEY_REPEAT_RATE] = obj->unkF8;
        text_window_close();
        gUnpackTailRoutine = decompress_routine_tail;
        if (obj->modeF0 != 0)
        {
            if (obj != NULL)
                close_screen(obj, 3);
            serial_free_buffers();
            scene_start_task(heap_alloc2(0xE4, 0, gSaveFinishSceneTag, 0), 8, (u8 *)gSaveFinishSceneTag, 1);
            break;
        }
        if ((obj->slotsUsedF1 >> obj->slotFA) & 1)
        {
            ((struct SaveCtl *)&gSaveSlotCtl)->slot = obj->slotFA;
            ((struct SaveCtl *)&gSaveSlotCtl)->bit1 = 1;
            if (obj != NULL)
                close_screen(obj, 3);
            load_save_slot();
            state_load();
            set_sys24_request(((struct SaveFile *)obj->save48)->slots[(gSaveSlotCtl << 28) >> 30].playTime);
            link_window_open(1);
            break;
        }
        ((struct SaveCtl *)&gSaveSlotCtl)->slot = obj->slotFA;
        ((struct SaveCtl *)&gSaveSlotCtl)->bit1 = 0;
        zero = 0;
        dma = (vu32 *)0x040000D4;
        dma[0] = (u32)&zero;
        dma[1] = (u32)((struct SaveFile *)obj->save48)->slots[obj->slotFA].data.bytes;
        dma[2] = 0x850001BC;
        (void)dma[2];
        if (obj != NULL)
            close_screen(obj, 3);
        state_load();
        init_party_state();
        link_window_open(0);
        break;
    }
    }
}

struct Quad
{
    u32 w[4];
};

struct SpriteListObj
{
    u8 filler0[0x1C];
    void *unk1C;
    void *unk20[6];
    void *unk38[4];
    u8 filler48[0xEC - 0x48];
    u16 unkEC;
    u8 filler0EE[0xF1 - 0xEE];
    u8 unkF1;
    u8 unkF2;
    u8 filler0F3[0xFA - 0xF3];
    s8 unkFA;
    u8 filler0FB[0x100 - 0xFB];
    struct SpriteListRow unk100[3];
};

struct SpriteObj
{
    u16 attr0;
    u16 attr1;
    u8 filler4[0xA];
    u16 attr2;
    u8 unk10;
    u8 filler11;
    u8 unk12;
    u8 filler13[0xC];
    u8 unk1F;
    u8 filler20[9];
    u8 unk29;
};

static inline struct Bits1F *bits1F(void *p)
{
    return (struct Bits1F *)&((struct SpriteObj *)p)->unk1F;
}

static inline struct Bits10 *bits10(void *p)
{
    return (struct Bits10 *)&((struct SpriteObj *)p)->unk10;
}

static inline struct Bits12 *bits12(void *p)
{
    return (struct Bits12 *)&((struct SpriteObj *)p)->unk12;
}

static inline struct Bits29 *bits29(void *p)
{
    return (struct Bits29 *)&((struct SpriteObj *)p)->unk29;
}

extern const struct Quad gSetupTable;
extern const struct Quad gSetupTableB;
extern const u8 gSaveScreenChildClass[];
extern u8 gObjLists[];
extern void *gSpriteSortRoutine;
extern void *gSpriteEmitRoutine;

struct AnimKeys
{
    u16 held;
    u16 pressed;
    u16 filler4;
    u16 repeat;
};
/* Per-frame step of the menu object: waits out the idle timer, plays the pending row animation,
   then moves the cursor and row selection from the pressed and repeated keys. Returns 1 or 2
   when the menu closes (A on the last entry, B on the top level), 0 while it runs. */
u8 obj_anim_step(struct AnimObj *obj)
{
    s8 *cursor;
    s8 *mode;
    s8 *flags;
    u8 *sel;
    struct Sys *sys;
    s8 bit;
    s32 cursorVal;
    s32 i;
    s32 selecting;

    if (obj->timer != 0)
    {
        if (++obj->timer > 0xB4)
        {
            if ((obj->keys->pressed & 3) != 0)
            {
                obj->timer = 0;
                obj->unkEE = 1;
                sprite_update_cd0((struct ObjNode *)obj->sprite);
            }
            else if (obj->timer > 300)
            {
                obj->timer = 0;
                obj->unkEE = 1;
                sprite_update_cd0((struct ObjNode *)obj->sprite);
            }
        }
        return 0;
    }
    if (obj->unkF2 != 0)
    {
        if (((obj->unkF1 >> obj->unkFA) & 1) == 0)
        {
            gBg2CntShadow = ((obj->unkDC >> 11) << 8) | 2;
            obj->unkE6 = 0x1D40;
        }
        else if (((obj->unkF3 >> obj->unkFA) & 1) != 0)
        {
            gBg2CntShadow = ((obj->unkDE >> 11) << 8) | 2;
            obj->unkE6 = 0x1D40;
        }
        else
        {
            obj->unkE6 = 0x1940;
        }
        *(u16 *)0x02000000 = obj->unkE6;
        obj->unkEE = 1;
        obj->unkF2 = 0;
        return 0;
    }

    if ((obj->keys->pressed & 1) != 0)
    {
        cursor = &obj->cursor;
        if (*cursor != 0)
        {
            mode = (s8 *)&obj->unkFB;
            if (*mode != 0)
            {
                if ((bit = *mode & 0x10) != 0)
                {
                    if ((*mode & 0xF) != 0)
                    {
                        set_slot_value(0x60, -1);
                        obj->unkEE = 1;
                        *mode = 0x20;
                        obj->sprite->attr0 = 0x2E;
                        obj->sprite->attr1 = 0x60;
                    }
                    else
                    {
                        set_slot_value(0x61, -1);
                        *mode = 0;
                        obj->sprite->attr0 = 0x22;
                        obj->sprite->attr1 = (*cursor - 1) * 12 + 0x28;
                        obj->unkEE = 1;
                    }
                }
                else if ((bit = *mode & 0x20) != 0)
                {
                    if (*mode == 0x21)
                    {
                        obj->unkF4 = stash_sound_slots(obj->unkF5, 0x1E);
                        obj->unkF0 = 3;
                        obj->unkEE = 1;
                        obj->index = 0;
                        set_slot_value(0x60, -1);
                        obj_release_slots((struct ObjNode *)obj->sprite);
                        sys = &gSys;
                        sys->unk88A_5 = 0;
                        sys->resetCombo = 0;
                        return 1;
                    }
                    else
                    {
                        set_slot_value(0x61, -1);
                        *mode = 0;
                        obj->sprite->attr0 = 0x22;
                        obj->sprite->attr1 = (*cursor - 1) * 12 + 0x28;
                        obj->unkEE = 1;
                    }
                }
                else
                {
                    obj->unkF4 = stash_sound_slots(obj->unkF5, 0x1E);
                    obj->unkF0 = 2;
                    obj->unkEE = 1;
                    obj->index = 0;
                    set_slot_value(0x60, -1);
                    obj_release_slots((struct ObjNode *)obj->sprite);
                    sys = &gSys;
                    sys->unk88A_5 = 0;
                    sys->resetCombo = 0;
                    return 1;
                }
            }
            else
            {
                cursorVal = *cursor;
                switch (cursorVal - 1)
                {
                case 0:
                    set_slot_value(0x60, -1);
                    return 2;
                case 1:
                    if (obj->unk157 == 0)
                    {
                        obj->timer = 1;
                        obj_release_slots((struct ObjNode *)obj->sprite);
                    }
                    else
                    {
                        set_slot_value(0x60, -1);
                        *mode = 1;
                        obj->sprite->attr0 = (obj->unk154[cursorVal - 2] << 5) + 0x20;
                        obj->sprite->attr1 = 0x16;
                    }
                    obj->unkEE = 1;
                    break;
                case 2:
                    set_slot_value(0x60, -1);
                    obj->unkEE = 1;
                    *mode = 0x10;
                    obj->sprite->attr0 = 0x2E;
                    obj->sprite->attr1 = 0x60;
                    break;
                case 3:
                    set_slot_value(0x61, -1);
                    obj->sprite->attr0 = (obj->unkFA << 5) + 0x20;
                    obj->sprite->attr1 = 0x16;
                    *cursor = 0;
                    obj->unkEE = 1;
                    break;
                }
            }
        }
        else
        {
            set_slot_value(0x60, -1);
            obj->unkEE = 1;
            *cursor = 1;
            obj->sprite->attr0 = 0x22;
            obj->sprite->attr1 = (*cursor - 1) * 12 + 0x28;
        }
    }
    else if ((obj->keys->pressed & 2) != 0)
    {
        if (obj->cursor != 0)
        {
            set_slot_value(0x61, -1);
            if (*(s8 *)&obj->unkFB != 0)
            {
                *(s8 *)&obj->unkFB = 0;
                obj->sprite->attr0 = 0x22;
                obj->sprite->attr1 = (obj->cursor - 1) * 12 + 0x28;
            }
            else
            {
                obj->cursor = 0;
                obj->sprite->attr0 = (obj->unkFA << 5) + 0x20;
                obj->sprite->attr1 = 0x16;
            }
            obj->unkEE = 1;
        }
        else
        {
            set_slot_value(0x61, -1);
            obj->unkF0 = 1;
            return 2;
        }
    }
    else
    {
        flags = (s8 *)&obj->unkFB;
        selecting = *flags & 0x30;
        sel = (u8 *)flags;
        if (selecting != 0)
        {
            if ((obj->keys->pressed & 0x80) != 0)
            {
                if ((*flags & 0xF) != 0)
                    *flags &= ~0xF;
                else
                    *flags = (*flags & ~0xF) + 1;
                set_slot_value(0x5F, -1);
                obj->sprite->attr0 = 0x2E;
                obj->sprite->attr1 = 0x60 - (*sel & 0xF) * 13;
            }
            else if ((obj->keys->pressed & 0x40) != 0)
            {
                if ((*flags & 0xF) != 0)
                    *flags &= ~0xF;
                else
                    *flags = (*flags & ~0xF) + 1;
                set_slot_value(0x5F, -1);
                obj->sprite->attr0 = 0x2E;
                obj->sprite->attr1 = 0x60 - (*sel & 0xF) * 13;
            }
        }
        else if ((obj->keys->repeat & 0x20) != 0)
        {
            if (obj->cursor == 0)
            {
                set_slot_value(0x5F, -1);
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    obj->rows[obj->unkFA * 2]->attr1 = 0xB4;
                    obj->rows[obj->unkFA * 2 + 1]->attr1 = 0xB4;
                }
                if (--obj->unkFA < 0)
                    obj->unkFA = 2;
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    obj->rows[obj->unkFA * 2]->attr1 = 0x68;
                    obj->rows[obj->unkFA * 2 + 1]->attr1 = 0x68;
                }
                obj->sprite->attr0 = (obj->unkFA << 5) + 0x20;
                obj->sprite->attr1 = 0x16;
                obj->unkF2 = 1;
            }
            else if (*flags != 0)
            {
                if (obj->unk157 == 2)
                    set_slot_value(0x5F, -1);
                if (--*flags <= 0)
                    *flags = obj->unk157;
                obj->sprite->attr0 = (obj->unk154[*flags - 1] << 5) + 0x20;
                obj->sprite->attr1 = 0x16;
            }
        }
        else if ((obj->keys->repeat & 0x10) != 0)
        {
            if (obj->cursor == 0)
            {
                set_slot_value(0x5F, -1);
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    obj->rows[obj->unkFA * 2]->attr1 = 0xB4;
                    obj->rows[obj->unkFA * 2 + 1]->attr1 = 0xB4;
                }
                if (++obj->unkFA > 2)
                    obj->unkFA = 0;
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    for (i = 0; i < 2; i++)
                    {
                        obj->rows[obj->unkFA * 2]->attr1 = 0x68;
                        obj->rows[obj->unkFA * 2 + 1]->attr1 = 0x68;
                    }
                }
                obj->sprite->attr0 = (obj->unkFA << 5) + 0x20;
                obj->sprite->attr1 = 0x16;
                obj->unkF2 = 1;
            }
            else if (*flags != 0)
            {
                if (obj->unk157 == 2)
                    set_slot_value(0x5F, -1);
                if (++*flags >= obj->unk157 + 1)
                    *flags = 1;
                obj->sprite->attr0 = (obj->unk154[*flags - 1] << 5) + 0x20;
                obj->sprite->attr1 = 0x16;
            }
        }
        else if ((obj->keys->repeat & 0x40) != 0)
        {
            if (obj->cursor != 0 && *flags == 0)
            {
                set_slot_value(0x5F, -1);
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    if (--obj->cursor <= 0)
                        obj->cursor = 4;
                }
                else if (obj->cursor == 1)
                    obj->cursor = 4;
                else
                    obj->cursor = 1;
                obj->sprite->attr0 = 0x22;
                obj->sprite->attr1 = (obj->cursor - 1) * 12 + 0x28;
            }
        }
        else if ((obj->keys->repeat & 0x80) != 0)
        {
            if (obj->cursor != 0 && *flags == 0)
            {
                set_slot_value(0x5F, -1);
                if (((obj->unkF1 >> obj->unkFA) & 1) != 0)
                {
                    if (++obj->cursor > 4)
                        obj->cursor = 1;
                }
                else if (obj->cursor == 4)
                    obj->cursor = 1;
                else
                    obj->cursor = 4;
                obj->sprite->attr0 = 0x22;
                obj->sprite->attr1 = (obj->cursor - 1) * 12 + 0x28;
            }
        }
    }
    return 0;
}

void obj_build_sprite_list(struct SpriteListObj *obj)
{
    struct Quad tableA;
    struct Quad tableB;
    u8 *flag;
    s32 k;
    s32 zero;

    tableA = gSetupTable;
    tableB = gSetupTableB;
    flag = &obj->unkF2;
    if (*flag == 0)
    {
        find_or_alloc_obj_slots(5, 0x6003, 0, 0, 0, (u8 *)obj + 0x4C, -1);
        obj->unk1C = create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
        obj_load_record(obj->unk1C, 0, -1, 0, 0);
        sprite_update_cd0(obj->unk1C);
        ((struct SpriteObj *)obj->unk1C)->attr0 = ((s8)obj->unkFA << 5) + 0x20;
        ((struct SpriteObj *)obj->unk1C)->attr1 = 0x16;
        ((struct SpriteObj *)obj->unk1C)->attr2 = 0xEFFF;
        bits1F(obj->unk1C)->b01 = 0;
        bits1F(obj->unk1C)->b23 = 0;
        bits1F(obj->unk1C)->bits45 = 0;
        bits1F(obj->unk1C)->top = 0;
        bits10(obj->unk1C)->b1_5 = 0;
        bits29(obj->unk1C)->b1 = 0;
        bits29(obj->unk1C)->b5 = 0;
        *flag = 1;
    }
    else if (*flag == 1)
    {
        obj->unk38[obj->unkEC] = create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
        obj_load_record(obj->unk38[obj->unkEC], obj->unkEC + 3, -1, 0, 0);
        sprite_update_cd0(obj->unk38[obj->unkEC]);
        ((struct SpriteObj *)obj->unk38[obj->unkEC])->attr0 = tableA.w[obj->unkEC];
        ((struct SpriteObj *)obj->unk38[obj->unkEC])->attr1 = tableB.w[obj->unkEC];
        ((struct SpriteObj *)obj->unk38[obj->unkEC])->attr2 = 0xEFFF;
        bits1F(obj->unk38[obj->unkEC])->b01 = 1;
        bits1F(obj->unk38[obj->unkEC])->b23 = 1;
        bits1F(obj->unk38[obj->unkEC])->bits45 = 1;
        bits1F(obj->unk38[obj->unkEC])->top = 1;
        bits10(obj->unk38[obj->unkEC])->b1_5 = 0;
        bits29(obj->unk38[obj->unkEC])->b1 = 0;
        bits29(obj->unk38[obj->unkEC])->b5 = 0;
        bits12(obj->unk38[obj->unkEC])->b4 = 1;
        bits12(obj->unk38[obj->unkEC])->b12 = 1;
        if (++obj->unkEC == 4)
            obj->unkF2 = 2;
    }
    else
    {
        s32 i;

        for (i = 0; i < 3; i++)
        {
            for (k = 0; k < 2; k++)
            {
                if (obj->unk100[i].ent[k].kind != 0
                    && (obj->unk100[i].mode == 2 || obj->unk100[i].mode == k))
                {
                    obj->unk20[i * 2 + k] = create_obj_de4(0, obj->unk100[i].ent[k].kind, 1, -1, -1, -1, -1);
                    obj_load_record(obj->unk20[i * 2 + k], obj->unk100[i].ent[k].record, -1, 0, 0);
                    obj_load_record(obj->unk20[i * 2 + k], obj->unk100[i].ent[k].record,
                        obj->unk100[i].ent[k].frame, 0, 0);
                    sprite_update_cd0(obj->unk20[i * 2 + k]);
                    ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr0 = 0xBC - k * 0x28;
                    ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr1 = (i != 0) ? 0xB4 : 0x68;
                    ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr2 = 0xEFFF;
                    bits1F(obj->unk20[i * 2 + k])->b01 = 3;
                    bits1F(obj->unk20[i * 2 + k])->b23 = 3;
                    bits1F(obj->unk20[i * 2 + k])->bits45 = 3;
                    bits1F(obj->unk20[i * 2 + k])->top = 3;
                    bits10(obj->unk20[i * 2 + k])->b1_5 = 0;
                    bits29(obj->unk20[i * 2 + k])->b1 = 0;
                    bits29(obj->unk20[i * 2 + k])->b5 = 0;
                    bits12(obj->unk20[i * 2 + k])->b4 = 1;
                    bits12(obj->unk20[i * 2 + k])->b12 = 1;
                }
                else
                {
                    s32 bit = (obj->unkF1 >> i) & 1;
                    if (bit != 0)
                    {
                        find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, (u8 *)obj + 0x4C, -1);
                        obj->unk20[i * 2 + k] = create_obj_de4(5, 0x6006, 1, -1, -1, -1, -1);
                        obj_load_record(obj->unk20[i * 2 + k], k, -1, 0, 0);
                        sprite_update_cd0(obj->unk20[i * 2 + k]);
                        ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr0 = 0xBC - k * 0x28;
                        ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr1 = (i != 0) ? 0xB4 : 0x68;
                        ((struct SpriteObj *)obj->unk20[i * 2 + k])->attr2 = 0xEFFF;
                        bits1F(obj->unk20[i * 2 + k])->b01 = 3;
                        bits1F(obj->unk20[i * 2 + k])->b23 = 3;
                        bits1F(obj->unk20[i * 2 + k])->bits45 = 3;
                        bits1F(obj->unk20[i * 2 + k])->top = 3;
                        bits10(obj->unk20[i * 2 + k])->b1_5 = 0;
                        bits29(obj->unk20[i * 2 + k])->b1 = 0;
                        bits29(obj->unk20[i * 2 + k])->b5 = 0;
                    }
                    else
                    {
                        obj->unk20[i * 2 + k] = (void *)bit;
                    }
                }
            }
        }
        zero = 0;
        update_obj_list();
        obj_list_pass_0a8c();
        ((void (*)(void *, void *))gSpriteSortRoutine)(((struct ObjList *)gObjLists)->unk3C,
            (u8 *)((struct ObjList *)gObjLists)->unk3C + 0xA14);
        obj->unkF2 = zero;
        obj->unkEC = zero;
    }
}

u32 draw_list_rows(struct SaveScreen *obj, u32 oam)
{
    u32 rowY;
    unsigned tile;
    u8 *entry;
    u8 *member;
    s32 i;
    s32 shape;
    s32 y;

    entry = (u8 *)obj + obj->unkFA * 0x1C;
    oam = (u32)text_sprites_b((u16 *)oam, entry[0x116], entry[0x117], *(u16 *)(entry + 0x110));
    member = (u8 *)obj + obj->unkFA * 0x1C;
    oam = (u32)draw_member_status((u16 *)oam, member[0x104], member[0x10C]);
    for (i = 0; i < 3; i++)
    {
        y = 8;
        rowY = 0xD;
        tile = 0x52;
        shape = 1;
        if (obj->unkFA == i)
        {
            y = 0;
            rowY = 6;
            tile = 0x42;
            shape = 0;
        }
        if (((obj->unkF1 >> i) & 1) == 0)
        {
            oam = (u32)draw_sprite((u16 *)oam, (s16)(i * 0x20 + 0x18), (s16)y, 0, shape, 2, (u16)(tile + 0x20), 2, 3, 0, 0);
        }
        else
        {
            oam = (u32)draw_sprite((u16 *)oam, (s16)(i * 0x20 + 0x20), rowY, 0, 1, 0, (u16)(0x92 + i * 2), 2, 3, 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, (s16)(i * 0x20 + 0x18), (s16)y, 0, shape, 2, (u16)(tile + 0x38), 2, 3, 0, 0);
        }
    }
    return oam;
}

struct RedrawObj
{
    u8 filler0[0x54];
    void *unk54;
    void *unk58;
    void *unk5C;
    void *unk60;
    u8 filler64[0xBC - 0x64];
    u8 *unkBC;
    u8 filler0C0[0xE8 - 0xC0];
    u16 unkE8;
    u16 unkEA;
    u8 filler0EC[0xEE - 0xEC];
    u8 unkEE;
    u8 filler0EF[0xF0 - 0xEF];
    u8 unkF0;
    u8 unkF1;
    u8 filler0F2[0xFA - 0xF2];
    s8 unkFA;
    u8 unkFB;
    u8 filler0FC[0x100 - 0xFC];
    u8 unk100[3][0x1C];
    u8 filler154[0x160 - 0x154];
    u8 *unk160;
};

extern void *gLangTracksA[];
extern u8 **gLangTracksB[];


/* The VRAM offset of the screen's tile blocks (obj->unk160 -> +0x28 -> +4 -> +0x194). */
#define cfg_value(obj) (*(u32 *)(*(u8 **)(*(u8 **)((obj)->unk160 + 0x28) + 4) + 0x194))

void obj_redraw_box(struct SaveScreen *self)
{
    struct RedrawObj *obj = (struct RedrawObj *)self;
    u32 mode = obj->unkEE;
    void **tbl;
    u8 idx;

    if (mode == 1)
    {
        tbl = gLangTracksA[gSys.lang];
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk58, 0xF20);
        if (obj->unkF0 > 1)
        {
            u32 i;

            idx = ((obj->unkF0 & mode) << 2) + 7;
            text_printer_setup((struct TextPrinter *)((u8 *)obj + 0x64), obj->unk58, 0xB, 0, 0, 0, 0, 2, 5, 4);
            text_set_string((struct TextPrinter *)((u8 *)obj + 0x64), 0, 4, tbl[idx]);
            for (i = 0; ((u8 *)tbl[idx])[i] != 0 || ((u8 *)tbl[idx])[i - 1] == 0xFF; i++)
                text_print_char((struct TextPrinter *)((u8 *)obj + 0x64));
        }
        else if (obj->unkEA != 0)
        {
            u32 i;

            text_printer_setup((struct TextPrinter *)((u8 *)obj + 0x64), obj->unk58, 0xB, 0, 0, 0, 0, 2, 9, 4);
            text_set_string((struct TextPrinter *)((u8 *)obj + 0x64), 0, 4, tbl[8]);
            for (i = 0; ((u8 *)tbl[8])[i] != 0 || ((u8 *)tbl[8])[i - 1] == 0xFF; i++)
                text_print_char((struct TextPrinter *)((u8 *)obj + 0x64));
        }
        else if (obj->unkE8 == 0xFFFF)
        {
            u8 **tblB = gLangTracksB[gSys.lang];
            u32 i;

            text_printer_setup((struct TextPrinter *)((u8 *)obj + 0x64), obj->unk58, 0xB, 0, 0, 0, 0, 2, 9, 4);
            text_set_string((struct TextPrinter *)((u8 *)obj + 0x64), 0, 0xB, tblB[7]);
            for (i = 0; ((u8 *)tbl[7])[i] != 0 || ((u8 *)tblB[7])[i - 1] == 0xFF; i++)
                text_print_char((struct TextPrinter *)((u8 *)obj + 0x64));
        }
        else
        {
            s8 bit;

            if ((bit = obj->unkFB & 0x20) != 0)
            {
                u32 i;

                text_printer_setup((struct TextPrinter *)((u8 *)obj + 0x64), obj->unk58, 0xB, 0, 0, 0, 0, 2, 9, 4);
                text_set_string((struct TextPrinter *)((u8 *)obj + 0x64), 0, 4, tbl[10]);
                for (i = 0; ((u8 *)tbl[10])[i] != 0 || ((u8 *)tbl[10])[i - 1] == 0xFF; i++)
                    text_print_char((struct TextPrinter *)((u8 *)obj + 0x64));
                draw_text(obj->unk58, 0xB, 0xC, 0x30, tbl[12], 5);
                draw_text(obj->unk58, 0xB, 0xC, 0x3C, tbl[13], 5);
            }
            else if ((bit = obj->unkFB & 0x10) != 0)
            {
                u32 i;

                text_printer_setup((struct TextPrinter *)((u8 *)obj + 0x64), obj->unk58, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string((struct TextPrinter *)((u8 *)obj + 0x64), 0, 4, tbl[9]);
                for (i = 0; ((u8 *)tbl[9])[i] != 0 || ((u8 *)tbl[9])[i - 1] == 0xFF; i++)
                    text_print_char((struct TextPrinter *)((u8 *)obj + 0x64));
                draw_text(obj->unk58, 0xB, 0xC, 0x30, tbl[12], 5);
                draw_text(obj->unk58, 0xB, 0xC, 0x3C, tbl[13], 5);
            }
            else if (obj->unkFB != 0)
            {
                u32 i;

                text_printer_setup((struct TextPrinter *)((u8 *)obj + 0x64), obj->unk58, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string((struct TextPrinter *)((u8 *)obj + 0x64), 0, 4, tbl[6]);
                for (i = 0; ((u8 *)tbl[6])[i] != 0 || ((u8 *)tbl[6])[i - 1] == 0xFF; i++)
                    text_print_char((struct TextPrinter *)((u8 *)obj + 0x64));
            }
            else
            {
                s32 row;

                for (row = 0; row <= 3; row++)
                {
                    if (((obj->unkF1 >> obj->unkFA) & 1) != 0 || row == 0 || row == 3)
                        draw_text(obj->unk58, 0xB, 0, (u16)(row * 12 + 4), tbl[row], 5);
                }
            }
        }

        /* common tail of the mode 1 path */
        dma_copy_or_queue(obj->unk58, (u8 *)obj->unk58 - cfg_value(obj), 0xF20, 0x20, 0);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk5C, 0x8A0);
        if (((struct SaveScreen *)obj)->entries[obj->unkFA].unk12 == 0xFFFF)
        {
            u8 **tblB = gLangTracksB[gSys.lang];

            text_printer_setup((struct TextPrinter *)((u8 *)obj + 0xB4), obj->unk5C, 0x17, 0, 0, 0, 0, 2, 0xB, 4);
            text_set_string((struct TextPrinter *)((u8 *)obj + 0xB4), 0, 8, tblB[10]);
            do
            {
                u8 *cp = obj->unkBC;
                if (cp[0] == 0xFF && cp[1] == 0)
                    obj->unkBC = cp + 2;
            } while ((u16)text_print_char((struct TextPrinter *)((u8 *)obj + 0xB4)) != 0);
        }
        else if ((obj->unkF1 >> obj->unkFA) & 1)
        {
            text_printer_setup((struct TextPrinter *)((u8 *)obj + 0xB4), obj->unk5C, 0x17, 0, 0, 0, 0, 2, 0xB, 4);
            text_set_string((struct TextPrinter *)((u8 *)obj + 0xB4), 0, 8, (void *)area_table_lookup_081240AC(((struct SaveScreen *)obj)->entries[obj->unkFA].unk12));
            do
            {
                u8 *cp = obj->unkBC;
                if (cp[0] == 0xFF && cp[1] == 0)
                    obj->unkBC = cp + 2;
            } while ((u16)text_print_char((struct TextPrinter *)((u8 *)obj + 0xB4)) != 0);
        }
        dma_copy_or_queue(obj->unk5C, (u8 *)obj->unk5C - cfg_value(obj), 0x8A0, 0x20, 0);
    }
    else if (mode == 2)
    {
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk58, 0xF20);
        free_list_move(obj->unk60, (u32)((u8 *)obj->unk58 - cfg_value(obj)));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk5C, 0x8A0);
        free_list_move(obj->unk60, (u32)((u8 *)obj->unk5C - cfg_value(obj)));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk54, 0x800);
    }
    else if (mode == 3)
    {
        obj->unk58 = (u8 *)free_list_alloc(obj->unk60, 0xF20) + cfg_value(obj);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk58, 0xF20);
        fill_tile_rect(obj->unk54, 0x20, 0x20, 0xB, 0xB, (u16)(vram_tile_index((u32)((u8 *)obj->unk58 - cfg_value(obj))) | 0xE000), 1);
        obj->unk5C = (u8 *)free_list_alloc(obj->unk60, 0x8A0) + cfg_value(obj);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk5C, 0x8A0);
        fill_tile_rect(obj->unk54, 0x20, 0x78, 0x17, mode, (u16)(vram_tile_index((u32)((u8 *)obj->unk5C - cfg_value(obj))) | 0xE000), 1);
    }

    obj->unkEE = 0;
    MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->unk54, (void *)0x0600D000, 0x800);
}

void update_entry_flags(struct SaveScreen *obj)
{
    s32 k;
    u16 src;

    obj->unk157 = 0;
    obj->unkF3 = 0;
    for (k = 0; k <= 2; k++)
    {
        s32 visible = (obj->unkF1 >> k) & 1;
        u8 *count = &obj->unk157;

        if (visible == 0)
        {
            obj->unk154[*count] = k;
            (*count)++;
            src = visible;
            cpu_set(&src, &obj->entries[k], 0x0100000E);
            obj->entries[k].unk17 = 0;
            if (((u8 *)obj->unk48)[k * 0x6F8 + 0x10] == 0xFF)
                obj->entries[k].unk12 = 0xFFFF;
        }
        else
        {
            save_slot_info(&obj->entries[k], k);
            if (obj->entries[k].unk12 == 0x113)
                obj->unkF3 |= 1 << k;
        }
    }
}

/* Per-frame draw of the save screen once its menu (obj->unk14) is past its setup states:
 * redraw the box if asked, draw the selected slot's two bro values when that slot holds a save,
 * run the object list and the IWRAM sprite routines, then the slot rows, appending to the
 * OAM write cursor at gSys+0x880. */
void update_screen(struct SaveScreen *obj)
{
    u32 sysBase = (u32)((u8 *)&gSys);
    u32 *oamCursor = (u32 *)(sysBase + 0x880);
    u32 oam = *oamCursor;
    struct SaveScreen *menu = (struct SaveScreen *)obj->unk14;
    if (menu->unk0 > 3)
    {
        u8 usedSlots;
        s8 slot;
        if (menu->unkEE != 0)
            obj_redraw_box(menu);
        usedSlots = menu->unkF1;
        slot = menu->unkFA;
        if ((usedSlots >> slot) & 1)
        {
            u8 *info = (u8 *)menu + slot * 0x1C;
            u8 value0 = info[0x114];
            u8 value1 = info[0x115];
            u8 *secondShown = &menu->unkF3;
            oam = draw_two_values((void *)oam, value0, value1, (1 << slot) & *secondShown);
        }
        update_obj_list();
        obj_list_pass_0a8c();
        ((void (*)(void *, void *))gSpriteSortRoutine)(((struct ObjList *)gObjLists)->unk3C,
            (u8 *)((struct ObjList *)gObjLists)->unk3C + 0xA14);
        oam = ((u32 (*)(void *, u32))gSpriteEmitRoutine)(((struct ObjList *)gObjLists)->unk3C, oam);
        oam = draw_list_rows(menu, oam);
        *oamCursor = oam;
    }
}

/* Inserts `task` as a child of the task tree with the given kind and data, then gives it the
 * save-screen child class (classPtr18). Returns the task. */
void *create_child_task(void *task, u8 kind, u8 *data)
{
    task_insert(task, kind, data);
    ((struct TaskObj *)task)->cb18 = gSaveScreenChildClass;
    return task;
}

/* Returns 1 while the save screen's child animation is still running. When it has
 * finished, unkEF is cleared and 0 is returned. */
u8 child_busy(struct SaveScreen *screen)
{
    u32 result;
    u8 running = display_fade_running(screen->child15C);
    if (running != 0)
        result = 1;
    else
    {
        screen->unkEF = running;
        result = 0;
    }
    return result;
}

/* Starts the fade-out: the child fades to colour over 16 frames while sound
 * slot 0 ramps down to silence over the same 16 frames. Marks the child as running. */
void start_child_anim(struct SaveScreen *obj, u16 colour)
{
    display_start_fade(obj->child15C, 4, colour, 0x10, 0xFFFF, 0xFFFF, 0, 0);
    set_slot_fields(0, 0, 0x10);
    obj->unkEF = 1;
}

/* Resets the child animation: fades the child's palette back in from the saved colour, starts slot 0's
 * song 0x1E at full level, copies the saved value to 0x02000000 and marks the child animation as running. */
void reset_child_anim(struct SaveScreen *obj)
{
    gSys.palMask = -1;
    display_start_fade(obj->child15C, 0, obj->unkE4, 0x10, 0xFFFF, 0xFFFF, 0, 0);
    set_slot_target(0, 0x1E, 0);
    set_slot_fields(0, 0xFF, 0x10);
    *(u16 *)0x02000000 = obj->unkE6;
    obj->unkEF = 1;
}

/* Draws the two values of the save screen's current slot (index in unkFA, 0x1C-byte slot records
 * from obj+0), with a flag saying whether that slot's bit is set in unkF3. Returns draw_two_values' result. */
u32 draw_slot_two_values(struct SaveScreen *obj, void *oam)
{
    s8 idx = obj->unkFA;
    u8 *entry = (u8 *)obj + idx * 0x1C;
    u8 a1 = entry[0x114];
    u8 a2 = entry[0x115];
    u8 *flags = &obj->unkF3;
    return draw_two_values(oam, a1, a2, (1 << idx) & *flags);
}

/* Fills info, the summary the save menu shows for save slot slotIndex: a copy
   of the slot's name and stats, its play time as hours and minutes (clamped
   to 99:59), the slot's bit 0 as a field, and a status code. */
void save_slot_info(void *info, u8 slotIndex)
{
    u8 *base = gSaveImageBuf;
    u32 off = slotIndex * 0x6F8;
    u8 *saved = base + off;
    u32 t;
    u8 *playTimeBase;
    u8 *playTime;
    u8 *slotBase;
    u32 w;
    u32 status;

    ((u8 *)info)[0x14] = saved[0x60];
    ((u8 *)info)[0x15] = saved[0x9C];
    *(long long *)info = *(long long *)(saved + 0xA8);
    *(long long *)((u8 *)info + 8) = *(long long *)(saved + 0xB0);
    *(u16 *)((u8 *)info + 0x10) = *(u16 *)(saved + 0xB8);
    t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(*(u32 *)(playTime = (playTimeBase = base + 0x700) + off), 216000);
    if (t > 0x63)
    {
        ((u8 *)info)[0x17] = 0x3B;
        ((u8 *)info)[0x16] = 0x63;
    }
    else
    {
        ((u8 *)info)[0x16] = t;
        t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(*(u32 *)playTime, 0xE10);
        ((u8 *)info)[0x17] = MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(t, 0x3C);
    }
    w = slotIndex * 0x6F8;
    slotBase = base + w;
    t = ((u32)slotBase[0x14] << 28) >> 31;
    *(u16 *)((u8 *)info + 0x12) = *(u16 *)(base + (t * 12 + w) + 0x18);
    status = ((s32)(slotBase[0x14] << 26) < 0 || (s32)(slotBase[0x16] << 29) < 0) ? 2 : ((u32)slotBase[0x14] << 28) >> 31;
    ((u8 *)info)[0x18] = status;
}

/* Draws a 0-terminated string into the tile buffer base at (x, y), moving right by each glyph's
   width and stopping at the right edge of maxTiles tiles. Byte 0xFF is padding and is skipped.
   Byte 0xFE selects font 1 for the next glyph (if font 1 is missing, the 0xFE byte is dropped);
   any other byte is drawn in font 0. */
void draw_text_line(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette)
{
    u32 **fonts;
    s32 ch;
    s32 fontIdx;
    s32 nextX;

    fonts = (u32 **)table_085213b8(1);
    y = ((fonts[0][0] & 0xF) << 2) + y;
    y++;
    palette &= 0xF;
    while (*text != 0)
    {
        if (x + 8 > maxTiles * 8)
            break;
        do
        {
            ch = *text++;
        } while (ch == 0xFF);
        fontIdx = 0xFF - ch;
        if (fontIdx == 0xFF)
            break;
        if (fontIdx > 1)
            fontIdx = 0;
        else
        {
            if (fonts[fontIdx] == 0)
                continue;
            ch = *text++;
        }
        text_draw_glyph((u32 *)base, maxTiles, x, y, fonts[fontIdx], ch, palette, 0);
        nextX = x + 1;
        x = nextX + ((fonts[fontIdx][ch / 8 + 1] >> ((ch & 7) << 2)) & 0xF);
    }
}

struct MenuHost
{
    u8 filler0[0x18];
    void *vtable;
    void *child;
    void *menu;
    void *owner;
    u8 filler28[0x8C - 0x28];
    u8 *keys;
    u8 filler90[0xA6 - 0x90];
    u16 unkA6; /* the enabled keys from before menu_obj_open */
    u8 unkA8;  /* the key repeat delay from before menu_obj_open */
    u8 unkA9;  /* the key repeat rate from before menu_obj_open */
    u8 filler[0xC8 - 0xAA];
    void *unkC8;
};

struct SaveMenuKeys
{
    u16 held;
    u16 pressed;
};

struct SaveMenuCursor
{
    u16 x;
    u16 y;
};

/* A sprite a save menu row shows: its object kind and the record and frame to load. */
/* The save menu's state (save_menu_update) */
struct SaveMenu
{
    u8 state;
    u8 filler1[0x14 - 0x1];
    void *unk14;
    u8 filler18[0x1C - 0x18];
    void *child;                   /* 0x1C: a MenuChild */
    u8 filler20[0x24 - 0x20];
    void *owner;                   /* 0x24 */
    struct SaveMenuCursor *cursor; /* 0x28 */
    void *unk2C[2];
    void *unk34[2];
    u16 *unk3C;
    u16 *unk40;
    void *unk44;
    void *unk48[5];
    u8 *saveFile;                  /* 0x5C */
    u8 filler60[0x62 - 0x60];
    u8 unk62;
    u8 unk63[2];
    u8 unk65;
    u8 unk66;
    u8 unk67;
    u8 unk68;
    u8 unk69;
    u8 filler6A[0x6C - 0x6A];
    u32 unk6C;
    struct PartySpriteRec unk70[2];
    u8 filler80[0x82 - 0x80];
    u16 unk82;
    u8 filler84[0x88 - 0x84];
    u8 unk88;
    u8 filler89[0x8C - 0x89];
    struct SaveMenuKeys *keys;     /* 0x8C */
    s32 unk90;
    const u8 *unk94;
    void *unk98;
    s32 unk9C;
    u16 unkA0;
    u16 unkA2;
    u16 unkA4;
    u16 unkA6;                     /* the enabled keys from before menu_obj_open */
    u8 unkA8;                      /* the key repeat delay from before menu_obj_open */
    u8 unkA9;                      /* the key repeat rate from before menu_obj_open */
    u8 rowY[3];                    /* cursor Y of each row */
    u8 row;                        /* 0xAD: bit 7: the confirm box is open */
    u8 choice;                     /* 0xAE: row of the confirm box */
    u8 unkAF;
    u8 unkB0;
    u8 unkB1;
    u8 unkB2;
    u8 unkB3;
    u8 unkB4;
    u8 width2;                     /* 0xB5 */
    u8 width1;                     /* 0xB6 */
    u8 unkB7;
    u8 unkB8;
    u8 fillerB9;
    u16 unkBA;
    u16 unkBC;
    u16 unkBE;
    u16 unkC0[3];
    u8 fillerC6[0xC8 - 0xC6];
    void *unkC8;
};

/* A slot of a MenuChild's vtable: the this-offset and the function. */
struct MenuVtSlot
{
    s16 offset;
    u16 filler2;
    void (*fn)();
};

struct MenuVtbl
{
    u8 filler0[8];
    struct MenuVtSlot step8;
};
extern u16 gWin0HShadow; /* WIN0H shadow */
extern u16 gWin0VShadow; /* WIN0V shadow */
extern u16 gWinInShadow; /* WININ shadow, then WINOUT */

/* The area entry the selected save slot was written in. */
static inline u16 save_area_entry(u8 *image)
{
    struct SaveFile *file = (struct SaveFile *)image;
    register u32 bits asm("r2") = gSaveSlotCtl << 28;

    return file->slots[bits >> 30].data.fields.areas[file->slots[bits >> 30].data.fields.area].entry;
}

/* Byte i of language track n. */
static inline const u8 *track_at(u8 **tracks, s32 n, s32 i)
{
    return tracks[n] + i;
}

struct MenuChild
{
    u8 filler0[0x14];
    void *parent;
    void *vtable;
};


/* Byte 0x12 of a save menu sprite (create_obj_de4) */
struct SaveMenuSpriteFlags
{
    u8 filler0[0x12];
    u8 b0 : 1;
    u8 b1_2 : 2;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5_7 : 3;
    u8 filler13[0x23 - 0x13];
    u8 unk23;
} __attribute__((packed));
extern const u8 gRomUnpackOffsetTable[];
extern const u8 gUnpackTag[];
extern const u8 gSaveMenuClass[];
extern const u8 gSaveMenuChildClass[];
extern const u8 gMenuChildTaskTag[];
extern const u8 gMenuChildObjTag[];
#define KEY_INPUT_ENABLED_KEYS 0x3C /* u16 offset in gKeySettings */
#define KEYS_ALL 0x3FF              /* all 10 GBA buttons */

/* Fills the tiles from (x, y) in pixels, width by height tiles, of a BG map (32 tiles per row).
 * flag 0 clears them to 0; otherwise each tile gets the next number from first. */
void fill_tile_rect(u16 *map, s32 x, s32 y, s32 width, s32 height, u16 firstTile, u8 flag)
{
    u16 tileY;
    u16 tileX;

    x >>= 3;
    y >>= 3;
    width += x;
    height += y;
    tileY = y;
    if (tileY < height)
    {
        do
        {
            s32 nextTileY;
            tileX = x;
            nextTileY = tileY + 1;
            if (tileX < width)
            {
                u16 *rowStart = (u16 *)((u32)(tileY << 6) + (u32)map);
                do
                {
                    if (flag == 0)
                        rowStart[tileX] = flag;
                    else
                        rowStart[tileX] = firstTile++;
                    tileX++;
                } while (tileX < width);
            }
            tileY = nextTileY;
        } while (tileY < height);
    }
}

/* Returns the 32-byte tile number of VRAM address addr within BG0's character block (the block
   selected by bits 2-3 of the BG0CNT shadow), counted from the block's start. */
u32 vram_tile_index(u32 addr)
{
    u32 charBase = (gBg0CntShadow & 0xC) << 12;
    return ((addr - charBase) << 17) >> 22;
}

/* Unpacks the packed data at src into heap memory; the unpacked size comes first (read_varlen_plus1). Without
 * direct, it unpacks into a temporary heap block and copies that to dst with a 32-bit CpuSet, then frees it. With
 * direct, it unpacks into a new heap block that is not handed back, so the caller only gets the size. Returns the
 * unpacked size. */
s32 unpack_to_block(const u8 *src, void *dst, u32 direct)
{
    s32 size = read_varlen_plus1((u8 *)src);
    if (direct != 0)
    {
        dst = heap_alloc_raw(1, size, gUnpackTag);
        gRamDecompressRoutine(src, dst);
        return size;
    }
    else
    {
        void *unpacked = heap_alloc_raw(1, size, gUnpackTag);
        gRamDecompressRoutine(src, unpacked);
        {
            u32 copyBytes = size;
            if (size < 0)
                copyBytes = size + 3;
            cpu_set(unpacked, dst, ((copyBytes << 9) >> 11) | 0x04000000);
        }
        heap_free(unpacked);
    }
    return size;
}

/* Returns the ROM data for entry idx of the offset table gRomUnpackOffsetTable (u32 offsets from the table's
 * start; each entry runs up to the next one). When len_out is given, stores the entry's length. */
u32 rom_table_entry(u32 idx, u32 *len_out)
{
    u32 off = idx << 2;
    u32 base = (u32)gRomUnpackOffsetTable;
    u32 entry = *(u32 *)(base + off) + base;
    if (len_out != 0)
    {
        u32 base4 = base + 4;
        *len_out = *(u32 *)(base4 + off) + base - entry;
    }
    return entry;
}

/* Constructor of the save menu: inserts obj as a task, saves the enabled keys and key repeat delay/rate
 * and switches to all keys with repeat 10/8, blanks the display, runs a frame, sets bits 5 and 6 of
 * byte 0x84C of gKeySettings, then creates its child task and menu object. screen_obj_free undoes it. */
void *menu_obj_open(struct MenuHost *obj, u32 kind, void *arg, s32 b)
{
    u32 enabledKeys;
    u8 *sysFlags;
    struct MenuChild *child;
    void *menuMem;
    void *menu;

    task_insert((struct ListNode *)obj, kind, arg);
    obj->vtable = (void *)gSaveMenuClass;
    obj->keys = gKeySettings;
    enabledKeys = *(u16 *)(gKeySettings + KEY_INPUT_ENABLED_KEYS);
    obj->unkA6 = (enabledKeys << 22) >> 22;
    *(u16 *)(gKeySettings + KEY_INPUT_ENABLED_KEYS) = enabledKeys | KEYS_ALL;
    obj->unkA8 = obj->keys[KEY_REPEAT_DELAY];
    obj->unkA9 = obj->keys[KEY_REPEAT_RATE];
    obj->keys[KEY_REPEAT_DELAY] = 10;
    obj->keys[KEY_REPEAT_RATE] = 8;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    frame_update();
    sysFlags = gKeySettings + 0x84C;
    *sysFlags |= 0x20;
    *sysFlags |= 0x40;
    child = heap_alloc2(0x1C, 0, gMenuChildTaskTag, 1);
    task_insert((struct ListNode *)child, 8, (u8 *)gMenuChildTaskTag);
    child->vtable = (void *)gSaveMenuChildClass;
    obj->child = child;
    menuMem = heap_alloc2(0x5C, 0, gMenuChildObjTag, 1);
    menu = menu_obj_init(menuMem, 8, gMenuChildObjTag, 8);
    obj->menu = menu;
    ((struct MenuChild *)obj->child)->parent = obj;
    return obj;
}

/* Frees a save menu object: resets its class and the window and blend shadows it changed, frees its
 * owner, pending callbacks, heap block (unkC8), child menu and task, then removes it from its task list. */
void screen_obj_free(struct MenuHost *screen, u32 taskKind)
{
    screen->vtable = (void *)gSaveMenuClass;
    *(u16 *)0x02000000 = 0;
    *(u16 *)0x02000048 = 0;
    *(u16 *)0x0200004A = 0;
    *(u16 *)0x02000050 = 0;
    gSys.oamSwap = 0;
    gSys.oamBank = 0;
    gSys.cpuCopy = 0;
    if (screen->owner != 0)
        owner_destroy(screen->owner, 3);
    run_pending_obj_callbacks();
    if (screen->unkC8 != 0)
        heap_free_a(screen->unkC8);
    if (screen->menu != 0)
        menu_obj_free(screen->menu, 3);
    if (screen->child != 0)
        task_remove(screen->child, 3);
    task_remove((struct ListNode *)screen, taskKind);
}
extern const u8 gSaveMenuTextTag[];
extern const u8 gSaveMenuGfxTag[];
extern const u8 gSaveMenuOwnerTag[];
extern const u8 gTileBlockKeys[];
void save_menu_step(struct SaveMenu *obj)
{
    void *state = obj->unk14;

    switch (obj->state)
    {
    case 0:
    {
        u8 **tracks;
        u8 **tables;
        u32 **fonts;
        u8 *text;
        s32 code;
        s32 font;
        s32 i;

        tracks = gLangTracksB[gSys.lang];
        obj->saveFile = gSaveImageBuf;
        obj->unkAF = 0;
        obj->width2 = 0;
        obj->width1 = 0;
        if (((obj->saveFile[6] >> ((gSaveSlotCtl << 28) >> 30)) & 1) == 0)
        {
            obj->unkB0 = 1;
            ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk70, 0x1C);
            obj->unkB4 = 0;
        }
        else
        {
            fonts = (u32 **)table_085213b8(3);
            {
                struct SaveFile *file = (struct SaveFile *)obj->saveFile;
                register u32 raw asm("r0") = gSaveSlotCtl;
                register u32 bits asm("r3") = raw << 28;

                if (file->slots[bits >> 30].index == 0xFF)
                {
                    tables = gLangTracksB[gSys.lang];
                    obj->unkB0 = 1;
                    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->unk70, 0x1C);
                    obj->unk82 = 0xFFFF;
                    text = tables[10];
                }
                else
                {
                    obj->unkB0 = 0;
                    save_slot_info(obj->unk70, bits >> 30);
                    if (obj->unk82 == 0x113)
                        obj->unkAF |= 1;
                    text = (u8 *)area_table_lookup_081240AC(obj->unk82);
                }
            }
            obj->unkB4 = 0;
            if (text != NULL)
            {
                while (*text != 0)
                {
                    do
                    {
                        code = *text++;
                    } while (code == 0xFF);
                    font = 0xFF - code;
                    if (font > 1)
                    {
                        font = 0;
                    }
                    else
                    {
                        if (fonts[font] == 0)
                            continue;
                        code = *text++;
                    }
                    if (font == 0 && code == ' ')
                    {
                        do
                        {
                            obj->unkB4 += 2;
                        } while (0);
                    }
                    else
                    {
                        s32 next = obj->unkB4 + 1;
                        obj->unkB4 = next + ((fonts[font][(code / 8) + 1] >> ((code & 7) << 2)) & 0xF);
                    }
                }
                obj->unkB4 += 2;
            }
        }
        obj->unkB3 = 0;
        obj->row = 0;
        obj->choice = 1;
        obj->unkB1 = 0;
        obj->unk67 = 0;
        obj->unk68 = 0;
        obj->unkBC = 0;
        *(vu16 *)&obj->unkBE &= 0;
        obj->unkB2 = 0;
        obj->unkB7 = 0;
        obj->unkB8 = 0;
        obj->unkBA = 0;
        obj->unk69 = 0;
        obj->unk65 = 0;
        obj->unk66 = 4;
        obj->unkA4 = 0;
        obj->unkC8 = heap_alloc(0x800, 1, gSaveMenuTextTag, 1);
        obj->rowY[0] = 0x2E;
        obj->rowY[1] = 0x3B;
        for (i = 0; track_at(tracks, 0, i)[0] != 0 || track_at(tracks, 0, i)[-1] == 0xFF; i++)
        {
            if (track_at(tracks, 0, i)[0] == 0 && track_at(tracks, 0, i)[-1] == 0xFF)
                obj->rowY[1] += 13;
        }
        obj->rowY[2] = obj->rowY[1] + 13;
        for (i = 0; track_at(tracks, 1, i)[0] != 0 || track_at(tracks, 1, i)[-1] == 0xFF; i++)
        {
            if (track_at(tracks, 1, i)[0] == 0 && track_at(tracks, 1, i)[-1] == 0xFF)
                obj->rowY[2] += 13;
        }
        obj->state = 1;
        break;
    }
    case 1:
    {
        u8 *sys;

        gUnpackTailRoutine = 0;
        sys = (u8 *)&gSys;
        *(u32 *)(sys + 0x884) = 0;
        obj->unk94 = (const u8 *)rom_table_entry(6, 0);
        obj->unk90 = read_varlen_plus1((u8 *)obj->unk94);
        obj->unk98 = heap_alloc_raw(1, obj->unk90, gSaveMenuGfxTag);
        gRamDecompressRoutine(obj->unk94, obj->unk98);
        refresh_hud_tiles(obj->unk98);
        obj->state = 2;
        break;
    }
    case 2:
        cpu_set(obj->unk98, (void *)0x06010400, (obj->unk90 / 4 & 0x1FFFFF) | 0x04000000);
        heap_free(obj->unk98);
        obj->state = 3;
        break;
    case 3:
        init_obj_09a8(obj->unk90 + 0x400, 0, 0, 0);
        obj->state = 4;
        break;
    case 4:
        screen_setup_sprites(obj);
        obj->state = 5;
        break;
    case 5:
    {
        void *owner;

        owner = owner_create(heap_alloc2(0x2C, 0, gSaveMenuOwnerTag, 0), 7, (u8 *)gSaveMenuOwnerTag);
        obj->owner = owner;
        ((struct MenuChild *)owner)->parent = obj;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)0x06008000, 0x4000);
        obj->unk6C = owner_init_entry(obj->owner, 0, 0xF, 0x06008000, 0x4B00, obj->unkC8, 0, 0x7000, 0xF, 1);
        obj->unk67 = 3;
        status_view_redraw((struct StatusView *)obj);
        obj->state = 6;
        break;
    }
    case 6:
        obj->unkA0 = 0;
        obj->unk94 = (const u8 *)rom_table_entry(0x25, 0);
        obj->unk9C = read_varlen_plus1((u8 *)obj->unk94);
        obj->unk98 = heap_alloc_raw(1, obj->unk9C, gSaveMenuGfxTag);
        gRamDecompressRoutine(obj->unk94, obj->unk98);
        obj->unk94 = (const u8 *)rom_table_entry(gSys.lang + 0x26, 0);
        unpack_to_block(obj->unk94, (u8 *)obj->unk98 + 0x1400, 0);
        obj->state = 7;
        break;
    case 7:
        cpu_set(obj->unk98, (void *)(obj->unkA0 + 0x06000000), (obj->unk9C / 4 & 0x1FFFFF) | 0x04000000);
        heap_free(obj->unk98);
        obj->unkA0 += obj->unk9C;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->unkA0, 0x800) != 0)
            obj->unkA0 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unkA0, 0x800) * 0x800 + 0x800;
        obj->state = 8;
        break;
    case 8:
    {
        u8 keys[2];
        s32 i;

        memcpy(keys, gTileBlockKeys + 1, 2);
        for (i = 0; i < 2; i++)
        {
            obj->unk94 = (const u8 *)rom_table_entry(keys[i], 0);
            obj->unkC0[i] = obj->unkA0;
            ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->unkA0 + 0x06000000), 0x800);
            obj->unk9C = unpack_to_block(obj->unk94, (void *)(obj->unkA0 + 0x06000000), 0);
            obj->unkA0 += obj->unk9C;
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->unkA0, 0x800) != 0)
                obj->unkA0 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unkA0, 0x800) * 0x800 + 0x800;
        }
        obj->unk94 = (const u8 *)rom_table_entry(keys[1], 0);
        obj->unkC0[2] = obj->unkA0;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->unkA0 + 0x06000000), 0x800);
        obj->unk9C = unpack_to_block(obj->unk94, (void *)(obj->unkA0 + 0x06000000), 0);
        obj->unkA0 += obj->unk9C;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->unkA0, 0x800) != 0)
            obj->unkA0 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->unkA0, 0x800) * 0x800 + 0x800;
        fill_tile_rect((u16 *)(obj->unkC0[2] + 0x06000000), 0xA8, 0x40, 5, 7, 0, 0);
        obj->state = 9;
        break;
    }
    case 9:
    {
        s32 len;

        {
            u8 *sys = (u8 *)&gSys;

            if ((sys[0x888] & 6) == 0)
                obj->unk94 = (const u8 *)rom_table_entry(0x2B, (u32 *)&len);
            else
                obj->unk94 = (const u8 *)rom_table_entry(0x2C, (u32 *)&len);
        }
        cpu_set(obj->unk94, (void *)0x02000080, (len / 4 & 0x1FFFFF) | 0x04000000);
        {
            u8 *sys = (u8 *)&gSys;
            s32 all = 0xFFFF;

            *(u16 *)(sys + 2) = all;
        }
        {
            vu16 *ofs = &gBg0VOfsShadow;

            *ofs = 0;
            ofs -= 1;
            *ofs = 0;
            ofs += 5;
            *ofs = 0;
            ofs -= 1;
            *ofs = 0;
            ofs += 2;
            *ofs = 0;
            ofs += 1;
            *ofs = 0;
        }
        {
            vu16 *bg = &gBg0CntShadow;

            *bg = 0x1A08;
            bg += 3;
            *bg = (((obj->unkC0[0] >> 11) & 0x1F) << 8) | 2;
            bg += 0x19;
            *bg = 0x2020;
            bg += 2;
            *bg = 0x8090;
            bg += 2;
            *bg = 0x1E;
        }
        gWinOutShadow = 0x1F;
        if (obj->unkB0 != 0)
        {
            gBg2CntShadow = (((obj->unkC0[1] >> 11) & 0x1F) << 8) | 2;
            obj->unkA2 = 0x3D40;
        }
        else if (obj->unkAF != 0)
        {
            gBg2CntShadow = (((obj->unkC0[2] >> 11) & 0x1F) << 8) | 2;
            obj->unkA2 = 0x3D40;
        }
        else
        {
            obj->unkA2 = 0x3940;
        }
        obj->state = 10;
        break;
    }
    case 10:
        if (gUnpackQueueCount != 0)
            break;
        obj->unk67 = 1;
        obj->unk68 = 0;
        obj->unkBC = 0;
        obj->state = 11;
        break;
    case 11:
        if (obj->unk69 != 1)
            save_menu_fade_in((struct SaveScreen *)obj);
        obj->state = 12;
        break;
    case 12:
        if (save_menu_fade_poll((struct SaveScreen *)obj) != 0)
            break;
        obj->state = 13;
        break;
    case 13:
    {
        u8 result = save_menu_update(obj);

        if (result == 1)
        {
            obj->state = 0x12;
            break;
        }
        if (result != 2)
            break;
        obj->state = 14;
        break;
    }
    case 14:
        if (obj->unkB3 != 2)
            break;
        window_state_update((struct StatusView *)obj);
        if (obj->unkA4 == 0)
        {
            u8 *sys;
            s32 i;

            if (obj->unkB7 != 1)
                break;
            if (((struct SaveMenuSpriteFlags *)obj->unk48[0])->b3)
            {
                set_sound_slot_modes(obj->unk62, obj->unk63, 0xFF);
                obj->state = 0x12;
                break;
            }
            if (((struct SaveMenuSpriteFlags *)obj->unk48[0])->unk23 == 9 && obj->unkB1 == 0)
            {
                set_slot_value(0xA2, -1);
                obj->unkB1 = 1;
                if (obj->unkB0 & 1)
                {
                    if (obj->unkAF & 2)
                    {
                        gBg2CntShadow = ((obj->unkC0[2] >> 11) << 8) | 2;
                        obj->unkA2 = 0x1D40;
                        REG_BUF_DISPCNT = 0x1D40;
                    }
                    else
                    {
                        obj->unkA2 = 0x1940;
                        REG_BUF_DISPCNT = 0x1940;
                    }
                    obj->unkB0 = 0;
                }
                else
                {
                    if (obj->unkAF & 2)
                    {
                        gBg2CntShadow = ((obj->unkC0[2] >> 11) << 8) | 2;
                        obj->unkA2 = 0x1D40;
                        REG_BUF_DISPCNT = 0x1D40;
                    }
                    else
                    {
                        obj->unkA2 = 0x1940;
                        REG_BUF_DISPCNT = 0x1940;
                    }
                    ((struct SaveMenuCursor *)obj->unk2C[0])->y = 0xB4;
                    ((struct SaveMenuCursor *)obj->unk2C[1])->y = 0xB4;
                }
                ((struct SaveMenuCursor *)obj->unk34[0])->y = 0x68;
                ((struct SaveMenuCursor *)obj->unk34[1])->y = 0x68;
                obj->unk67 = 1;
                obj->unk68 = 0;
                obj->unkBC = 0;
                break;
            }
            if (!((struct SaveMenuSpriteFlags *)obj->unk48[0])->b4)
                break;
            sys = (u8 *)&gSys;
            ((struct SysBits888 *)&sys[0x88C])->bit0 = 1;
            ((struct SysBits888 *)&sys[0x88A])->bit5 = 1;
            ((struct SysBits888 *)&sys[0x88A])->bit3 = 1;
            for (i = 0; i < 5; i++)
            {
                ((struct SaveMenuSpriteFlags *)obj->unk48[i])->b4 = 0;
                ((struct SaveMenuSpriteFlags *)obj->unk48[i])->b1_2 = 1;
            }
        }
        else if (obj->unkA4 == 0xFF)
        {
            struct MenuChild *child;
            struct MenuVtbl *vt;
            u16 zero;
            u8 *sys;

            if (obj->unkB2 == 0)
                break;
            child = obj->child;
            vt = child->vtable;
            vt->step8.fn((u8 *)child + vt->step8.offset);
            frame_update();
            obj->unkBA = eeprom_store_blocks(obj->unkBA, 8);
            zero = 0;
            if (obj->unkBA == 0xFFFF)
            {
                sound_driver_init();
                ((struct SaveFile *)obj->saveFile)->slots[(gSaveSlotCtl << 28) >> 30].index = 0xFF;
                sys = (u8 *)&gSys;
                ((struct SysBits888 *)&sys[0x88A])->bit5 = 1;
                ((struct SysBits888 *)&sys[0x88A])->bit3 = 1;
                obj->unk67 = 1;
                obj->unk68 = 0;
                obj->unkBC = zero;
                obj->unkA4 = zero;
                gWin0HShadow = zero;
                obj->state = 15;
                break;
            }
            if (obj->unkBA == (((gSaveSlotCtl << 28) >> 30) + 1) * 0xDF + 2)
            {
                sound_driver_init();
                obj->unkA4 = zero;
            }
        }
        else
        {
            u8 *sys;

            if (++obj->unkA4 <= 0x2A)
                break;
            obj->unkA4 = 0xFF;
            sound_dma_reset();
            sys = (u8 *)&gSys;
            ((struct SysBits888 *)&sys[0x88C])->bit0 = 0;
        }
        break;
    case 15:
        if (((s16 *)obj->unk3C)[1] < 0xC0)
            ((s16 *)obj->unk3C)[1] += 4;
        if (((s16 *)obj->unk40)[1] < 0xC0)
            ((s16 *)obj->unk40)[1] += 4;
        if (((s16 *)obj->unk44)[1] < 0xC0)
            ((s16 *)obj->unk44)[1] += 4;
        if (obj->unkA4 == 0)
        {
            u8 *sys = (u8 *)&gSys;

            ((struct SysBits888 *)&sys[0x88C])->bit0 = 1;
        }
        else if (obj->unkA4 == 10)
            set_sound_slot_modes(obj->unk62, obj->unk63, 0x7F);
        if (++obj->unkA4 <= 0xB4)
            break;
        if (!(obj->keys->pressed & 3))
            break;
        obj->row = 0;
        obj->state = 0x12;
        break;
    case 0x12:
        if ((obj->row & 0x7F) == 1)
            save_menu_fade_out((struct SaveScreen *)obj, 0xFFFF);
        else
            save_menu_fade_out((struct SaveScreen *)obj, 0);
        obj->state = 0x13;
        break;
    case 0x13:
    {
        u8 row;
        u8 *sys;

        if (save_menu_fade_poll((struct SaveScreen *)obj) != 0)
            break;
        row = obj->row & 0x7F;
        gBgPaletteShadow = 0;
        sys = (u8 *)&gSys;
        *(u16 *)(sys + 2) = 1;
        ((struct SysKeys78 *)sys)->keyEnable = obj->unkA6;
        ((u8 *)obj->keys)[KEY_REPEAT_DELAY] = obj->unkA8;
        ((u8 *)obj->keys)[KEY_REPEAT_RATE] = obj->unkA9;
        gUnpackTailRoutine = decompress_routine_tail;
        if (obj != NULL)
            screen_obj_free((struct MenuHost *)obj, 3);
        if (row == 1)
        {
            dma_stop_and_reset();
            break;
        }
        set_flags_2_3(state);
        break;
    }
    }
}

/* Save menu, one frame. With a row selected it moves the cursor between the choices; on A "Yes" saves the file, sets the window for the save-name box and returns 2. Without a row it moves between the menu rows (2 returns 1 to leave the menu, 0 otherwise). */
u32 save_menu_update(struct SaveMenu *menu)
{
  void *sprite = menu->unk14;
  u32 **fontTables;
  u8 *name;
  u8 *otherName;
  u8 *sys;
  s32 code;
  s32 font;
  u8 ca;
  u8 cb;
  if (menu->row & 0x80)
  {
    if (menu->keys->pressed & 1)
    {
      if (menu->choice != 0)
      {
        set_slot_value(0x61, -1);
        menu->row &= 0x7F;
        menu->cursor->y = menu->rowY[menu->row];
        menu->unk67 = 1;
        menu->unk68 = 0;
        menu->unkBC = 0;
      }
      else
      {
        fontTables = (u32 **) table_085213b8(3);
        {
          s32 valid = menu->saveFile[6];
          register u32 bits asm("r2") = gSaveSlotCtl << 28;
          if ((valid >> (bits >> 30)) & 1)
          {
            menu->unkBA = (((gSaveSlotCtl << 28) >> 30) * 0xDF) + 2;
          }
        }
        obj_fill_sprite_entry(sprite);
        save_slot(0);
        sys = (u8 *)&gSys;
        ((struct SysBits888 *) (&sys[0x88A]))->bit5 = 0;
        ((struct SysBits888 *) (&sys[0x88A]))->bit3 = 0;
        if (save_area_entry(menu->saveFile) == 0x113)
        {
          menu->unkAF |= 2;
        }
        name = (u8 *) area_table_lookup_081240AC(save_area_entry(menu->saveFile));
        menu->width1 = 0;
        menu->width2 = 0;
        if (name != NULL)
        {
          while ((*name) != 0)
          {
            do
            {
              code = *(name++);
            }
            while (code == 0xFF);
            font = 0xFF - code;
            if (font == 0xFF)
            {
              break;
            }
            if (font > 1)
            {
              font = 0;
            }
            else
            {
              if (fontTables[font] == 0)
              {
                continue;
              }
              code = *(name++);
            }
            if ((font == 0) && (code == ' '))
            {
              menu->width1 += 2;
            }
            else
            {
              s32 next = menu->width1 + 1;
              menu->width1 = next + ((fontTables[font][(code / 8) + 1] >> ((code & 7) << 2)) & 0xF);
            }
          }

          menu->width2 = menu->width1;
          while ((*name) != 0)
          {
            do
            {
              code = *(name++);
            }
            while (code == 0xFF);
            font = 0xFF - code;
            if (font == 0xFF)
            {
              break;
            }
            if (font > 1)
            {
              font = 0;
            }
            else
            {
              if (fontTables[font] == 0)
              {
                continue;
              }
              code = *(name++);
            }
            if ((font == 0) && (code == ' '))
            {
              menu->width2 += 2;
            }
            else
            {
              s32 next = menu->width2 + 1;
              menu->width2 = next + ((fontTables[font][(code / 8) + 1] >> ((code & 7) << 2)) & 0xF);
            }
          }

          menu->width2 += 2;
        }
        if (!(menu->unkB0 & 1))
        {
          otherName = (u8 *) area_table_lookup_081240AC(menu->unk82);
          name = (u8 *) area_table_lookup_081240AC(save_area_entry(menu->saveFile));
          if ((otherName != NULL) && (name != NULL))
          {
            if (otherName == name)
            {
              menu->unkB0 = 0;
            }
            else
            {
              while (((*name) != 0) || ((*otherName) != 0))
              {
                do
                {
                  ca = *(name++);
                }
                while (ca == 0xFF);
                do
                {
                  cb = *(otherName++);
                }
                while (cb == 0xFF);
                if ((ca == 0) && (cb == 0))
                {
                  menu->unkB0 |= 2;
                  break;
                }
                if (ca != cb)
                {
                  menu->unkB0 |= 4;
                  break;
                }
              }

            }
          }
        }
        menu->choice = 0x80;
        menu->unkA4 = 1;
        menu->unk62 = stash_sound_slots(menu->unk63, 0x1E);
        obj_release_slots((struct ObjNode *)menu->cursor);
        menu->unkB3 = 2;
        menu->unk67 = 1;
        menu->unk68 = 1;
        menu->unkBC = 0;
        if (menu->unkB0 & 1)
        {
          if (menu->unk82 == 0xFFFF)
          {
            menu->unk82 = 0;
            gWin0HShadow = (0x20 << 8) | (menu->unkB4 + 0x20);
            gWin0VShadow = 0x8090;
            REG_WIN0H = (0x20 << 8) | (menu->unkB4 + 0x20);
            REG_WIN0V = 0x8090;
          }
          else
          {
            gWin0HShadow = (0x20 << 8) | (menu->width2 + 0x20);
            gWin0VShadow = 0x8090;
            REG_WIN0H = (0x20 << 8) | (menu->width2 + 0x20);
            REG_WIN0V = 0x8090;
          }
          {
            register vu16 *win asm("r1") = (vu16 *) (&gWinInShadow);
            *win = 0x1E;
            win++;
            *win = 0x1F;
          }
          menu->unkB8 = 1;
          menu->unkB2 = 1;
        }
        else
          if (menu->unkB0 & 6)
        {
          gWin0HShadow = ((menu->unkB4 + 0x20) << 8) | (menu->unkB4 + 0x20);
          {
            register vu16 *win asm("r1") = (vu16 *) (&gWin0VShadow);
            *win = 0x8090;
            win += 2;
            *win = 0x1E;
            win++;
            *win = 0x1F;
          }
          *menu->unk40 = menu->unkB4 + 0x20;
          menu->unkB8 = 5;
        }
        else
        {
          *menu->unk3C = menu->width2 + 0x28;
          menu->unkB8 = 1;
          menu->unkB2 = 1;
        }
        set_slot_value(0x60, -1);
        return 2;
      }
    }
    else
      if (menu->keys->pressed & 2)
    {
      set_slot_value(0x61, -1);
      menu->row &= 0x7F;
      menu->cursor->y = menu->rowY[menu->row];
      menu->unk67 = 1;
      menu->unk68 = 0;
      menu->unkBC = 0;
    }
    else
      if (menu->keys->pressed & 0x40)
    {
      if (menu->choice == 0)
      {
        menu->choice = 1;
      }
      else
      {
        menu->choice--;
      }
      menu->cursor->y = (menu->choice * 13) + 0x56;
      set_slot_value(0x5F, -1);
    }
    else
      if (menu->keys->pressed & 0x80)
    {
      if (menu->choice == 1)
      {
        menu->choice = 0;
      }
      else
      {
        menu->choice++;
      }
      menu->cursor->y = (menu->choice * 13) + 0x56;
      set_slot_value(0x5F, -1);
    }
  }
  else
  {
    if (menu->keys->pressed & 2)
    {
      set_slot_value(0x61, -1);
      menu->row = 2;
      return 1;
    }
    if (menu->keys->pressed & 1)
    {
      if (menu->row == 2)
      {
        set_slot_value(0x61, -1);
        return 1;
      }
      menu->row |= 0x80;
      menu->choice = 1;
      menu->cursor->y = (menu->choice * 13) + 0x56;
      menu->unk67 = 1;
      menu->unk68 = 0;
      menu->unkBC = 0;
      set_slot_value(0x60, -1);
    }
    else
      if (menu->keys->pressed & 0x40)
    {
      if (menu->row == 0)
      {
        menu->row = 2;
      }
      else
      {
        menu->row--;
      }
      menu->cursor->y = menu->rowY[menu->row];
      set_slot_value(0x5F, -1);
    }
    else
      if (menu->keys->pressed & 0x80)
    {
      if (menu->row == 2)
      {
        menu->row = 0;
      }
      else
      {
        menu->row++;
      }
              menu->cursor->y = menu->rowY[menu->row];
        set_slot_value(0x5F, -1);
      }
    }
    return 0;
}

/* Byte 0x208 of the save menu's state (obj->unk14): bit 2 picks the shown row of gPartySpriteRecs. */
struct SaveStateBits208
{
    u8 b0_1 : 2;
    u8 row : 1;
    u8 rest : 5;
} __attribute__((packed));

/* Five sprite coordinates (the save menu's four slot markers use the first four). */
struct Quint
{
    u32 w[5];
};

extern const struct Quint gRomTmplA;
extern const struct Quint gRomTmplB;
/* Save menu screen setup: creates the cursor sprite, the four-part frame sprites from the ROM
   templates, the two save slot previews (ROM art when the slot has a save, a blank otherwise), then
   updates the object list and runs the screen's pass. */
void screen_setup_sprites(struct SaveMenu *obj)
{
    u8 *saveState;
    struct Quint tmplA;
    struct Quint tmplB;
    s32 i;

    saveState = obj->unk14;
    tmplA = gRomTmplA;
    tmplB = gRomTmplB;
    find_or_alloc_obj_slots(5, 0x6003, 0, 0, 0, (u8 *)obj + 0x60, -1);

    obj->cursor = (struct SaveMenuCursor *)create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->cursor, 0, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->cursor);
    ((struct SpriteObj *)obj->cursor)->attr0 = 0x24;
    ((struct SpriteObj *)obj->cursor)->attr1 = obj->rowY[obj->row];
    bits1F(obj->cursor)->b01 = 0;
    bits1F(obj->cursor)->b23 = 0;
    bits1F(obj->cursor)->bits45 = 0;
    bits1F(obj->cursor)->top = 0;
    ((struct SpriteObj *)obj->cursor)->attr2 = 0xEFFF;
    bits10(obj->cursor)->b1_5 = 0;
    bits29(obj->cursor)->b1 = 0;
    bits29(obj->cursor)->b5 = 0;

    obj->unk3C = (u16 *)create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->unk3C, 1, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->unk3C);
    ((struct SpriteObj *)obj->unk3C)->attr0 = 0x20;
    ((struct SpriteObj *)obj->unk3C)->attr1 = 0xC0;
    ((struct SpriteObj *)obj->unk3C)->attr2 = 0xEFFF;
    bits1F(obj->unk3C)->b01 = 0;
    bits1F(obj->unk3C)->b23 = 0;
    bits1F(obj->unk3C)->bits45 = 0;
    bits1F(obj->unk3C)->top = 0;
    bits10(obj->unk3C)->b1_5 = 0;
    bits29(obj->unk3C)->b1 = 0;
    bits29(obj->unk3C)->b5 = 0;
    bits12(obj->unk3C)->b4 = 1;

    obj->unk40 = (u16 *)create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->unk40, 7, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->unk40);
    ((struct SpriteObj *)obj->unk40)->attr0 = 0x20;
    ((struct SpriteObj *)obj->unk40)->attr1 = 0xC0;
    ((struct SpriteObj *)obj->unk40)->attr2 = 0xEFFF;
    bits1F(obj->unk40)->b01 = 0;
    bits1F(obj->unk40)->b23 = 0;
    bits1F(obj->unk40)->bits45 = 0;
    bits1F(obj->unk40)->top = 0;
    bits10(obj->unk40)->b1_5 = 0;
    bits29(obj->unk40)->b1 = 0;
    bits29(obj->unk40)->b5 = 0;
    bits12(obj->unk40)->b4 = 1;

    obj->unk44 = create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
    obj_load_record(obj->unk44, 8, -1, 0, 0);
    sprite_update_cd0(obj->unk44);
    ((struct SpriteObj *)obj->unk44)->attr0 = 0x20;
    ((struct SpriteObj *)obj->unk44)->attr1 = 0xC0;
    ((struct SpriteObj *)obj->unk44)->attr2 = 0xEFFF;
    bits1F(obj->unk44)->b01 = 0;
    bits1F(obj->unk44)->b23 = 0;
    bits1F(obj->unk44)->bits45 = 0;
    bits1F(obj->unk44)->top = 0;
    bits10(obj->unk44)->b1_5 = 0;
    bits29(obj->unk44)->b1 = 0;
    bits29(obj->unk44)->b5 = 0;
    bits12(obj->unk44)->b4 = 1;

    for (i = 0; i < 4; i++)
    {
        obj->unk48[i] = create_obj_de4(5, 0x6005, 0, -1, -1, -1, -1);
        obj_load_record(obj->unk48[i], i + 2, -1, 0, 0);
        sprite_update_cd0(obj->unk48[i]);
        ((struct SpriteObj *)obj->unk48[i])->attr0 = tmplA.w[i];
        ((struct SpriteObj *)obj->unk48[i])->attr1 = tmplB.w[i];
        ((struct SpriteObj *)obj->unk48[i])->attr2 = 0xEFFF;
        if (i == 0)
        {
            bits1F(obj->unk48[i])->b01 = 0;
            bits1F(obj->unk48[i])->b23 = 0;
            bits1F(obj->unk48[i])->bits45 = 0;
            bits1F(obj->unk48[i])->top = 0;
        }
        else
        {
            bits1F(obj->unk48[i])->b01 = 1;
            bits1F(obj->unk48[i])->b23 = 1;
            bits1F(obj->unk48[i])->bits45 = 1;
            bits1F(obj->unk48[i])->top = 1;
        }
        bits10(obj->unk48[i])->b1_5 = 0;
        bits29(obj->unk48[i])->b1 = 0;
        bits29(obj->unk48[i])->b5 = 0;
        bits12(obj->unk48[i])->b4 = 1;
        bits12(obj->unk48[i])->b12 = 1;
    }

    if (!(obj->unkB0 & 1))
    {
        s32 k;

        for (k = 0; k < 2; k++)
        {
            if (obj->unk70[k].spriteId != 0 && (obj->unk88 == 2 || obj->unk88 == k))
            {
                find_or_alloc_obj_slots(0, ((struct RomTableEntry *)rom_table_ptr(0, obj->unk70[k].spriteId))->tiles, 0, 0, 0, (u8 *)obj + 0x60, -1);
                obj->unk2C[k] = create_obj_de4(0, obj->unk70[k].spriteId, 1, -1, -1, -1, -1);
                obj_load_record(obj->unk2C[k], obj->unk70[k].record, -1, 0, 0);
                obj_load_record(obj->unk2C[k], obj->unk70[k].record, obj->unk70[k].frame, 0, 0);
                sprite_update_cd0(obj->unk2C[k]);
                ((struct SpriteObj *)obj->unk2C[k])->attr0 = 0xBC - k * 0x28;
                ((struct SpriteObj *)obj->unk2C[k])->attr1 = 0x68;
                ((struct SpriteObj *)obj->unk2C[k])->attr2 = 0xEFFF;
                bits1F(obj->unk2C[k])->b01 = 3;
                bits1F(obj->unk2C[k])->b23 = 3;
                bits1F(obj->unk2C[k])->bits45 = 3;
                bits1F(obj->unk2C[k])->top = 3;
                bits10(obj->unk2C[k])->b1_5 = 0;
                bits29(obj->unk2C[k])->b1 = 0;
                bits29(obj->unk2C[k])->b5 = 0;
                bits12(obj->unk2C[k])->b4 = 1;
                bits12(obj->unk2C[k])->b12 = 1;
            }
            else
            {
                find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, (u8 *)obj + 0x60, -1);
                obj->unk2C[k] = create_obj_de4(5, 0x6006, 0, -1, -1, -1, -1);
                obj_load_record(obj->unk2C[k], k, -1, 0, 0);
                sprite_update_cd0(obj->unk2C[k]);
                ((struct SpriteObj *)obj->unk2C[k])->attr0 = 0xBC - k * 0x28;
                ((struct SpriteObj *)obj->unk2C[k])->attr1 = 0x68;
                ((struct SpriteObj *)obj->unk2C[k])->attr2 = 0xEFFF;
                bits1F(obj->unk2C[k])->b01 = 3;
                bits1F(obj->unk2C[k])->b23 = 3;
                bits1F(obj->unk2C[k])->bits45 = 3;
                bits1F(obj->unk2C[k])->top = 3;
                bits10(obj->unk2C[k])->b1_5 = 0;
                bits29(obj->unk2C[k])->b1 = 0;
                bits29(obj->unk2C[k])->b5 = 0;
            }
        }
    }

    {
        s32 k;

        for (k = 0; k < 2; k++)
        {
            if (gPartySpriteRecs[k].spriteId == 0
                || ((saveState[0x208] & 0x50) == 0 && ((struct SaveStateBits208 *)&saveState[0x208])->row != k))
            {
                find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, (u8 *)obj + 0x60, -1);
                obj->unk34[k] = create_obj_de4(5, 0x6006, 0, -1, -1, -1, -1);
                obj_load_record(obj->unk34[k], k, -1, 0, 0);
                sprite_update_cd0(obj->unk34[k]);
                ((struct SpriteObj *)obj->unk34[k])->attr0 = 0xBC - k * 0x28;
                ((struct SpriteObj *)obj->unk34[k])->attr1 = 0xB4;
                ((struct SpriteObj *)obj->unk34[k])->attr2 = 0xEFFF;
                bits1F(obj->unk34[k])->b01 = 3;
                bits1F(obj->unk34[k])->b23 = 3;
                bits1F(obj->unk34[k])->bits45 = 3;
                bits1F(obj->unk34[k])->top = 3;
                bits10(obj->unk34[k])->b1_5 = 0;
                bits29(obj->unk34[k])->b1 = 0;
                bits29(obj->unk34[k])->b5 = 0;
            }
            else
            {
                find_or_alloc_obj_slots(0, ((struct RomTableEntry *)rom_table_ptr(0, gPartySpriteRecs[k].spriteId))->tiles, 0, 0, 0, (u8 *)obj + 0x60, -1);
                obj->unk34[k] = create_obj_de4(0, gPartySpriteRecs[k].spriteId, 1, -1, -1, -1, -1);
                obj_load_record(obj->unk34[k], gPartySpriteRecs[k].record, -1, 0, 0);
                obj_load_record(obj->unk34[k], gPartySpriteRecs[k].record, gPartySpriteRecs[k].frame, 0, 0);
                sprite_update_cd0(obj->unk34[k]);
                ((struct SpriteObj *)obj->unk34[k])->attr0 = 0xBC - k * 0x28;
                ((struct SpriteObj *)obj->unk34[k])->attr1 = 0xB4;
                ((struct SpriteObj *)obj->unk34[k])->attr2 = 0xEFFF;
                bits1F(obj->unk34[k])->b01 = 3;
                bits1F(obj->unk34[k])->b23 = 3;
                bits1F(obj->unk34[k])->bits45 = 3;
                bits1F(obj->unk34[k])->top = 3;
                bits10(obj->unk34[k])->b1_5 = 0;
                bits29(obj->unk34[k])->b1 = 0;
                bits29(obj->unk34[k])->b5 = 0;
                bits12(obj->unk34[k])->b4 = 1;
                bits12(obj->unk34[k])->b12 = 1;
            }
        }
    }
    update_obj_list();
    obj_list_pass_0a8c();
    ((void (*)(void *, void *))gSpriteSortRoutine)(((struct ObjList *)gObjLists)->unk3C,
        (u8 *)((struct ObjList *)gObjLists)->unk3C + 0xA14);
}

/* Key input settings at gKeySettings (also used as a byte array by other files). */
struct KeyBlock
{
    u8 filler0[8];
    u8 repeatDelay8;
    u8 repeatRate9;
    u8 filler10[0x3C - 0x0A];
    u16 enableMask3C;
};

/* A shop menu screen: flagsBD set lists the stage's items (flagsBE picks the stage, bit 0 for
 * the gear and badge lists), clear lists the bros' items (menu_list_build). */
struct MenuObj
{
    u8 state0;
    u8 filler1[0x14 - 0x1];
    void *parent14;
    const void *cb18;
    struct SubObj *sub1C;
    struct SubObj *sub20;
    void *owner24;
    void *anim28;
    struct MenuSprite *cursor2C;
    struct MenuSprite *hand30;
    u32 entry34;
    void *block38;
    struct KeyBlock *keys3C;
    u8 *unk40;    /* entries of the list: ids, bit 7 marks a new one */
    u8 *unk44;    /* gRowTableC rows */
    u8 *unk48;    /* gRowTable rows */
    u16 *unk4C;   /* their menu_item_values */
    u16 *unk50;
    void *unk54;
    u16 *unk58;   /* the menu_item_values of unk40 */
    u8 filler5C[0x68 - 0x5C];
    s32 path68;   /* poll_spline_path outputs */
    s32 path6C;
    u8 filler70[0x7C - 0x70];
    u16 vram7C[9]; /* VRAM offsets of the loaded tile blocks */
    u16 keyMask8E;
    u8 repeatDelay90;
    u8 repeatRate91;
    u8 filler92[0x94 - 0x92];
    s32 size94;
    const void *data98;
    u8 *buf9C;
    s32 sizeA0;
    u16 vramA4;   /* next free VRAM offset */
    u16 dispcntA6;
    u16 countA8;  /* entries */
    u16 fillerAA;
    u16 countAC;  /* gRowTableC rows */
    u16 countAE;  /* gRowTable rows */
    u16 valueB0;  /* menu_item_value of the entry under the cursor */
    u16 priceB2;
    u16 indexB4;
    u16 kindB6;
    u8 flagB8;    /* menu_redraw_step */
    u8 stepB9;
    u8 unkBA;
    u8 modeBB;    /* 1: hand moving, 2: hand animating */
    u8 broBC;     /* 0xFF: none */
    u8 flagsBD;
    u8 flagsBE;
    u8 newBF;
    u8 unkC0;
    u8 unkC1;
    u8 amountC2;
    u8 fillerC3;
    u8 cursorC4;  /* bits 0-6: entry under the cursor */
    u8 unkC5;
    u8 unkC6;
};

struct StatusCtx
{
    u8 filler0[0x14];
    struct StatusView *view14;
};

/* A sprite of the status screen's sliding window (window_state_update). */
struct WinSprite
{
    u16 x;
    u16 y;
    u8 filler4[0x12 - 0x4];
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi3 : 3;
    u8 filler13[0x2C - 0x13];
    s16 unk2C;
};

struct StatusView
{
    u8 state0;
    u8 filler1[0x24 - 0x1];
    void *owner24;
    u8 filler28[0x3C - 0x28];
    struct WinSprite *spr3C;
    struct WinSprite *spr40;
    struct WinSprite *spr44;
    u8 filler48[0x5C - 0x48];
    void *owner5C;
    u8 filler60[0x67 - 0x60];
    u8 unk67;
    u8 unk68;
    u8 filler69[0x6C - 0x69];
    void *heap6C;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 filler75[0x7C - 0x75];
    u8 unk7C;
    u8 filler7D[0x80 - 0x7D];
    u16 unk80;
    u16 unk82;
    u8 unk84;
    u8 unk85;
    u8 unk86;
    u8 unk87;
    u8 filler88[0xA4 - 0x88];
    u16 unkA4;
    u8 fillerA6[0xAD - 0xA6];
    u8 unkAD;
    u8 flagsAE;
    u8 flagsAF;
    u8 flagsB0;
    u8 unkB1;
    u8 unkB2;
    u8 unkB3;
    u8 unkB4;
    u8 unkB5;
    u8 unkB6;
    u8 unkB7;
    u8 stateB8; /* window_state_update's step, 1-8 */
    u8 fillerB9;
    u16 unkBA;
    u16 unkBC;
    vu16 unkBE;        /* a WIN0H value to apply on the next redraw */
    u8 fillerC0[0xC8 - 0xC0];
    u16 *map;          /* 0xC8: the window's tile map, copied to 0x0600D000 */
    u8 voice[0x14];    /* 0xCC */
    u8 voice2[0x14];   /* 0xE0 */
    u8 voice3[0x14];   /* 0xF4 */
    u8 voice4[8];      /* 0x108 */
    u8 *voice4Text;    /* 0x110 */
    u8 filler114[0x120 - 0x114];
    u8 *bufA;          /* 0x120: 0xF20-byte tile block */
    u8 *bufB;          /* 0x124: 0x8A0-byte tile block */
};

/* A text track goes on while its byte isn't 0 or follows an 0xFF escape. */
#define TRACK_MORE(text, i) (((u8 *)(text))[i] != 0 || ((u8 *)(text))[(i) - 1] == 0xFF)
/* A line ends at a 0 that follows an 0xFF escape. */
#define TRACK_LINE_END(text, i) (((u8 *)(text))[i] == 0 && ((u8 *)(text))[(i) - 1] == 0xFF)

/* The VRAM offset of the view's tile blocks (owner24 -> +0x28 -> +4 -> +0x194). */
#define VIEW_VRAM_BASE(view) (*(u32 *)(*(u8 **)(*(u8 **)((u8 *)(view)->owner24 + 0x28) + 4) + 0x194))

/* Draws the member panel: when view->unkB1 is set, the selected save slot's play time as hours
 * (capped at 99, then 59 minutes) and minutes, its status, and its name line; otherwise the values
 * stored in the view. Returns the OAM pointer after the sprites it wrote. */
void *member_panel_draw(struct StatusView *view, void *oam)
{
    u8 hoursCl;
    u8 minutes;

    if (view->unkB1 != 0)
    {
        u32 t;

        t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(
            ((struct SaveFile *)view->owner5C)->slots[((struct SaveCtl *)&gSaveSlotCtl)->slot].playTime, 216000);
        if (t > 0x63)
        {
            minutes = 0x3B;
            hoursCl = 0x63;
        }
        else
        {
            hoursCl = t;
            t = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(
                ((struct SaveFile *)view->owner5C)->slots[((struct SaveCtl *)&gSaveSlotCtl)->slot].playTime, 0xE10);
            minutes = MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(t, 0x3C);
        }
        oam = text_sprites_b(oam, hoursCl, minutes,
                             ((struct SaveFile *)view->owner5C)->slots[((struct SaveCtl *)&gSaveSlotCtl)->slot].data.fields.party.coins);
        oam = draw_member_status(oam, ((struct SaveFile *)view->owner5C)->slots[((struct SaveCtl *)&gSaveSlotCtl)->slot].data.fields.party.sprites[0].hud,
                                 ((struct SaveFile *)view->owner5C)->slots[((struct SaveCtl *)&gSaveSlotCtl)->slot].data.fields.party.sprites[1].hud);
    }
    else
    {
        oam = text_sprites_b(oam, view->unk86, view->unk87, view->unk80);
        oam = draw_member_status(oam, view->unk74, view->unk7C);
    }
    return oam;
}
void status_view_redraw(struct StatusView *view)
{
    u32 mode = view->unk67;

    if (mode == 1)
    {
        void *area = 0;
        u8 **tbl = gLangTracksB[gSys.lang];

        if (view->unk68 != 2)
        {
            if (view->unkBC == 0)
                ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufA, 0xF20);
            if (view->unkBA == 0xFFFF)
            {
                u32 i;
                u8 *p;

                text_printer_setup((struct TextPrinter *)view->voice, view->bufA, 0xB, 0, 0, 0, 0, 2, 9, 4);
                text_set_string((struct TextPrinter *)view->voice, 0, 0xB, tbl[7]);
                for (i = 0; p = (u8 *)tbl[7] + i, p[0] != 0 || p[-1] == 0xFF; i++)
                    text_print_char((struct TextPrinter *)view->voice);
            }
            else if (view->flagsAE & 0x80)
            {
                if (view->unkB3 == 2 && view->unkA4 == 0)
                {
                    u32 i;
                    u8 *p;

                    text_printer_setup((struct TextPrinter *)view->voice, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                    text_set_string((struct TextPrinter *)view->voice, 0, 0xB, tbl[6]);
                    for (i = 0; p = (u8 *)tbl[6] + i, p[0] != 0 || p[-1] == 0xFF; i++)
                        text_print_char((struct TextPrinter *)view->voice);
                }
                else
                {
                    s32 count = 0;
                    u32 i;

                    if (view->unkBC == 0)
                    {
                        text_printer_setup((struct TextPrinter *)view->voice, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                        text_set_string((struct TextPrinter *)view->voice, 0, 0xB, tbl[5]);
                    }
                    i = view->unkBC;
                    for (;;)
                    {
                        if (!TRACK_MORE(tbl[5], i))
                        {
                            view->unkBC = 0;
                            break;
                        }
                        if (TRACK_LINE_END(tbl[5], i) && ++count == 3)
                            break;
                        text_print_char((struct TextPrinter *)view->voice);
                        i++;
                        view->unkBC++;
                    }
                }
            }
            else if (view->unkAD & 0x80)
            {
                u32 i;

                text_printer_setup((struct TextPrinter *)view->voice, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string((struct TextPrinter *)view->voice, 0, 0xB, *(void **)((u32)tbl + ((u8)((view->unkAD & 0x7F) + 3) << 2)));
                for (i = 0; TRACK_MORE(*(void **)((u32)tbl + ((u8)((view->unkAD & 0x7F) + 3) << 2)), i); i++)
                    text_print_char((struct TextPrinter *)view->voice);
                draw_text(view->bufA, 0xB, 0, 0x32, tbl[8], 5);
                draw_text(view->bufA, 0xB, 0, 0x3F, tbl[9], 5);
            }
            else
            {
                s32 lines = 0;

                text_printer_setup((struct TextPrinter *)view->voice, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string((struct TextPrinter *)view->voice, 0, 0xB, tbl[0]);
                {
                    u32 i;

                    for (i = 0; ; i++)
                    {
                        u8 *p;

                        if (!TRACK_MORE(tbl[0], i))
                            break;
                        if (TRACK_LINE_END(tbl[0], i))
                            lines++;
                        text_print_char((struct TextPrinter *)view->voice);
                    }
                }
                text_printer_setup((struct TextPrinter *)view->voice2, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string((struct TextPrinter *)view->voice2, 0, lines * 13 + 0x18, tbl[1]);
                {
                    u32 j;

                    for (j = 0; ; j++)
                    {
                        u8 *p;

                        if (!TRACK_MORE(tbl[1], j))
                            break;
                        if (TRACK_LINE_END(tbl[1], j))
                            lines++;
                        text_print_char((struct TextPrinter *)view->voice2);
                    }
                }
                text_printer_setup((struct TextPrinter *)view->voice3, view->bufA, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string((struct TextPrinter *)view->voice3, 0, lines * 13 + 0x25, tbl[2]);
                {
                    u32 k;

                    for (k = 0; ; k++)
                    {
                        u8 *p;

                        if (!TRACK_MORE(tbl[2], k))
                            break;
                        if (TRACK_LINE_END(tbl[2], k))
                            lines++;
                        text_print_char((struct TextPrinter *)view->voice3);
                    }
                }
            }
            if (view->unkBC == 0)
                MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(view->bufA, view->bufA - VIEW_VRAM_BASE(view), 0xF20);
        }

        if (view->unk68 != 1)
        {
            if (view->unkBE != 0)
            {
                gWin0HShadow = view->unkBE;
                view->unkBE = 0;
                view->unkB2 = 1;
            }
            ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufB, 0x8A0);
            if (view->unkBA == 0xFFFF || view->unk82 == 0xFFFF)
                area = tbl[10];
            else if (view->stateB8 == 1 || view->unkB7 != 0)
            {
                area = (void *)area_table_lookup_081240AC(save_area_entry(view->owner5C));
                view->unkB2 = 1;
            }
            else if (!(view->flagsB0 & 1))
                area = (void *)area_table_lookup_081240AC(view->unk82);
            if (area != 0)
            {
                text_printer_setup((struct TextPrinter *)view->voice4, view->bufB, 0x17, 0, 0, 0, 0, 2, 0xB, 4);
                text_set_string((struct TextPrinter *)view->voice4, 0, 8, area);
                do
                {
                    u8 *cp = view->voice4Text;
                    if (cp[0] == 0xFF && cp[1] == 0)
                        view->voice4Text = cp + 2;
                } while ((s16)text_print_char((struct TextPrinter *)view->voice4) != 0);
            }
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(view->bufB, view->bufB - VIEW_VRAM_BASE(view), 0x8A0);
            view->unk68 = 0;
        }
    }
    else if (mode == 2)
    {
        ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufA, 0xF20);
        free_list_move(view->heap6C, (u32)(view->bufA - VIEW_VRAM_BASE(view)));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufB, 0x8A0);
        free_list_move(view->heap6C, (u32)(view->bufB - VIEW_VRAM_BASE(view)));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, view->map, 0x800);
    }
    else if (mode == 3)
    {
        view->bufA = (u8 *)free_list_alloc(view->heap6C, 0xF20) + VIEW_VRAM_BASE(view);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufA, 0xF20);
        fill_tile_rect(view->map, 0x20, 0x20, 0xB, 0xB, vram_tile_index((u32)(view->bufA - VIEW_VRAM_BASE(view))) | 0xE000, 1);
        view->bufB = (u8 *)free_list_alloc(view->heap6C, 0x8A0) + VIEW_VRAM_BASE(view);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, view->bufB, 0x8A0);
        fill_tile_rect(view->map, 0x20, 0x78, 0x17, 3, vram_tile_index((u32)(view->bufB - VIEW_VRAM_BASE(view))) | 0xE000, 1);
    }

    if (view->unkBC == 0)
    {
        if (view->unk68 == 0)
            view->unk67 = 0;
        else
            view->unk68 = 2;
    }
    MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(view->map, (void *)0x0600D000, 0x800);
}

void window_state_update(struct StatusView *view)
{
  s32 pos;
  switch (view->stateB8)
  {
    case 1:
      if (((s16) view->spr3C->y) > 0x88)
    {
      view->spr3C->y -= 4;
      if (((s16) view->spr3C->y) > 0x88)
      {
        break;
      }
    }
      if (view->flagsB0 != 0)
    {
      view->stateB8 = 2;
      view->spr3C->y = 0x88;
      view->spr3C->bit4 = 0;
    }
    else
    {
      view->unkB7 = 1;
      view->stateB8 = 3;
      view->spr3C->y = 0xC0;
      view->spr3C->bit4 = 1;
      view->spr44->x = view->spr3C->x;
      view->spr44->y = 0x88;
      view->spr44->bit4 = 0;
    }
      break;

    case 2:
      if (((s16) view->spr3C->x) < (view->unkB5 + 0x28))
    {
      view->spr3C->x += 1;
      if (((s16) view->spr3C->x) < (view->unkB5 + 0x20))
      {
        gWin0HShadow = (view->spr3C->x << 8) | (view->unkB5 + 0x20);
      }
      else
      {
        gWin0HShadow = ((view->unkB5 + 0x20) << 8) | (view->unkB5 + 0x20);
      }
      break;
    }
      view->unkB7 = 1;
      view->spr3C->x = view->unkB5 + 0x28;
      if (view->unkA4 != 0)
    {
      view->stateB8 = 3;
      view->spr3C->y = 0xC0;
      view->spr3C->bit4 = 1;
      view->spr44->x = view->spr3C->x;
      view->spr44->y = 0x88;
      view->spr44->bit4 = 0;
    }
    else
    {
      view->spr3C->y = 0xC0;
      view->spr3C->bit4 = 1;
      view->spr44->x = view->spr3C->x;
      view->spr44->y = 0x88;
      view->spr44->bit4 = 1;
      view->stateB8 = 4;
    }
      break;

    case 3:
      if (view->unkA4 == 0)
    {
      view->stateB8 = 4;
      view->spr44->bit4 = 1;
    }
      break;

    case 4:
      if (((s16) view->spr44->y) < 0xC0)
    {
      view->spr44->y += 4;
    }
    else
    {
      view->stateB8 = 4;
      view->spr44->y = 0xC0;
    }
      break;

    case 5:
      if (((s16) view->spr40->y) > 0x88)
    {
      view->spr40->y -= 4;
      if (((s16) view->spr40->y) > 0x88)
      {
        break;
      }
    }
      view->stateB8 = 6;
      view->spr40->y = 0x88;
      view->spr40->bit4 = 0;
      break;

    case 6:
      pos = view->spr40->unk2C;
      if (pos < 0)
        pos = 0;
      if (view->flagsB0 & 2)
    {
      if ((view->unkB6 + 0x20) < ((s16) view->spr40->x))
      {
        view->spr40->x--;
        gWin0HShadow = (view->spr40->x << 8) | (view->unkB4 + 0x20);
      }
      else
        if (((s16) view->spr40->x) <= (view->unkB6 + 0x20))
      {
        view->stateB8 = 7;
        view->spr40->x = view->unkB6 + 0x20;
        view->spr40->bit4 = 1;
      }
    }
    else
      if (view->flagsB0 & 4)
    {
      if (((s16) view->spr40->x) > 0x20)
      {
        view->spr40->x--;
        gWin0HShadow = (view->spr40->x << 8) | (view->unkB4 + 0x20);
      }
      else
      {
        view->stateB8 = 7;
        view->spr40->x = 0x20;
        view->spr40->bit4 = 1;
      }
    }
      break;

    case 7:
      if (((s16) view->spr40->y) < 0xC0)
    {
      view->spr40->y += 4;
      if (((s16) view->spr40->y) < 0xC0)
      {
        break;
      }
    }
      view->spr3C->x = view->spr40->x;
      view->spr40->y = 0xC0;
      if (view->flagsB0 & 2)
    {
      if (view->unkB4 < view->unkB5)
      {
        REG_WIN0H = ((view->unkB6 + 0x20) << 8) | (view->unkB5 + 0x20);
        gWin0HShadow = ((view->unkB6 + 0x20) << 8) | (view->unkB5 + 0x20);
      }
      else
      {
        REG_WIN0H = ((view->unkB6 + 0x20) << 8) | (view->unkB4 + 0x20);
        gWin0HShadow = ((view->unkB6 + 0x20) << 8) | (view->unkB4 + 0x20);
      }
    }
    else
      if (view->flagsB0 & 4)
    {
      if (view->unkB4 < view->unkB5)
      {
        REG_WIN0H = (0x20 << 8) | (view->unkB5 + 0x20);
        gWin0HShadow = (0x20 << 8) | (view->unkB5 + 0x20);
      }
      else
      {
        REG_WIN0H = (0x20 << 8) | (view->unkB4 + 0x20);
        gWin0HShadow = (0x20 << 8) | (view->unkB4 + 0x20);
      }
    }

    case 8:
      view->stateB8 = 1;
      view->unk67 = 1;
      view->unk68 = 1;
      view->unkBC = 0;
      break;

  }

}

/* Per-frame draw of the status screen once its view is past state 4: redraws the view when
 * unk67 asks for it and, unless gSys flags888 bit 4 holds drawing back, draws the two values
 * (the party's when unkB1 is set, else the view's own; skipped when flagsB0 bit 0 is set),
 * the object list (through the IWRAM routines at gSpriteSortRoutine and gSpriteEmitRoutine) and the
 * member panel into OAM, then stores the new OAM write position in gSys. */
void status_screen_update(struct StatusCtx *ctx)
{
    struct StatusView *view = ctx->view14;
    void *oam = (void *)((struct SysView *)&gSys)->oam880;

    if (view->state0 > 4)
    {
        if (view->unk67 != 0)
            status_view_redraw(view);
        if (!gSys.oamHold)
        {
            if (!(view->flagsB0 & 1))
            {
                u8 first;
                u8 second;
                void *next;

                if (view->unkB1 != 0)
                {
                    first = gParty[0x30];
                    second = gParty[0x6C];
                    next = (void *)draw_two_values(oam, first, second, 2 & view->flagsAF);
                }
                else
                {
                    first = view->unk84;
                    second = view->unk85;
                    next = (void *)draw_two_values(oam, first, second, 1 & view->flagsAF);
                }
                oam = next;
            }
            update_obj_list();
            obj_list_pass_0a8c();
            ((void (*)(void *, void *))gSpriteSortRoutine)(((void *)((struct ObjLists *)gObjLists)->root),
                (u8 *)((struct ObjLists *)gObjLists)->root + 0xA14);
            oam = ((void *(*)(void *, void *))gSpriteEmitRoutine)(((void *)((struct ObjLists *)gObjLists)->root), oam);
            oam = member_panel_draw(view, oam);
            ((struct SysView *)&gSys)->oam880 = (u32)oam;
        }
    }
}

/* Returns 1 while the save menu's palette fade on its fader (sub20) is still running. Once the fade has
 * finished, clears flag69 and returns 0. */
u8 save_menu_fade_poll(struct SaveScreen *obj)
{
    u8 running = display_fade_running((struct MenuTable *)obj->sub20);

    if (running == 0)
    {
        obj->flag69 = running;
        return 0;
    }
    return 1;
}

/* Starts the save menu's palette fade out to `colour` on its fader (sub20), over 8 frames
   (display_start_fade, mode 4 = PALETTE_FADE_OUT), and sets flag69. */
void save_menu_fade_out(struct SaveScreen *obj, u16 colour)
{
    display_start_fade((struct MenuTable *)obj->sub20, 4 /* PALETTE_FADE_OUT */, colour, 8, 0xFFFF, 0xFFFF, 0, 0);
    obj->flag69 = 1;
}

/* Resets the save menu's shared word in gSys to -1, starts its palette fade 0 on the fader (sub20),
 * restores DISPCNT from the saved copy and sets flag69. */
void save_menu_fade_in(struct SaveScreen *obj)
{
    u8 *sys;

    sys = (u8 *)&gSys;
    *(u32 *)(sys + 0x884) = -1;
    display_start_fade((struct MenuTable *)obj->sub20, 0, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
    *(u16 *)0x02000000 = obj->dispcntCopyA2;
    obj->flag69 = 1;
}

// Draws the status view's pair of values: the party's values (gParty + 0x30 and + 0x6C) when
// view->unkB1 is set, else the view's own unk84 and unk85. The matching bit of flagsAF (bit 1 for
// the party, bit 0 for the view) is passed on as the mask. Returns the OAM pointer after the
// sprites it wrote.
void *draw_two_values_dispatch(struct StatusView *view, void *oam)
{
    u8 first;
    u8 second;

    if (view->unkB1 != 0)
    {
        first = gParty[0x30];
        second = gParty[0x6C];
        oam = (void *)draw_two_values(oam, first, second, 2 & view->flagsAF);
    }
    else
    {
        first = view->unk84;
        second = view->unk85;
        oam = (void *)draw_two_values(oam, first, second, 1 & view->flagsAF);
    }
    return oam;
}

/* Inserts a menu object into the task list with priority kind, then sets its child class (cb18) to gSaveMenuChildClass. */
void *save_menu_task_insert(void *obj, u8 kind, u8 *data)
{
    task_insert(obj, kind, data);
    ((struct MenuObj *)obj)->cb18 = gSaveMenuChildClass;
    return obj;
}
