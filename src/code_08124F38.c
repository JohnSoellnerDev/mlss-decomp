#include "global.h"
#include "ram_routines.h"

struct ByteBit1
{
    u8 lo : 1;
    u8 bit1 : 1;
    u8 hi : 6;
};

struct SaveHdrBits
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 hi : 2;
};

struct SysBits888
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct SysFlags888
{
    u8 filler0[0x888];
    struct SysBits888 bits;
};

struct DmaChannel
{
    vu32 src;
    vu32 dst;
    vu16 cntL;
    vu16 cntH;
};

struct SysSlots
{
    u8 filler0[0x898];
    u16 songSlot[2];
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

/* A party member shown for a save slot. */
struct SpriteListEnt
{
    u16 kind;
    u8 record;
    u8 frame;
    u8 filler4[4];
};

/* What a save slot shows: its party and which members (2 = both). */
struct SpriteListRow
{
    struct SpriteListEnt ent[3];
    u8 mode;
    u8 filler19[3];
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
    u8 *save48;         /* the EEPROM image (gUnk_03000FFC) */
    u32 palMask4C;
    u8 *settings50;     /* gUnk_03000388: KEY_REPEAT_DELAY, KEY_REPEAT_RATE */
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

/* One save slot in the EEPROM image. */
struct SaveSlot
{
    u8 index;
    u8 sum;
    u8 tag[2];
    u8 data[0x6F0 - 0x4];
    u32 playTime;
    u8 tail[4];
};

/* The EEPROM save image. */
struct SaveFile
{
    u8 magic[6];
    u8 valid;
    u8 unk7;
    u8 filler8[8];
    struct SaveSlot slots[3];
};

/* gUnk_03000D40: save/session state bits. */
struct SaveCtl
{
    u32 bit0 : 1;
    u32 bit1 : 1;
    u32 slot : 2;
    u32 rest : 28;
};

extern u8 gSys[];
extern u32 gUnk_03000FFC;
extern u32 gUnk_03000D40;
extern const u8 gSaveScreenClass[];
extern const u8 gOpenScreenTaskTag[];
extern const u8 gOpenScreenObjTag[];
extern u8 gUnk_03000388[];
/* Bytes of gUnk_03000388: frames before a held key repeats, and frames between repeats. */
#define KEY_REPEAT_DELAY 8
#define KEY_REPEAT_RATE 9

void owner_destroy(void *obj, u32 kind);
void run_pending_obj_callbacks(void);
void heap_free_a(void *p);
void menu_obj_free(void *obj, u32 kind);
void task_remove(void *node, u32 kind);
void task_insert(void *node, u8 kind, u32 data);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void *create_child_task(void *task, u8 kind, const void *data);
void *menu_obj_init(void *obj, u32 kind, const void *tag, u32 flag);
void frame_update(void);
void cpu_fast_set(const void *src, void *dst, u32 control);
u8 *ptr_03000ffc_plus_1ff8(void);

void slot_set_mode(u32 i, u32 v, u8 flag);
void slot_reset(u32 id);
u32 slot_bit_test(u32 a);
void set_slot_fields(u32 a, u32 b, u32 c);
void sound_dma_reset(void);
void sound_driver_init(void);
u16 eeprom_write_block_wait(u16 idx, void *data);
u32 eeprom_verify(u16 idx, void *data);
u16 eeprom_read_block(u16 idx, void *data);
#define EEPROM_BLOCK_COUNT 0x400 // 8-byte blocks in the 8 KiB EEPROM

extern u8 gUnk_03001004; // song slots playing (bit 0, bit 1) when an EEPROM erase started
extern u8 gUnk_03001006[]; // both slots' song ids, saved when an EEPROM erase started
extern u8 *gUnk_03001BD0;

/* Stops both song slots and the sound DMAs, saving their song ids in dst[0..1];
 * returns which slots were playing (bit 0, bit 1). Same as sound_slots_save_reset. */
static inline u32 stop_sound_slots(u8 *dst)
{
    u32 flags = 0;
    if ((u8)slot_bit_test(0) == 1)
        flags = 1;
    dst[0] = ((struct SysSlots *)gSys)->songSlot[0];
    slot_reset(0);
    if ((u8)slot_bit_test(1) == 1)
        flags |= 2;
    dst[1] = ((struct SysSlots *)gSys)->songSlot[1];
    slot_reset(1);
    sound_dma_reset();
    return flags;
}

/* Starts a blank save: clears the 8 KiB EEPROM image at gUnk_03000FFC and writes its header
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

    save = (u8 *)gUnk_03000FFC;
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

/* Writes sizeBytes of the save buffer (gUnk_03000FFC, 8-byte blocks) to EEPROM from firstBlock, then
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
        if (blk + firstBlock + 1 == EEPROM_BLOCK_COUNT)
            break;
    }
    if (tries == 5)
    {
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

    saveBuf = (u8 *)gUnk_03000FFC;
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
    block = (u8 *)gUnk_03000FFC + 8;
    for (i = 0; i < 1; i++)
    {
        for (tries = 0; tries < 5; tries++)
        {
            if (eeprom_write_block_wait(i + firstBlock, block) == 0)
                break;
        }
        if (tries == 5)
            break;
        block += 8;
    }
    if (tries == 5)
    {
        block = (u8 *)gUnk_03000FFC + 8;
        for (i = 0; i < 1; i++)
        {
            for (tries = 0; tries < 5; tries++)
            {
                if ((u16)eeprom_verify(i + firstBlock, block) == 0)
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
            if (eeprom_write_block_wait(i + eepromBlock, blockPtr) == 0)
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
                if ((u16)eeprom_verify(i + eepromBlock, blockPtr) == 0)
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

void cpu_set(const void *src, void *dst, u32 ctl);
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
        count = *(u16 *)(gUnk_03001BD0 + 4);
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
        cpu_set(&zero, (void *)gUnk_03000FFC, 0x05000800);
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
    for (blk = first; blk < *(u16 *)(gUnk_03001BD0 + 4); blk++)
    {
        eeprom_write_block_wait(blk, p);
        p += 8;
    }
    p = buf;
    for (blk = first; blk < *(u16 *)(gUnk_03001BD0 + 4); blk++)
    {
        eeprom_verify(blk, p);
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
    u8 *sys;
    u8 *songs;
    u16 *fill;
    u16 *start;
    s32 nextBlock;

    savedIe = REG_IE;
    REG_IME = 0;
    REG_IE = 0;
    if (block == 0)
    {
        sys = gSys;
        sys[0x888] |= 0x40;
        songs = gUnk_03001006;
        playingMask = 0;
        if ((u8)slot_bit_test(0) == 1)
            playingMask = 1;
        songs[0] = ((struct SysSlots *)sys)->songSlot[0];
        slot_reset(0);
        if ((u8)slot_bit_test(1) == 1)
            playingMask |= 2;
        songs[1] = ((struct SysSlots *)sys)->songSlot[1];
        slot_reset(1);
        sound_dma_reset();
        gUnk_03001004 = playingMask;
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
        ((struct SysFlags888 *)gSys)->bits.bit6 = 0;
        savedMask = gUnk_03001004;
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
        for (block = 0; block < *(u16 *)(gUnk_03001BD0 + 4); block++)
        {
            err = eeprom_read_block(block, cursor);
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
    blockCount = *(u16 *)(gUnk_03001BD0 + 4);
    for (attempt = 0; attempt < 5; attempt++)
    {
        err = 0;
        cursor = buf;
        for (block = firstBlock; block < blockCount; block++)
        {
            err = eeprom_write_block_wait(block, cursor);
            if (err != 0)
                break;
            cursor += 8;
        }
        if (err == 0)
        {
            cursor = buf;
            for (block = firstBlock; block < blockCount; block++)
            {
                err = eeprom_verify(block, cursor);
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

/* Returns the save image's 8-byte trailer, the last block of the EEPROM save buffer at gUnk_03000FFC (+0x1FF8). */
u8 *ptr_03000ffc_plus_1ff8(void)
{
    return (u8 *)gUnk_03000FFC + 0x1FF8;
}

/* Returns 1 when the selected save slot (gUnk_03000D40 bits 2-3) has its bit set in byte 6 of the
   save image (gUnk_03000FFC), one bit per slot; 0 otherwise. */
u32 save_slot_in_use(void)
{
    s32 flags = ((u8 *)gUnk_03000FFC)[6];
    if (((flags >> ((gUnk_03000D40 << 0x1C) >> 0x1E)) & 1) != 0)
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
    saved_songs[0] = ((struct SysSlots *)gSys)->songSlot[0];
    slot_reset(0);
    if ((u8)slot_bit_test(1) == 1)
        playing |= 2;
    saved_songs[1] = ((struct SysSlots *)gSys)->songSlot[1];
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
    dst[0] = ((struct SysSlots *)gSys)->songSlot[0];
    value = (u8)value;
    set_slot_fields(0, 0, value);
    if ((u8)slot_bit_test(1) == 1)
        active |= 2;
    dst[1] = ((struct SysSlots *)gSys)->songSlot[1];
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
 * then runs a frame and sets bits 5 and 6 of byte 0x84C of gUnk_03000388. */
struct ScreenObj *open_screen(struct ScreenObj *obj, u8 kind, u32 arg, u16 flags)
{
    struct ScreenObj *menu;
    struct ScreenObj **taskSlot;
    struct ScreenObj **menuSlot;

    task_insert(obj, kind, arg);
    obj->cls18 = gSaveScreenClass;
    obj->flagsE4 = flags;
    obj->settings50 = gUnk_03000388;
    obj->unkF7 = gUnk_03000388[KEY_REPEAT_DELAY];
    obj->unkF8 = obj->settings50[KEY_REPEAT_RATE];
    obj->settings50[KEY_REPEAT_DELAY] = 10;
    obj->settings50[KEY_REPEAT_RATE] = 8;
    taskSlot = &obj->childTask158;
    *taskSlot = create_child_task(heap_alloc2(0x1C, 0, gOpenScreenTaskTag, 0), 8, gOpenScreenTaskTag);
    menuSlot = &obj->childObj15C;
    menu = menu_obj_init(heap_alloc2(0x5C, 0, gOpenScreenObjTag, 1), 8, gOpenScreenObjTag, 8);
    *menuSlot = menu;
    (*taskSlot)->unk14 = obj;
    menu->unk14 = obj;
    frame_update();
    gUnk_03000388[0x84C] |= 0x20;
    gUnk_03000388[0x84C] |= 0x40;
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
    ((struct SysFlags888 *)gSys)->bits.bit5 = 0;
    ((struct SysFlags888 *)gSys)->bits.bit3 = 0;
    ((struct SysFlags888 *)gSys)->bits.bit6 = 0;
    if (screen->auxObj160 != 0)
        owner_destroy(screen->auxObj160, 3);
    run_pending_obj_callbacks();
    if (screen->heapBlock54 != 0)
        heap_free_a(screen->heapBlock54);
    if (screen->childObj15C != 0)
        menu_obj_free(screen->childObj15C, 3);
    if (screen->childTask158 != 0)
        task_remove(screen->childTask158, 3);
    task_remove(screen, kind);
}

extern const u8 gSaveTileBufTag[];
extern const u8 gSaveUnpackBufTag[];
extern const u8 gSaveScreenOwnerTag[];
extern const u8 gSaveFinishSceneTag[];
extern u32 gUnk_03000C78;
extern void (*gUnk_03000C84)(const void *src, void *dst);
extern u8 gUnk_03000C80;
extern u16 gUnk_02000080;
void sub_0800063C(void);

void update_entry_flags(struct ScreenObj *obj);
void *heap_alloc(u32 size, u32 pool, const u8 *tag, u8 clear);
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void heap_free(void *p);
void *rom_table_entry(u32 index, s32 *len);
u32 read_varlen_plus1(const void *src);
s32 unpack_to_block(const void *src, void *dst, u32 mode);
void refresh_hud_tiles(void *tiles);
void init_obj_09a8(u16 a0, u8 a1, u8 a2, u8 a3);
void *lookup_or_alloc_13b4(u32 bank, u32 index, s32 tiles, u8 reuse);
void obj_build_sprite_list(struct ScreenObj *obj);
void text_window_open(void);
void text_window_close(void);
void *owner_create(void *owner, u32 prio, const u8 *tag);
u32 owner_init_entry(void *owner, u8 layer, u8 pal, u32 vramAddr, u32 textSize, u32 gfx, u16 bgArg, u32 curWord20, u8 curMid4, u8 keep_slots);
void obj_redraw_box(struct ScreenObj *obj);
void reset_child_anim(struct ScreenObj *obj);
void start_child_anim(struct ScreenObj *obj, u32 arg);
u8 child_busy(struct ScreenObj *obj);
u8 obj_anim_step(struct ScreenObj *obj);
u16 eeprom_store_blocks(u16 first, u32 count);
void release_obj_131c(void *obj);
void save_slot(u32 mode);
void *create_obj_de4(u32 a, u32 b, u32 c, s32 d, s32 e, s32 f, s32 g);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *sprite);
u32 find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
void fill_tile_rect(void *map, s32 x, s32 y, s32 width, s32 height, u16 first, u8 flag);
void free_list_move(void *head, void *block);
void serial_free_buffers(void);
void scene_start_task(void *node, u32 kind, const void *tag, u32 arg);
void load_save_slot(void);
void state_load(void);
void set_sys24_request(u32 value);
void link_window_open(u32 mode);
void init_party_state(void);

/* The key state at gUnk_03000388 (settings50). */
struct KeyState
{
    u16 held;
    u16 pressed;
};

/* The tile heap base of the save screen's text owner. */
#define OWNER_VRAM_BASE(obj) (*(u32 *)(*(u8 **)(*(u8 **)((u8 *)(obj)->auxObj160 + 0x28) + 4) + 0x194))

extern u16 gUnk_02000008;
extern u16 gUnk_0200000C;
extern u16 gUnk_02000012;
extern u16 gUnk_02000018;
extern u16 gUnk_0200001E;
NONMATCH("asm/code_08124F38/save_screen_task.s", void save_screen_task(struct ScreenObj *obj))
{
    s32 i;
    u8 result;

    switch (obj->state)
    {
    case 0:
        obj->save48 = (u8 *)gUnk_03000FFC;
        obj->unkF9 = 0;
        obj->slotFA = 0;
        obj->unkFB = 0;
        obj->unkEA = 0;
        obj->modeF0 = 0;
        obj->timerEC = 0;
        obj->unkEE = 0;
        obj->busyF2 = 0;
        obj->slotsUsedF1 = obj->save48[6];
        update_entry_flags(obj);
        obj->heapBlock54 = heap_alloc(0x800, 1, gSaveTileBufTag, 1);
        obj->state = 1;
        break;
    case 1:
    {
        u8 *sys;

        gUnk_03000C78 = 0;
        sys = gSys;
        *(u32 *)(sys + 0x884) = 0;
        obj->dataC8 = rom_table_entry(6, 0);
        obj->sizeD0 = read_varlen_plus1(obj->dataC8);
        obj->bufCC = heap_alloc_raw(1, obj->sizeD0, gSaveUnpackBufTag);
        gUnk_03000C84(obj->dataC8, obj->bufCC);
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
        obj_build_sprite_list(obj);
        if (obj->busyF2 == 0)
            obj->state = 6;
        break;
    case 6:
    {
        u8 *sys;
        vu16 *ofs;

        obj->vramD8 = 0;
        ofs = &gUnk_02000012;
        *ofs = 0;
        ofs -= 1;
        *ofs = 0;
        ofs += 2;
        *ofs = 0;
        ofs += 1;
        *ofs = 0;
        *(vu16 *)&gUnk_02000018 = *(ofs += 2) = 0;
        ofs = &gUnk_0200001E;
        *ofs = 0;
        ofs -= 1;
        *ofs = 0;
        obj->dataC8 = rom_table_entry(0x25, 0);
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->vramD8 + 0x06000000), 0x8000);
        obj->sizeD4 = unpack_to_block(obj->dataC8, (void *)(obj->vramD8 + 0x06000000), 0);
        sys = gSys;
        obj->dataC8 = rom_table_entry(sys[0x8C0] + 0x26, 0);
        unpack_to_block(obj->dataC8, (void *)(obj->vramD8 + 0x06001400), 0);
        obj->vramD8 += obj->sizeD4;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->vramD8, 0x800) != 0)
            obj->vramD8 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->vramD8, 0x800) * 0x800 + 0x800;
        obj->state = 8;
        break;
    }
    case 8:
        obj->dataC8 = rom_table_entry(0x2F, 0);
        obj->vramDA = obj->vramD8;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->vramD8 + 0x06000000), 0x800);
        obj->sizeD4 = unpack_to_block(obj->dataC8, (void *)(obj->vramD8 + 0x06000000), 0);
        obj->vramD8 += obj->sizeD4;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->vramD8, 0x800) != 0)
            obj->vramD8 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->vramD8, 0x800) * 0x800 + 0x800;
        obj->dataC8 = rom_table_entry(0x2E, 0);
        obj->vramDC = obj->vramD8;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)(obj->vramD8 + 0x06000000), 0x800);
        obj->sizeD4 = unpack_to_block(obj->dataC8, (void *)(obj->vramD8 + 0x06000000), 0);
        obj->vramD8 += obj->sizeD4;
        if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(obj->vramD8, 0x800) != 0)
            obj->vramD8 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->vramD8, 0x800) * 0x800 + 0x800;
        obj->dataC8 = rom_table_entry(0x2E, 0);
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
        u8 *sys;
        vu16 *bg;

        sys = gSys;
        if ((sys[0x888] & 6) == 0)
            obj->dataC8 = rom_table_entry(0x2B, &obj->sizeD4);
        else
            obj->dataC8 = rom_table_entry(0x2C, &obj->sizeD4);
        cpu_set(obj->dataC8, (void *)0x02000080, (obj->sizeD4 / 4 & 0x1FFFFF) | 0x04000000);
        {
            u8 *sys2 = gSys;
            s32 all = 0xFFFF;

            *(u16 *)(sys2 + 2) = all;
        }
        bg = &gUnk_02000008;
        *bg = 0x1A08;
        bg += 3;
        *bg = ((obj->vramDA >> 11) & 0x1F) << 8 | 2;
        gUnk_0200000C = ((obj->vramDC >> 11) & 0x1F) << 8 | 2;
        if (!(obj->slotsUsedF1 & 1))
            obj->dispcntE6 = 0x1D40;
        else if (obj->unkF3 & 1)
        {
            gUnk_0200000C = ((obj->vramDE >> 11) & 0x1F) << 8 | 2;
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
        *owner = owner_create(heap_alloc2(0x2C, 0, gSaveScreenOwnerTag, 0), 7, gSaveScreenOwnerTag);
        ((struct ScreenObj *)*owner)->unk14 = obj;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, (void *)0x06008000, 0x20);
        obj->entry60 = owner_init_entry(*owner, 0, 0xF, 0x06008000, 0x4B00, (u32)obj->heapBlock54, 0, 0x7000, 0xF, 1);
        obj->unkEE = 3;
        obj_redraw_box(obj);
        obj->busyF2 = 0;
        obj->state = 10;
        break;
    }
    case 10:
        if (gUnk_03000C80 != 0)
            break;
        obj->state = 11;
        obj->unkEE = 1;
        break;
    case 11:
        if (obj->unkEF != 1)
            reset_child_anim(obj);
        obj->state = 12;
        break;
    case 12:
        if (child_busy(obj))
            break;
        obj->state = 13;
        break;
    case 13:
        if (obj->modeF0 != 0)
        {
            if (obj->timerEC == 0)
            {
                u8 *sys = gSys;

                ((struct SysBits888 *)&sys[0x88C])->bit0 = 1;
            }
            if (++obj->timerEC > 0x14)
            {
                set_sound_slot_modes(obj->songMaskF4, obj->songsF5, 0xFF);
                obj->modeF0 = 0;
                obj->timerEC = 0;
            }
        }
        result = obj_anim_step(obj);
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
                u8 *sys;

                if (obj->modeF0 == 3)
                {
                    for (i = 0; i < 2; i++)
                        release_obj_131c(obj->slotSprites20[obj->slotFA * 2 + i]);
                }
                if (obj->modeF0 == 2)
                {
                    ((struct SaveCtl *)&gUnk_03000D40)->slot = obj->order154[obj->unkFB - 1];
                    obj->slotFA = obj->order154[obj->unkFB - 1];
                    save_slot(1);
                }
                ((struct SaveCtl *)&gUnk_03000D40)->slot = 0;
                obj->slotsUsedF1 = obj->save48[6];
                ((struct SaveFile *)obj->save48)->slots[obj->slotFA].index = 0xFF;
                obj->unkF9 = 0;
                obj->unkFB = 0;
                obj->unkEE = 1;
                update_entry_flags(obj);
                obj->dispcntE6 = 0x1D40;
                REG_BUF_DISPCNT = 0x1D40;
                sound_driver_init();
                sys = gSys;
                ((struct SysBits888 *)&sys[0x88A])->bit5 = 1;
                ((struct SysBits888 *)&sys[0x88A])->bit3 = 1;
                obj->modeF0 = 0;
                obj->timerEC = 0;
                obj->state = 15;
                break;
            }
            if (obj->blockE8 != (((gUnk_03000D40 << 28) >> 30) + 1) * 0xDF + 2)
                break;
            if (obj->modeF0 == 3)
            {
                u8 *sys;

                for (i = 0; i < 2; i++)
                    release_obj_131c(obj->slotSprites20[obj->slotFA * 2 + i]);
                ((struct SaveCtl *)&gUnk_03000D40)->slot = 0;
                obj->slotsUsedF1 = obj->save48[6];
                obj->unkF9 = 0;
                obj->unkFB = 0;
                sprite_update_cd0(obj->cursor1C);
                obj->cursor1C->x = obj->slotFA * 32 + 32;
                obj->cursor1C->y = 0x16;
                obj->unkEE = 1;
                update_entry_flags(obj);
                gUnk_0200000C = ((obj->vramDC >> 11) & 0x1F) << 8 | 2;
                obj->dispcntE6 = 0x1D40;
                REG_BUF_DISPCNT = 0x1D40;
                sound_driver_init();
                sys = gSys;
                ((struct SysBits888 *)&sys[0x88A])->bit5 = 1;
                ((struct SysBits888 *)&sys[0x88A])->bit3 = 1;
                obj->modeF0 = 1;
                obj->timerEC = 0;
            }
            else if (obj->modeF0 == 2)
            {
                u8 *sys;

                cpu_set(&obj->rows100[obj->slotFA], &obj->rows100[obj->order154[obj->unkFB - 1]], 0x04000007);
                for (i = 0; i < 2; i++)
                {
                    if (obj->rows100[obj->order154[obj->unkFB - 1]].ent[i].kind != 0
                        && (obj->rows100[obj->order154[obj->unkFB - 1]].mode == 2
                            || obj->rows100[obj->order154[obj->unkFB - 1]].mode == i))
                    {
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]
                            = create_obj_de4(0, obj->rows100[obj->order154[obj->unkFB - 1]].ent[i].kind, 1, -1, -1, -1, -1);
                        obj_load_record(obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i],
                            obj->rows100[obj->order154[obj->unkFB - 1]].ent[i].record, -1, 0, 0);
                        obj_load_record(obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i],
                            obj->rows100[obj->order154[obj->unkFB - 1]].ent[i].record,
                            obj->rows100[obj->order154[obj->unkFB - 1]].ent[i].frame, 0, 0);
                        sprite_update_cd0(obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]);
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->x = 0xBC - i * 0x28;
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->y = 0xB4;
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->b4_12 = 1;
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]->b1_2_12 = 1;
                    }
                    else
                    {
                        find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, &obj->palMask4C, -1);
                        obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i] = create_obj_de4(5, 0x6006, 1, -1, -1, -1, -1);
                        obj_load_record(obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i], i, -1, 0, 0);
                        sprite_update_cd0(obj->slotSprites20[obj->order154[obj->unkFB - 1] * 2 + i]);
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
                ((struct SaveCtl *)&gUnk_03000D40)->slot = 0;
                obj->slotsUsedF1 = obj->save48[6];
                obj->unkF9 = 0;
                obj->unkFB = 0;
                sprite_update_cd0(obj->cursor1C);
                obj->cursor1C->x = obj->slotFA * 32 + 32;
                obj->cursor1C->y = 0x16;
                obj->unkEE = 1;
                update_entry_flags(obj);
                sound_driver_init();
                sys = gSys;
                ((struct SysBits888 *)&sys[0x88A])->bit5 = 1;
                ((struct SysBits888 *)&sys[0x88A])->bit3 = 1;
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
            u8 *sys;

            if (obj->modeF0 == 3)
            {
                obj->timerEC |= 0xFFFF;
                ((struct SaveCtl *)&gUnk_03000D40)->slot = (u8)obj->slotFA;
                save_slot(1);
                obj->blockE8 = 0;
                sound_dma_reset();
            }
            else if (obj->modeF0 == 2)
            {
                obj->timerEC |= 0xFFFF;
                ((struct SaveCtl *)&gUnk_03000D40)->slot = obj->order154[obj->unkFB - 1];
                cpu_set(((struct SaveFile *)obj->save48)->slots[obj->slotFA].data,
                    ((struct SaveFile *)obj->save48)->slots[obj->order154[obj->unkFB - 1]].data, 0x378);
                save_slot(2);
                obj->blockE8 = 0;
                sound_dma_reset();
            }
            sys = gSys;
            ((struct SysBits888 *)&sys[0x88C])->bit0 = 0;
        }
        break;
    case 15:
        if (obj->modeF0 == 0)
        {
            u8 *sys;

            obj->modeF0 = 1;
            sys = gSys;
            ((struct SysBits888 *)&sys[0x88C])->bit0 = 1;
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
        sprite_update_cd0(obj->cursor1C);
        obj->cursor1C->x = obj->slotFA * 32 + 32;
        obj->cursor1C->y = 0x16;
        obj->state = 13;
        break;
    case 19:
        if (obj->modeF0 != 0)
            start_child_anim(obj, 0xFFFF);
        else
            start_child_anim(obj, 0);
        obj->state = 20;
        break;
    case 20:
    {
        u32 zero;
        vu32 *dma;
        u8 *sys;
        s32 dirty;

        if (child_busy(obj))
            break;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->tiles58, 0xF20);
        free_list_move((void *)obj->entry60, obj->tiles58 - OWNER_VRAM_BASE(obj));
        ((void (*)(u32, void *, u32))gMemRoutines)(0, obj->heapBlock54, 0x800);
        gUnk_02000080 = 0;
        sys = gSys;
        dirty = 1;
        *(u16 *)(sys + 2) = dirty;
        obj->settings50[KEY_REPEAT_DELAY] = obj->unkF7;
        obj->settings50[KEY_REPEAT_RATE] = obj->unkF8;
        text_window_close();
        gUnk_03000C78 = (u32)sub_0800063C;
        if (obj->modeF0 != 0)
        {
            if (obj != NULL)
                close_screen(obj, 3);
            serial_free_buffers();
            scene_start_task(heap_alloc2(0xE4, 0, gSaveFinishSceneTag, 0), 8, gSaveFinishSceneTag, 1);
            break;
        }
        if ((obj->slotsUsedF1 >> obj->slotFA) & 1)
        {
            ((struct SaveCtl *)&gUnk_03000D40)->slot = obj->slotFA;
            ((struct SaveCtl *)&gUnk_03000D40)->bit1 = 1;
            if (obj != NULL)
                close_screen(obj, 3);
            load_save_slot();
            state_load();
            set_sys24_request(((struct SaveFile *)obj->save48)->slots[(gUnk_03000D40 << 28) >> 30].playTime);
            link_window_open(1);
            break;
        }
        ((struct SaveCtl *)&gUnk_03000D40)->slot = obj->slotFA;
        ((struct SaveCtl *)&gUnk_03000D40)->bit1 = 0;
        zero = 0;
        dma = (vu32 *)0x040000D4;
        dma[0] = (u32)&zero;
        dma[1] = (u32)((struct SaveFile *)obj->save48)->slots[obj->slotFA].data;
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
END_NONMATCH
