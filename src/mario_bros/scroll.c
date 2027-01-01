/* The positions of the four backgrounds */

#include "mario_bros/scroll.h"
#include "mario_bros/main.h"

void mb_bg_scroll_to_regs(void)
{
    REG_BG0HOFS = gMb.scroll[0].x;
    REG_BG0VOFS = gMb.scroll[0].y;
    REG_BG1HOFS = gMb.scroll[1].x;
    REG_BG1VOFS = gMb.scroll[1].y;
    REG_BG2HOFS = gMb.scroll[2].x;
    REG_BG2VOFS = gMb.scroll[2].y;
    REG_BG3HOFS = gMb.scroll[3].x;
    REG_BG3VOFS = gMb.scroll[3].y;
}
