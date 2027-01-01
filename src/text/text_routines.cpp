/* The routines that draw text run from the heap in IWRAM. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_screen.h"
#include "effect/model_defs.h"
#include "struct/text_printer.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "text/get_font.h"
#include "text/text_printer.h"
#include "text/text_routines.h"

u8 *gTileDrawRoutines;

/* Loads the text printer: its code and tables go to IWRAM. */
void load_text_routines(void)
{
    u8 **block = &gTileDrawRoutines;
    u32 driverOff = tile_draw_routines_end - tile_draw;
    u32 textOff = driverOff + (glyph_routines_end - glyph_routines);
    u32 size = textOff + (tile_shape_routines_end - tile_rect_fill);

    *block = heap_alloc_block(HEAP_IWRAM, size, "AMSF");
    CpuCopy32(tile_draw, *block, driverOff);
    text_printer_init(*block + driverOff, gFonts);
    tile_rect_fill_load(*block + textOff);
}

void free_text_routines(void)
{
    heap_free(gTileDrawRoutines);
}
