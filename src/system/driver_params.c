/* Picks one of the text printer's fonts. */

#include "global.h"
#include "system/driver_params.h"
#include "struct/text_printer.h"

/* Returns font `index` of the text printer: its glyph sets. */
u32 **get_font(u32 index)
{
    return gFonts[index];
}
