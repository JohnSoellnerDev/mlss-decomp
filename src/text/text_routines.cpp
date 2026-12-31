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

/* Loads the text printer: its code and tables go to IWRAM. */
void load_text_routines(void)
{
    u32 driverOff;
    u32 textOff;
    u32 size;
    u8 **block;

    block = &gTileDrawRoutines;
    driverOff = tile_draw_routines_end - tile_draw;
    textOff = driverOff + (glyph_routines_end - glyph_routines);
    size = textOff + (tile_shape_routines_end - tile_rect_fill);
    *block = heap_alloc_block(0, size, "AMSF");
    CpuCopy32(tile_draw, *block, driverOff);
    text_printer_init(*block + driverOff, gFonts);
    tile_rect_fill_load(*block + textOff);
}

void free_text_routines(void)
{
    heap_free(gTileDrawRoutines);
}
