/* agbcc: -fno-builtin */
/* EEPROM save data, save slots, and the save screen and menu with their status views (one large
 * atom). */

#include <string.h>
#include "global.h"
#include "struct/palette_fader.h"
#include "struct/save_file.h"
#include "struct/text_obj.h"
#include "struct/script.h"
#include "struct/room.h"
#include "struct/eeprom_type.h"
#include "struct/area_entry.h"
#include "struct/sys.h"
#include "struct/party.h"
#include "struct/obj_list.h"
#include "struct/text_printer.h"
#include "system/ram_routines.h"
#include "system/agb_main.h"
#include "system/save_slot.h"
#include "system/save_game.h"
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
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/sprite.h"
#include "struct/task.h"

/* What a save slot shows: its party and which members (2 = both). save_slot_get_info fills it from the
 * save image; an empty slot is zeroed with area 0xFFFF when its image is blank. */
struct SaveSlotInfo
{
    struct PartySpriteRec sprites[2];
    u16 coins;
    u16 area; /* where the slot was saved (room_area_name), 0xFFFF: none */
    u8 level[2];
    u8 hours; /* play time, at most 99:59 */
    u8 minutes;
    u8 bros; /* the bro in front, 2: both together */
    u8 filler19[3];
};

struct KeyRecord;
struct MenuScript;
struct PaletteFader;
struct SaveFile;
struct Sprite;
struct TileHeap;

/* FileSelect.action: what happens once the slot menu has closed */
enum FileSelectAction
{
    SAVE_ACTION_NONE, /* load the slot, or start a new game in it */
    SAVE_ACTION_LEAVE, /* back to the title screen */
    SAVE_ACTION_COPY,
    SAVE_ACTION_ERASE
};

/* FileSelect.row: the cursor is on the slots, or on a row of the selected slot's menu */
enum FileSelectRow
{
    SAVE_ROW_SLOTS,
    SAVE_ROW_PLAY,
    SAVE_ROW_COPY,
    SAVE_ROW_ERASE,
    SAVE_ROW_BACK
};

/* FileSelect.choice: 0, the free slot to copy to (counted from 1), or the answer to a question */
#define SAVE_ASK_ERASE 0x10
#define SAVE_ASK_ERASE_AGAIN 0x20
#define SAVE_ANSWER 0x0F /* 1: yes */

/* FileSelect.redraw */
#define SAVE_REDRAW_TEXT 1
#define SAVE_FREE_TEXT 2
#define SAVE_ALLOC_TEXT 3

/* The screen with the three save slots shown before a game (system/save_game.c): the parties, the cursor
 * and the box with the menu of the selected slot. */
struct FileSelect
{
    struct Task task;
    struct Sprite *cursor;
    struct Sprite *heroSprites[6]; /* the bros of each slot; those of the other slots wait below the screen */
    struct Sprite
        *cover[4]; /* records 3-6 of sprite 0x6005, made one per frame by file_select_make_sprites */
    struct SaveFile *save;
    u16 palMask;
    struct KeyRecord *keys;
    void *textMap; /* the text layer's tilemap */
    u8 *boxTiles; /* tiles of the box's text, in VRAM */
    u8 *areaTiles; /* tiles of the slot's area name, in VRAM */
    struct TileHeap *tileHeap;
    struct TextPrinter boxPrinter; /* writes into boxTiles (file_select_draw_text) */
    u8 filler78[0xB4 - 0x78];
    struct TextPrinter areaPrinter; /* writes into areaTiles */
    const void *packed; /* the graphics being unpacked */
    u8 *unpacked;
    s32 objTilesSize;
    s32 bgSize; /* of the data unpacked last */
    u16 vramEnd; /* where the next background data goes */
    u16 frameMap; /* VRAM offsets of the tilemaps: the frame, */
    u16 slotMap; /* the slot's box, */
    u16 slotMapArea113; /* and the one for slots of area113Slots */
    u8 fillerE0[0xE4 - 0xE0];
    u16 fadeColor; /* what the screen fades in from */
    u16 dispcnt;
    u16 nextBlock; /* EEPROM block to write next, 0xFFFF: a write failed */
    u16 noFreeSlotTimer; /* runs while the text shows that there is no slot to copy to */
    u16 timer;
    u8 redraw; /* SAVE_REDRAW_TEXT, SAVE_FREE_TEXT or SAVE_ALLOC_TEXT: what file_select_draw_text has to do */
    u8 fading;
    u8 action; /* enum FileSelectAction */
    u8 slotsUsed; /* bit per slot */
    u8 step; /* of the setup states; in the menu: another slot was selected */
    u8 area113Slots; /* bit per slot: saved in area 0x113 */
    u8 songMask;
    u8 songs[2];
    u8 savedKeyDelay; /* the key settings from before the screen was opened */
    u8 savedKeyInterval;
    s8 row; /* enum FileSelectRow */
    s8 slot;
    s8 choice; /* SAVE_ASK_* */
    u8 fillerFC[0x100 - 0xFC];
    struct SaveSlotInfo infos[3];
    u8 freeSlots[3];
    u8 freeCount;
    struct Task *drawTask;
    struct PaletteFader *fader;
    struct MenuScript *script; /* owns the text layer */
};

/* The selected save slot, from gSaveSlotCtl. */
#define CUR_SAVE_SLOT (gSaveSlotCtl.bits.slot)

static inline u32 save_byte_sum(u8 *data, s32 size)
{
    u32 sum = 0;
    s32 i;

    for (i = 0; i < size; i++)
        sum += data[i];
    return sum;
}

/* The checksum of the options and of the record is their last byte. */
#define CHECKED_BYTES 7

#define SET_SAVE_MAGIC(save)    \
    {                           \
        (save)->magic[0] = 'M'; \
        (save)->magic[1] = 'A'; \
        (save)->magic[2] = 'L'; \
        (save)->magic[3] = 'R'; \
        (save)->magic[4] = 'P'; \
        (save)->magic[5] = 'G'; \
    }

/* Clears the word with the phase and what follows it. */
#define SET_DEFAULT_RECORD(record)                       \
    {                                                    \
        (record)->score = DEFAULT_RECORD_SCORE;          \
        *(u32 *)&(record)->phase = DEFAULT_RECORD_PHASE; \
    }

/* Stops the music while the EEPROM is accessed; returns the players that were playing as a mask, with their
   songs in songs. */
static inline u8 stop_music(u8 *songs)
{
    u8 players = 0;

    if ((u8)music_is_playing(0) == 1)
        players = 1;
    songs[0] = gSys.musicSong[0];
    music_stop(0);
    if ((u8)music_is_playing(1) == 1)
        players |= 2;
    songs[1] = gSys.musicSong[1];
    music_stop(1);
    sound_dma_reset();
    return players;
}

static inline void resume_music(u32 players)
{
    if (players != 0)
    {
        if (players & 1)
            music_resume(0, 0xFF, 30);
        if (players & 2)
            music_resume(1, 0xFF, 30);
    }
}

/* The EEPROM is accessed with every interrupt source off: its timing allows no interruption. */
#define STOP_DMAS_AND_TIMERS()                       \
    REG_DMA0CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE); \
    REG_DMA1CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE); \
    REG_DMA2CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE); \
    REG_DMA3CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE); \
    REG_TM0CNT_H &= ~TIMER_IRQ_ENABLE;               \
    REG_TM1CNT_H &= ~TIMER_IRQ_ENABLE;               \
    REG_TM2CNT_H &= ~TIMER_IRQ_ENABLE;               \
    REG_TM3CNT_H &= ~TIMER_IRQ_ENABLE;               \
    REG_KEYCNT &= ~KEY_IRQ_ENABLE;                   \
    REG_JOYCNT &= ~JOY_IRQ_ENABLE

#define STOP_IRQ_SOURCES() \
    REG_DISPSTAT = 0;      \
    STOP_DMAS_AND_TIMERS()

#define RESUME_IRQS(savedIe, savedDispstat) \
    REG_DISPSTAT = savedDispstat;           \
    REG_IME = 0;                            \
    REG_IE = savedIe;                       \
    REG_IF = savedIe;                       \
    REG_IME = 1

extern const u8 gHeapTagParty[];
extern u8 **const *const gAreaNames[]; /* per area and language */

/* The name of area idx in the current language. */
u8 *area_name(u16 idx)
{
    return *gAreaNames[idx][gSys.lang];
}

/* The name of the area that room `entry` (an index into gAreaEntryTable) belongs to, in the current language. */
u8 *room_area_name(u16 entry)
{
    return *gAreaNames[gAreaEntryTable[entry].area][gSys.lang];
}

/* Frees the party block (gParty) if it is allocated, and clears the pointer. */
void party_free(void)
{
    if (gParty != NULL)
    {
        heap_delete_array(gParty);
    }
    gParty = NULL;
}

/* Loads the party for the selected save slot: allocates gParty and copies the
   slot's party block into it, then points gPartySpriteRecs at the party's sprite records. */
void party_load(void)
{
    struct SaveFile *save = gSaveFile;

    gParty = heap_new(sizeof(struct Party), 1, gHeapTagParty, 0);
    CpuCopy16(&save->slots[CUR_SAVE_SLOT].data.party, gParty, sizeof(struct Party));
    gPartySpriteRecs = gParty->sprites;
}

extern const u8 gHeapTagSaveFile[];
extern const u8 *gSaveMagic;

u8 save_init(void)
{
    vu16 savedIe;
    u8 spare[4];
    u32 zero;
    struct SaveFile *save;
    u8 *p;
    struct ScoreRecord *record;
    s32 i;
    s32 tries;
    if (eeprom_select_type_kbits(0x40) != 0)
    {
        return 0;
    }
    if (gSaveFile != NULL)
    {
        return 0;
    }
    gSaveFile = heap_new_array(sizeof(struct SaveFile), 1, gHeapTagSaveFile, 1);
    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    p = (u8 *)gSaveFile;
    for (i = 0; i < gEepromType->blocks; i++)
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

    save = gSaveFile;
    for (i = 0; i < 6; i++)
    {
        if (save->magic[i] != gSaveMagic[i])
        {
            save->damaged |= 1;
            save->magic[i] = gSaveMagic[i];
        }
    }

    for (i = 0; i < 3; i++)
    {
        if ((save->slotsUsed >> i) & 1)
        {
            if (save->slots[i].index == i && save->slots[i].tag[0] == 'A' && save->slots[i].tag[1] == 'D' &&
                save->slots[i].sum == (u8)save_byte_sum((u8 *)&save->slots[i].data, sizeof(struct SaveData)))
            {
                continue;
            }
            save->damaged |= 1 << (i + 1);
        }
        else
        {
            CpuFillFrom(zero, 0, &save->slots[i], sizeof(struct SaveSlot));
        }
    }

    REG_IE = savedIe;
    if (save->damaged & 1)
    {
        zero = 0;
        cpu_fast_set(&zero, save, CPU_SET_SRC_FIXED | sizeof(struct SaveFile) / 4);
        SET_SAVE_MAGIC(save);
        save->slotsUsed = 0;
        save->damaged = 0;
        if (tries != 5)
        {
            save_slot_write_blocks(0, 8);
            save_options_write();
        }
        record = save_record_get();
        SET_DEFAULT_RECORD(record);
        if (tries == 5)
        {
            save_record_write(record, 1);
        }
        gSys.lang = LANG_NONE;
        gSys.easySleep = 0;
        gSys.rumble = 0;
    }
    else
    {
        if (save->damaged != 0)
        {
            for (i = 0; i < 3; i++)
            {
                if ((save->damaged >> (i + 1)) & 1)
                {
                    u32 clear = 0;

                    save->slotsUsed &= ~(1 << i);
                    zero = clear;
                    cpu_set(&zero, &save->slots[i],
                            CPU_SET_SRC_FIXED | CPU_SET_32BIT | sizeof(struct SaveSlot) / 4);
                }
            }
        }
        record = save_record_get();
        if (record->sum != (u8)save_byte_sum((u8 *)record, CHECKED_BYTES))
        {
            SET_DEFAULT_RECORD(record);
        }
        if (save->opts.sum == (u8)save_byte_sum((u8 *)&save->opts, CHECKED_BYTES))
        {
            gSys.lang = save->opts.lang;
            gSys.easySleep = save->opts.easySleep;
            gSys.rumble = save->opts.rumble;
        }
        else
        {
            gSys.lang = LANG_ENGLISH;
            gSys.easySleep = 0;
            gSys.rumble = 0;
        }
    }
    save->damaged = 0;
    if (tries == 5)
    {
        return 0;
    }
    return 1;
}

/* songs reuses the second parameter, which the original never reads: a call result assigned to a
 * promoted u8 parameter is stored as a byte (`strb` to its stack slot, read back with `ldr`). */
u32 save_slot_write_at_once(u32 mode, u8 songs, u8 *out)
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

    save = gSaveFile;
    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    songs = stop_music(out);
    SET_SAVE_MAGIC(save);
    save->damaged = 0;
    if (mode != 1)
    {
        if (mode == 0)
        {
            save_slot_store();
            save->slots[CUR_SAVE_SLOT].data.playTime = gSys.playTime;
            MEM_COPY(gParty, &save->slots[CUR_SAVE_SLOT].data.party, sizeof(struct Party));
        }
        save->slotsUsed |= 1 << CUR_SAVE_SLOT;
        save->slots[CUR_SAVE_SLOT].index = CUR_SAVE_SLOT & 3;
        save->slots[CUR_SAVE_SLOT].sum =
            save_byte_sum((u8 *)&save->slots[CUR_SAVE_SLOT].data, sizeof(struct SaveData));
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
        for (ptr = (u8 *)gSaveFile, i = 0;
             i < wc && (res = eeprom_write_block_wait(blk + i, (u16 *)ptr)) == 0; i++)
            ptr += 8;
        if (res == 0)
        {
            for (ptr = (u8 *)gSaveFile, i = 0, n = vc;
                 i < (short)n && (res = eeprom_verify(blk + i, (u16 *)ptr)) == 0; i++)
                ptr += 8;
            if (res == 0)
                break;
        }
        attempt++;
    }
    if (attempt == 5)
    {
        resume_music(songs);
        REG_IE = savedIe;
        return 0;
    }
    blk = CUR_SAVE_SLOT * SAVE_SLOT_BLOCKS + 2;
    blocks = SAVE_SLOT_BLOCKS;
    for (attempt = 0; attempt < 5; attempt++)
    {
        res = 0;
        for (ptr = (u8 *)&gSaveFile->slots[CUR_SAVE_SLOT], i = 0, vc = SAVE_SLOT_BLOCKS;
             i < blocks && (res = eeprom_write_block_wait(blk + i, (u16 *)ptr)) == 0; i++)
            ptr += 8;
        if (res == 0)
        {
            for (ptr = (u8 *)&gSaveFile->slots[CUR_SAVE_SLOT], i = 0, n = vc;
                 i < n && (res = eeprom_verify(blk + i, (u16 *)ptr)) == 0; i++)
                ptr += 8;
            if (res == 0)
                break;
        }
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
void save_slot_update(u32 mode)
{
    struct SaveFile *save;
    s32 i;

    save = gSaveFile;
    SET_SAVE_MAGIC(save);
    save->damaged = 0;
    if (mode != 1)
    {
        if (mode == 0)
        {
            save_slot_store();
            save->slots[CUR_SAVE_SLOT].data.playTime = gSys.playTime;
            CpuCopy16(gParty, &save->slots[CUR_SAVE_SLOT].data.party, sizeof(struct Party));
        }
        save->slotsUsed |= 1 << CUR_SAVE_SLOT;
        save->slots[CUR_SAVE_SLOT].index = CUR_SAVE_SLOT;
        save->slots[CUR_SAVE_SLOT].sum =
            save_byte_sum((u8 *)&save->slots[CUR_SAVE_SLOT].data, sizeof(struct SaveData));
        save->slots[CUR_SAVE_SLOT].tag[0] = 'A';
        save->slots[CUR_SAVE_SLOT].tag[1] = 'D';
        for (i = 0; i < 4; i++)
            save->slots[CUR_SAVE_SLOT].tail[i] = 0;
    }
    else
    {
        CpuFill32(0, &save->slots[CUR_SAVE_SLOT], sizeof(struct SaveSlot));
        save->slotsUsed &= ~(1 << CUR_SAVE_SLOT);
    }
}

/* Writes sizeBytes of the save buffer (gSaveFile, 8-byte blocks) to EEPROM from block firstBlock,
 * then reads each written block back and checks it. Block 0 is the 8-byte header. Interrupts, DMA and
 * timers are paused meanwhile, and each block gets up to 5 tries. A write stops at the end of the
 * current save slot. Returns the next block to write, or 0xFFFF if a block never verified. */
u16 save_slot_write_blocks(u16 firstBlock, u16 sizeBytes)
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
    STOP_IRQ_SOURCES();
    REG_IF = savedIe;
    src = (u8 *)gSaveFile + firstBlock * 8;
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
        if (blk + firstBlock + 1 == (gSaveSlotCtl.bits.slot + 1) * SAVE_SLOT_BLOCKS + 2)
        {
            stop = blk + 1;
            break;
        }
    }
    if (tries != 5)
    {
        s32 vblk;

        src = (u8 *)gSaveFile + firstBlock * 8;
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
            if (vblk + firstBlock + 1 == (gSaveSlotCtl.bits.slot + 1) * SAVE_SLOT_BLOCKS + 2)
                break;
        }
    }
    RESUME_IRQS(savedIe, savedDispstat);
    if (tries == 5)
    {
        firstBlock = 0xFFFF;
    }
    else if (firstBlock == 0)
    {
        firstBlock = gSaveSlotCtl.bits.slot * SAVE_SLOT_BLOCKS + 2;
    }
    else if (stop != 0xFF)
    {
        firstBlock = stop + firstBlock;
    }
    else
    {
        firstBlock += sizeBytes >> 3;
        if (firstBlock > EEPROM_BLOCK_COUNT)
            firstBlock = EEPROM_BLOCK_COUNT;
    }
    return firstBlock;
}

extern const u8 gFileSelectClass[];
extern const u8 gHeapTagFileSelectDraw[];
extern const u8 gHeapTagFileSelectFader[];

extern u8 gEepromClearPlayers; // song slots playing (bit 0, bit 1) when an EEPROM erase started
extern u8 gEepromClearSongs[]; // both slots' song ids, saved when an EEPROM erase started

/* Starts a blank save: clears the 8 KiB EEPROM image at gSaveFile and writes its header
 * ("MALRPG", no save slots in use, the default option bits and their checksum at byte 15) and the
 * record in its last 8 bytes that check_warm_reset_counter uses (20000 and 3, checksummed in byte
 * 7). Then stops both song slots and the sound FIFO DMAs 1 and 2. */
void save_image_format(void)
{
    s32 j;
    struct SaveFile *save;
    struct ScoreRecord *record;

    save = gSaveFile;
    CpuFastFill(0, save, sizeof(struct SaveFile));
    SET_SAVE_MAGIC(save);
    save->slotsUsed = 0;
    save->damaged = 0;
    save->opts.lang = LANG_NONE;
    save->opts.easySleep = 0;
    save->opts.rumble = 0;
    save->opts.autoSleep = 0;
    save->opts.sum = save_byte_sum((u8 *)&save->opts, CHECKED_BYTES);
    record = save_record_get();
    SET_DEFAULT_RECORD(record);
    record->sum = save_byte_sum((u8 *)record, CHECKED_BYTES);
    for (j = 0; j < 2; j++)
        music_stop(j);
    DmaStop(1);
    DmaStop(2);
}

/* Writes sizeBytes of the save buffer (gSaveFile, 8-byte blocks) to EEPROM from firstBlock, then
 * reads each written block back and checks it. Interrupts, DMA and timers are paused meanwhile, and
 * each block gets up to 5 tries. Returns the next block to write, or 0xFFFF if a block never verified. */
u16 save_image_write_blocks(u16 firstBlock, u16 sizeBytes)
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
    STOP_IRQ_SOURCES();
    err = 0;
    src = (u8 *)gSaveFile + firstBlock * 8;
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
        src = (u8 *)gSaveFile + firstBlock * 8;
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
    RESUME_IRQS(savedIe, savedDispstat);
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
u32 save_options_write(void)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u8 songs[2];
    struct SaveFile *save;
    u8 *block;
    s32 firstBlock;
    u32 i;
    s32 tries;

    save = gSaveFile;
    stop_music(songs);
    savedIe = REG_IE;
    savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_IF = savedIe;
    STOP_IRQ_SOURCES();
    save->opts.sum = save_byte_sum((u8 *)&save->opts, CHECKED_BYTES);
    firstBlock = 1;
    block = (u8 *)&gSaveFile->opts;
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
        block = (u8 *)&gSaveFile->opts;
        for (i = 0; i < 1; i++)
        {
            for (tries = 0; tries < 5; tries++)
            {
                if (eeprom_verify(i + firstBlock, (u16 *)block) == 0)
                    break;
            }
            if (tries == 5)
                break;
            block += 8;
        }
    }
    RESUME_IRQS(savedIe, savedDispstat);
    sound_driver_init();
    if (tries == 5)
        return 0;
    return 1;
}

/* Saves the 8-byte save slot in buf to EEPROM block 0x3FF (checksum in byte 7, written and then
 * verified, up to 5 tries each), with interrupts, DMA, timers and keypad stopped meanwhile. Unless
 * keepSound is set, the sound is stopped and its slots restarted afterwards. Returns 1 on success. */
u32 save_record_write(struct ScoreRecord *record, u8 keepSound)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u8 songs[2];
    u8 *blockPtr;
    s32 eepromBlock;
    s32 i;
    s32 tries;
    u32 players;

    if (keepSound == 0)
        players = stop_music(songs);
    savedIe = REG_IE;
    savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_IE = 0;
    REG_IF = savedIe;
    STOP_IRQ_SOURCES();
    record->sum = save_byte_sum((u8 *)record, CHECKED_BYTES);
    eepromBlock = EEPROM_BLOCK_COUNT - 1;
    blockPtr = (u8 *)record;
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
        blockPtr = (u8 *)record;
        for (i = 0; i < 1; i++)
        {
            for (tries = 0; tries < 5; tries++)
            {
                if (eeprom_verify(i + eepromBlock, (u16 *)blockPtr) == 0)
                    break;
            }
            if (tries == 5)
                break;
            blockPtr += 8;
        }
    }
    RESUME_IRQS(savedIe, savedDispstat);
    if (keepSound == 0)
    {
        sound_driver_init();
        resume_music(players);
    }
    if (tries == 5)
        return 0;
    return 1;
}

u32 eeprom_fill(u32 mode, u8 fill)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u16 data[4];
    u8 slots[2];
    u32 mask;
    u16 *p;
    u16 pattern;
    s32 count;
    s32 start;
    s32 tries;
    s32 i;
    u16 err;
    u32 ok;

    savedIe = REG_IE;
    savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_IF = savedIe;
    REG_DISPSTAT = 0;
    mask = stop_music(slots);
    STOP_DMAS_AND_TIMERS();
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
        count = gEepromType->blocks;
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
        CpuFill32(0, gSaveFile, sizeof(struct SaveFile));
    }
    resume_music(mask);
    REG_DISPSTAT = savedDispstat;
    REG_IME = 0;
    REG_IE = savedIe;
    REG_IF = savedIe;
    ok = 1;
    REG_IME = ok;
    if (tries == 5)
        return 0;
    return ok;
}

// Writes buf (8-byte blocks) to the EEPROM from block `offset` counted back from the end of the save
// area to its last block, then reads each block back and checks it. Runs with interrupts off:
// stops the song slots, resets the sound driver and restarts the slots that were playing.
void eeprom_write_end(u8 *buf, u16 offset)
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
    playing = stop_music(songIds);
    first = EEPROM_BLOCK_COUNT;
    if ((offset & 7) != 0)
        first = first - ((offset >> 3) + 1);
    else
        first -= offset >> 3;
    p = buf;
    for (blk = first; blk < gEepromType->blocks; blk++)
    {
        eeprom_write_block_wait(blk, (u16 *)p);
        p += 8;
    }
    p = buf;
    for (blk = first; blk < gEepromType->blocks; blk++)
    {
        eeprom_verify(blk, (u16 *)p);
        p += 8;
    }
    sound_driver_init();
    resume_music(playing);
    REG_IE = savedIe;
}

// One step of wiping the save EEPROM: writes 8 zero bytes to `block` and verifies them,
// with interrupts off. Block 0 stops both song slots (remembering which were playing);
// after the last block they are started again.
u16 eeprom_clear_block(u32 unused0, u32 unused1, u16 block)
{
    vu16 savedIe;
    u16 zeros[4];
    s32 ofs;
    u8 mask;
    u16 *fill;
    u16 *start;
    s32 nextBlock;

    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    if (block == 0)
    {
        gSys.cpuCopy = 1;
        gEepromClearPlayers = stop_music(gEepromClearSongs);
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
        mask = gEepromClearPlayers;
        resume_music(mask);
    }
    REG_IE = savedIe;
    return nextBlock;
}

/* Reads the whole EEPROM save image into buf, one 8-byte block at a time, retrying the whole
 * read up to 5 times. Interrupts are off meanwhile, and the song slots that were playing are
 * restarted afterwards. Returns 1. */
u32 eeprom_read_all(u8 *buf)
{
    vu16 savedIe;
    u8 songIds[2];
    s32 attempt;
    s32 block;
    u8 *cursor;
    u16 err;
    u32 playingSlots;

    playingSlots = stop_music(songIds);
    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    for (attempt = 0; attempt < 5; attempt++)
    {
        err = 0;
        cursor = buf;
        for (block = 0; block < gEepromType->blocks; block++)
        {
            err = eeprom_read_block(block, (u16 *)cursor);
            if (err != 0)
                break;
            cursor += 8;
        }
        if (err == 0)
            break;
    }
    resume_music(playingSlots);
    REG_IE = savedIe;
    return 1;
}

/* Writes the save data in buf to every EEPROM block, reads it back to verify, and retries the whole
 * write up to 5 times. The song slots are stopped meanwhile and restarted afterward. Returns 1 when
 * a pass verified, 0 when all 5 passes failed. */
u32 eeprom_write_all(u8 *buf)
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

    playingSlots = stop_music(songIds);
    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    firstBlock = 0;
    blockCount = gEepromType->blocks;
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
    resume_music(playingSlots);
    if (attempt == 5)
        return 0;
    return 1;
}

/* Returns the save image's 8-byte trailer, the last block of the EEPROM save buffer at gSaveFile
 * (+0x1FF8). */
struct ScoreRecord *save_record_get(void)
{
    return &gSaveFile->record;
}

/* Returns 1 when the selected save slot (gSaveSlotCtl bits 2-3) has its bit set in byte 6 of the
   save image (gSaveFile), one bit per slot; 0 otherwise. */
u8 save_slot_in_use(void)
{
    if (((gSaveFile->slotsUsed >> gSaveSlotCtl.bits.slot) & 1) != 0)
        return 1;
    return 0;
}

/* Sets the volume of each song slot picked by slotMask (bit 0 = slot 0, bit 1 = slot 1), fading over 30 frames.
 * songs is not used here. */
void music_resume_players(u8 slotMask, u8 *songs, u8 volume)
{
    if (slotMask != 0)
    {
        if (slotMask & 1)
            music_resume(0, volume, 0x1E);
        if (slotMask & 2)
            music_resume(1, volume, 0x1E);
    }
}

/* Stops both song slots and the sound DMAs, saving their song ids in saved_songs[0..1]. Returns which
 * slots were playing: bit 0 for slot 0, bit 1 for slot 1. */
u32 music_stop_players(u8 *saved_songs)
{
    u32 playing = 0;
    if ((u8)music_is_playing(0) == 1)
        playing = 1;
    saved_songs[0] = gSys.musicSong[0];
    music_stop(0);
    if ((u8)music_is_playing(1) == 1)
        playing |= 2;
    saved_songs[1] = gSys.musicSong[1];
    music_stop(1);
    sound_dma_reset();
    return playing;
}

/* Copies the songs of players 1 and 2 into dst[0] and dst[1] and resets both slots' fields to
 * (0, value & 0xFF). Returns a mask: bit 0 if player 1's slot is active, bit 1 if player 2's is. */
u32 music_fade_out_players(u8 *dst, u32 value)
{
    u32 active = 0;
    if ((u8)music_is_playing(0) == 1)
        active = 1;
    dst[0] = gSys.musicSong[0];
    music_set_volume(0, 0, value);
    if ((u8)music_is_playing(1) == 1)
        active |= 2;
    dst[1] = gSys.musicSong[1];
    music_set_volume(1, 0, value);
    return active;
}

/* Save checksum: the sum of the len bytes at data. The save files keep only its low byte. */
u32 byte_sum(u8 *data, u16 len)
{
    s32 i;
    s32 sum = 0;

    for (i = 0; i < len; i++)
        sum += data[i];
    return sum;
}

/* Opens the save screen: inserts obj as a task of the given kind, saves the key repeat delay and rate
 * and sets them to 10 and 8 frames, creates its child task and menu object (both pointing back at obj),
 * then runs a frame and turns on the double-buffered OAM, copied by the CPU. */
struct FileSelect *file_select_create(struct FileSelect *obj, u8 kind, const u8 *tag, u16 flags)
{
    struct PaletteFader *fader;
    struct Task **drawTask;
    struct PaletteFader **faderSlot;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gFileSelectClass;
    obj->fadeColor = flags;
    obj->keys = &gSys.keys[1];
    obj->savedKeyDelay = gSys.keys[1].delay;
    obj->savedKeyInterval = obj->keys->interval;
    obj->keys->delay = 10;
    obj->keys->interval = 8;
    drawTask = &obj->drawTask;
    *drawTask = file_select_draw_task_create(heap_new(sizeof(struct Task), 0, gHeapTagFileSelectDraw, 0), 8,
                                             gHeapTagFileSelectDraw);
    faderSlot = &obj->fader;
    fader = menu_obj_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagFileSelectFader, 1), 8,
                          gHeapTagFileSelectFader, 8);
    *faderSlot = fader;
    (*drawTask)->parent = &obj->task;
    fader->task.parent = &obj->task;
    frame_update();
    gSys.oamSwap = 1;
    gSys.cpuCopy = 1;
    REG_BUF_DISPCNT = 0;
    return obj;
}

/* Closes the save screen: resets its class and the shadow registers and system flags it set,
 * destroys the owner, child menu and task objects it opened and frees its heap block, then
 * removes its own task with the given kind. */
void file_select_destroy(struct FileSelect *screen, u32 kind)
{
    screen->task.vtable = gFileSelectClass;
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;
    gSys.oamSwap = 0;
    gSys.oamBank = 0;
    gSys.cpuCopy = 0;
    if (screen->script != NULL)
        owner_destroy(screen->script, 3);
    sprites_free();
    if (screen->textMap != NULL)
        heap_delete_array(screen->textMap);
    if (screen->fader != NULL)
        menu_obj_free(screen->fader, 3);
    if (screen->drawTask != NULL)
        task_remove(screen->drawTask, 3);
    task_remove(&screen->task, kind);
}

extern const u8 gHeapTagFileSelectMap[];
extern const u8 gHeapTagFileSelectGfx[];
extern const u8 gHeapTagFileSelectScript[];
extern const u8 gHeapTagFileSelectTitle[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

void file_select_update(struct FileSelect *obj)
{
    s32 i;
    u8 result;

    switch (obj->task.state)
    {
    case 0:
        obj->save = gSaveFile;
        obj->row = 0;
        obj->slot = 0;
        obj->choice = 0;
        obj->noFreeSlotTimer = 0;
        obj->action = SAVE_ACTION_NONE;
        obj->timer = 0;
        obj->redraw = 0;
        obj->step = 0;
        obj->slotsUsed = obj->save->slotsUsed;
        file_select_load_infos(obj);
        obj->textMap = heap_new_array(0x800, 1, gHeapTagFileSelectMap, 1);
        obj->task.state = 1;
        break;
    case 1:
    {
        struct Sys *sys;

        gUnpackMode = NULL;
        sys = &gSys;
        sys->palMask = 0;
        obj->packed = menu_gfx_get(6, NULL);
        obj->objTilesSize = read_packed_length(obj->packed);
        obj->unpacked = heap_alloc_block(1, obj->objTilesSize, gHeapTagFileSelectGfx);
        gRamDecompressRoutine(obj->packed, obj->unpacked);
        obj->task.state = 2;
        break;
    }
    case 2:
        refresh_hud_tiles(obj->unpacked);
        CpuCopy32(obj->unpacked, (void *)0x06010400, obj->objTilesSize);
        heap_free(obj->unpacked);
        obj->task.state = 3;
        break;
    case 3:
        sprites_init(obj->objTilesSize + 0x400, 0, 0, 0);
        sprite_load_tiles(5, 0x6005, -1, 1);
        obj->task.state = 4;
        break;
    case 4:
        file_select_make_sprites(obj);
        if (obj->step == 0)
            obj->task.state = 6;
        break;
    case 6:
    {
        struct Sys *sys;

        obj->vramEnd = 0;
        REG_BUF_BG0VOFS = 0;
        REG_BUF_BG0HOFS = 0;
        REG_BUF_BG1HOFS = 0;
        REG_BUF_BG1VOFS = 0;
        REG_BUF_BG2HOFS = REG_BUF_BG2VOFS = 0;
        REG_BUF_BG3VOFS = 0;
        REG_BUF_BG3HOFS = 0;
        obj->packed = menu_gfx_get(0x25, NULL);
        MEM_FILL(0, (void *)(obj->vramEnd + 0x06000000), 0x8000);
        obj->bgSize = unpack_to(obj->packed, (void *)(obj->vramEnd + 0x06000000), 0);
        sys = &gSys;
        obj->packed = menu_gfx_get(sys->lang + 0x26, NULL);
        unpack_to(obj->packed, (void *)(obj->vramEnd + 0x06001400), 0);
        obj->vramEnd += obj->bgSize;
        if (MOD(obj->vramEnd, 0x800) != 0)
            obj->vramEnd = DIV(obj->vramEnd, 0x800) * 0x800 + 0x800;
        obj->task.state = 8;
        break;
    }
    case 8:
        obj->packed = menu_gfx_get(0x2F, NULL);
        obj->frameMap = obj->vramEnd;
        MEM_FILL(0, (void *)(obj->vramEnd + 0x06000000), 0x800);
        obj->bgSize = unpack_to(obj->packed, (void *)(obj->vramEnd + 0x06000000), 0);
        obj->vramEnd += obj->bgSize;
        if (MOD(obj->vramEnd, 0x800) != 0)
            obj->vramEnd = DIV(obj->vramEnd, 0x800) * 0x800 + 0x800;
        obj->packed = menu_gfx_get(0x2E, NULL);
        obj->slotMap = obj->vramEnd;
        MEM_FILL(0, (void *)(obj->vramEnd + 0x06000000), 0x800);
        obj->bgSize = unpack_to(obj->packed, (void *)(obj->vramEnd + 0x06000000), 0);
        obj->vramEnd += obj->bgSize;
        if (MOD(obj->vramEnd, 0x800) != 0)
            obj->vramEnd = DIV(obj->vramEnd, 0x800) * 0x800 + 0x800;
        obj->packed = menu_gfx_get(0x2E, NULL);
        obj->slotMapArea113 = obj->vramEnd;
        MEM_FILL(0, (void *)(obj->vramEnd + 0x06000000), 0x800);
        obj->bgSize = unpack_to(obj->packed, (void *)(obj->vramEnd + 0x06000000), 0);
        obj->vramEnd += obj->bgSize;
        if (MOD(obj->vramEnd, 0x800) != 0)
            obj->vramEnd = DIV(obj->vramEnd, 0x800) * 0x800 + 0x800;
        fill_tile_rect((void *)(obj->slotMapArea113 + 0x06000000), 0xA8, 0x40, 5, 7, 0, 0);
        obj->task.state = 9;
        break;
    case 9:
    {
        struct Sys *sys;

        sys = &gSys;
        if (sys->gbPlayer == 0)
            obj->packed = menu_gfx_get(0x2B, &obj->bgSize);
        else
            obj->packed = menu_gfx_get(0x2C, &obj->bgSize);
        CpuCopy32(obj->packed, BG_PALETTE(0), obj->bgSize);
        gSys.bgPalDirty = 0xFFFF;
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        REG_BUF_BG3CNT = ((obj->frameMap >> 11) & 0x1F) << 8 | 2;
        REG_BUF_BG2CNT = ((obj->slotMap >> 11) & 0x1F) << 8 | 2;
        if (!(obj->slotsUsed & 1))
            obj->dispcnt = 0x1D40;
        else if (obj->area113Slots & 1)
        {
            REG_BUF_BG2CNT = ((obj->slotMapArea113 >> 11) & 0x1F) << 8 | 2;
            obj->dispcnt = 0x1D40;
        }
        else
            obj->dispcnt = 0x1940;
        obj->task.state = 5;
        break;
    }
    case 5:
        if (obj->step == 0)
        {
            text_window_open();
            obj->step = 1;
            break;
        }
        STORE_NEW(obj->script,
                  owner_create(heap_new(sizeof(struct MenuScript), 0, gHeapTagFileSelectScript, 0), 7,
                               gHeapTagFileSelectScript));
        obj->script->task.parent = &obj->task;
        MEM_FILL(0, (void *)0x06008000, 0x20);
        obj->tileHeap =
            owner_init_entry(obj->script, 0, 0xF, 0x06008000, 0x4B00, obj->textMap, 0, 0x7000, 0xF, 1);
        obj->redraw = SAVE_ALLOC_TEXT;
        file_select_draw_text(obj);
        obj->step = 0;
        obj->task.state = 10;
        break;
    case 10:
        if (gUnpackQueueCount != 0)
            break;
        obj->task.state = 11;
        obj->redraw = SAVE_REDRAW_TEXT;
        break;
    case 11:
        if (obj->fading != 1)
            file_select_fade_in(obj);
        obj->task.state = 12;
        break;
    case 12:
        if (file_select_fading(obj))
            break;
        obj->task.state = 13;
        break;
    case 13:
        if (obj->action != SAVE_ACTION_NONE)
        {
            if (obj->timer == 0)
            {
                struct Sys *sys = &gSys;

                sys->soundOn = 1;
            }
            if (++obj->timer > 0x14)
            {
                music_resume_players(obj->songMask, obj->songs, 0xFF);
                obj->action = SAVE_ACTION_NONE;
                obj->timer = 0;
            }
        }
        result = file_select_input(obj);
        if (result == 1)
            obj->task.state = 14;
        else if (result == 2)
            obj->task.state = 0x13;
        break;
    case 14:
        if (obj->timer == 0xFFFF)
        {
            obj->nextBlock = save_slot_write_blocks(obj->nextBlock, 8);
            if (obj->nextBlock == 0xFFFF)
            {
                struct Sys *sys;

                if (obj->action == SAVE_ACTION_ERASE)
                {
                    for (i = 0; i < 2; i++)
                        sprite_delete(obj->heroSprites[obj->slot * 2 + i]);
                }
                if (obj->action == SAVE_ACTION_COPY)
                {
                    gSaveSlotCtl.bits.slot = obj->freeSlots[obj->choice - 1];
                    obj->slot = obj->freeSlots[obj->choice - 1];
                    save_slot_update(1);
                }
                gSaveSlotCtl.bits.slot = 0;
                obj->slotsUsed = obj->save->slotsUsed;
                obj->save->slots[obj->slot].index = 0xFF;
                obj->row = 0;
                obj->choice = 0;
                obj->redraw = SAVE_REDRAW_TEXT;
                file_select_load_infos(obj);
                obj->dispcnt = 0x1D40;
                REG_BUF_DISPCNT =
                    DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
                sound_driver_init();
                sys = &gSys;
                sys->maySleep = 1;
                sys->resetCombo = 1;
                obj->action = SAVE_ACTION_NONE;
                obj->timer = 0;
                obj->task.state = 15;
                break;
            }
            if (obj->nextBlock != (gSaveSlotCtl.bits.slot + 1) * SAVE_SLOT_BLOCKS + 2)
                break;
            if (obj->action == SAVE_ACTION_ERASE)
            {
                struct Sys *sys;

                for (i = 0; i < 2; i++)
                    sprite_delete(obj->heroSprites[obj->slot * 2 + i]);
                gSaveSlotCtl.bits.slot = 0;
                obj->slotsUsed = obj->save->slotsUsed;
                obj->row = 0;
                obj->choice = 0;
                sprite_turn_on(obj->cursor);
                obj->cursor->x = obj->slot * 32 + 32;
                obj->cursor->y = 0x16;
                obj->redraw = SAVE_REDRAW_TEXT;
                file_select_load_infos(obj);
                REG_BUF_BG2CNT = ((obj->slotMap >> 11) & 0x1F) << 8 | 2;
                obj->dispcnt = 0x1D40;
                REG_BUF_DISPCNT =
                    DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
                sound_driver_init();
                sys = &gSys;
                sys->maySleep = 1;
                sys->resetCombo = 1;
                obj->action = SAVE_ACTION_LEAVE;
                obj->timer = 0;
            }
            else if (obj->action == SAVE_ACTION_COPY)
            {
                struct Sys *sys;

                CpuCopy32(&obj->infos[obj->slot], &obj->infos[obj->freeSlots[obj->choice - 1]], 0x1C);
                for (i = 0; i < 2; i++)
                {
                    if (obj->infos[obj->freeSlots[obj->choice - 1]].sprites[i].spriteId != 0 &&
                        (obj->infos[obj->freeSlots[obj->choice - 1]].bros == 2 ||
                         obj->infos[obj->freeSlots[obj->choice - 1]].bros == i))
                    {
                        obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i] =
                            sprite_new(0, obj->infos[obj->freeSlots[obj->choice - 1]].sprites[i].spriteId, 1,
                                       -1, -1, -1, -1);
                        sprite_set_anim(obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i],
                                        obj->infos[obj->freeSlots[obj->choice - 1]].sprites[i].record, -1,
                                        NULL, 0);
                        sprite_set_anim(obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i],
                                        obj->infos[obj->freeSlots[obj->choice - 1]].sprites[i].record,
                                        obj->infos[obj->freeSlots[obj->choice - 1]].sprites[i].frame, NULL,
                                        0);
                        sprite_turn_on(obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]);
                        obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]->x = 0xBC - i * 0x28;
                        obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]->y = 0xB4;
                        obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]->flags.bits.hold = 1;
                        obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]->flags.bits.mode =
                            ANIM_HOLD_LAST;
                    }
                    else
                    {
                        obj_palettes_load(5, 0x6002, 0, 0, 0, &obj->palMask, -1);
                        obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i] =
                            sprite_new(5, 0x6006, 1, -1, -1, -1, -1);
                        sprite_set_anim(obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i], i, -1,
                                        NULL, 0);
                        sprite_turn_on(obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]);
                        obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]->x = 0xBC - i * 0x28;
                        obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]->y = 0xB4;
                    }
                    obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]->depth = 0xEFFF;
                    SPRITE_SET_PRIORITIES(obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i], 3);
                    obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]->oam.bits.affineSlot = 0;
                    obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]->gfx.bits.callAlways = 0;
                    obj->heroSprites[obj->freeSlots[obj->choice - 1] * 2 + i]->gfx.bits.unpackNow = 0;
                }
                gSaveSlotCtl.bits.slot = 0;
                obj->slotsUsed = obj->save->slotsUsed;
                obj->row = 0;
                obj->choice = 0;
                sprite_turn_on(obj->cursor);
                obj->cursor->x = obj->slot * 32 + 32;
                obj->cursor->y = 0x16;
                obj->redraw = SAVE_REDRAW_TEXT;
                file_select_load_infos(obj);
                sound_driver_init();
                sys = &gSys;
                sys->maySleep = 1;
                sys->resetCombo = 1;
                obj->action = SAVE_ACTION_LEAVE;
                obj->timer = 0;
            }
            else
                break;
            obj->task.state = 13;
            break;
        }
        if (++obj->timer > 0x2A)
        {
            struct Sys *sys;

            if (obj->action == SAVE_ACTION_ERASE)
            {
                obj->timer |= 0xFFFF;
                gSaveSlotCtl.bits.slot = obj->slot;
                save_slot_update(1);
                obj->nextBlock = 0;
                sound_dma_reset();
            }
            else if (obj->action == SAVE_ACTION_COPY)
            {
                obj->timer |= 0xFFFF;
                gSaveSlotCtl.bits.slot = obj->freeSlots[obj->choice - 1];
                CpuCopy16(&obj->save->slots[obj->slot].data,
                          &obj->save->slots[obj->freeSlots[obj->choice - 1]].data, sizeof(struct SaveData));
                save_slot_update(2);
                obj->nextBlock = 0;
                sound_dma_reset();
            }
            sys = &gSys;
            sys->soundOn = 0;
        }
        break;
    case 15:
        if (obj->action == SAVE_ACTION_NONE)
        {
            struct Sys *sys;

            obj->action = SAVE_ACTION_LEAVE;
            sys = &gSys;
            sys->soundOn = 1;
        }
        else if (obj->timer == 0x14)
            music_resume_players(obj->songMask, obj->songs, 0xFF);
        if (++obj->timer <= 0xB4)
            break;
        if (!(obj->keys->pressed & (A_BUTTON | B_BUTTON)))
            break;
        obj->nextBlock = 0;
        obj->timer = 0;
        obj->action = SAVE_ACTION_NONE;
        obj->redraw = SAVE_REDRAW_TEXT;
        sprite_turn_on(obj->cursor);
        obj->cursor->x = obj->slot * 32 + 32;
        obj->cursor->y = 0x16;
        obj->task.state = 13;
        break;
    case 19:
        if (obj->action != SAVE_ACTION_NONE)
            file_select_fade_out(obj, 0xFFFF);
        else
            file_select_fade_out(obj, 0);
        obj->task.state = 20;
        break;
    case 20:
    {
        struct Sys *sys;

        if (file_select_fading(obj))
            break;
        MEM_FILL(0, obj->boxTiles, 0xF20);
        free_list_move(obj->tileHeap, (u32)(obj->boxTiles - TEXT_VRAM_BASE(obj)));
        MEM_FILL(0, obj->textMap, 0x800);
        BG_PALETTE(0)[0] = 0;
        sys = &gSys;
        sys->bgPalDirty = 1;
        obj->keys->delay = obj->savedKeyDelay;
        obj->keys->interval = obj->savedKeyInterval;
        text_window_close();
        gUnpackMode = decompress_routine_tail;
        if (obj->action != SAVE_ACTION_NONE)
        {
            if (obj != NULL)
                file_select_destroy(obj, 3);
            session_free();
            scene_start_task(heap_new(0xE4, 0, gHeapTagFileSelectTitle, 0), 8, gHeapTagFileSelectTitle, 1);
            break;
        }
        if ((obj->slotsUsed >> obj->slot) & 1)
        {
            gSaveSlotCtl.bits.slot = obj->slot;
            gSaveSlotCtl.bits.fromSave = 1;
            if (obj != NULL)
                file_select_destroy(obj, 3);
            save_slot_load_vars();
            party_load();
            start_play_time(obj->save->slots[gSaveSlotCtl.bits.slot].data.playTime);
            field_start(1);
            break;
        }
        gSaveSlotCtl.bits.slot = obj->slot;
        gSaveSlotCtl.bits.fromSave = 0;
        DmaFill32(3, 0, &obj->save->slots[obj->slot].data, sizeof(struct SaveData));
        if (obj != NULL)
            file_select_destroy(obj, 3);
        party_load();
        init_party_state();
        field_start(0);
        break;
    }
    }
}

struct Quad
{
    u32 w[4];
};

extern const struct Quad gFileSelectCoverX;
extern const struct Quad gFileSelectCoverY;
extern const u8 gFileSelectDrawTaskClass[];

/* Per-frame step of the menu object: waits out the idle timer, plays the pending row animation,
   then moves the cursor and row selection from the pressed and repeated keys. Returns 1 or 2
   when the menu closes (A on the last entry, B on the top level), 0 while it runs. */
u8 file_select_input(struct FileSelect *obj)
{
    s8 *choice;
    s8 *choice2;
    u8 *sel;
    struct Sys *sys;
    s8 bit;
    s32 rowVal;
    s32 i;
    s32 selecting;

    if (obj->noFreeSlotTimer != 0)
    {
        if (++obj->noFreeSlotTimer > 0xB4)
        {
            if ((obj->keys->pressed & (A_BUTTON | B_BUTTON)) != 0)
            {
                obj->noFreeSlotTimer = 0;
                obj->redraw = SAVE_REDRAW_TEXT;
                sprite_turn_on(obj->cursor);
            }
            else if (obj->noFreeSlotTimer > 300)
            {
                obj->noFreeSlotTimer = 0;
                obj->redraw = SAVE_REDRAW_TEXT;
                sprite_turn_on(obj->cursor);
            }
        }
        return 0;
    }
    if (obj->step != 0)
    {
        if (((obj->slotsUsed >> obj->slot) & 1) == 0)
        {
            REG_BUF_BG2CNT = ((obj->slotMap >> 11) << 8) | 2;
            obj->dispcnt = 0x1D40;
        }
        else if (((obj->area113Slots >> obj->slot) & 1) != 0)
        {
            REG_BUF_BG2CNT = ((obj->slotMapArea113 >> 11) << 8) | 2;
            obj->dispcnt = 0x1D40;
        }
        else
            obj->dispcnt = 0x1940;
        REG_BUF_DISPCNT = obj->dispcnt;
        obj->redraw = SAVE_REDRAW_TEXT;
        obj->step = 0;
        return 0;
    }

    if ((obj->keys->pressed & A_BUTTON) != 0)
    {
        if (obj->row != 0)
        {
            choice = &obj->choice;
            if (*choice != 0)
            {
                if ((bit = *choice & SAVE_ASK_ERASE) != 0)
                {
                    if ((*choice & SAVE_ANSWER) != 0)
                    {
                        play_sound(0x60, -1);
                        obj->redraw = SAVE_REDRAW_TEXT;
                        *choice = SAVE_ASK_ERASE_AGAIN;
                        obj->cursor->x = 0x2E;
                        obj->cursor->y = 0x60;
                    }
                    else
                    {
                        play_sound(0x61, -1);
                        *choice = 0;
                        obj->cursor->x = 0x22;
                        obj->cursor->y = (obj->row - 1) * 12 + 0x28;
                        obj->redraw = SAVE_REDRAW_TEXT;
                    }
                }
                else if ((bit = *choice & SAVE_ASK_ERASE_AGAIN) != 0)
                {
                    if (*choice == (SAVE_ASK_ERASE_AGAIN | 1))
                    {
                        obj->songMask = music_fade_out_players(obj->songs, 0x1E);
                        obj->action = SAVE_ACTION_ERASE;
                        obj->redraw = SAVE_REDRAW_TEXT;
                        obj->timer = 0;
                        play_sound(0x60, -1);
                        sprite_turn_off(obj->cursor);
                        sys = &gSys;
                        sys->maySleep = 0;
                        sys->resetCombo = 0;
                        return 1;
                    }
                    else
                    {
                        play_sound(0x61, -1);
                        *choice = 0;
                        obj->cursor->x = 0x22;
                        obj->cursor->y = (obj->row - 1) * 12 + 0x28;
                        obj->redraw = SAVE_REDRAW_TEXT;
                    }
                }
                else
                {
                    obj->songMask = music_fade_out_players(obj->songs, 0x1E);
                    obj->action = SAVE_ACTION_COPY;
                    obj->redraw = SAVE_REDRAW_TEXT;
                    obj->timer = 0;
                    play_sound(0x60, -1);
                    sprite_turn_off(obj->cursor);
                    sys = &gSys;
                    sys->maySleep = 0;
                    sys->resetCombo = 0;
                    return 1;
                }
            }
            else
            {
                rowVal = obj->row;
                switch (rowVal - 1)
                {
                case 0:
                    play_sound(0x60, -1);
                    return 2;
                case 1:
                    if (obj->freeCount == 0)
                    {
                        obj->noFreeSlotTimer = 1;
                        sprite_turn_off(obj->cursor);
                    }
                    else
                    {
                        play_sound(0x60, -1);
                        *choice = 1;
                        obj->cursor->x = (obj->freeSlots[rowVal - 2] << 5) + 0x20;
                        obj->cursor->y = 0x16;
                    }
                    obj->redraw = SAVE_REDRAW_TEXT;
                    break;
                case 2:
                    play_sound(0x60, -1);
                    obj->redraw = SAVE_REDRAW_TEXT;
                    *choice = SAVE_ASK_ERASE;
                    obj->cursor->x = 0x2E;
                    obj->cursor->y = 0x60;
                    break;
                case 3:
                    play_sound(0x61, -1);
                    obj->cursor->x = (obj->slot << 5) + 0x20;
                    obj->cursor->y = 0x16;
                    obj->row = 0;
                    obj->redraw = SAVE_REDRAW_TEXT;
                    break;
                }
            }
        }
        else
        {
            play_sound(0x60, -1);
            obj->redraw = SAVE_REDRAW_TEXT;
            obj->row = SAVE_ROW_PLAY;
            obj->cursor->x = 0x22;
            obj->cursor->y = (obj->row - 1) * 12 + 0x28;
        }
    }
    else if ((obj->keys->pressed & B_BUTTON) != 0)
    {
        if (obj->row != 0)
        {
            play_sound(0x61, -1);
            if (obj->choice != 0)
            {
                obj->choice = 0;
                obj->cursor->x = 0x22;
                obj->cursor->y = (obj->row - 1) * 12 + 0x28;
            }
            else
            {
                obj->row = 0;
                obj->cursor->x = (obj->slot << 5) + 0x20;
                obj->cursor->y = 0x16;
            }
            obj->redraw = SAVE_REDRAW_TEXT;
        }
        else
        {
            play_sound(0x61, -1);
            obj->action = SAVE_ACTION_LEAVE;
            return 2;
        }
    }
    else
    {
        choice2 = &obj->choice;
        selecting = *choice2 & (SAVE_ASK_ERASE | SAVE_ASK_ERASE_AGAIN);
        sel = choice2;
        if (selecting != 0)
        {
            if ((obj->keys->pressed & DPAD_DOWN) != 0)
            {
                if ((*choice2 & SAVE_ANSWER) != 0)
                    *choice2 &= ~SAVE_ANSWER;
                else
                    *choice2 = (*choice2 & ~SAVE_ANSWER) + 1;
                play_sound(0x5F, -1);
                obj->cursor->x = 0x2E;
                obj->cursor->y = 0x60 - (*sel & SAVE_ANSWER) * 13;
            }
            else if ((obj->keys->pressed & DPAD_UP) != 0)
            {
                if ((*choice2 & SAVE_ANSWER) != 0)
                    *choice2 &= ~SAVE_ANSWER;
                else
                    *choice2 = (*choice2 & ~SAVE_ANSWER) + 1;
                play_sound(0x5F, -1);
                obj->cursor->x = 0x2E;
                obj->cursor->y = 0x60 - (*sel & SAVE_ANSWER) * 13;
            }
        }
        else if ((obj->keys->fired & DPAD_LEFT) != 0)
        {
            if (obj->row == 0)
            {
                play_sound(0x5F, -1);
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    obj->heroSprites[obj->slot * 2]->y = 0xB4;
                    obj->heroSprites[obj->slot * 2 + 1]->y = 0xB4;
                }
                if (--obj->slot < 0)
                    obj->slot = 2;
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    obj->heroSprites[obj->slot * 2]->y = 0x68;
                    obj->heroSprites[obj->slot * 2 + 1]->y = 0x68;
                }
                obj->cursor->x = (obj->slot << 5) + 0x20;
                obj->cursor->y = 0x16;
                obj->step = 1;
            }
            else if (*choice2 != 0)
            {
                if (obj->freeCount == 2)
                    play_sound(0x5F, -1);
                if (--*choice2 <= 0)
                    *choice2 = obj->freeCount;
                obj->cursor->x = (obj->freeSlots[*choice2 - 1] << 5) + 0x20;
                obj->cursor->y = 0x16;
            }
        }
        else if ((obj->keys->fired & DPAD_RIGHT) != 0)
        {
            if (obj->row == 0)
            {
                play_sound(0x5F, -1);
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    obj->heroSprites[obj->slot * 2]->y = 0xB4;
                    obj->heroSprites[obj->slot * 2 + 1]->y = 0xB4;
                }
                if (++obj->slot > 2)
                    obj->slot = 0;
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    for (i = 0; i < 2; i++)
                    {
                        obj->heroSprites[obj->slot * 2]->y = 0x68;
                        obj->heroSprites[obj->slot * 2 + 1]->y = 0x68;
                    }
                }
                obj->cursor->x = (obj->slot << 5) + 0x20;
                obj->cursor->y = 0x16;
                obj->step = 1;
            }
            else if (*choice2 != 0)
            {
                if (obj->freeCount == 2)
                    play_sound(0x5F, -1);
                if (++*choice2 >= obj->freeCount + 1)
                    *choice2 = 1;
                obj->cursor->x = (obj->freeSlots[*choice2 - 1] << 5) + 0x20;
                obj->cursor->y = 0x16;
            }
        }
        else if ((obj->keys->fired & DPAD_UP) != 0)
        {
            if (obj->row != 0 && *choice2 == 0)
            {
                play_sound(0x5F, -1);
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    if (--obj->row <= 0)
                        obj->row = 4;
                }
                else if (obj->row == 1)
                    obj->row = 4;
                else
                    obj->row = 1;
                obj->cursor->x = 0x22;
                obj->cursor->y = (obj->row - 1) * 12 + 0x28;
            }
        }
        else if ((obj->keys->fired & DPAD_DOWN) != 0)
        {
            if (obj->row != 0 && *choice2 == 0)
            {
                play_sound(0x5F, -1);
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    if (++obj->row > 4)
                        obj->row = 1;
                }
                else if (obj->row == 4)
                    obj->row = 1;
                else
                    obj->row = 4;
                obj->cursor->x = 0x22;
                obj->cursor->y = (obj->row - 1) * 12 + 0x28;
            }
        }
    }
    return 0;
}

void file_select_make_sprites(struct FileSelect *obj)
{
    struct Quad tableA;
    struct Quad tableB;
    s32 k;

    tableA = gFileSelectCoverX;
    tableB = gFileSelectCoverY;
    if (obj->step == 0)
    {
        obj_palettes_load(5, 0x6003, 0, 0, 0, &obj->palMask, -1);
        obj->cursor = sprite_new(5, 0x6005, 0, -1, -1, -1, -1);
        sprite_set_anim(obj->cursor, 0, -1, NULL, 0);
        sprite_turn_on(obj->cursor);
        obj->cursor->x = (obj->slot << 5) + 0x20;
        obj->cursor->y = 0x16;
        obj->cursor->depth = 0xEFFF;
        SPRITE_SET_PRIORITIES(obj->cursor, 0);
        obj->cursor->oam.bits.affineSlot = 0;
        obj->cursor->gfx.bits.callAlways = 0;
        obj->cursor->gfx.bits.unpackNow = 0;
        obj->step = 1;
    }
    else if (obj->step == 1)
    {
        obj->cover[obj->timer] = sprite_new(5, 0x6005, 0, -1, -1, -1, -1);
        sprite_set_anim(obj->cover[obj->timer], obj->timer + 3, -1, NULL, 0);
        sprite_turn_on(obj->cover[obj->timer]);
        obj->cover[obj->timer]->x = tableA.w[obj->timer];
        obj->cover[obj->timer]->y = tableB.w[obj->timer];
        obj->cover[obj->timer]->depth = 0xEFFF;
        SPRITE_SET_PRIORITIES(obj->cover[obj->timer], 1);
        obj->cover[obj->timer]->oam.bits.affineSlot = 0;
        obj->cover[obj->timer]->gfx.bits.callAlways = 0;
        obj->cover[obj->timer]->gfx.bits.unpackNow = 0;
        obj->cover[obj->timer]->flags.bits.hold = 1;
        obj->cover[obj->timer]->flags.bits.mode = ANIM_HOLD_LAST;
        if (++obj->timer == 4)
            obj->step = 2;
    }
    else
    {
        s32 i;

        for (i = 0; i < 3; i++)
        {
            for (k = 0; k < 2; k++)
            {
                if (obj->infos[i].sprites[k].spriteId != 0 &&
                    (obj->infos[i].bros == 2 || obj->infos[i].bros == k))
                {
                    obj->heroSprites[i * 2 + k] =
                        sprite_new(0, obj->infos[i].sprites[k].spriteId, 1, -1, -1, -1, -1);
                    sprite_set_anim(obj->heroSprites[i * 2 + k], obj->infos[i].sprites[k].record, -1, NULL,
                                    0);
                    sprite_set_anim(obj->heroSprites[i * 2 + k], obj->infos[i].sprites[k].record,
                                    obj->infos[i].sprites[k].frame, NULL, 0);
                    sprite_turn_on(obj->heroSprites[i * 2 + k]);
                    obj->heroSprites[i * 2 + k]->x = 0xBC - k * 0x28;
                    obj->heroSprites[i * 2 + k]->y = (i != 0) ? 0xB4 : 0x68;
                    obj->heroSprites[i * 2 + k]->depth = 0xEFFF;
                    SPRITE_SET_PRIORITIES(obj->heroSprites[i * 2 + k], 3);
                    obj->heroSprites[i * 2 + k]->oam.bits.affineSlot = 0;
                    obj->heroSprites[i * 2 + k]->gfx.bits.callAlways = 0;
                    obj->heroSprites[i * 2 + k]->gfx.bits.unpackNow = 0;
                    obj->heroSprites[i * 2 + k]->flags.bits.hold = 1;
                    obj->heroSprites[i * 2 + k]->flags.bits.mode = ANIM_HOLD_LAST;
                }
                else
                {
                    s32 bit = (obj->slotsUsed >> i) & 1;
                    if (bit != 0)
                    {
                        obj_palettes_load(5, 0x6002, 0, 0, 0, &obj->palMask, -1);
                        obj->heroSprites[i * 2 + k] = sprite_new(5, 0x6006, 1, -1, -1, -1, -1);
                        sprite_set_anim(obj->heroSprites[i * 2 + k], k, -1, NULL, 0);
                        sprite_turn_on(obj->heroSprites[i * 2 + k]);
                        obj->heroSprites[i * 2 + k]->x = 0xBC - k * 0x28;
                        obj->heroSprites[i * 2 + k]->y = (i != 0) ? 0xB4 : 0x68;
                        obj->heroSprites[i * 2 + k]->depth = 0xEFFF;
                        SPRITE_SET_PRIORITIES(obj->heroSprites[i * 2 + k], 3);
                        obj->heroSprites[i * 2 + k]->oam.bits.affineSlot = 0;
                        obj->heroSprites[i * 2 + k]->gfx.bits.callAlways = 0;
                        obj->heroSprites[i * 2 + k]->gfx.bits.unpackNow = 0;
                    }
                    else
                        obj->heroSprites[i * 2 + k] = NULL;
                }
            }
        }
        sprites_step_anims();
        sprites_draw();
        SORT_OAM_NODES();
        obj->step = 0;
        obj->timer = 0;
    }
}

u16 *file_select_draw_tabs(struct FileSelect *obj, u16 *oam)
{
    u32 rowY;
    unsigned tile;
    s32 i;
    s32 shape;
    s32 y;

    oam = text_sprites_b(oam, obj->infos[obj->slot].hours, obj->infos[obj->slot].minutes,
                         obj->infos[obj->slot].coins);
    oam = draw_member_status(oam, obj->infos[obj->slot].sprites[0].hud, obj->infos[obj->slot].sprites[1].hud);
    for (i = 0; i < 3; i++)
    {
        y = 8;
        rowY = 0xD;
        tile = 0x52;
        shape = 1;
        if (obj->slot == i)
        {
            y = 0;
            rowY = 6;
            tile = 0x42;
            shape = 0;
        }
        if (((obj->slotsUsed >> i) & 1) == 0)
        {
            oam = draw_sprite(oam, i * 0x20 + 0x18, y, 0, shape, 2, tile + 0x20, 2, 3, 0, 0);
        }
        else
        {
            oam = draw_sprite(oam, i * 0x20 + 0x20, rowY, 0, 1, 0, (u16)(0x92 + i * 2), 2, 3, 0, 0);
            oam = draw_sprite(oam, i * 0x20 + 0x18, y, 0, shape, 2, (u16)(tile + 0x38), 2, 3, 0, 0);
        }
    }
    return oam;
}

/* A text goes on while its byte isn't 0 or follows an 0xFF escape. */
#define TRACK_MORE(text, i) ((text)[i] != 0 || (text)[(i) - 1] == 0xFF)
/* A line ends at a 0 that follows an 0xFF escape. */
#define TRACK_LINE_END(text, i) ((text)[i] == 0 && (text)[(i) - 1] == 0xFF)

/* prints a track as far as TRACK_MORE says */
#define PRINT_TRACK(printer, track)            \
    {                                          \
        u32 i;                                 \
        for (i = 0; TRACK_MORE(track, i); i++) \
            text_print_char(printer);          \
    }

/* prints a text in one line: line breaks (FF 00) are left out */
#define TEXT_PRINT_LINE(printer)                             \
    do                                                       \
    {                                                        \
        if (printer.text[0] == 0xFF && printer.text[1] == 0) \
            printer.text += 2;                               \
    } while (text_print_char(&printer) != 0)

/* The save screen's texts, per language */
enum FileSelectText
{
    SAVE_TEXT_ROWS, /* the slot's menu, a text for each FileSelectRow */
    SAVE_TEXT_COPY_TO = 6,
    SAVE_TEXT_COPYING,
    SAVE_TEXT_NO_FREE_SLOT,
    SAVE_TEXT_ERASE,
    SAVE_TEXT_ERASE_AGAIN,
    SAVE_TEXT_ERASING,
    SAVE_TEXT_YES,
    SAVE_TEXT_NO
};

extern u8 **gFileSelectTexts[];

/* The save menu's texts, per language */
enum SaveMenuText
{
    SAVE_MENU_TEXT_ROWS, /* a text for each SaveMenuRow */
    SAVE_MENU_TEXT_QUESTIONS = 3, /* about the first two rows */
    SAVE_MENU_TEXT_SAVING = 5,
    SAVE_MENU_TEXT_SAVED,
    SAVE_MENU_TEXT_FAILED,
    SAVE_MENU_TEXT_YES,
    SAVE_MENU_TEXT_NO,
    SAVE_MENU_TEXT_NO_SAVE /* in place of the area's name */
};

extern u8 **gSaveMenuTexts[];

void file_select_draw_text(struct FileSelect *obj)
{
    u32 mode = obj->redraw;
    u8 **tbl;
    u8 idx;

    if (mode == SAVE_REDRAW_TEXT)
    {
        tbl = gFileSelectTexts[gSys.lang];
        MEM_FILL(0, obj->boxTiles, 0xF20);
        if (obj->action >= SAVE_ACTION_COPY)
        {
            idx = ((obj->action & mode) << 2) + SAVE_TEXT_COPYING; /* or SAVE_TEXT_ERASING */
            text_printer_setup(&obj->boxPrinter, obj->boxTiles, 0xB, 0, 0, 0, 0, 2, 5, 4);
            text_set_string(&obj->boxPrinter, 0, 4, tbl[idx]);
            PRINT_TRACK(&obj->boxPrinter, tbl[idx])
        }
        else if (obj->noFreeSlotTimer != 0)
        {
            text_printer_setup(&obj->boxPrinter, obj->boxTiles, 0xB, 0, 0, 0, 0, 2, 9, 4);
            text_set_string(&obj->boxPrinter, 0, 4, tbl[SAVE_TEXT_NO_FREE_SLOT]);
            PRINT_TRACK(&obj->boxPrinter, tbl[SAVE_TEXT_NO_FREE_SLOT])
        }
        else if (obj->nextBlock == 0xFFFF)
        {
            u8 **tblB = gSaveMenuTexts[gSys.lang];
            u32 i;

            text_printer_setup(&obj->boxPrinter, obj->boxTiles, 0xB, 0, 0, 0, 0, 2, 9, 4);
            text_set_string(&obj->boxPrinter, 0, 0xB, tblB[SAVE_MENU_TEXT_FAILED]);
            for (i = 0; tbl[SAVE_TEXT_COPYING][i] != 0 || tblB[SAVE_MENU_TEXT_FAILED][i - 1] == 0xFF; i++)
                text_print_char(&obj->boxPrinter);
        }
        else
        {
            s8 bit;

            if ((bit = obj->choice & SAVE_ASK_ERASE_AGAIN) != 0)
            {
                text_printer_setup(&obj->boxPrinter, obj->boxTiles, 0xB, 0, 0, 0, 0, 2, 9, 4);
                text_set_string(&obj->boxPrinter, 0, 4, tbl[SAVE_TEXT_ERASE_AGAIN]);
                PRINT_TRACK(&obj->boxPrinter, tbl[SAVE_TEXT_ERASE_AGAIN])
                draw_text(obj->boxTiles, 0xB, 0xC, 0x30, tbl[SAVE_TEXT_YES], 5);
                draw_text(obj->boxTiles, 0xB, 0xC, 0x3C, tbl[SAVE_TEXT_NO], 5);
            }
            else if ((bit = obj->choice & SAVE_ASK_ERASE) != 0)
            {
                text_printer_setup(&obj->boxPrinter, obj->boxTiles, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string(&obj->boxPrinter, 0, 4, tbl[SAVE_TEXT_ERASE]);
                PRINT_TRACK(&obj->boxPrinter, tbl[SAVE_TEXT_ERASE])
                draw_text(obj->boxTiles, 0xB, 0xC, 0x30, tbl[SAVE_TEXT_YES], 5);
                draw_text(obj->boxTiles, 0xB, 0xC, 0x3C, tbl[SAVE_TEXT_NO], 5);
            }
            else if (obj->choice != 0)
            {
                text_printer_setup(&obj->boxPrinter, obj->boxTiles, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string(&obj->boxPrinter, 0, 4, tbl[SAVE_TEXT_COPY_TO]);
                PRINT_TRACK(&obj->boxPrinter, tbl[SAVE_TEXT_COPY_TO])
            }
            else
            {
                s32 row;

                for (row = 0; row <= 3; row++)
                {
                    if (((obj->slotsUsed >> obj->slot) & 1) != 0 || row == 0 || row == 3)
                        draw_text(obj->boxTiles, 0xB, 0, row * 12 + 4, tbl[SAVE_TEXT_ROWS + row], 5);
                }
            }
        }

        /* common tail of the mode 1 path */
        dma_copy_or_queue(obj->boxTiles, obj->boxTiles - TEXT_VRAM_BASE(obj), 0xF20, 0x20, 0);
        MEM_FILL(0, obj->areaTiles, 0x8A0);
        if (obj->infos[obj->slot].area == 0xFFFF)
        {
            u8 **tblB = gSaveMenuTexts[gSys.lang];

            text_printer_setup(&obj->areaPrinter, obj->areaTiles, 0x17, 0, 0, 0, 0, 2, 0xB, 4);
            text_set_string(&obj->areaPrinter, 0, 8, tblB[SAVE_MENU_TEXT_NO_SAVE]);
            TEXT_PRINT_LINE(obj->areaPrinter);
        }
        else if ((obj->slotsUsed >> obj->slot) & 1)
        {
            text_printer_setup(&obj->areaPrinter, obj->areaTiles, 0x17, 0, 0, 0, 0, 2, 0xB, 4);
            text_set_string(&obj->areaPrinter, 0, 8, room_area_name(obj->infos[obj->slot].area));
            TEXT_PRINT_LINE(obj->areaPrinter);
        }
        dma_copy_or_queue(obj->areaTiles, obj->areaTiles - TEXT_VRAM_BASE(obj), 0x8A0, 0x20, 0);
    }
    else if (mode == SAVE_FREE_TEXT)
    {
        MEM_FILL(0, obj->boxTiles, 0xF20);
        free_list_move(obj->tileHeap, (u32)(obj->boxTiles - TEXT_VRAM_BASE(obj)));
        MEM_FILL(0, obj->areaTiles, 0x8A0);
        free_list_move(obj->tileHeap, (u32)(obj->areaTiles - TEXT_VRAM_BASE(obj)));
        MEM_FILL(0, obj->textMap, 0x800);
    }
    else if (mode == SAVE_ALLOC_TEXT)
    {
        obj->boxTiles = (u8 *)free_list_alloc(obj->tileHeap, 0xF20) + TEXT_VRAM_BASE(obj);
        MEM_FILL(0, obj->boxTiles, 0xF20);
        fill_tile_rect(obj->textMap, 0x20, 0x20, 0xB, 0xB,
                       vram_tile_index((u32)(obj->boxTiles - TEXT_VRAM_BASE(obj))) | 0xE000, 1);
        obj->areaTiles = (u8 *)free_list_alloc(obj->tileHeap, 0x8A0) + TEXT_VRAM_BASE(obj);
        MEM_FILL(0, obj->areaTiles, 0x8A0);
        fill_tile_rect(obj->textMap, 0x20, 0x78, 0x17, mode,
                       vram_tile_index((u32)(obj->areaTiles - TEXT_VRAM_BASE(obj))) | 0xE000, 1);
    }

    obj->redraw = 0;
    MEM_COPY(obj->textMap, (void *)0x0600D000, 0x800);
}

void file_select_load_infos(struct FileSelect *obj)
{
    s32 k;

    obj->freeCount = 0;
    obj->area113Slots = 0;
    for (k = 0; k <= 2; k++)
    {
        s32 visible = (obj->slotsUsed >> k) & 1;
        u8 *count = &obj->freeCount;

        if (visible == 0)
        {
            obj->freeSlots[*count] = k;
            (*count)++;
            CpuFill16(0, &obj->infos[k], 0x1C);
            obj->infos[k].minutes = 0;
            if (obj->save->slots[k].index == 0xFF)
                obj->infos[k].area = 0xFFFF;
        }
        else
        {
            save_slot_get_info(&obj->infos[k], k);
            if (obj->infos[k].area == 0x113)
                obj->area113Slots |= 1 << k;
        }
    }
}

/* Per-frame draw of the save screen once its menu (obj->task.parent) is past its setup states:
 * redraw the box if asked, draw the selected slot's two bro values when that slot holds a save,
 * run the object list and the IWRAM sprite routines, then the slot rows, appending to the
 * OAM write cursor at gSys.oamCur. */
void file_select_draw(struct FileSelect *obj)
{
    u16 *oam = gSys.oamCur;
    struct FileSelect *menu = (struct FileSelect *)obj->task.parent;
    if (menu->task.state > 3)
    {
        u8 usedSlots;
        s8 slot;
        if (menu->redraw != 0)
            file_select_draw_text(menu);
        usedSlots = menu->slotsUsed;
        slot = menu->slot;
        if ((usedSlots >> slot) & 1)
        {
            u8 level0 = menu->infos[slot].level[0];
            u8 level1 = menu->infos[slot].level[1];
            u8 *secondShown = &menu->area113Slots;
            oam = draw_level_boxes(oam, level0, level1, (1 << slot) & *secondShown);
        }
        sprites_step_anims();
        sprites_draw();
        WRITE_OAM_NODES(oam);
        oam = file_select_draw_tabs(menu, oam);
        gSys.oamCur = oam;
    }
}

/* Inserts `task` as a child of the task tree with the given kind and data, then gives it the
 * save-screen child class (classPtr18). Returns the task. */
struct Task *file_select_draw_task_create(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gFileSelectDrawTaskClass;
    return task;
}

/* Returns 1 while the save screen's child animation is still running. When it has
 * finished, fading is cleared and 0 is returned. */
u8 file_select_fading(struct FileSelect *screen)
{
    u32 result;
    u8 running = display_fade_running(screen->fader);
    if (running != 0)
        result = 1;
    else
    {
        screen->fading = running;
        result = 0;
    }
    return result;
}

/* Starts the fade-out: the child fades to colour over 16 frames while sound
 * slot 0 ramps down to silence over the same 16 frames. Marks the child as running. */
void file_select_fade_out(struct FileSelect *obj, u16 colour)
{
    display_start_fade(obj->fader, PALETTE_FADE_OUT, colour, 0x10, 0xFFFF, 0xFFFF, NULL, NULL);
    music_set_volume(0, 0, 0x10);
    obj->fading = 1;
}

/* Resets the child animation: fades the child's palette back in from the saved colour, starts slot 0's
 * song 0x1E at full level, copies the saved value to 0x02000000 and marks the child animation as running. */
void file_select_fade_in(struct FileSelect *obj)
{
    gSys.palMask = -1;
    display_start_fade(obj->fader, 0, obj->fadeColor, 0x10, 0xFFFF, 0xFFFF, NULL, NULL);
    music_play(0, 0x1E, 0);
    music_set_volume(0, 0xFF, 0x10);
    REG_BUF_DISPCNT = obj->dispcnt;
    obj->fading = 1;
}

/* Draws the two values of the save screen's current slot (slotFA, its row in rows100), with a flag
 * saying whether that slot's bit is set in area113Slots. Returns draw_level_boxes' result. */
u16 *file_select_draw_levels(struct FileSelect *obj, u16 *oam)
{
    s8 idx = obj->slot;
    u8 a1 = obj->infos[idx].level[0];
    u8 a2 = obj->infos[idx].level[1];
    u8 *flags = &obj->area113Slots;
    return draw_level_boxes(oam, a1, a2, (1 << idx) & *flags);
}

/* Fills info with what the menus show of a save slot. */
void save_slot_get_info(struct SaveSlotInfo *info, u8 slotIndex)
{
    struct SaveFile *save = gSaveFile;
    u32 t;

    info->level[0] = save->slots[slotIndex].data.party.bros[0].level;
    info->level[1] = save->slots[slotIndex].data.party.bros[1].level;
    info->sprites[0] = *save->slots[slotIndex].data.party.sprites;
    info->sprites[1] = *(save->slots[slotIndex].data.party.sprites + 1);
    info->coins = save->slots[slotIndex].data.party.coins;
    t = UDIV(save->slots[slotIndex].data.playTime, 60 * 60 * 60);
    if (t > 99)
    {
        info->minutes = 59;
        info->hours = 99;
    }
    else
    {
        info->hours = t;
        t = UDIV(save->slots[slotIndex].data.playTime, 60 * 60);
        info->minutes = UMOD(t, 60);
    }
    t = save->slots[slotIndex].data.room.leader;
    info->area = save->slots[slotIndex].data.room.bros[t].room;
    info->bros = (save->slots[slotIndex].data.room.together || save->slots[slotIndex].data.room.switching)
                     ? 2
                     : save->slots[slotIndex].data.room.leader;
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

    fonts = get_font(1);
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
            if (fonts[fontIdx] == NULL)
                continue;
            ch = *text++;
        }
        text_draw_glyph((u32 *)base, maxTiles, x, y, fonts[fontIdx], ch, palette, 0);
        nextX = x + 1;
        x = nextX + ((fonts[fontIdx][ch / 8 + 1] >> ((ch & 7) << 2)) & 0xF);
    }
}

/* The save menu: the menu itself, the windows over it and the info on the selected slot. */
/* SaveMenu.task.state */
enum SaveMenuState
{
    SAVE_MENU_INIT,
    SAVE_MENU_UNPACK_TILES,
    SAVE_MENU_LOAD_TILES,
    SAVE_MENU_INIT_SPRITES,
    SAVE_MENU_MAKE_SPRITES,
    SAVE_MENU_MAKE_TEXT,
    SAVE_MENU_UNPACK_BG,
    SAVE_MENU_LOAD_BG,
    SAVE_MENU_LOAD_MAPS,
    SAVE_MENU_SET_DISPLAY,
    SAVE_MENU_WAIT_UNPACK,
    SAVE_MENU_FADE_IN,
    SAVE_MENU_WAIT_FADE_IN,
    SAVE_MENU_CHOOSE,
    SAVE_MENU_SAVE,
    SAVE_MENU_FAILED,
    SAVE_MENU_FADE_OUT = 18,
    SAVE_MENU_CLOSE
};

/* SaveMenu.row */
enum SaveMenuRow
{
    SAVE_MENU_ROW_SAVE,
    SAVE_MENU_ROW_TITLE, /* back to the title screen: resets the game */
    SAVE_MENU_ROW_BACK
};

#define SAVE_MENU_ROW 0x7F
#define SAVE_MENU_CONFIRM 0x80 /* the question about the row is open */

/* SaveMenu.slotFlags */
#define SLOT_EMPTY 1
#define SLOT_SAME_NAME 2 /* the old and the new save's areas have names with the same first part, */
#define SLOT_OTHER_NAME 4 /* or names that begin differently */

/* SaveMenu.area113: saves in area 0x113 are shown on a tilemap of their own */
#define OLD_SAVE_IN_113 1
#define NEW_SAVE_IN_113 2

/* SaveMenu.redraw */
#define SAVE_MENU_REDRAW_TEXT 1
#define SAVE_MENU_FREE_TEXT 2
#define SAVE_MENU_ALLOC_TEXT 3

/* SaveMenu.redrawPart */
#define REDRAW_BOX_AND_NAME 0
#define REDRAW_BOX 1
#define REDRAW_NAME 2

#define SAVE_TIMER_WRITING 0xFF /* SaveMenu.timer: the blocks are being written */

struct SaveMenu
{
    struct Task task;
    struct Task *drawTask;
    struct PaletteFader *fader;
    struct MenuScript *script; /* owns the text layer */
    struct Sprite *cursor;
    struct Sprite *oldHeroes[2]; /* the bros of the save in the slot */
    struct Sprite *newHeroes[2]; /* the bros now; below the screen until the game is saved */
    struct Sprite *writer; /* uncovers the area's new name from left to right */
    struct Sprite *eraser; /* covers the old one from right to left */
    struct Sprite *writerDone; /* takes the writer's place at the end of the name */
    struct Sprite *cover[5]; /* the animation during which the new bros replace the old ones */
    struct SaveFile *saveFile;
    u16 slotMask; /* what obj_palettes_load returned, not read */
    u8 songMask;
    u8 songs[2];
    u8 unk65;
    u8 unk66;
    u8 redraw; /* SAVE_MENU_REDRAW_TEXT, ...: what save_menu_draw_text has to do */
    u8 redrawPart; /* REDRAW_* */
    u8 fading; /* set by save_menu_fade_in/out, cleared once the fade is done */
    u8 filler6A[0x6C - 0x6A];
    struct TileHeap *tileHeap;
    struct SaveSlotInfo slot; /* the save in the slot */
    struct KeyRecord *keys;
    s32 objTilesSize;
    const u8 *packed; /* the graphics being unpacked */
    u8 *unpacked;
    s32 bgSize; /* of the data unpacked last */
    u16 vramEnd; /* where the next background data goes */
    u16 dispcnt; /* what save_menu_fade_in restores */
    u16 timer;
    u16 savedKeyMask; /* the key settings from before the menu was opened */
    u8 savedKeyDelay;
    u8 savedKeyInterval;
    u8 rowY[3]; /* cursor Y of each row */
    u8 row; /* enum SaveMenuRow, SAVE_MENU_CONFIRM */
    u8 choice; /* row of the question: 0 yes, 1 no; 0x80 once the game is being saved */
    u8 marioAlone; /* OLD_SAVE_IN_113, NEW_SAVE_IN_113 */
    u8 slotFlags; /* SLOT_* */
    u8 showNew; /* the new save is shown instead of the old one */
    u8 nameReady; /* the new name is drawn: the save may be written */
    u8 saving; /* 2: yes */
    u8 oldNameWidth;
    u8 newNameWidth;
    u8 newNameStart; /* width of the new name's first part */
    u8 nameWritten; /* the writer is at the end of the name */
    u8 nameStep; /* save_menu_step_name's step, 1-8 */
    u8 fillerB9;
    u16 nextBlock; /* EEPROM block to write next, 0xFFFF: a write failed */
    u16 textPos; /* characters of the text while saving printed so far, 0: a new text */
    vu16 win0H; /* set at the next redraw, unless 0 */
    u16 maps
        [3]; /* VRAM offsets of the tilemaps: the frame, the empty slot, a slot with a save in area 0x113 */
    u8 fillerC6[0xC8 - 0xC6];
    u16 *map; /* of the text, copied to VRAM */
    struct TextPrinter printers[3]; /* the lines of the box with the question */
    struct TextPrinter areaPrinter; /* the name of the slot's area */
    u8 filler11C[0x120 - 0x11C];
    u8 *boxTiles;
    u8 *areaTiles;
};

/* The area entry the selected save slot was written in. */
static inline u32 save_area_entry(struct SaveFile *file)
{
    u8 leader = file->slots[CUR_SAVE_SLOT].data.room.leader;

    return file->slots[CUR_SAVE_SLOT].data.room.bros[leader].room;
}

/* Byte i of language track n. */
static inline const u8 *track_at(u8 **tracks, s32 n, s32 i)
{
    return tracks[n] + i;
}

extern const u8 gMenuGfx[];
extern const u8 gHeapTagUnpack[];
extern const u8 gSaveMenuClass[];
extern const u8 gSaveMenuDrawTaskClass[];
extern const u8 gHeapTagSaveMenuDraw[];
extern const u8 gHeapTagSaveMenuFader[];
#define KEYS_ALL 0x3FF /* all 10 GBA buttons */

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
    while (tileY < height)
    {
        s32 nextTileY;
        tileX = x;
        nextTileY = tileY + 1;
        if (tileX < width)
        {
            u16 *rowStart = (u16 *)((tileY << 6) + (u32)map);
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
    }
}

/* Returns the 32-byte tile number of VRAM address addr within BG0's character block (the block
   selected by bits 2-3 of the BG0CNT shadow), counted from the block's start. */
u32 vram_tile_index(u32 addr)
{
    u32 charBase = (REG_BUF_BG0CNT & 0xC) << 12;
    return ((addr - charBase) << 17) >> 22;
}

/* Unpacks the packed data at src into heap memory; the unpacked size comes first (read_packed_length). Without
 * direct, it unpacks into a temporary heap block and copies that to dst with a 32-bit CpuSet, then frees it. With
 * direct, it unpacks into a new heap block that is not handed back, so the caller only gets the size. Returns the
 * unpacked size. */
s32 unpack_to(const u8 *src, void *dst, u32 direct)
{
    s32 size = read_packed_length(src);
    u32 copyBytes;
    if (direct != 0)
    {
        dst = heap_alloc_block(1, size, gHeapTagUnpack);
        gRamDecompressRoutine(src, dst);
        return size;
    }
    else
    {
        void *unpacked = heap_alloc_block(1, size, gHeapTagUnpack);
        gRamDecompressRoutine(src, unpacked);
        copyBytes = size;
        if (size < 0)
            copyBytes = size + 3;
        CpuCopy32(unpacked, dst, copyBytes);
        heap_free(unpacked);
    }
    return size;
}

/* Returns the ROM data for entry idx of the offset table gMenuGfx (u32 offsets from the table's
 * start; each entry runs up to the next one). When len_out is given, stores the entry's length. */
const u8 *menu_gfx_get(u32 idx, u32 *len_out)
{
    u32 off = idx << 2;
    u32 base = (u32)gMenuGfx;
    u32 entry = *(u32 *)(base + off) + base;
    if (len_out != NULL)
    {
        u32 base4 = base + 4;
        *len_out = *(u32 *)(base4 + off) + base - entry;
    }
    return (const u8 *)entry;
}

/* Constructor of the save menu: inserts obj as a task, saves the enabled keys and key repeat delay/rate
 * and switches to all keys with repeat 10/8, blanks the display, runs a frame, turns on the
 * double-buffered OAM, copied by the CPU, then creates its child task and menu object. save_menu_destroy
 * undoes it. */
void *save_menu_create(struct SaveMenu *obj, u32 kind, const u8 *tag, s32 b)
{
    struct Task *child;
    void *menuMem;
    void *menu;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gSaveMenuClass;
    obj->keys = &gSys.keys[1];
    obj->savedKeyMask = gSys.keyMask;
    gSys.keyMask = KEYS_ALL;
    obj->savedKeyDelay = obj->keys->delay;
    obj->savedKeyInterval = obj->keys->interval;
    obj->keys->delay = 10;
    obj->keys->interval = 8;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    frame_update();
    gSys.oamSwap = 1;
    gSys.cpuCopy = 1;
    child = heap_new(sizeof(struct Task), 0, gHeapTagSaveMenuDraw, 1);
    task_insert(child, 8, gHeapTagSaveMenuDraw);
    child->vtable = gSaveMenuDrawTaskClass;
    obj->drawTask = child;
    menuMem = heap_new(0x5C, 0, gHeapTagSaveMenuFader, 1);
    menu = menu_obj_init(menuMem, 8, gHeapTagSaveMenuFader, 8);
    obj->fader = menu;
    obj->drawTask->parent = &obj->task;
    return obj;
}

/* Frees a save menu object: resets its class and the window and blend shadows it changed, frees its
 * owner, pending callbacks, text map, fader and draw task, then removes it from its task list. */
void save_menu_destroy(struct SaveMenu *screen, u32 taskKind)
{
    screen->task.vtable = gSaveMenuClass;
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;
    gSys.oamSwap = 0;
    gSys.oamBank = 0;
    gSys.cpuCopy = 0;
    if (screen->script != NULL)
        owner_destroy(screen->script, 3);
    sprites_free();
    if (screen->map != NULL)
        heap_delete_array(screen->map);
    if (screen->fader != NULL)
        menu_obj_free(screen->fader, 3);
    if (screen->drawTask != NULL)
        task_remove(screen->drawTask, 3);
    task_remove(&screen->task, taskKind);
}

extern const u8 gHeapTagSaveMenuMap[];
extern const u8 gHeapTagSaveMenuGfx[];
extern const u8 gHeapTagSaveMenuScript[];
extern const u8 gSaveMenuMapEntries[];

void save_menu_update(struct SaveMenu *obj)
{
    void *state = obj->task.parent;

    switch (obj->task.state)
    {
    case SAVE_MENU_INIT:
    {
        u8 **tracks;
        u8 **tables;
        u32 **fonts;
        u8 *text;
        s32 code;
        s32 font;
        s32 i;

        tracks = gSaveMenuTexts[gSys.lang];
        obj->saveFile = gSaveFile;
        obj->marioAlone = 0;
        obj->newNameWidth = 0;
        obj->newNameStart = 0;
        if (((obj->saveFile->slotsUsed >> gSaveSlotCtl.bits.slot) & 1) == 0)
        {
            obj->slotFlags = SLOT_EMPTY;
            MEM_FILL(0, &obj->slot, 0x1C);
            obj->oldNameWidth = 0;
        }
        else
        {
            fonts = get_font(3);
            if (obj->saveFile->slots[CUR_SAVE_SLOT].index == 0xFF)
            {
                tables = gSaveMenuTexts[gSys.lang];
                obj->slotFlags = SLOT_EMPTY;
                MEM_FILL(0, &obj->slot, 0x1C);
                obj->slot.area = 0xFFFF;
                text = tables[SAVE_MENU_TEXT_NO_SAVE];
            }
            else
            {
                obj->slotFlags = 0;
                save_slot_get_info(&obj->slot, CUR_SAVE_SLOT);
                if (obj->slot.area == 0x113)
                    obj->marioAlone |= OLD_SAVE_IN_113;
                text = room_area_name(obj->slot.area);
            }
            obj->oldNameWidth = 0;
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
                        if (fonts[font] == NULL)
                            continue;
                        code = *text++;
                    }
                    if (font == 0 && code == ' ')
                    {
                        obj->oldNameWidth += 2;
                    }
                    else
                    {
                        s32 next = obj->oldNameWidth + 1;
                        obj->oldNameWidth = next + ((fonts[font][(code / 8) + 1] >> ((code & 7) << 2)) & 0xF);
                    }
                }
                obj->oldNameWidth += 2;
            }
        }
        obj->saving = 0;
        obj->row = SAVE_MENU_ROW_SAVE;
        obj->choice = 1;
        obj->showNew = 0;
        obj->redraw = 0;
        obj->redrawPart = REDRAW_BOX_AND_NAME;
        obj->textPos = 0;
        obj->win0H = 0;
        obj->nameReady = 0;
        obj->nameWritten = 0;
        obj->nameStep = 0;
        obj->nextBlock = 0;
        obj->fading = 0;
        obj->unk65 = 0;
        obj->unk66 = 4;
        obj->timer = 0;
        obj->map = heap_new_array(0x800, 1, gHeapTagSaveMenuMap, 1);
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
        obj->task.state = SAVE_MENU_UNPACK_TILES;
        break;
    }
    case SAVE_MENU_UNPACK_TILES:
        gUnpackMode = NULL;
        gSys.palMask = 0;
        obj->packed = menu_gfx_get(6, NULL);
        obj->objTilesSize = read_packed_length(obj->packed);
        obj->unpacked = heap_alloc_block(1, obj->objTilesSize, gHeapTagSaveMenuGfx);
        gRamDecompressRoutine(obj->packed, obj->unpacked);
        refresh_hud_tiles(obj->unpacked);
        obj->task.state = SAVE_MENU_LOAD_TILES;
        break;
    case SAVE_MENU_LOAD_TILES:
        CpuCopy32(obj->unpacked, (void *)0x06010400, obj->objTilesSize);
        heap_free(obj->unpacked);
        obj->task.state = SAVE_MENU_INIT_SPRITES;
        break;
    case SAVE_MENU_INIT_SPRITES:
        sprites_init(obj->objTilesSize + 0x400, 0, 0, 0);
        obj->task.state = SAVE_MENU_MAKE_SPRITES;
        break;
    case SAVE_MENU_MAKE_SPRITES:
        save_menu_make_sprites(obj);
        obj->task.state = SAVE_MENU_MAKE_TEXT;
        break;
    case SAVE_MENU_MAKE_TEXT:
    {
        struct MenuScript *owner;

        owner = owner_create(heap_new(sizeof(struct MenuScript), 0, gHeapTagSaveMenuScript, 0), 7,
                             gHeapTagSaveMenuScript);
        obj->script = owner;
        owner->task.parent = &obj->task;
        MEM_FILL(0, (void *)0x06008000, 0x4000);
        obj->tileHeap =
            owner_init_entry(obj->script, 0, 0xF, 0x06008000, 0x4B00, obj->map, 0, 0x7000, 0xF, 1);
        obj->redraw = SAVE_MENU_ALLOC_TEXT;
        save_menu_draw_text(obj);
        obj->task.state = SAVE_MENU_UNPACK_BG;
        break;
    }
    case SAVE_MENU_UNPACK_BG:
        obj->vramEnd = 0;
        obj->packed = menu_gfx_get(0x25, NULL);
        obj->bgSize = read_packed_length(obj->packed);
        obj->unpacked = heap_alloc_block(1, obj->bgSize, gHeapTagSaveMenuGfx);
        gRamDecompressRoutine(obj->packed, obj->unpacked);
        obj->packed = menu_gfx_get(gSys.lang + 0x26, NULL);
        unpack_to(obj->packed, obj->unpacked + 0x1400, 0);
        obj->task.state = SAVE_MENU_LOAD_BG;
        break;
    case SAVE_MENU_LOAD_BG:
        CpuCopy32(obj->unpacked, (void *)(obj->vramEnd + 0x06000000), obj->bgSize);
        heap_free(obj->unpacked);
        obj->vramEnd += obj->bgSize;
        if (MOD(obj->vramEnd, 0x800) != 0)
            obj->vramEnd = DIV(obj->vramEnd, 0x800) * 0x800 + 0x800;
        obj->task.state = SAVE_MENU_LOAD_MAPS;
        break;
    case SAVE_MENU_LOAD_MAPS:
    {
        u8 keys[2];
        s32 i;

        memcpy(keys, gSaveMenuMapEntries + 1, 2);
        for (i = 0; i < 2; i++)
        {
            obj->packed = menu_gfx_get(keys[i], NULL);
            obj->maps[i] = obj->vramEnd;
            MEM_FILL(0, (void *)(obj->vramEnd + 0x06000000), 0x800);
            obj->bgSize = unpack_to(obj->packed, (void *)(obj->vramEnd + 0x06000000), 0);
            obj->vramEnd += obj->bgSize;
            if (MOD(obj->vramEnd, 0x800) != 0)
                obj->vramEnd = DIV(obj->vramEnd, 0x800) * 0x800 + 0x800;
        }
        obj->packed = menu_gfx_get(keys[1], NULL);
        obj->maps[2] = obj->vramEnd;
        MEM_FILL(0, (void *)(obj->vramEnd + 0x06000000), 0x800);
        obj->bgSize = unpack_to(obj->packed, (void *)(obj->vramEnd + 0x06000000), 0);
        obj->vramEnd += obj->bgSize;
        if (MOD(obj->vramEnd, 0x800) != 0)
            obj->vramEnd = DIV(obj->vramEnd, 0x800) * 0x800 + 0x800;
        fill_tile_rect((u16 *)(obj->maps[2] + 0x06000000), 0xA8, 0x40, 5, 7, 0, 0);
        obj->task.state = SAVE_MENU_SET_DISPLAY;
        break;
    }
    case SAVE_MENU_SET_DISPLAY:
    {
        s32 len;

        if (gSys.gbPlayer == 0)
            obj->packed = menu_gfx_get(0x2B, &len);
        else
            obj->packed = menu_gfx_get(0x2C, &len);
        CpuCopy32(obj->packed, BG_PALETTE(0), len);
        gSys.bgPalDirty = 0xFFFF;
        REG_BUF_BG0VOFS = 0;
        REG_BUF_BG0HOFS = 0;
        REG_BUF_BG2VOFS = 0;
        REG_BUF_BG2HOFS = 0;
        REG_BUF_BG3HOFS = 0;
        REG_BUF_BG3VOFS = 0;
        REG_BUF_BG0CNT = 0x1A08;
        REG_BUF_BG3CNT = (((obj->maps[0] >> 11) & 0x1F) << 8) | 2;
        REG_BUF_WIN0H = 0x2020;
        REG_BUF_WIN0V = 0x8090;
        REG_BUF_WININ = 0x1E;
        REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
        if (obj->slotFlags != 0)
        {
            REG_BUF_BG2CNT = (((obj->maps[1] >> 11) & 0x1F) << 8) | 2;
            obj->dispcnt = 0x3D40;
        }
        else if (obj->marioAlone != 0)
        {
            REG_BUF_BG2CNT = (((obj->maps[2] >> 11) & 0x1F) << 8) | 2;
            obj->dispcnt = 0x3D40;
        }
        else
        {
            obj->dispcnt = 0x3940;
        }
        obj->task.state = SAVE_MENU_WAIT_UNPACK;
        break;
    }
    case SAVE_MENU_WAIT_UNPACK:
        if (gUnpackQueueCount != 0)
            break;
        obj->redraw = SAVE_MENU_REDRAW_TEXT;
        obj->redrawPart = REDRAW_BOX_AND_NAME;
        obj->textPos = 0;
        obj->task.state = SAVE_MENU_FADE_IN;
        break;
    case SAVE_MENU_FADE_IN:
        if (obj->fading != 1)
            save_menu_fade_in(obj);
        obj->task.state = SAVE_MENU_WAIT_FADE_IN;
        break;
    case SAVE_MENU_WAIT_FADE_IN:
        if (save_menu_fading(obj) != 0)
            break;
        obj->task.state = SAVE_MENU_CHOOSE;
        break;
    case SAVE_MENU_CHOOSE:
    {
        u8 result = save_menu_input(obj);

        if (result == 1)
        {
            obj->task.state = SAVE_MENU_FADE_OUT;
            break;
        }
        if (result != 2)
            break;
        obj->task.state = SAVE_MENU_SAVE;
        break;
    }
    case SAVE_MENU_SAVE:
        if (obj->saving != 2)
            break;
        save_menu_step_name(obj);
        if (obj->timer == 0)
        {
            s32 i;

            if (obj->nameWritten != 1)
                break;
            if (obj->cover[0]->flags.bits.animDone)
            {
                music_resume_players(obj->songMask, obj->songs, 0xFF);
                obj->task.state = SAVE_MENU_FADE_OUT;
                break;
            }
            if (obj->cover[0]->frame == 9 && obj->showNew == 0)
            {
                play_sound(0xA2, -1);
                obj->showNew = 1;
                if (obj->slotFlags & SLOT_EMPTY)
                {
                    if (obj->marioAlone & NEW_SAVE_IN_113)
                    {
                        REG_BUF_BG2CNT = ((obj->maps[2] >> 11) << 8) | 2;
                        obj->dispcnt = 0x1D40;
                        REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG2_ON |
                                          DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
                    }
                    else
                    {
                        obj->dispcnt = 0x1940;
                        REG_BUF_DISPCNT =
                            DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
                    }
                    obj->slotFlags = 0;
                }
                else
                {
                    if (obj->marioAlone & NEW_SAVE_IN_113)
                    {
                        REG_BUF_BG2CNT = ((obj->maps[2] >> 11) << 8) | 2;
                        obj->dispcnt = 0x1D40;
                        REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG2_ON |
                                          DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
                    }
                    else
                    {
                        obj->dispcnt = 0x1940;
                        REG_BUF_DISPCNT =
                            DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
                    }
                    obj->oldHeroes[0]->y = 0xB4;
                    obj->oldHeroes[1]->y = 0xB4;
                }
                obj->newHeroes[0]->y = 0x68;
                obj->newHeroes[1]->y = 0x68;
                obj->redraw = SAVE_MENU_REDRAW_TEXT;
                obj->redrawPart = REDRAW_BOX_AND_NAME;
                obj->textPos = 0;
                break;
            }
            if (!obj->cover[0]->flags.bits.hold)
                break;
            gSys.soundOn = 1;
            gSys.maySleep = 1;
            gSys.resetCombo = 1;
            for (i = 0; i < 5; i++)
            {
                obj->cover[i]->flags.bits.hold = 0;
                obj->cover[i]->flags.bits.mode = ANIM_HOLD_LAST;
            }
        }
        else if (obj->timer == SAVE_TIMER_WRITING)
        {
            struct Task *child;
            const struct TaskClass *vt;

            if (obj->nameReady == 0)
                break;
            child = obj->drawTask;
            vt = child->vtable;
            vt->base.run((u8 *)child + vt->base.thisOffset);
            frame_update();
            obj->nextBlock = save_slot_write_blocks(obj->nextBlock, 8);
            if (obj->nextBlock == 0xFFFF)
            {
                sound_driver_init();
                obj->saveFile->slots[gSaveSlotCtl.bits.slot].index = 0xFF;
                gSys.maySleep = 1;
                gSys.resetCombo = 1;
                obj->redraw = SAVE_MENU_REDRAW_TEXT;
                obj->redrawPart = REDRAW_BOX_AND_NAME;
                obj->textPos = 0;
                obj->timer = 0;
                REG_BUF_WIN0H = 0;
                obj->task.state = SAVE_MENU_FAILED;
                break;
            }
            if (obj->nextBlock == (gSaveSlotCtl.bits.slot + 1) * SAVE_SLOT_BLOCKS + 2)
            {
                sound_driver_init();
                obj->timer = 0;
            }
        }
        else
        {
            if (++obj->timer <= 0x2A)
                break;
            obj->timer = SAVE_TIMER_WRITING;
            sound_dma_reset();
            gSys.soundOn = 0;
        }
        break;
    case SAVE_MENU_FAILED:
        if (obj->writer->y < 0xC0)
            obj->writer->y += 4;
        if (obj->eraser->y < 0xC0)
            obj->eraser->y += 4;
        if (obj->writerDone->y < 0xC0)
            obj->writerDone->y += 4;
        if (obj->timer == 0)
            gSys.soundOn = 1;
        else if (obj->timer == 10)
            music_resume_players(obj->songMask, obj->songs, 0x7F);
        if (++obj->timer <= 0xB4)
            break;
        if (!(obj->keys->pressed & (A_BUTTON | B_BUTTON)))
            break;
        obj->row = SAVE_MENU_ROW_SAVE;
        obj->task.state = SAVE_MENU_FADE_OUT;
        break;
    case SAVE_MENU_FADE_OUT:
        if ((obj->row & SAVE_MENU_ROW) == SAVE_MENU_ROW_TITLE)
            save_menu_fade_out(obj, 0xFFFF);
        else
            save_menu_fade_out(obj, 0);
        obj->task.state = SAVE_MENU_CLOSE;
        break;
    case SAVE_MENU_CLOSE:
    {
        u8 row;

        if (save_menu_fading(obj) != 0)
            break;
        row = obj->row & SAVE_MENU_ROW;
        BG_PALETTE(0)[0] = 0;
        gSys.bgPalDirty = 1;
        gSys.keyMask = obj->savedKeyMask;
        obj->keys->delay = obj->savedKeyDelay;
        obj->keys->interval = obj->savedKeyInterval;
        gUnpackMode = decompress_routine_tail;
        if (obj != NULL)
            save_menu_destroy(obj, 3);
        if (row == SAVE_MENU_ROW_TITLE)
        {
            restart_game();
            break;
        }
        task_resume(state);
        break;
    }
    }
}

/* Save menu, one frame. With a row selected it moves the cursor between the choices; on A "Yes" saves the
 * file, sets the window for the save-name box and returns 2. Without a row it moves between the menu rows
 * (2 returns 1 to leave the menu, 0 otherwise). */
u32 save_menu_input(struct SaveMenu *menu)
{
    void *sprite = menu->task.parent;
    u32 **fontTables;
    u8 *name;
    u8 *otherName;
    s32 code;
    s32 font;
    u8 ca;
    u8 cb;
    if (menu->row & SAVE_MENU_CONFIRM)
    {
        if (menu->keys->pressed & A_BUTTON)
        {
            if (menu->choice != 0)
            {
                play_sound(0x61, -1);
                menu->row &= SAVE_MENU_ROW;
                menu->cursor->y = menu->rowY[menu->row];
                menu->redraw = SAVE_MENU_REDRAW_TEXT;
                menu->redrawPart = REDRAW_BOX_AND_NAME;
                menu->textPos = 0;
            }
            else
            {
                fontTables = get_font(3);
                if ((menu->saveFile->slotsUsed >> CUR_SAVE_SLOT) & 1)
                {
                    menu->nextBlock = (CUR_SAVE_SLOT * SAVE_SLOT_BLOCKS) + 2;
                }
                room_write_save(sprite);
                save_slot_update(0);
                gSys.maySleep = 0;
                gSys.resetCombo = 0;
                if (save_area_entry(menu->saveFile) == 0x113)
                {
                    menu->marioAlone |= NEW_SAVE_IN_113;
                }
                name = room_area_name(save_area_entry(menu->saveFile));
                menu->newNameStart = 0;
                menu->newNameWidth = 0;
                if (name != NULL)
                {
                    while ((*name) != 0)
                    {
                        do
                        {
                            code = *(name++);
                        } while (code == 0xFF);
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
                            if (fontTables[font] == NULL)
                            {
                                continue;
                            }
                            code = *(name++);
                        }
                        if ((font == 0) && (code == ' '))
                        {
                            menu->newNameStart += 2;
                        }
                        else
                        {
                            s32 next = menu->newNameStart + 1;
                            menu->newNameStart =
                                next + ((fontTables[font][(code / 8) + 1] >> ((code & 7) << 2)) & 0xF);
                        }
                    }

                    menu->newNameWidth = menu->newNameStart;
                    while ((*name) != 0)
                    {
                        do
                        {
                            code = *(name++);
                        } while (code == 0xFF);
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
                            if (fontTables[font] == NULL)
                            {
                                continue;
                            }
                            code = *(name++);
                        }
                        if ((font == 0) && (code == ' '))
                        {
                            menu->newNameWidth += 2;
                        }
                        else
                        {
                            s32 next = menu->newNameWidth + 1;
                            menu->newNameWidth =
                                next + ((fontTables[font][(code / 8) + 1] >> ((code & 7) << 2)) & 0xF);
                        }
                    }

                    menu->newNameWidth += 2;
                }
                if (!(menu->slotFlags & SLOT_EMPTY))
                {
                    otherName = room_area_name(menu->slot.area);
                    name = room_area_name(save_area_entry(menu->saveFile));
                    if ((otherName != NULL) && (name != NULL))
                    {
                        if (otherName == name)
                        {
                            menu->slotFlags = 0;
                        }
                        else
                        {
                            while (((*name) != 0) || ((*otherName) != 0))
                            {
                                do
                                {
                                    ca = *(name++);
                                } while (ca == 0xFF);
                                do
                                {
                                    cb = *(otherName++);
                                } while (cb == 0xFF);
                                if ((ca == 0) && (cb == 0))
                                {
                                    menu->slotFlags |= SLOT_SAME_NAME;
                                    break;
                                }
                                if (ca != cb)
                                {
                                    menu->slotFlags |= SLOT_OTHER_NAME;
                                    break;
                                }
                            }
                        }
                    }
                }
                menu->choice = 0x80;
                menu->timer = 1;
                menu->songMask = music_fade_out_players(menu->songs, 0x1E);
                sprite_turn_off(menu->cursor);
                menu->saving = 2;
                menu->redraw = SAVE_MENU_REDRAW_TEXT;
                menu->redrawPart = REDRAW_BOX;
                menu->textPos = 0;
                if (menu->slotFlags & SLOT_EMPTY)
                {
                    if (menu->slot.area == 0xFFFF)
                    {
                        menu->slot.area = 0;
                        REG_BUF_WIN0H = (0x20 << 8) | (menu->oldNameWidth + 0x20);
                        REG_BUF_WIN0V = WIN_RANGE(128, 144);
                        REG_WIN0H = (0x20 << 8) | (menu->oldNameWidth + 0x20);
                        REG_WIN0V = WIN_RANGE(128, 144);
                    }
                    else
                    {
                        REG_BUF_WIN0H = (0x20 << 8) | (menu->newNameWidth + 0x20);
                        REG_BUF_WIN0V = WIN_RANGE(128, 144);
                        REG_WIN0H = (0x20 << 8) | (menu->newNameWidth + 0x20);
                        REG_WIN0V = WIN_RANGE(128, 144);
                    }
                    REG_BUF_WININ = 0x1E;
                    REG_BUF_WINOUT = 0x1F;
                    menu->nameStep = 1;
                    menu->nameReady = 1;
                }
                else if (menu->slotFlags & (SLOT_SAME_NAME | SLOT_OTHER_NAME))
                {
                    REG_BUF_WIN0H = ((menu->oldNameWidth + 0x20) << 8) | (menu->oldNameWidth + 0x20);
                    REG_BUF_WIN0V = 0x8090;
                    REG_BUF_WININ = 0x1E;
                    REG_BUF_WINOUT = 0x1F;
                    menu->eraser->x = menu->oldNameWidth + 0x20;
                    menu->nameStep = 5;
                }
                else
                {
                    menu->writer->x = menu->newNameWidth + 0x28;
                    menu->nameStep = 1;
                    menu->nameReady = 1;
                }
                play_sound(0x60, -1);
                return 2;
            }
        }
        else if (menu->keys->pressed & B_BUTTON)
        {
            play_sound(0x61, -1);
            menu->row &= SAVE_MENU_ROW;
            menu->cursor->y = menu->rowY[menu->row];
            menu->redraw = SAVE_MENU_REDRAW_TEXT;
            menu->redrawPart = REDRAW_BOX_AND_NAME;
            menu->textPos = 0;
        }
        else if (menu->keys->pressed & DPAD_UP)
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
            play_sound(0x5F, -1);
        }
        else if (menu->keys->pressed & DPAD_DOWN)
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
            play_sound(0x5F, -1);
        }
    }
    else
    {
        if (menu->keys->pressed & B_BUTTON)
        {
            play_sound(0x61, -1);
            menu->row = SAVE_MENU_ROW_BACK;
            return 1;
        }
        if (menu->keys->pressed & A_BUTTON)
        {
            if (menu->row == SAVE_MENU_ROW_BACK)
            {
                play_sound(0x61, -1);
                return 1;
            }
            menu->row |= SAVE_MENU_CONFIRM;
            menu->choice = 1;
            menu->cursor->y = (menu->choice * 13) + 0x56;
            menu->redraw = SAVE_MENU_REDRAW_TEXT;
            menu->redrawPart = REDRAW_BOX_AND_NAME;
            menu->textPos = 0;
            play_sound(0x60, -1);
        }
        else if (menu->keys->pressed & DPAD_UP)
        {
            if (menu->row == SAVE_MENU_ROW_SAVE)
            {
                menu->row = SAVE_MENU_ROW_BACK;
            }
            else
            {
                menu->row--;
            }
            menu->cursor->y = menu->rowY[menu->row];
            play_sound(0x5F, -1);
        }
        else if (menu->keys->pressed & DPAD_DOWN)
        {
            if (menu->row == SAVE_MENU_ROW_BACK)
            {
                menu->row = SAVE_MENU_ROW_SAVE;
            }
            else
            {
                menu->row++;
            }
            menu->cursor->y = menu->rowY[menu->row];
            play_sound(0x5F, -1);
        }
    }
    return 0;
}

/* Five sprite coordinates (the save menu's four slot markers use the first four). */
struct Quint
{
    u32 w[5];
};

extern const struct Quint gSaveMenuCoverX;
extern const struct Quint gSaveMenuCoverY;

/* Save menu screen setup: creates the cursor sprite, the four-part frame sprites from the ROM
   templates, the two save slot previews (ROM art when the slot has a save, a blank otherwise), then
   updates the object list and runs the screen's pass. */
void save_menu_make_sprites(struct SaveMenu *obj)
{
    struct Room *room;
    struct Quint tmplA;
    struct Quint tmplB;
    s32 i;

    room = (struct Room *)obj->task.parent;
    tmplA = gSaveMenuCoverX;
    tmplB = gSaveMenuCoverY;
    obj_palettes_load(5, 0x6003, 0, 0, 0, &obj->slotMask, -1);

    obj->cursor = sprite_new(5, 0x6005, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->cursor, 0, -1, NULL, 0);
    sprite_turn_on(obj->cursor);
    obj->cursor->x = 0x24;
    obj->cursor->y = obj->rowY[obj->row];
    SPRITE_SET_PRIORITIES(obj->cursor, 0);
    obj->cursor->depth = 0xEFFF;
    obj->cursor->oam.bits.affineSlot = 0;
    obj->cursor->gfx.bits.callAlways = 0;
    obj->cursor->gfx.bits.unpackNow = 0;

    obj->writer = sprite_new(5, 0x6005, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->writer, 1, -1, NULL, 0);
    sprite_turn_on(obj->writer);
    obj->writer->x = 0x20;
    obj->writer->y = 0xC0;
    obj->writer->depth = 0xEFFF;
    SPRITE_SET_PRIORITIES(obj->writer, 0);
    obj->writer->oam.bits.affineSlot = 0;
    obj->writer->gfx.bits.callAlways = 0;
    obj->writer->gfx.bits.unpackNow = 0;
    obj->writer->flags.bits.hold = 1;

    obj->eraser = sprite_new(5, 0x6005, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->eraser, 7, -1, NULL, 0);
    sprite_turn_on(obj->eraser);
    obj->eraser->x = 0x20;
    obj->eraser->y = 0xC0;
    obj->eraser->depth = 0xEFFF;
    SPRITE_SET_PRIORITIES(obj->eraser, 0);
    obj->eraser->oam.bits.affineSlot = 0;
    obj->eraser->gfx.bits.callAlways = 0;
    obj->eraser->gfx.bits.unpackNow = 0;
    obj->eraser->flags.bits.hold = 1;

    obj->writerDone = sprite_new(5, 0x6005, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->writerDone, 8, -1, NULL, 0);
    sprite_turn_on(obj->writerDone);
    obj->writerDone->x = 0x20;
    obj->writerDone->y = 0xC0;
    obj->writerDone->depth = 0xEFFF;
    SPRITE_SET_PRIORITIES(obj->writerDone, 0);
    obj->writerDone->oam.bits.affineSlot = 0;
    obj->writerDone->gfx.bits.callAlways = 0;
    obj->writerDone->gfx.bits.unpackNow = 0;
    obj->writerDone->flags.bits.hold = 1;

    for (i = 0; i < 4; i++)
    {
        obj->cover[i] = sprite_new(5, 0x6005, 0, -1, -1, -1, -1);
        sprite_set_anim(obj->cover[i], i + 2, -1, NULL, 0);
        sprite_turn_on(obj->cover[i]);
        obj->cover[i]->x = tmplA.w[i];
        obj->cover[i]->y = tmplB.w[i];
        obj->cover[i]->depth = 0xEFFF;
        if (i == 0)
        {
            SPRITE_SET_PRIORITIES(obj->cover[i], 0);
        }
        else
        {
            SPRITE_SET_PRIORITIES(obj->cover[i], 1);
        }
        obj->cover[i]->oam.bits.affineSlot = 0;
        obj->cover[i]->gfx.bits.callAlways = 0;
        obj->cover[i]->gfx.bits.unpackNow = 0;
        obj->cover[i]->flags.bits.hold = 1;
        obj->cover[i]->flags.bits.mode = ANIM_HOLD_LAST;
    }

    if (!(obj->slotFlags & SLOT_EMPTY))
    {
        s32 k;

        for (k = 0; k < 2; k++)
        {
            if (obj->slot.sprites[k].spriteId != 0 && (obj->slot.bros == 2 || obj->slot.bros == k))
            {
                obj_palettes_load(0, sprite_entry(0, obj->slot.sprites[k].spriteId)->paletteId, 0, 0, 0,
                                  &obj->slotMask, -1);
                obj->oldHeroes[k] = sprite_new(0, obj->slot.sprites[k].spriteId, 1, -1, -1, -1, -1);
                sprite_set_anim(obj->oldHeroes[k], obj->slot.sprites[k].record, -1, NULL, 0);
                sprite_set_anim(obj->oldHeroes[k], obj->slot.sprites[k].record, obj->slot.sprites[k].frame,
                                NULL, 0);
                sprite_turn_on(obj->oldHeroes[k]);
                obj->oldHeroes[k]->x = 0xBC - k * 0x28;
                obj->oldHeroes[k]->y = 0x68;
                obj->oldHeroes[k]->depth = 0xEFFF;
                SPRITE_SET_PRIORITIES(obj->oldHeroes[k], 3);
                obj->oldHeroes[k]->oam.bits.affineSlot = 0;
                obj->oldHeroes[k]->gfx.bits.callAlways = 0;
                obj->oldHeroes[k]->gfx.bits.unpackNow = 0;
                obj->oldHeroes[k]->flags.bits.hold = 1;
                obj->oldHeroes[k]->flags.bits.mode = ANIM_HOLD_LAST;
            }
            else
            {
                obj_palettes_load(5, 0x6002, 0, 0, 0, &obj->slotMask, -1);
                obj->oldHeroes[k] = sprite_new(5, 0x6006, 0, -1, -1, -1, -1);
                sprite_set_anim(obj->oldHeroes[k], k, -1, NULL, 0);
                sprite_turn_on(obj->oldHeroes[k]);
                obj->oldHeroes[k]->x = 0xBC - k * 0x28;
                obj->oldHeroes[k]->y = 0x68;
                obj->oldHeroes[k]->depth = 0xEFFF;
                SPRITE_SET_PRIORITIES(obj->oldHeroes[k], 3);
                obj->oldHeroes[k]->oam.bits.affineSlot = 0;
                obj->oldHeroes[k]->gfx.bits.callAlways = 0;
                obj->oldHeroes[k]->gfx.bits.unpackNow = 0;
            }
        }
    }

    {
        s32 k;

        for (k = 0; k < 2; k++)
        {
            if (gPartySpriteRecs[k].spriteId == 0 ||
                (!room->together && !room->switching && room->leader != k))
            {
                obj_palettes_load(5, 0x6002, 0, 0, 0, &obj->slotMask, -1);
                obj->newHeroes[k] = sprite_new(5, 0x6006, 0, -1, -1, -1, -1);
                sprite_set_anim(obj->newHeroes[k], k, -1, NULL, 0);
                sprite_turn_on(obj->newHeroes[k]);
                obj->newHeroes[k]->x = 0xBC - k * 0x28;
                obj->newHeroes[k]->y = 0xB4;
                obj->newHeroes[k]->depth = 0xEFFF;
                SPRITE_SET_PRIORITIES(obj->newHeroes[k], 3);
                obj->newHeroes[k]->oam.bits.affineSlot = 0;
                obj->newHeroes[k]->gfx.bits.callAlways = 0;
                obj->newHeroes[k]->gfx.bits.unpackNow = 0;
            }
            else
            {
                obj_palettes_load(0, sprite_entry(0, gPartySpriteRecs[k].spriteId)->paletteId, 0, 0, 0,
                                  &obj->slotMask, -1);
                obj->newHeroes[k] = sprite_new(0, gPartySpriteRecs[k].spriteId, 1, -1, -1, -1, -1);
                sprite_set_anim(obj->newHeroes[k], gPartySpriteRecs[k].record, -1, NULL, 0);
                sprite_set_anim(obj->newHeroes[k], gPartySpriteRecs[k].record, gPartySpriteRecs[k].frame,
                                NULL, 0);
                sprite_turn_on(obj->newHeroes[k]);
                obj->newHeroes[k]->x = 0xBC - k * 0x28;
                obj->newHeroes[k]->y = 0xB4;
                obj->newHeroes[k]->depth = 0xEFFF;
                SPRITE_SET_PRIORITIES(obj->newHeroes[k], 3);
                obj->newHeroes[k]->oam.bits.affineSlot = 0;
                obj->newHeroes[k]->gfx.bits.callAlways = 0;
                obj->newHeroes[k]->gfx.bits.unpackNow = 0;
                obj->newHeroes[k]->flags.bits.hold = 1;
                obj->newHeroes[k]->flags.bits.mode = ANIM_HOLD_LAST;
            }
        }
    }
    sprites_step_anims();
    sprites_draw();
    SORT_OAM_NODES();
}

/* Draws the member panel: when view->showNew is set, the selected save slot's play time as hours
 * (capped at 99, then 59 minutes) and minutes, its status, and its name line; otherwise the values
 * stored in the view. Returns the OAM pointer after the sprites it wrote. */
u16 *save_menu_draw_info(struct SaveMenu *view, u16 *oam)
{
    u8 hoursCl;
    u8 minutes;

    if (view->showNew != 0)
    {
        u32 t;

        t = UDIV(view->saveFile->slots[gSaveSlotCtl.bits.slot].data.playTime, 216000);
        if (t > 0x63)
        {
            minutes = 0x3B;
            hoursCl = 0x63;
        }
        else
        {
            hoursCl = t;
            t = UDIV(view->saveFile->slots[gSaveSlotCtl.bits.slot].data.playTime, 0xE10);
            minutes = UMOD(t, 0x3C);
        }
        oam = text_sprites_b(oam, hoursCl, minutes,
                             view->saveFile->slots[gSaveSlotCtl.bits.slot].data.party.coins);
        oam = draw_member_status(oam, view->saveFile->slots[gSaveSlotCtl.bits.slot].data.party.sprites[0].hud,
                                 view->saveFile->slots[gSaveSlotCtl.bits.slot].data.party.sprites[1].hud);
    }
    else
    {
        oam = text_sprites_b(oam, view->slot.hours, view->slot.minutes, view->slot.coins);
        oam = draw_member_status(oam, view->slot.sprites[0].hud, view->slot.sprites[1].hud);
    }
    return oam;
}

void save_menu_draw_text(struct SaveMenu *view)
{
    u32 mode = view->redraw;
    u32 j;
    u32 k;

    if (mode == SAVE_MENU_REDRAW_TEXT)
    {
        u8 *area = NULL;
        u8 **tbl = gSaveMenuTexts[gSys.lang];

        if (view->redrawPart != REDRAW_NAME)
        {
            if (view->textPos == 0)
                MEM_FILL(0, view->boxTiles, 0xF20);
            if (view->nextBlock == 0xFFFF)
            {
                text_printer_setup(&view->printers[0], view->boxTiles, 0xB, 0, 0, 0, 0, 2, 9, 4);
                text_set_string(&view->printers[0], 0, 0xB, tbl[SAVE_MENU_TEXT_FAILED]);
                PRINT_TRACK(&view->printers[0], tbl[SAVE_MENU_TEXT_FAILED])
            }
            else if (view->choice & 0x80)
            {
                if (view->saving == 2 && view->timer == 0)
                {
                    text_printer_setup(&view->printers[0], view->boxTiles, 0xB, 0, 0, 0, 0, 2, 5, 4);
                    text_set_string(&view->printers[0], 0, 0xB, tbl[SAVE_MENU_TEXT_SAVED]);
                    PRINT_TRACK(&view->printers[0], tbl[SAVE_MENU_TEXT_SAVED])
                }
                else
                {
                    s32 count = 0;
                    u32 i;

                    if (view->textPos == 0)
                    {
                        text_printer_setup(&view->printers[0], view->boxTiles, 0xB, 0, 0, 0, 0, 2, 5, 4);
                        text_set_string(&view->printers[0], 0, 0xB, tbl[SAVE_MENU_TEXT_SAVING]);
                    }
                    i = view->textPos;
                    for (;;)
                    {
                        if (!TRACK_MORE(tbl[SAVE_MENU_TEXT_SAVING], i))
                        {
                            view->textPos = 0;
                            break;
                        }
                        if (TRACK_LINE_END(tbl[SAVE_MENU_TEXT_SAVING], i) && ++count == 3)
                            break;
                        text_print_char(&view->printers[0]);
                        i++;
                        view->textPos++;
                    }
                }
            }
            else if (view->row & SAVE_MENU_CONFIRM)
            {
                text_printer_setup(&view->printers[0], view->boxTiles, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string(
                    &view->printers[0], 0, 0xB,
                    *(u8 **)((u32)tbl + (((view->row & SAVE_MENU_ROW) + SAVE_MENU_TEXT_QUESTIONS) << 2)));
                PRINT_TRACK(
                    &view->printers[0],
                    *(u8 **)((u32)tbl + (((view->row & SAVE_MENU_ROW) + SAVE_MENU_TEXT_QUESTIONS) << 2)))
                draw_text(view->boxTiles, 0xB, 0, 0x32, tbl[SAVE_MENU_TEXT_YES], 5);
                draw_text(view->boxTiles, 0xB, 0, 0x3F, tbl[SAVE_MENU_TEXT_NO], 5);
            }
            else
            {
                s32 lines = 0;

                text_printer_setup(&view->printers[0], view->boxTiles, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string(&view->printers[0], 0, 0xB, tbl[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE]);
                {
                    u32 i;

                    for (i = 0;; i++)
                    {
                        u8 *p;
                        if (!TRACK_MORE(tbl[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE], i))
                            break;
                        if (TRACK_LINE_END(tbl[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE], i))
                            lines++;
                        text_print_char(&view->printers[0]);
                    }
                }
                text_printer_setup(&view->printers[1], view->boxTiles, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string(&view->printers[1], 0, lines * 13 + 0x18,
                                tbl[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE]);
                for (j = 0;; j++)
                {
                    u8 *p;
                    if (!TRACK_MORE(tbl[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE], j))
                        break;
                    if (TRACK_LINE_END(tbl[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE], j))
                        lines++;
                    text_print_char(&view->printers[1]);
                }
                text_printer_setup(&view->printers[2], view->boxTiles, 0xB, 0, 0, 0, 0, 2, 5, 4);
                text_set_string(&view->printers[2], 0, lines * 13 + 0x25,
                                tbl[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_BACK]);
                for (k = 0;; k++)
                {
                    u8 *p;
                    if (!TRACK_MORE(tbl[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_BACK], k))
                        break;
                    if (TRACK_LINE_END(tbl[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_BACK], k))
                        lines++;
                    text_print_char(&view->printers[2]);
                }
            }
            if (view->textPos == 0)
                MEM_COPY(view->boxTiles, view->boxTiles - TEXT_VRAM_BASE(view), 0xF20);
        }

        if (view->redrawPart != REDRAW_BOX)
        {
            if (view->win0H != 0)
            {
                REG_BUF_WIN0H = view->win0H;
                view->win0H = 0;
                view->nameReady = 1;
            }
            MEM_FILL(0, view->areaTiles, 0x8A0);
            if (view->nextBlock == 0xFFFF || view->slot.area == 0xFFFF)
                area = tbl[SAVE_MENU_TEXT_NO_SAVE];
            else if (view->nameStep == 1 || view->nameWritten != 0)
            {
                area = room_area_name(save_area_entry(view->saveFile));
                view->nameReady = 1;
            }
            else if (!(view->slotFlags & SLOT_EMPTY))
                area = room_area_name(view->slot.area);
            if (area != NULL)
            {
                text_printer_setup(&view->areaPrinter, view->areaTiles, 0x17, 0, 0, 0, 0, 2, 0xB, 4);
                text_set_string(&view->areaPrinter, 0, 8, area);
                TEXT_PRINT_LINE(view->areaPrinter);
            }
            MEM_COPY(view->areaTiles, view->areaTiles - TEXT_VRAM_BASE(view), 0x8A0);
            view->redrawPart = REDRAW_BOX_AND_NAME;
        }
    }
    else if (mode == SAVE_MENU_FREE_TEXT)
    {
        MEM_FILL(0, view->boxTiles, 0xF20);
        free_list_move(view->tileHeap, (u32)(view->boxTiles - TEXT_VRAM_BASE(view)));
        MEM_FILL(0, view->areaTiles, 0x8A0);
        free_list_move(view->tileHeap, (u32)(view->areaTiles - TEXT_VRAM_BASE(view)));
        MEM_FILL(0, view->map, 0x800);
    }
    else if (mode == SAVE_MENU_ALLOC_TEXT)
    {
        view->boxTiles = (u8 *)free_list_alloc(view->tileHeap, 0xF20) + TEXT_VRAM_BASE(view);
        MEM_FILL(0, view->boxTiles, 0xF20);
        fill_tile_rect(view->map, 0x20, 0x20, 0xB, 0xB,
                       vram_tile_index((u32)(view->boxTiles - TEXT_VRAM_BASE(view))) | 0xE000, 1);
        view->areaTiles = (u8 *)free_list_alloc(view->tileHeap, 0x8A0) + TEXT_VRAM_BASE(view);
        MEM_FILL(0, view->areaTiles, 0x8A0);
        fill_tile_rect(view->map, 0x20, 0x78, 0x17, 3,
                       vram_tile_index((u32)(view->areaTiles - TEXT_VRAM_BASE(view))) | 0xE000, 1);
    }

    if (view->textPos == 0)
    {
        if (view->redrawPart == 0)
            view->redraw = 0;
        else
            view->redrawPart = REDRAW_NAME;
    }
    MEM_COPY(view->map, (void *)0x0600D000, 0x800);
}

void save_menu_step_name(struct SaveMenu *view)
{
    s32 pos;
    switch (view->nameStep)
    {
    case 1:
        if (view->writer->y > 0x88)
        {
            view->writer->y -= 4;
            if (view->writer->y > 0x88)
            {
                break;
            }
        }
        if (view->slotFlags != 0)
        {
            view->nameStep = 2;
            view->writer->y = 0x88;
            view->writer->flags.bits.hold = 0;
        }
        else
        {
            view->nameWritten = 1;
            view->nameStep = 3;
            view->writer->y = 0xC0;
            view->writer->flags.bits.hold = 1;
            view->writerDone->x = view->writer->x;
            view->writerDone->y = 0x88;
            view->writerDone->flags.bits.hold = 0;
        }
        break;

    case 2:
        if (view->writer->x < (view->newNameWidth + 0x28))
        {
            view->writer->x += 1;
            if (view->writer->x < (view->newNameWidth + 0x20))
            {
                REG_BUF_WIN0H = (view->writer->x << 8) | (view->newNameWidth + 0x20);
            }
            else
            {
                REG_BUF_WIN0H = ((view->newNameWidth + 0x20) << 8) | (view->newNameWidth + 0x20);
            }
            break;
        }
        view->nameWritten = 1;
        view->writer->x = view->newNameWidth + 0x28;
        if (view->timer != 0)
        {
            view->nameStep = 3;
            view->writer->y = 0xC0;
            view->writer->flags.bits.hold = 1;
            view->writerDone->x = view->writer->x;
            view->writerDone->y = 0x88;
            view->writerDone->flags.bits.hold = 0;
        }
        else
        {
            view->writer->y = 0xC0;
            view->writer->flags.bits.hold = 1;
            view->writerDone->x = view->writer->x;
            view->writerDone->y = 0x88;
            view->writerDone->flags.bits.hold = 1;
            view->nameStep = 4;
        }
        break;

    case 3:
        if (view->timer == 0)
        {
            view->nameStep = 4;
            view->writerDone->flags.bits.hold = 1;
        }
        break;

    case 4:
        if (view->writerDone->y < 0xC0)
        {
            view->writerDone->y += 4;
        }
        else
        {
            view->nameStep = 4;
            view->writerDone->y = 0xC0;
        }
        break;

    case 5:
        if (view->eraser->y > 0x88)
        {
            view->eraser->y -= 4;
            if (view->eraser->y > 0x88)
            {
                break;
            }
        }
        view->nameStep = 6;
        view->eraser->y = 0x88;
        view->eraser->flags.bits.hold = 0;
        break;

    case 6:
        pos = view->eraser->animTime;
        if (pos < 0)
            pos = 0;
        if (view->slotFlags & SLOT_SAME_NAME)
        {
            if ((view->newNameStart + 0x20) < view->eraser->x)
            {
                view->eraser->x--;
                REG_BUF_WIN0H = (view->eraser->x << 8) | (view->oldNameWidth + 0x20);
            }
            else if (view->eraser->x <= (view->newNameStart + 0x20))
            {
                view->nameStep = 7;
                view->eraser->x = view->newNameStart + 0x20;
                view->eraser->flags.bits.hold = 1;
            }
        }
        else if (view->slotFlags & SLOT_OTHER_NAME)
        {
            if (view->eraser->x > 0x20)
            {
                view->eraser->x--;
                REG_BUF_WIN0H = (view->eraser->x << 8) | (view->oldNameWidth + 0x20);
            }
            else
            {
                view->nameStep = 7;
                view->eraser->x = 0x20;
                view->eraser->flags.bits.hold = 1;
            }
        }
        break;

    case 7:
        if (view->eraser->y < 0xC0)
        {
            view->eraser->y += 4;
            if (view->eraser->y < 0xC0)
            {
                break;
            }
        }
        view->writer->x = view->eraser->x;
        view->eraser->y = 0xC0;
        if (view->slotFlags & SLOT_SAME_NAME)
        {
            if (view->oldNameWidth < view->newNameWidth)
            {
                REG_WIN0H = ((view->newNameStart + 0x20) << 8) | (view->newNameWidth + 0x20);
                REG_BUF_WIN0H = ((view->newNameStart + 0x20) << 8) | (view->newNameWidth + 0x20);
            }
            else
            {
                REG_WIN0H = ((view->newNameStart + 0x20) << 8) | (view->oldNameWidth + 0x20);
                REG_BUF_WIN0H = ((view->newNameStart + 0x20) << 8) | (view->oldNameWidth + 0x20);
            }
        }
        else if (view->slotFlags & SLOT_OTHER_NAME)
        {
            if (view->oldNameWidth < view->newNameWidth)
            {
                REG_WIN0H = (0x20 << 8) | (view->newNameWidth + 0x20);
                REG_BUF_WIN0H = (0x20 << 8) | (view->newNameWidth + 0x20);
            }
            else
            {
                REG_WIN0H = (0x20 << 8) | (view->oldNameWidth + 0x20);
                REG_BUF_WIN0H = (0x20 << 8) | (view->oldNameWidth + 0x20);
            }
        }

    case 8:
        view->nameStep = 1;
        view->redraw = SAVE_MENU_REDRAW_TEXT;
        view->redrawPart = REDRAW_BOX;
        view->textPos = 0;
        break;
    }
}

/* Draws the save menu, once a frame after its setup: the texts when something about them changed and,
 * unless the OAM is held, the bros' levels, the sprites and the slot's times and HP. */
void save_menu_draw(struct Task *task)
{
    struct SaveMenu *view = (struct SaveMenu *)task->parent;
    u16 *oam = gSys.oamCur;

    if (view->task.state > 4)
    {
        if (view->redraw != 0)
            save_menu_draw_text(view);
        if (!gSys.oamHold)
        {
            if (!(view->slotFlags & SLOT_EMPTY))
            {
                u8 first;
                u8 second;
                u16 *next;

                if (view->showNew != 0)
                {
                    first = gParty->bros[0].level;
                    second = gParty->bros[1].level;
                    next = draw_level_boxes(oam, first, second, NEW_SAVE_IN_113 & view->marioAlone);
                }
                else
                {
                    first = view->slot.level[0];
                    second = view->slot.level[1];
                    next = draw_level_boxes(oam, first, second, OLD_SAVE_IN_113 & view->marioAlone);
                }
                oam = next;
            }
            sprites_step_anims();
            sprites_draw();
            WRITE_OAM_NODES(oam);
            oam = save_menu_draw_info(view, oam);
            gSys.oamCur = oam;
        }
    }
}

/* Returns 1 while the save menu's palette fade on its fader is still running. Once the fade has
 * finished, clears fading and returns 0. */
u8 save_menu_fading(struct SaveMenu *obj)
{
    u8 running = display_fade_running(obj->fader);

    if (running == 0)
    {
        obj->fading = 0;
        return 0;
    }
    return 1;
}

/* Starts the save menu's palette fade out to `colour` on its fader, over 8 frames
   (display_start_fade, mode 4 = PALETTE_FADE_OUT), and sets fading. */
void save_menu_fade_out(struct SaveMenu *obj, u16 colour)
{
    display_start_fade(obj->fader, PALETTE_FADE_OUT, colour, 8, 0xFFFF, 0xFFFF, NULL, NULL);
    obj->fading = 1;
}

/* Resets the save menu's shared word in gSys to -1, starts its palette fade 0 on the fader,
 * restores DISPCNT from the saved copy and sets fading. */
void save_menu_fade_in(struct SaveMenu *obj)
{
    gSys.palMask = -1;
    display_start_fade(obj->fader, 0, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
    REG_BUF_DISPCNT = obj->dispcnt;
    obj->fading = 1;
}

/* Draws the levels of the bros: those of the party when the new save is shown, or the old save's.
 * Returns the OAM pointer after the sprites it wrote. */
u16 *save_menu_draw_levels(struct SaveMenu *view, u16 *oam)
{
    u8 first;
    u8 second;

    if (view->showNew != 0)
    {
        first = gParty->bros[0].level;
        second = gParty->bros[1].level;
        oam = draw_level_boxes(oam, first, second, NEW_SAVE_IN_113 & view->marioAlone);
    }
    else
    {
        first = view->slot.level[0];
        second = view->slot.level[1];
        oam = draw_level_boxes(oam, first, second, OLD_SAVE_IN_113 & view->marioAlone);
    }
    return oam;
}

/* Inserts a menu object into the task list with priority kind, then sets its child class (cb18) to
 * gSaveMenuDrawTaskClass. */
void *save_menu_draw_task_create(struct Task *obj, u8 kind, const u8 *tag)
{
    task_insert(obj, kind, tag);
    obj->vtable = gSaveMenuDrawTaskClass;
    return obj;
}
