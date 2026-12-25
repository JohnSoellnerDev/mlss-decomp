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

/* ==========================================================================
 * Names of the areas
 * ========================================================================== */

static inline u32 save_byte_sum(void *data, s32 size)
{
    u32 sum = 0;
    s32 i;

    for (i = 0; i < size; i++)
        sum += ((u8 *)data)[i];

    return sum;
}

/* The checksum of the options and of the record is their last byte. */
#define CHECKED_BYTES 7

#define SAVE_HEADER_DAMAGED     1 /* SaveFile.damaged */
#define SAVE_SLOT_DAMAGED(slot) (1 << ((slot) + 1))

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

static inline void resume_music(u32 players)
{
    if (players != 0)
    {
        if (players & 1)
            music_resume(0, FULL_VOLUME, 30);
        if (players & 2)
            music_resume(1, FULL_VOLUME, 30);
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

/* The name of the area that room `entry` (an index into gAreaEntryTable) belongs to, in the current
 * language. */
u8 *room_area_name(u16 entry)
{
    return *gAreaNames[gAreaEntryTable[entry].area][gSys.lang];
}

/* ==========================================================================
 * The party and set-up
 * ========================================================================== */

/* Frees the party block (gParty) if it is allocated, and clears the pointer. */
void party_free(void)
{
    if (gParty != NULL)
        heap_delete_array(gParty);
    gParty = NULL;
}

/* Loads the party for the selected save slot: allocates gParty and copies the
   slot's party block into it, then points gPartySpriteRecs at the party's sprite records. */
void party_load(void)
{
    struct SaveFile *save = gSaveFile;

    gParty = NEW(heap_new(sizeof(struct Party), 1, gHeapTagParty, 0));
    CpuCopy16(&save->slots[CUR_SAVE_SLOT].data.party, gParty, sizeof(struct Party));
    gPartySpriteRecs = gParty->sprites;
}

/* A block of the EEPROM is tried so many times. */
#define SAVE_TRIES 5

#define TRY_BLOCK(tries, access)                 \
    for (tries = 0; tries < SAVE_TRIES; tries++) \
    {                                            \
        if ((access) == 0)                       \
            break;                               \
    }

/* The same; err keeps the last result. */
#define TRY_BLOCK_KEEP(tries, err, access)       \
    for (tries = 0; tries < SAVE_TRIES; tries++) \
    {                                            \
        err = access;                            \
        if (err == 0)                            \
            break;                               \
    }

struct EepromBlock
{
    u16 data[EEPROM_BLOCK_SIZE / 2];
};

#define EEPROM_BLOCKS(data) ((struct EepromBlock *)(data))

extern const u8 gHeapTagSaveFile[];
extern const u8 *gSaveMagic;

bool save_init(void)
{
    vu16 savedIe;
    u8 spare[4];
    u32 zero;
    struct SaveFile *save;
    struct EepromBlock *block;
    struct ScoreRecord *record;
    s32 i;
    s32 tries;

    if (eeprom_select_type_kbits(64) != 0)
        return false;
    if (gSaveFile != NULL)
        return false;

    gSaveFile = NEW(heap_new_array(sizeof(struct SaveFile), 1, gHeapTagSaveFile, 1));
    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;

    block = EEPROM_BLOCKS(gSaveFile);
    for (i = 0; i < gEepromType->blocks; i++)
    {
        TRY_BLOCK(tries, eeprom_read_block(i, block->data));

        if (tries == SAVE_TRIES)
            break;
        block++;
    }

    save = gSaveFile;
    for (i = 0; i < 6; i++)
    {
        if (save->magic[i] != gSaveMagic[i])
        {
            save->damaged |= SAVE_HEADER_DAMAGED;
            save->magic[i] = gSaveMagic[i];
        }
    }

    for (i = 0; i < 3; i++)
    {
        if ((save->slotsUsed >> i) & 1)
        {
            if (save->slots[i].index == i && save->slots[i].tag[0] == 'A' && save->slots[i].tag[1] == 'D' &&
                save->slots[i].sum == (u8)save_byte_sum(&save->slots[i].data, sizeof(struct SaveData)))
            {
                continue;
            }

            save->damaged |= SAVE_SLOT_DAMAGED(i);
        }
        else
        {
            CpuFillFrom(zero, 0, &save->slots[i], sizeof(struct SaveSlot));
        }
    }

    REG_IE = savedIe;

    if (save->damaged & SAVE_HEADER_DAMAGED)
    {
        zero = 0;
        cpu_fast_set(&zero, save, CPU_SET_SRC_FIXED | sizeof(struct SaveFile) / 4);
        SET_SAVE_MAGIC(save);
        save->slotsUsed = 0;
        save->damaged = 0;

        if (tries != SAVE_TRIES)
        {
            save_slot_write_blocks(0, 8);
            save_options_write();
        }

        record = save_record_get();
        SET_DEFAULT_RECORD(record);
        if (tries == SAVE_TRIES) /* BUG: != was meant */
            save_record_write(record, 1);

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
                    save->slotsUsed &= ~(1 << i);
                    CpuFillFrom(zero, 0, &save->slots[i], sizeof(struct SaveSlot));
                }
            }
        }

        record = save_record_get();
        if (record->sum != (u8)save_byte_sum(record, CHECKED_BYTES))
        {
            SET_DEFAULT_RECORD(record);
        }

        if (save->opts.sum == (u8)save_byte_sum(&save->opts, CHECKED_BYTES))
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
 * Saving a slot
 * ========================================================================== */

/* songs reuses the second parameter, which the original never reads: a call result assigned to a
 * promoted u8 parameter is stored as a byte (`strb` to its stack slot, read back with `ldr`). */
bool save_slot_write_at_once(u32 mode, u8 songs, u8 *out)
{
    struct SaveFile *save;
    vu16 savedIe;
    s32 i;
    s32 attempt;
    s32 writeCount;
    s32 verifyCount;
    s32 count;
    s32 blocks;
    u32 firstBlock;
    struct EepromBlock *block;
    u16 error;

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
        save->slots[CUR_SAVE_SLOT].index = CUR_SAVE_SLOT;
        save->slots[CUR_SAVE_SLOT].sum =
            save_byte_sum(&save->slots[CUR_SAVE_SLOT].data, sizeof(struct SaveData));
        save->slots[CUR_SAVE_SLOT].tag[0] = 'A';
        save->slots[CUR_SAVE_SLOT].tag[1] = 'D';

        for (i = 0; i < 4; i++)
            save->slots[CUR_SAVE_SLOT].tail[i] = 0;
    }

    firstBlock = 0;
    attempt = 0;
    writeCount = verifyCount = 1;
    while (attempt < SAVE_TRIES)
    {
        error = 0;
        for (block = EEPROM_BLOCKS(gSaveFile), i = 0;
             i < writeCount && (error = eeprom_write_block_wait(firstBlock + i, block->data)) == 0; i++)
        {
            block++;
        }

        if (error == 0)
        {
            for (block = EEPROM_BLOCKS(gSaveFile), i = 0, count = verifyCount;
                 i < (s16)count && (error = eeprom_verify(firstBlock + i, block->data)) == 0; i++)
            {
                block++;
            }

            if (error == 0)
                break;
        }

        attempt++;
    }

    if (attempt == SAVE_TRIES)
    {
        resume_music(songs);
        REG_IE = savedIe;
        return false;
    }

    firstBlock = SAVE_SLOT_FIRST_BLOCK(CUR_SAVE_SLOT);
    blocks = SAVE_SLOT_BLOCKS;
    for (attempt = 0; attempt < SAVE_TRIES; attempt++)
    {
        error = 0;
        for (block = EEPROM_BLOCKS(&gSaveFile->slots[CUR_SAVE_SLOT]), i = 0, verifyCount = SAVE_SLOT_BLOCKS;
             i < blocks && (error = eeprom_write_block_wait(firstBlock + i, block->data)) == 0; i++)
        {
            block++;
        }

        if (error == 0)
        {
            for (block = EEPROM_BLOCKS(&gSaveFile->slots[CUR_SAVE_SLOT]), i = 0, count = verifyCount;
                 i < count && (error = eeprom_verify(firstBlock + i, block->data)) == 0; i++)
            {
                block++;
            }

            if (error == 0)
                break;
        }
    }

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
    struct SaveFile *save;
    s32 i;

    save = gSaveFile;
    SET_SAVE_MAGIC(save);
    save->damaged = 0;

    if (mode != SAVE_SLOT_ERASE)
    {
        if (mode == SAVE_SLOT_STORE)
        {
            save_slot_store();
            save->slots[CUR_SAVE_SLOT].data.playTime = gSys.playTime;
            CpuCopy16(gParty, &save->slots[CUR_SAVE_SLOT].data.party, sizeof(struct Party));
        }

        save->slotsUsed |= 1 << CUR_SAVE_SLOT;
        save->slots[CUR_SAVE_SLOT].index = CUR_SAVE_SLOT;
        save->slots[CUR_SAVE_SLOT].sum =
            save_byte_sum(&save->slots[CUR_SAVE_SLOT].data, sizeof(struct SaveData));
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

#define NO_STOP 0xFF

/* Writes sizeBytes of the save buffer (gSaveFile, 8-byte blocks) to EEPROM from block firstBlock,
 * then reads each written block back and checks it. Block 0 is the 8-byte header. Interrupts, DMA and
 * timers are paused meanwhile, and each block gets up to 5 tries. A write stops at the end of the
 * current save slot. Returns the next block to write, or SAVE_BLOCK_FAILED if a block never verified. */
u16 save_slot_write_blocks(u16 firstBlock, u16 sizeBytes)
{
    u8 stop = NO_STOP;
    vu16 savedIe;
    vu16 savedDispstat;
    struct EepromBlock *src;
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

    src = EEPROM_BLOCKS(gSaveFile) + firstBlock;
    for (blk = 0; blk < sizeBytes >> 3; blk++)
    {
        TRY_BLOCK_KEEP(tries, err, eeprom_write_block_wait(blk + firstBlock, src->data));
        if (tries == SAVE_TRIES)
            break;

        src++;

        if (blk + firstBlock + 1 == SAVE_SLOT_FIRST_BLOCK(CUR_SAVE_SLOT + 1))
        {
            stop = blk + 1;
            break;
        }
    }

    if (tries != SAVE_TRIES)
    {
        s32 vblk;

        src = EEPROM_BLOCKS(gSaveFile) + firstBlock;
        for (vblk = 0; vblk < sizeBytes >> 3; vblk++)
        {
            TRY_BLOCK_KEEP(tries, err, eeprom_verify(vblk + firstBlock, src->data));
            if (tries == SAVE_TRIES)
                break;

            src++;
            if (vblk + firstBlock + 1 == SAVE_SLOT_FIRST_BLOCK(CUR_SAVE_SLOT + 1))
                break;
        }
    }

    RESUME_IRQS(savedIe, savedDispstat);

    if (tries == SAVE_TRIES)
    {
        firstBlock = SAVE_BLOCK_FAILED;
    }
    else if (firstBlock == 0)
    {
        firstBlock = SAVE_SLOT_FIRST_BLOCK(CUR_SAVE_SLOT);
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
 * Writing to the EEPROM
 * ========================================================================== */

extern u8 gEepromClearPlayers; /* song slots playing (bit 0, bit 1) when an EEPROM erase started */
extern u8 gEepromClearSongs[]; /* both slots' song ids, saved when an EEPROM erase started */

/* Starts a blank save: clears the 8 KiB EEPROM image at gSaveFile and writes its header
 * ("MALRPG", no save slots in use, the default option bits and their checksum at byte 15) and the
 * record in its last 8 bytes that save_mario_bros_record uses (20000 and 3, checksummed in byte
 * 7). Then stops both song slots and the sound FIFO DMAs 1 and 2. */
void save_image_format(void)
{
    s32 player;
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
    save->opts.sum = save_byte_sum(&save->opts, CHECKED_BYTES);

    record = save_record_get();
    SET_DEFAULT_RECORD(record);
    record->sum = save_byte_sum(record, CHECKED_BYTES);

    for (player = 0; player < 2; player++)
        music_stop(player);

    DmaStop(1);
    DmaStop(2);
}

/* Writes sizeBytes of the save buffer (gSaveFile, 8-byte blocks) to EEPROM from firstBlock. Interrupts, DMA
 * and timers are paused meanwhile, and each block gets up to SAVE_TRIES tries. Returns the next block to
 * write, or SAVE_BLOCK_FAILED. */
u16 save_image_write_blocks(u16 firstBlock, u16 sizeBytes)
{
    vu16 savedIe;
    vu16 savedDispstat;
    struct EepromBlock *src;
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
    src = EEPROM_BLOCKS(gSaveFile) + firstBlock;
    for (blk = 0; blk < sizeBytes >> 3; blk++)
    {
        TRY_BLOCK_KEEP(tries, err, eeprom_write_block_wait(blk + firstBlock, src->data));
        if (tries == SAVE_TRIES)
            break;

        src++;
        if (blk + firstBlock + 1 == EEPROM_BLOCK_COUNT)
            break;
    }

    /* BUG: != was meant, as in save_slot_write_blocks. What was written well is not read back. */
    if (tries == SAVE_TRIES)
    {
        src = EEPROM_BLOCKS(gSaveFile) + firstBlock;
        for (vblk = 0; vblk < sizeBytes >> 3; vblk++)
        {
            TRY_BLOCK_KEEP(tries, err, eeprom_verify(vblk + firstBlock, src->data));
            if (tries == SAVE_TRIES)
                break;

            src++;
            if (vblk + firstBlock + 1 == EEPROM_BLOCK_COUNT)
                break;
        }
    }

    RESUME_IRQS(savedIe, savedDispstat);

    if (tries == SAVE_TRIES)
    {
        firstBlock = SAVE_BLOCK_FAILED;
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
   Returns true on success, false if the write could not be made good. */
bool save_options_write(void)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u8 songs[2];
    struct SaveFile *save;
    struct EepromBlock *block;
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
    save->opts.sum = save_byte_sum(&save->opts, CHECKED_BYTES);

    firstBlock = 1;
    block = EEPROM_BLOCKS(&gSaveFile->opts);
    for (i = 0; i < 1; i++)
    {
        TRY_BLOCK(tries, eeprom_write_block_wait(i + firstBlock, block->data));
        if (tries == SAVE_TRIES)
            break;
        block++;
    }

    /* BUG: != was meant, as in save_slot_write_blocks. What was written well is not read back. */
    if (tries == SAVE_TRIES)
    {
        block = EEPROM_BLOCKS(&gSaveFile->opts);
        for (i = 0; i < 1; i++)
        {
            TRY_BLOCK(tries, eeprom_verify(i + firstBlock, block->data));
            if (tries == SAVE_TRIES)
                break;
            block++;
        }
    }

    RESUME_IRQS(savedIe, savedDispstat);
    sound_driver_init();
    if (tries == SAVE_TRIES)
        return false;
    return true;
}

/* Saves the record with its checksum in the last block of the EEPROM. Interrupts, DMA, timers and keypad are
 * stopped meanwhile and, unless keepSound is set, the music. Returns whether it worked. */
bool save_record_write(struct ScoreRecord *record, u8 keepSound)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u8 songs[2];
    struct EepromBlock *blockPtr;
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
    record->sum = save_byte_sum(record, CHECKED_BYTES);

    eepromBlock = EEPROM_BLOCK_COUNT - 1;
    blockPtr = EEPROM_BLOCKS(record);
    for (i = 0; i < 1; i++)
    {
        TRY_BLOCK(tries, eeprom_write_block_wait(i + eepromBlock, blockPtr->data));
        if (tries == SAVE_TRIES)
            break;
        blockPtr++;
    }

    /* BUG: != was meant, as in save_slot_write_blocks. What was written well is not read back. */
    if (tries == SAVE_TRIES)
    {
        blockPtr = EEPROM_BLOCKS(record);
        for (i = 0; i < 1; i++)
        {
            TRY_BLOCK(tries, eeprom_verify(i + eepromBlock, blockPtr->data));
            if (tries == SAVE_TRIES)
                break;
            blockPtr++;
        }
    }

    RESUME_IRQS(savedIe, savedDispstat);

    if (keepSound == 0)
    {
        sound_driver_init();
        resume_music(players);
    }

    if (tries == SAVE_TRIES)
        return false;
    return true;
}

/* ==========================================================================
 * Reading and clearing the EEPROM
 * ========================================================================== */

bool eeprom_fill(u32 mode, u8 fill)
{
    vu16 savedIe;
    vu16 savedDispstat;
    u16 data[4];
    u8 songs[2];
    u32 players;
    u16 *block;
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
    players = stop_music(songs);
    STOP_DMAS_AND_TIMERS();

    pattern = (fill << 8) | fill;
    block = data;
    for (i = 0; i < 8; i += 2)
        *block++ = pattern;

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

    for (tries = 0; tries < SAVE_TRIES; tries++)
    {
        err = 0;
        block = data;
        for (i = start; i < count; i++)
        {
            err = eeprom_write_block_wait(i, block);
            if (err != 0)
                break;
            block += 4; /* BUG: data is only one block long */
        }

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

    if (tries != SAVE_TRIES)
    {
        CpuFill32(0, gSaveFile, sizeof(struct SaveFile));
    }

    resume_music(players);
    REG_DISPSTAT = savedDispstat;
    REG_IME = 0;
    REG_IE = savedIe;
    REG_IF = savedIe;
    REG_IME = 1;

    if (tries == SAVE_TRIES)
        return false;
    return true;
}

/* Writes buf (8-byte blocks) to the EEPROM from block `offset` counted back from the end of the save
 * area to its last block, then reads each block back and checks it. Runs with interrupts off:
 * stops the song slots, resets the sound driver and restarts the slots that were playing. */
void eeprom_write_end(void *buf, u16 offset)
{
    vu16 savedIe;
    u8 unused[8];
    u8 songIds[2];
    s32 blk;
    s32 first;
    struct EepromBlock *p;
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
        eeprom_write_block_wait(blk, p->data);
        p++;
    }

    p = buf;
    for (blk = first; blk < gEepromType->blocks; blk++)
    {
        eeprom_verify(blk, p->data);
        p++;
    }

    sound_driver_init();
    resume_music(playing);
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
bool eeprom_read_all(void *buf)
{
    vu16 savedIe;
    u8 songIds[2];
    s32 attempt;
    s32 block;
    struct EepromBlock *cursor;
    u16 err;
    u32 playingSlots;

    playingSlots = stop_music(songIds);
    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;

    for (attempt = 0; attempt < SAVE_TRIES; attempt++)
    {
        err = 0;
        cursor = buf;
        for (block = 0; block < gEepromType->blocks; block++)
        {
            err = eeprom_read_block(block, cursor->data);
            if (err != 0)
                break;
            cursor++;
        }

        if (err == 0)
            break;
    }

    resume_music(playingSlots);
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
    s32 block;
    s32 firstBlock;
    s32 blockCount;
    struct EepromBlock *cursor;
    u16 err;
    u32 playingSlots;

    playingSlots = stop_music(songIds);
    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;

    firstBlock = 0;
    blockCount = gEepromType->blocks;
    for (attempt = 0; attempt < SAVE_TRIES; attempt++)
    {
        err = 0;
        cursor = buf;
        for (block = firstBlock; block < blockCount; block++)
        {
            err = eeprom_write_block_wait(block, cursor->data);
            if (err != 0)
                break;
            cursor++;
        }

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

    REG_IE = savedIe;
    resume_music(playingSlots);
    if (attempt == SAVE_TRIES)
        return false;
    return true;
}

/* ==========================================================================
 * Records, music and checksums
 * ========================================================================== */

/* Returns the save image's 8-byte trailer, the last block of the EEPROM save buffer at gSaveFile
 * (+0x1FF8). */
struct ScoreRecord *save_record_get(void)
{
    return &gSaveFile->record;
}

/* Whether the current save slot has a game in it */
bool save_slot_in_use(void)
{
    if (((gSaveFile->slotsUsed >> gSaveSlotCtl.bits.slot) & 1) != 0)
        return true;
    return false;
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

/* Stops both music players and the sound DMAs, and keeps their songs in savedSongs. Returns the mask of those
 * that were playing. */
u32 music_stop_players(u8 *savedSongs)
{
    return stop_music(savedSongs);
}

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

/* Save checksum: the sum of the len bytes at data. The save files keep only its low byte. */
u32 byte_sum(u8 *data, u16 len)
{
    s32 i;
    s32 sum = 0;

    for (i = 0; i < len; i++)
        sum += data[i];

    return sum;
}
