#ifndef GUARD_GBA_GBA_H
#define GUARD_GBA_GBA_H

#include "gba/types.h"
#include "gba/io_reg.h"
#include "gba/macro.h"
#include "gba/oam.h"

#define EWRAM_START    0x02000000
#define EWRAM_END      (EWRAM_START + 0x40000)
#define IWRAM_START    0x03000000
#define IWRAM_END      (IWRAM_START + 0x8000)
#define PLTT           0x05000000
#define BG_PLTT        PLTT
#define OBJ_PLTT       (PLTT + 0x200)
#define BACKDROP_COLOR (*(vu16 *)BG_PLTT) // BG colour 0: where nothing is drawn

// Colours are 5 bits each of red, green and blue, from the lowest on
#define RGB_BLACK             0
#define RGB_WHITE             0x7FFF
#define RGB(red, green, blue) ((red) | (green) << 5 | (blue) << 10) // 0-31 each
#define RED(rgb)              ((rgb) & 0x1F)
#define GREEN(rgb)            (((rgb) >> 5) & 0x1F)
#define BLUE(rgb)             (((rgb) >> 10) & 0x1F)
#define FADE_WHITE            0xFFFF /* the same, as the menus and scripts give it to a fade */
#define RGB_BLUE              0x7C00 // only its blue

#define PALETTE_SIZE 32 // of 16 colours
#define BG_PLTT_SIZE 0x200
#define PLTT_SIZE    0x400

#define VRAM      0x06000000
#define VRAM_END  (VRAM + 0x18000)
#define OBJ_VRAM  (VRAM + 0x10000)
#define BG_VRAM   ((u8 *)VRAM)
#define OAM       0x07000000
#define ROM_START 0x08000000

/* Places in VRAM: tile number `tile` of a background tile block (0-3), a tile map block (0-31), a sprite
 * tile */
/* A colour in all eight pixels of a tile row */
#define ALL_PIXELS(colour)    ((colour) * 0x11111111u)
#define TWICE(halfword)       ((halfword) * 0x10001u) // two of them, for a fill with words
#define TILE_SIZE_4BPP        32
#define BG_CHAR_SIZE          0x4000
#define BG_TILES(block, tile) ((void *)(VRAM + (block) * BG_CHAR_SIZE + (tile) * TILE_SIZE_4BPP))
#define BG_MAP_SIZE           0x800 /* 32x32 tiles */
#define SCREEN_MAP_SIZE       0x500 /* the 20 rows that the screen shows */
#define BG_MAP(block)         ((void *)(VRAM + (block) * BG_MAP_SIZE))
#define VRAM_OFFSET(address)  ((u32)(address) - VRAM) // where a parameter has no room for the whole address
#define OBJ_TILES(tile)       ((void *)(OBJ_VRAM + (tile) * TILE_SIZE_4BPP))

// The BIOS's interrupt check flags: IRQ handlers set the IRQ_* bit of the interrupt they served,
// and VBlankIntrWait / IntrWait wait for it.
#define INTR_CHECK (*(u16 *)(IWRAM_END - 8))

// The address of the interrupt handler, called by the BIOS.
#define INTR_VECTOR (*(void **)(IWRAM_END - 4))

// The only two inline assembly statements allowed in C (see CONTRIBUTING.md), because the
// original C had them through the Nintendo SDK's macros:
// SystemCall(n) calls BIOS function n in the middle of a function (Thumb `swi n`), like the
// SDK's SystemCall (e.g. SystemCall(3) is Stop).
#define SystemCall(n) asm("swi " #n)

// The four no-ops the SDK waits with after writing a DMA control register.
#define DMA_WAIT_NOPS() asm("mov r8, r8\n\tmov r8, r8\n\tmov r8, r8\n\tmov r8, r8")

#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 160

// EWRAM begins with a copy of the I/O registers (same offsets as REG_BASE) that the game
// writes to the hardware once a frame; code changes the copy, not the registers.
#define REG_BUF_DISPCNT  (*(vu16 *)(EWRAM_START + 0x000))
#define REG_BUF_DISPSTAT (*(vu16 *)(EWRAM_START + 0x004))
#define REG_BUF_BG0CNT   (*(vu16 *)(EWRAM_START + 0x008))
#define REG_BUF_BG1CNT   (*(vu16 *)(EWRAM_START + 0x00A))
#define REG_BUF_BG2CNT   (*(vu16 *)(EWRAM_START + 0x00C))
#define REG_BUF_BG3CNT   (*(vu16 *)(EWRAM_START + 0x00E))

#define REG_BUF_BG0HOFS   (*(vu16 *)(EWRAM_START + 0x010))
#define REG_BUF_BG0VOFS   (*(vu16 *)(EWRAM_START + 0x012))
#define REG_BUF_BG1HOFS   (*(vu16 *)(EWRAM_START + 0x014))
#define REG_BUF_BG1VOFS   (*(vu16 *)(EWRAM_START + 0x016))
#define REG_BUF_BG2HOFS   (*(vu16 *)(EWRAM_START + 0x018))
#define REG_BUF_BG2VOFS   (*(vu16 *)(EWRAM_START + 0x01A))
#define REG_BUF_BG3HOFS   (*(vu16 *)(EWRAM_START + 0x01C))
#define REG_BUF_BG3VOFS   (*(vu16 *)(EWRAM_START + 0x01E))
#define BG_CNT_BUF(bg)    (((u16 *)&REG_BUF_BG0CNT)[bg])
#define BG_SCROLL_BUF(bg) ((u16 *)&REG_BUF_BG0HOFS + (bg) * 2) /* the two of a background: x, y */

#define REG_BUF_BG2PA (*(vu16 *)(EWRAM_START + 0x020))
#define REG_BUF_BG2PB (*(vu16 *)(EWRAM_START + 0x022))
#define REG_BUF_BG2PC (*(vu16 *)(EWRAM_START + 0x024))
#define REG_BUF_BG2PD (*(vu16 *)(EWRAM_START + 0x026))
#define REG_BUF_BG2X  (*(vu32 *)(EWRAM_START + 0x028))
#define REG_BUF_BG2Y  (*(vu32 *)(EWRAM_START + 0x02C))
#define REG_BUF_BG3PA (*(vu16 *)(EWRAM_START + 0x030))
#define REG_BUF_BG3PB (*(vu16 *)(EWRAM_START + 0x032))
#define REG_BUF_BG3PC (*(vu16 *)(EWRAM_START + 0x034))
#define REG_BUF_BG3PD (*(vu16 *)(EWRAM_START + 0x036))
#define REG_BUF_BG3X  (*(vu32 *)(EWRAM_START + 0x038))
#define REG_BUF_BG3Y  (*(vu32 *)(EWRAM_START + 0x03C))

#define REG_BUF_WIN0H  (*(vu16 *)(EWRAM_START + 0x040))
#define REG_BUF_WIN1H  (*(vu16 *)(EWRAM_START + 0x042))
#define REG_BUF_WIN0V  (*(vu16 *)(EWRAM_START + 0x044))
#define REG_BUF_WIN1V  (*(vu16 *)(EWRAM_START + 0x046))
#define REG_BUF_WININ  (*(vu16 *)(EWRAM_START + 0x048))
#define REG_BUF_WINOUT (*(vu16 *)(EWRAM_START + 0x04A))

#define REG_BUF_BLDCNT   (*(vu16 *)(EWRAM_START + 0x050))
#define REG_BUF_BLDALPHA (*(vu16 *)(EWRAM_START + 0x052))
#define REG_BUF_BLDY     (*(vu16 *)(EWRAM_START + 0x054))

// The palettes, 16 of 16 colours each; copied to PLTT where gSys.bgPalDirty and objPalDirty are set.
#define BG_PLTT_BUF  (EWRAM_START + 0x080)
#define OBJ_PLTT_BUF (EWRAM_START + 0x280)

// Palette n of those copies, as an array of 16 colours; colour 0 of BG palette 0 is the backdrop.
#define BG_PALETTE(n)  ((u16 *)(BG_PLTT_BUF + (n) * PALETTE_SIZE))
#define OBJ_PALETTE(n) ((u16 *)(OBJ_PLTT_BUF + (n) * PALETTE_SIZE))

#endif // GUARD_GBA_GBA_H
