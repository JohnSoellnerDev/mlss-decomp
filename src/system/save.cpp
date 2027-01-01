/* The saved data in the EEPROM: slots, options and records with their checksums, the party of a new game, and
 * the names of the areas. */

#include "global.h"
#include "agb/eeprom.h"
#include "agb/libagbsyscall.h"
#include "menu/file_select.h"
#include "sound/mixer.h"
#include "struct/area_entry.h"
#include "struct/eeprom_type.h"
#include "struct/party.h"
#include "struct/save_file.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/save_slots.h"
#include "system/session.h"
#include "system/sound.h"

SaveFile *gSaveFile;
static u32 sUnused; /* nothing uses it */

/* The checksum of the options and of the record is their last byte. */
#define CHECKED_BYTES 7

#define SAVE_HEADER_DAMAGED 1 /* SaveFile.damaged */

/* A block of the EEPROM is tried so many times. */
#define SAVE_TRIES 5

struct EepromBlock
{
    u16 data[EEPROM_BLOCK_SIZE / 2];
};

const u8 *gSaveMagic = (const u8 *)"MALRPG";

#define NO_STOP 0xFF

static u8 gEepromClearPlayers;  /* song slots playing (bit 0, bit 1) when an EEPROM erase started */
static u8 gEepromClearSongs[2]; /* both slots' song ids, saved when an EEPROM erase started */

/* Save checksum: the sum of the len bytes at data. The save files keep only its low byte. */
u32 byte_sum(const void *data, u16 len)
{
    s32 sum = 0;

    for (s32 i = 0; i < len; i++)
        sum += ((const u8 *)data)[i];
    return sum;
}

/* ==========================================================================
 * Checking the save file at start
 * ========================================================================== */

static void save_write_magic(SaveFile *save)
{
    save->magic[0] = 'M';
    save->magic[1] = 'A';
    save->magic[2] = 'L';
    save->magic[3] = 'R';
    save->magic[4] = 'P';
    save->magic[5] = 'G';
}

/* Loads the save image from the EEPROM when the game starts, and makes a new one where it is damaged.
 * Returns false when the EEPROM cannot be used. */
bool save_init(void)
{
    vu16 savedIe;
    u8 spare[4];
    ScoreRecord *record;
    s32 i;
    s32 tries;

    /* the game needs a 64-kilobit EEPROM: otherwise there is no save */
    if (eeprom_select_type_kbits(64) != 0)
        return false;

    /* the save is already loaded: nothing more to do */
    if (gSaveFile != NULL)
        return false;

    /* the save image lives in the big RAM pool */
    gSaveFile = (SaveFile *)new (HEAP_EWRAM, "EEPR", true) u8[sizeof(SaveFile)];

    /* interrupts are off while the EEPROM is read */
    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    EepromBlock *block = (EepromBlock *)gSaveFile;

    /* every block is read, up to SAVE_TRIES tries each */
    for (i = 0; i < gEepromType->blocks; i++)
    {
        for (tries = 0; tries < SAVE_TRIES; tries++)
        {
            if (eeprom_read_block(i, block->data) == 0)
                break;
        }

        if (tries == SAVE_TRIES)
            break;

        block++;
    }

    SaveFile *save = gSaveFile;

    /* the header's magic bytes must match, or the header counts as damaged */
    for (i = 0; i < 6; i++)
    {
        if (save->magic[i] != gSaveMagic[i])
        {
            save->damaged |= SAVE_HEADER_DAMAGED;
            save->magic[i] = gSaveMagic[i];
        }
    }

    /* each of the three slots is checked: tag, index and checksum */
    for (i = 0; i < 3; i++)
    {
        if (save->slotsUsed & (1 << i))
        {
            if (save->slots[i].index == i && save->slots[i].tag[0] == 'A' && save->slots[i].tag[1] == 'D' &&
                save->slots[i].sum == (u8)byte_sum(&save->slots[i].data, sizeof(SaveData)))
            {
                continue;
            }

            /* a slot that does not check out is marked damaged */
            save->damaged |= 1 << (i + 1);
        }
        else
        {
            /* an unused slot is cleared */
            CpuFill32(0, &save->slots[i], sizeof(SaveSlot));
        }
    }

    REG_IE = savedIe;

    /* a damaged header: the save starts as a blank one */
    if (save->damaged & SAVE_HEADER_DAMAGED)
    {
        CpuFastFill(0, save, sizeof(SaveFile));
        save_write_magic(save);
        save->slotsUsed = 0;
        save->damaged = 0;

        /* a working EEPROM gets the new header and options */
        if (tries != SAVE_TRIES)
        {
            save_slot_write_blocks(0, 8);
            save_options_write();
        }

        /* the score record starts at its default */
        record = save_record_get();
        record->score = DEFAULT_RECORD_SCORE;
        record->phase.word = DEFAULT_RECORD_PHASE;
        if (tries == SAVE_TRIES) /* BUG: != was meant */
            save_record_write(record, 1);

        /* the options go back to their defaults: no language yet */
        gSys.lang = LANG_NONE;
        gSys.easySleep = 0;
        gSys.rumble = 0;
    }
    else
    {
        /* the damaged slots are cleared */
        if (save->damaged != 0)
        {
            for (i = 0; i < 3; i++)
            {
                if (save->damaged & (1 << (i + 1)))
                {
                    save->slotsUsed &= ~(1 << i);
                    CpuFill32(0, &save->slots[i], sizeof(SaveSlot));
                }
            }
        }

        /* the record's checksum must match, or it starts at the defaults */
        record = save_record_get();
        if (record->phase.bytes.sum != (u8)byte_sum(record, CHECKED_BYTES))
        {
            record->score = DEFAULT_RECORD_SCORE;
            record->phase.word = DEFAULT_RECORD_PHASE;
        }

        /* the options are used if their checksum matches */
        if (save->opts.sum == (u8)byte_sum(&save->opts, CHECKED_BYTES))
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
    if (tries == SAVE_TRIES)
        return false;

    return true;
}

/* ==========================================================================
 * Music players stopped and resumed for saving
 * ========================================================================== */

/* Fades both music players out within `frames` frames and keeps their songs in savedSongs. Returns the mask
 * of those that were playing. */
u32 music_fade_out_players(u8 *savedSongs, u32 frames)
{
    u32 active = 0;

    if (music_is_playing(0) == 1)
        active = 1;

    savedSongs[0] = gSys.musicSong[0];
    music_set_volume(0, 0, frames);
    if (music_is_playing(1) == 1)
        active |= 2;

    savedSongs[1] = gSys.musicSong[1];
    music_set_volume(1, 0, frames);
    return active;
}

/* Stops both music players and the sound DMAs, and keeps their songs in `songs`. Returns the mask of those
 * that were playing. */
u8 music_stop_players(u8 *songs)
{
    u8 players = 0;

    if (music_is_playing(0) == 1)
        players = 1;

    songs[0] = gSys.musicSong[0];
    music_stop(0);
    if (music_is_playing(1) == 1)
        players |= 2;

    songs[1] = gSys.musicSong[1];
    music_stop(1);
    sound_dma_reset();
    return players;
}

/* Lets the music players in the mask go on and get as loud as `volume` within 30 frames. songs is not
 * used. */
void music_resume_players(u8 slotMask, u8 *songs, u8 volume)
{
    if (slotMask != 0)
    {
        if (slotMask & 1)
            music_resume(0, volume, 30);
        if (slotMask & 2)
            music_resume(1, volume, 30);
    }
}

/* ==========================================================================
 * Writing a save slot to EEPROM
 * ========================================================================== */

/* Writes the selected save slot to EEPROM, verifying each block. With mode 0 the party and the play time
 * are copied into the slot first. Returns false if it fails. */
bool save_slot_write_at_once(u32 mode, u8 songMask, u8 *songs)
{
    SaveFile *save;
    s32 i;
    s32 writeCount;
    s32 verifyCount;
    EepromBlock *block;
    u16 error;

    save = gSaveFile;
    vu16 savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;

    /* the music stops while the EEPROM is written */
    songMask = music_stop_players(songs);

    /* the header is written first */
    save_write_magic(save);
    save->damaged = 0;

    if (mode != 1)
    {
        /* mode 0: the slot gets the party and the play time */
        if (mode == 0)
        {
            save_slot_store();
            save->slots[gSaveSlotCtl.bits.slot].data.playTime = gSys.playTime;
            MEM_COPY(gParty, &save->slots[gSaveSlotCtl.bits.slot].data.party, sizeof(Party));
        }

        /* the slot is marked used, with its index, checksum and tag */
        save->slotsUsed |= 1 << gSaveSlotCtl.bits.slot;
        save->slots[gSaveSlotCtl.bits.slot].index = gSaveSlotCtl.bits.slot;
        save->slots[gSaveSlotCtl.bits.slot].sum =
            byte_sum(&save->slots[gSaveSlotCtl.bits.slot].data, sizeof(SaveData));
        save->slots[gSaveSlotCtl.bits.slot].tag[0] = 'A';
        save->slots[gSaveSlotCtl.bits.slot].tag[1] = 'D';

        /* the four tail bytes of the slot are cleared */
        for (i = 0; i < 4; i++)
            save->slots[gSaveSlotCtl.bits.slot].tail[i] = 0;
    }

    u32 firstBlock = 0;
    s32 attempt = 0;
    writeCount = verifyCount = 1;

    /* the header is written and checked, up to SAVE_TRIES times */
    while (attempt < SAVE_TRIES)
    {
        error = 0;
        for (block = (EepromBlock *)gSaveFile, i = 0;
             i < writeCount && (error = eeprom_write_block_wait(firstBlock + i, block->data)) == 0; i++)
        {
            block++;
        }

        if (error == 0)
        {
            s32 count;

            for (block = (EepromBlock *)gSaveFile, i = 0, count = verifyCount;
                 i < count && (error = eeprom_verify(firstBlock + i, block->data)) == 0; i++)
            {
                block++;
            }

            if (error == 0)
                break;
        }

        attempt++;
    }

    /* the header did not work: the music goes on and the call fails */
    if (attempt == SAVE_TRIES)
    {
        music_resume_players(songMask, songs, FULL_VOLUME);
        REG_IE = savedIe;
        return false;
    }

    /* the slot's blocks start after the two header blocks */
    firstBlock = gSaveSlotCtl.bits.slot * SAVE_SLOT_BLOCKS + 2;
    s32 blocks = SAVE_SLOT_BLOCKS;

    /* the slot's data: written and checked, up to SAVE_TRIES times */
    for (attempt = 0; attempt < SAVE_TRIES; attempt++)
    {
        error = 0;
        block = (EepromBlock *)&gSaveFile->slots[gSaveSlotCtl.bits.slot];
        verifyCount = SAVE_SLOT_BLOCKS;

        for (i = 0; i < blocks && (error = eeprom_write_block_wait(firstBlock + i, block->data)) == 0; i++)
        {
            block++;
        }

        if (error == 0)
        {
            s32 count;

            for (block = (EepromBlock *)&gSaveFile->slots[gSaveSlotCtl.bits.slot], i = 0, count = verifyCount;
                 i < count && (error = eeprom_verify(firstBlock + i, block->data)) == 0; i++)
            {
                block++;
            }

            if (error == 0)
                break;
        }
    }

    /* the interrupts come back on */
    REG_IE = savedIe;
    if (attempt == SAVE_TRIES)
        return false;

    return true;
}

/*
 * Fills the EEPROM save image's header and the selected save slot before it is
 * written out. mode 0 stores the current game (play time and party) into the
 * slot, 1 erases the slot; any other mode only refreshes its checksum and tags.
 */
void save_slot_update(u32 mode)
{
    SaveFile *save = gSaveFile;

    save_write_magic(save);
    save->damaged = 0;

    if (mode != SAVE_SLOT_ERASE)
    {
        /* the current game is stored first: its play time and party */
        if (mode == SAVE_SLOT_STORE)
        {
            save_slot_store();
            save->slots[gSaveSlotCtl.bits.slot].data.playTime = gSys.playTime;
            CpuCopy16(gParty, &save->slots[gSaveSlotCtl.bits.slot].data.party, sizeof(Party));
        }

        /* the slot is marked as used, with its number and a checksum */
        save->slotsUsed |= 1 << gSaveSlotCtl.bits.slot;
        save->slots[gSaveSlotCtl.bits.slot].index = gSaveSlotCtl.bits.slot;
        save->slots[gSaveSlotCtl.bits.slot].sum =
            byte_sum(&save->slots[gSaveSlotCtl.bits.slot].data, sizeof(SaveData));
        save->slots[gSaveSlotCtl.bits.slot].tag[0] = 'A';
        save->slots[gSaveSlotCtl.bits.slot].tag[1] = 'D';

        /* the tail of the slot is cleared */
        for (s32 i = 0; i < 4; i++)
            save->slots[gSaveSlotCtl.bits.slot].tail[i] = 0;
    }
    else
    {
        CpuFill32(0, &save->slots[gSaveSlotCtl.bits.slot], sizeof(SaveSlot));
        save->slotsUsed &= ~(1 << gSaveSlotCtl.bits.slot);
    }
}

/* ==========================================================================
 * Writing save blocks to EEPROM, with checks
 * ========================================================================== */

/* Writes sizeBytes of the save buffer (gSaveFile, 8-byte blocks) to EEPROM from block firstBlock,
 * then reads each written block back and checks it. Block 0 is the 8-byte header. Interrupts, DMA and
 * timers are paused meanwhile, and each block gets up to 5 tries. A write stops at the end of the
 * current save slot. Returns the next block to write, or SAVE_BLOCK_FAILED if a block never verified. */
u16 save_slot_write_blocks(u16 firstBlock, u16 sizeBytes)
{
    u8 stop = NO_STOP;
    s32 tries;
    u16 err;

    /* the header is always one block of 8 bytes */
    if (firstBlock == 0)
        sizeBytes = 8;

    vu16 savedIe = REG_IE;
    vu16 savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_DISPSTAT = 0;

    /* The EEPROM is accessed with every interrupt source off: its timing allows no interruption. */
    REG_DMA0CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA1CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA2CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA3CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_TM0CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM1CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM2CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM3CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_KEYCNT &= ~KEY_IRQ_ENABLE;
    REG_JOYCNT &= ~JOY_IRQ_ENABLE;
    REG_IF = savedIe;
    EepromBlock *src = (EepromBlock *)gSaveFile + firstBlock;

    /* each block is written, retried up to SAVE_TRIES times */
    for (s32 blk = 0; blk < sizeBytes >> 3; blk++)
    {
        for (tries = 0; tries < SAVE_TRIES; tries++)
        {
            err = eeprom_write_block_wait(blk + firstBlock, src->data);
            if (err == 0)
                break;
        }

        if (tries == SAVE_TRIES)
            break;

        src++;

        /* writing stops at the end of the current slot */
        if (blk + firstBlock + 1 == (gSaveSlotCtl.bits.slot + 1) * SAVE_SLOT_BLOCKS + 2)
        {
            stop = blk + 1;
            break;
        }
    }

    /* the written blocks are read back and checked */
    if (tries != SAVE_TRIES)
    {
        src = (EepromBlock *)gSaveFile + firstBlock;

        for (s32 vblk = 0; vblk < sizeBytes >> 3; vblk++)
        {
            for (tries = 0; tries < SAVE_TRIES; tries++)
            {
                err = eeprom_verify(vblk + firstBlock, src->data);
                if (err == 0)
                    break;
            }

            if (tries == SAVE_TRIES)
                break;

            src++;
            if (vblk + firstBlock + 1 == (gSaveSlotCtl.bits.slot + 1) * SAVE_SLOT_BLOCKS + 2)
                break;
        }
    }

    /* the interrupts come back on */
    REG_DISPSTAT = savedDispstat;
    REG_IME = 0;
    REG_IE = savedIe;
    REG_IF = savedIe;
    REG_IME = 1;

    /* a block that never worked gives SAVE_BLOCK_FAILED */
    if (tries == SAVE_TRIES)
    {
        firstBlock = SAVE_BLOCK_FAILED;
    }
    else if (firstBlock == 0)
    {
        firstBlock = gSaveSlotCtl.bits.slot * SAVE_SLOT_BLOCKS + 2;
    }
    else if (stop != NO_STOP)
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

/* ==========================================================================
 * Save slot in use, blank save image, record
 * ========================================================================== */

/* Whether the current save slot has a game in it */
bool save_slot_in_use(void)
{
    if (((gSaveFile->slotsUsed >> gSaveSlotCtl.bits.slot) & 1) != 0)
        return true;

    return false;
}

/* Starts a blank save: clears the 8 KiB EEPROM image at gSaveFile and writes its header
 * ("MALRPG", no save slots in use, the default option bits and their checksum at byte 15) and the
 * record in its last 8 bytes that save_mario_bros_record uses (20000 and 3, checksummed in byte
 * 7). Then stops both song slots and the sound FIFO DMAs 1 and 2. */
void save_image_format(void)
{
    SaveFile *save = gSaveFile;

    CpuFastFill(0, save, sizeof(SaveFile));
    save_write_magic(save);
    save->slotsUsed = 0;
    save->damaged = 0;
    save->opts.lang = LANG_NONE;
    save->opts.easySleep = 0;
    save->opts.rumble = 0;
    save->opts.autoSleep = 0;
    save->opts.sum = byte_sum(&save->opts, CHECKED_BYTES);

    ScoreRecord *record = save_record_get();
    record->score = DEFAULT_RECORD_SCORE;
    record->phase.word = DEFAULT_RECORD_PHASE;
    record->phase.bytes.sum = byte_sum(record, CHECKED_BYTES);

    for (s32 player = 0; player < 2; player++)
        music_stop(player);

    DmaStop(1);
    DmaStop(2);
}

/* Returns the save image's 8-byte trailer, the last block of the EEPROM save buffer at gSaveFile
 * (+0x1FF8). */
ScoreRecord *save_record_get(void)
{
    return &gSaveFile->record;
}

/* ==========================================================================
 * Writing the whole save image
 * ========================================================================== */

/* Writes sizeBytes of the save buffer (gSaveFile, 8-byte blocks) to EEPROM from firstBlock. Interrupts, DMA
 * and timers are paused meanwhile, and each block gets up to SAVE_TRIES tries. Returns the next block to
 * write, or SAVE_BLOCK_FAILED. */
u16 save_image_write_blocks(u16 firstBlock, u16 sizeBytes)
{
    s32 tries;
    vu16 savedIe = REG_IE;
    vu16 savedDispstat = REG_DISPSTAT;

    REG_IME = 0;
    REG_IE = 0;
    REG_IF = savedIe;
    REG_DISPSTAT = 0;

    /* The EEPROM is accessed with every interrupt source off: its timing allows no interruption. */
    REG_DMA0CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA1CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA2CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA3CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_TM0CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM1CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM2CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM3CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_KEYCNT &= ~KEY_IRQ_ENABLE;
    REG_JOYCNT &= ~JOY_IRQ_ENABLE;
    u16 err = 0;
    EepromBlock *src = (EepromBlock *)gSaveFile + firstBlock;

    for (s32 blk = 0; blk < sizeBytes >> 3; blk++)
    {
        for (tries = 0; tries < SAVE_TRIES; tries++)
        {
            err = eeprom_write_block_wait(blk + firstBlock, src->data);
            if (err == 0)
                break;
        }

        if (tries == SAVE_TRIES)
            break;

        src++;

        /* the write stops at the last block of the EEPROM */
        if (blk + firstBlock + 1 == EEPROM_BLOCK_COUNT)
            break;
    }

    /* BUG: != was meant, as in save_slot_write_blocks. What was written well is not read back. */
    if (tries == SAVE_TRIES)
    {
        src = (EepromBlock *)gSaveFile + firstBlock;

        for (s32 vblk = 0; vblk < sizeBytes >> 3; vblk++)
        {
            for (tries = 0; tries < SAVE_TRIES; tries++)
            {
                err = eeprom_verify(vblk + firstBlock, src->data);
                if (err == 0)
                    break;
            }

            if (tries == SAVE_TRIES)
                break;

            src++;
            if (vblk + firstBlock + 1 == EEPROM_BLOCK_COUNT)
                break;
        }
    }

    REG_DISPSTAT = savedDispstat;
    REG_IME = 0;
    REG_IE = savedIe;
    REG_IF = savedIe;
    REG_IME = 1;

    /* the write failed: the result is the failed marker */
    if (tries == SAVE_TRIES)
    {
        firstBlock = SAVE_BLOCK_FAILED;
    }
    else
    {
        /* the next free block is returned */
        firstBlock += sizeBytes >> 3;
        if (firstBlock > EEPROM_BLOCK_COUNT)
            firstBlock = EEPROM_BLOCK_COUNT;
    }

    return firstBlock;
}

/* ==========================================================================
 * Saving the options
 * ========================================================================== */

/* Writes the save block to EEPROM with interrupts, DMA and timers switched off, retrying each
   write up to 5 times and verifying it when a write fails. The checksum of bytes 8..14 goes into
   byte 15 first. The registers are restored and sound is reinitialised afterwards.
   Returns true on success, false if the write could not be made good. */
bool save_options_write(void)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u8 songs[2];
    s32 tries;
    SaveFile *save = gSaveFile;

    /* the music stops while the options are written */
    music_stop_players(songs);
    savedIe = REG_IE;
    savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_IF = savedIe;
    REG_DISPSTAT = 0;

    /* The EEPROM is accessed with every interrupt source off: its timing allows no interruption. */
    REG_DMA0CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA1CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA2CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA3CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_TM0CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM1CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM2CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM3CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_KEYCNT &= ~KEY_IRQ_ENABLE;
    REG_JOYCNT &= ~JOY_IRQ_ENABLE;

    /* the checksum of the options is set before the write */
    save->opts.sum = byte_sum(&save->opts, CHECKED_BYTES);
    s32 firstBlock = 1;
    EepromBlock *block = (EepromBlock *)&gSaveFile->opts;

    /* the options are written to block 1 */
    for (u32 i = 0; i < 1; i++)
    {
        for (tries = 0; tries < SAVE_TRIES; tries++)
        {
            if (eeprom_write_block_wait(i + firstBlock, block->data) == 0)
                break;
        }

        if (tries == SAVE_TRIES)
            break;

        block++;
    }

    /* BUG: != was meant, as in save_slot_write_blocks. What was written well is not read back. */
    if (tries == SAVE_TRIES)
    {
        block = (EepromBlock *)&gSaveFile->opts;

        for (u32 i = 0; i < 1; i++)
        {
            for (tries = 0; tries < SAVE_TRIES; tries++)
            {
                if (eeprom_verify(i + firstBlock, block->data) == 0)
                    break;
            }

            if (tries == SAVE_TRIES)
                break;

            block++;
        }
    }

    /* the interrupts come back on */
    REG_DISPSTAT = savedDispstat;
    REG_IME = 0;
    REG_IE = savedIe;
    REG_IF = savedIe;
    REG_IME = 1;

    /* the sound driver is set up again */
    sound_driver_init();

    /* false if the write could not be made good */
    if (tries == SAVE_TRIES)
        return false;

    return true;
}

/* ==========================================================================
 * Saving the score record
 * ========================================================================== */

/* Saves the record with its checksum in the last block of the EEPROM. Interrupts, DMA, timers and keypad are
 * stopped meanwhile and, unless keepSound is set, the music. Returns whether it worked. */
bool save_record_write(ScoreRecord *record, u8 keepSound)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u8 songs[2];
    s32 i;
    s32 tries;
    u8 players;

    /* the music stops unless keepSound is set */
    if (keepSound == 0)
        players = music_stop_players(songs);

    savedIe = REG_IE;
    savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_IE = 0;
    REG_IF = savedIe;
    REG_DISPSTAT = 0;

    /* The EEPROM is accessed with every interrupt source off: its timing allows no interruption. */
    REG_DMA0CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA1CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA2CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA3CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_TM0CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM1CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM2CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM3CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_KEYCNT &= ~KEY_IRQ_ENABLE;
    REG_JOYCNT &= ~JOY_IRQ_ENABLE;

    /* the record's checksum is set before the write */
    record->phase.bytes.sum = byte_sum(record, CHECKED_BYTES);

    /* the record goes to the EEPROM's last block */
    s32 eepromBlock = EEPROM_BLOCK_COUNT - 1;
    EepromBlock *blockPtr = (EepromBlock *)record;

    for (i = 0; i < 1; i++)
    {
        for (tries = 0; tries < SAVE_TRIES; tries++)
        {
            if (eeprom_write_block_wait(i + eepromBlock, blockPtr->data) == 0)
                break;
        }

        if (tries == SAVE_TRIES)
            break;

        blockPtr++;
    }

    /* BUG: != was meant, as in save_slot_write_blocks. What was written well is not read back. */
    if (tries == SAVE_TRIES)
    {
        blockPtr = (EepromBlock *)record;

        for (i = 0; i < 1; i++)
        {
            for (tries = 0; tries < SAVE_TRIES; tries++)
            {
                if (eeprom_verify(i + eepromBlock, blockPtr->data) == 0)
                    break;
            }

            if (tries == SAVE_TRIES)
                break;

            blockPtr++;
        }
    }

    REG_DISPSTAT = savedDispstat;
    REG_IME = 0;
    REG_IE = savedIe;
    REG_IF = savedIe;
    REG_IME = 1;

    /* the sound and the music go on again, unless they were kept */
    if (keepSound == 0)
    {
        sound_driver_init();
        music_resume_players(players, songs, FULL_VOLUME);
    }

    /* false if the record could not be made good */
    if (tries == SAVE_TRIES)
        return false;

    return true;
}

/* ==========================================================================
 * Filling and wiping the EEPROM
 * ========================================================================== */

/* Fills the EEPROM, in blocks of 8 bytes with one value, and checks it by reading it back. Returns false
 * if it fails. */
bool eeprom_fill(u32 mode, u8 fill)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u16 data[4];
    u8 songs[2];
    s32 count;
    s32 start;
    s32 tries;
    s32 i;

    savedIe = REG_IE;
    savedDispstat = REG_DISPSTAT;
    REG_IME = 0;
    REG_IE = 0;
    REG_IF = savedIe;
    REG_DISPSTAT = 0;

    /* the music stops for the time of the fill */
    u8 players = music_stop_players(songs);

    /* The EEPROM is accessed with every interrupt source off: its timing allows no interruption. */
    REG_DMA0CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA1CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA2CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_DMA3CNT_H &= ~(DMA_ENABLE | DMA_IRQ_ENABLE);
    REG_TM0CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM1CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM2CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_TM3CNT_H &= ~TIMER_IRQ_ENABLE;
    REG_KEYCNT &= ~KEY_IRQ_ENABLE;
    REG_JOYCNT &= ~JOY_IRQ_ENABLE;

    /* one block of 8 bytes, all of them the fill value */
    u16 pattern = (fill << 8) | fill;
    u16 *block = data;
    for (i = 0; i < 8; i += 2)
        *block++ = pattern;

    /* mode 0 fills 672 blocks, mode 1 fills the whole EEPROM */
    switch (mode)
    {
    case 0:
        start = 0;
        count = 672;
        break;

    case 1:
        start = 0;
        count = gEepromType->blocks;
        break;
    }

    /* the whole fill is retried up to SAVE_TRIES times */
    for (tries = 0; tries < SAVE_TRIES; tries++)
    {
        u16 err = 0;

        block = data;

        for (i = start; i < count; i++)
        {
            err = eeprom_write_block_wait(i, block);
            if (err != 0)
                break;

            block += 4; /* BUG: data is only one block long */
        }

        /* the fill is checked by reading it back */
        if (err == 0)
        {
            block = data;

            for (i = start; i < count; i++)
            {
                err = eeprom_verify(i, block);
                if (err != 0)
                    break;

                block += 4;
            }

            if (err == 0)
                break;
        }
    }

    /* the fill worked: the save image in RAM is cleared too */
    if (tries != SAVE_TRIES)
    {
        CpuFill32(0, gSaveFile, sizeof(SaveFile));
    }

    /* the music goes on again */
    music_resume_players(players, songs, FULL_VOLUME);
    REG_DISPSTAT = savedDispstat;
    REG_IME = 0;
    REG_IE = savedIe;
    REG_IF = savedIe;
    REG_IME = 1;

    if (tries == SAVE_TRIES)
        return false;

    return true;
}

/* ==========================================================================
 * Reading and writing the EEPROM image
 * ========================================================================== */

/* Writes buf (8-byte blocks) to the EEPROM from block `offset` counted back from the end of the save
 * area to its last block, then reads each block back and checks it. Runs with interrupts off:
 * stops the song slots, resets the sound driver and restarts the slots that were playing. */
void eeprom_write_end(void *buf, u16 offset)
{
    vu16 savedIe;
    u8 unused[8];
    u8 songIds[2];
    s32 blk;

    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    u8 playing = music_stop_players(songIds);
    s32 first = EEPROM_BLOCK_COUNT;

    /* the first block: counted back from the end, one more when the offset is not a whole block */
    if ((offset & 7) != 0)
        first -= (offset >> 3) + 1;
    else
        first -= offset >> 3;

    EepromBlock *p = buf;

    /* the blocks are written first */
    for (blk = first; blk < gEepromType->blocks; blk++)
    {
        eeprom_write_block_wait(blk, p->data);
        p++;
    }

    p = buf;

    for (blk = first; blk < gEepromType->blocks; blk++)
    {
        eeprom_verify(blk, p->data);
        p++;
    }

    /* the sound driver starts again, and the songs that were playing go on */
    sound_driver_init();
    music_resume_players(playing, songIds, FULL_VOLUME);
    REG_IE = savedIe;
}

/* One step of wiping the save EEPROM: writes 8 zero bytes to `block` and verifies them,
 * with interrupts off. Block 0 stops both song slots (remembering which were playing);
 * after the last block they are started again. */
u16 eeprom_clear_block(u32 unused0, u32 unused1, u16 block)
{
    vu16 savedIe;
    u16 zeros[4];
    s32 ofs;
    s32 nextBlock;

    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;

    if (block == 0)
    {
        gSys.cpuCopy = 1;
        gEepromClearPlayers = music_stop_players(gEepromClearSongs);
    }

    /* eight zero bytes for the block */
    u16 *fill = zeros;
    u16 *start = fill;
    nextBlock = block + 1;
    for (ofs = 0; ofs < 8; ofs += 2)
        *fill++ = 0;

    fill = zeros;
    fill = start;
    eeprom_write_block_wait(block, fill);
    eeprom_verify(block, zeros);

    /* after the last block the songs that were playing start again */
    if (nextBlock == EEPROM_BLOCK_COUNT)
    {
        gSys.cpuCopy = 0;
        u8 mask = gEepromClearPlayers;
        music_resume_players(mask, gEepromClearSongs, FULL_VOLUME);
    }

    REG_IE = savedIe;
    return nextBlock;
}

/* Reads the whole EEPROM save image into buf, one 8-byte block at a time, retrying the whole
 * read up to 5 times. Interrupts are off meanwhile, and the song slots that were playing are
 * restarted afterwards. Returns 1. */
bool eeprom_read_all(void *buf)
{
    vu16 savedIe;
    u8 songIds[2];
    s32 attempt;
    u8 playingSlots = music_stop_players(songIds);

    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;

    /* the read is tried again, up to SAVE_TRIES times, until it has no error */
    for (attempt = 0; attempt < SAVE_TRIES; attempt++)
    {
        u16 err = 0;
        EepromBlock *cursor = buf;

        for (s32 block = 0; block < gEepromType->blocks; block++)
        {
            err = eeprom_read_block(block, cursor->data);
            if (err != 0)
                break;

            cursor++;
        }

        /* a read without errors ends the tries */
        if (err == 0)
            break;
    }

    music_resume_players(playingSlots, songIds, FULL_VOLUME);
    REG_IE = savedIe;
    return true;
}

/* Writes the save data in buf to every EEPROM block, reads it back to verify, and retries the whole
 * write up to 5 times. The song slots are stopped meanwhile and restarted afterward. Returns 1 when
 * a pass verified, 0 when all 5 passes failed. */
bool eeprom_write_all(void *buf)
{
    vu16 savedIe;
    u8 songIds[2];
    s32 attempt;
    u8 playingSlots = music_stop_players(songIds);

    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    s32 firstBlock = 0;
    s32 blockCount = gEepromType->blocks;

    /* the whole write is tried up to SAVE_TRIES times */
    for (attempt = 0; attempt < SAVE_TRIES; attempt++)
    {
        s32 block;
        u16 err = 0;
        EepromBlock *cursor = buf;

        /* every block is written; an error stops this try */
        for (block = firstBlock; block < blockCount; block++)
        {
            err = eeprom_write_block_wait(block, cursor->data);
            if (err != 0)
                break;

            cursor++;
        }

        /* all written: the blocks are read back and checked */
        if (err == 0)
        {
            cursor = buf;

            for (block = firstBlock; block < blockCount; block++)
            {
                err = eeprom_verify(block, cursor->data);
                if (err != 0)
                    break;

                cursor++;
            }

            if (err == 0)
                break;
        }
    }

    /* interrupts back on */
    REG_IE = savedIe;
    music_resume_players(playingSlots, songIds, FULL_VOLUME);

    /* false when all the passes failed */
    if (attempt == SAVE_TRIES)
        return false;

    return true;
}
