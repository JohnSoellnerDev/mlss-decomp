/* agbcc: -O1 */
#include "global.h"

/* Nintendo's EEPROM save library: type select, DMA3 bit-stream transfer, block read, write,
   verify. */

// One EEPROM type: block count, WAITCNT bits for the save chip, address width.
struct EepromType
{
    u32 size;     // +0x00
    u16 blocks;   // +0x04
    u16 waitcnt;  // +0x06
    u8 addrBits;  // +0x08
};

#define EEPROM_ADDR ((u16 *)0x0D000000)
#define EEPROM_REG (*(vu16 *)0x0D000000)

extern const struct EepromType *gUnk_03001BD0;
extern const struct EepromType gSaveLayout4k;
extern const struct EepromType gSaveLayout8k;

void dma3_copy(const void *src, void *dst, u16 count);
u16 eeprom_read_block(u16 idx, u16 *dst);
u16 eeprom_write_block(u16 idx, u16 *src, u8 wait);
u16 eeprom_verify(u16 idx, u16 *data);
u16 eeprom_write_block_wait(u16 idx, u16 *src);

/* Selects the EEPROM type from its size in kbit (4 or 64). Returns 1 for an unknown size (then the
   4 kbit type is used). */
u16 sub_081DB7B8(u16 kbits)
{
    u16 result = 0;

    if (kbits == 4)
    {
        gUnk_03001BD0 = &gSaveLayout4k;
    }
    else if (kbits == 64)
    {
        gUnk_03001BD0 = &gSaveLayout8k;
    }
    else
    {
        gUnk_03001BD0 = &gSaveLayout4k;
        result = 1;
    }
    return result;
}

/* Copies count halfwords with DMA3 and waits for the end, with interrupts off and the save chip's
   wait states set. */
void dma3_copy(const void *src, void *dst, u16 count)
{
    u16 ime = REG_IME;

    REG_IME = 0;
    REG_WAITCNT = (REG_WAITCNT & 0xF8FF) | gUnk_03001BD0->waitcnt;
    REG_DMA3SAD = (u32)src;
    REG_DMA3DAD = (u32)dst;
    REG_DMA3CNT = 0x80000000 | count;
    while (REG_DMA3CNT_H & 0x8000)
        ;
    REG_IME = ime;
}

/* Reads block idx (four halfwords) into dst. Returns 0, or 0x80FF when idx is out of range. */
u16 eeprom_read_block(u16 idx, u16 *dst)
{
    u16 buffer[0x44];
    u16 *ptr;
    u8 i;
    u8 j;
    u16 value;
    u32 offset;

    if (idx >= gUnk_03001BD0->blocks)
        return 0x80FF;

    // The request is built backwards: address bits (lowest last), then the read command 1, 1.
    offset = gUnk_03001BD0->addrBits * 2;
    ptr = (u16 *)(offset + (u32)buffer) + 1;
    for (i = 0; i < gUnk_03001BD0->addrBits; i++)
    {
        *ptr-- = idx;
        idx >>= 1;
    }
    *ptr-- = 1;
    *ptr = 1;
    dma3_copy(buffer, EEPROM_ADDR, gUnk_03001BD0->addrBits + 3);
    dma3_copy(EEPROM_ADDR, buffer, 0x44);

    ptr = &buffer[4];
    dst += 3;
    for (i = 0; i < 4; i++)
    {
        value = 0;
        for (j = 0; j < 16; j++)
        {
            value <<= 1;
            value |= *ptr++ & 1;
        }
        *dst-- = value;
    }
    return 0;
}

/* Writes block idx and waits out the whole write time. */
u16 eeprom_write_block_wait(u16 idx, u16 *src)
{
    return eeprom_write_block(idx, src, 1);
}

/* Writes block idx from four halfwords at src, then polls the chip until it reports ready (with
   wait set, until the write time is over). Returns 0, 0xC001 when the chip never got ready, or
   0x80FF when idx is out of range. */
u16 eeprom_write_block(u16 idx, u16 *src, u8 wait)
{
    u16 buffer[0x52];
    vu16 ready;
    vu16 lastLine;
    vu16 line;
    vu32 lines;
    u16 *ptr;
    u16 value;
    u8 i;
    u8 j;
    u16 result;
    u32 offset;

    if (idx >= gUnk_03001BD0->blocks)
        return 0x80FF;

    // The request is built backwards: stop bit, 64 data bits, address bits, write command 1, 0.
    offset = gUnk_03001BD0->addrBits * 2;
    ptr = (u16 *)(offset + (u32)buffer) + 0x42;
    *ptr-- = 0;
    for (i = 0; i < 4; i++)
    {
        value = *src++;
        for (j = 0; j < 16; j++)
        {
            *ptr-- = value;
            value >>= 1;
        }
    }
    for (i = 0; i < gUnk_03001BD0->addrBits; i++)
    {
        *ptr-- = idx;
        idx >>= 1;
    }
    *ptr-- = 0;
    *ptr = 1;
    dma3_copy(buffer, EEPROM_ADDR, gUnk_03001BD0->addrBits + 0x43);

    result = 0;
    ready = 0;
    lastLine = REG_VCOUNT;
    lines = 0;
    while (ready != 0 || !(EEPROM_REG & 1) || (ready++, wait != 0))
    {
        line = REG_VCOUNT;
        if (line != lastLine)
        {
            if (line > lastLine)
                lines += line - lastLine;
            else
                lines += 0xE4 - lastLine + line;
            if (lines > 0x88)
            {
                if (ready == 0 && !(EEPROM_REG & 1))
                    result = 0xC001;
                break;
            }
            lastLine = line;
        }
    }
    return result;
}

/* Compares block idx with the four halfwords at data. Returns 0 when equal, 0x8000 when not, or
   0x80FF when idx is out of range. */
u16 eeprom_verify(u16 idx, u16 *data)
{
    u16 result = 0;
    u16 buffer[4];
    u16 *ptr;
    u8 i;

    if (idx >= gUnk_03001BD0->blocks)
        return 0x80FF;

    eeprom_read_block(idx, buffer);
    ptr = buffer;
    for (i = 0; i < 4; i++)
    {
        if (*data++ != *ptr++)
        {
            result = 0x8000;
            break;
        }
    }
    return result;
}

/* Writes block idx and reads it back, up to three times until both succeed. Returns the last
   result. */
u16 eeprom_write_verify_retry(u16 idx, u16 *data)
{
    u8 i;
    u16 result;

    for (i = 0; i < 3; i++)
    {
        result = eeprom_write_block_wait(idx, data);
        if (result == 0)
        {
            result = eeprom_verify(idx, data);
            if (result == 0)
                break;
        }
    }
    return result;
}
