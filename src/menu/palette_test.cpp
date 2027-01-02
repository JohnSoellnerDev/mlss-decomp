/* A test screen for the moving palettes. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/palette_test.h"
#include "struct/bro_sprite.h"
#include "struct/palette_fader.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/task.h"

const u32 gPaletteTestMap[] = {
#include "data/menu/palette_test/gPaletteTestMap.inc"
};

const u32 gPaletteTestPalette[] = {
#include "data/menu/palette_test/gPaletteTestPalette.inc"
};

const u32 gPaletteTestTiles[] = {
#include "data/menu/palette_test/gPaletteTestTiles.inc"
};

PaletteTestView::PaletteTestView(u8 prio, const char *tag) : Task(prio, tag)
{
    drawn = 0;
}

/* Opens the palette test, a screen of the developers: the palettes, a cursor and a palette fader. */
PaletteTest::PaletteTest(u8 prio, const char *tag) : Task(prio, tag)
{
    loaded = 0;
    cursor = 0;
    unused24 = 0;
    unused22 = 0;

    PaletteTestView *child = new (HEAP_IWRAM, "TPAD", false) PaletteTestView(8, "TPATD");
    child->drawn = 0;
    toggle = child;
    fader = new (HEAP_IWRAM, "FADE", false) PaletteFader(8, "FADE", 16);
    toggle->parent = this;

    sprites_init(0, 0, 0, 0);
    sprite = sprite_new(0, BRO_SPRITE_MARIO, 0, -1, -1, -1, -1);
    sprite_set_anim(sprite, 4, -1, NULL, 0);
    sprite_turn_on(sprite);
    sprite->endMode = ANIM_HOLD_LAST;
    sprite->x = 80;
    sprite->y = 120;

    CpuFastCopy(gPaletteTestTiles, BG_TILES(0, 0), 60 * PALETTE_SIZE);
    CpuFastCopy(gPaletteTestMap, BG_MAP(2), 44 * PALETTE_SIZE);
    CpuCopy32(gPaletteTestPalette, BG_PALETTE(0), PALETTE_SIZE);
    gSys.bgPalDirty = 255;
    REG_BUF_BG1CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(2);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_ON;
}

PaletteTest::~PaletteTest()
{
    sprites_free();
    delete fader;
    delete toggle;
}

/* One frame of the palette test: Up and Down choose a palette, A starts or stops its animation, R fades
 * everything out, B switches the view on and off, START closes the test. */
void PaletteTest::run()
{
    /* up and down move the cursor; it stops at both ends */
    if (gSys.keys[KEY_SLOT_PAD].pressed & DPAD_UP)
    {
        if (cursor != 7)
            cursor++;
    }
    else if (gSys.keys[KEY_SLOT_PAD].pressed & DPAD_DOWN)
    {
        if (cursor != 0)
            cursor--;
    }

    /* the A button starts the animation of the palette under the cursor, or stops it */
    if (gSys.keys[KEY_SLOT_PAD].pressed & A_BUTTON)
    {
        if (loaded == 0)
        {
            fader->anim_start(0, cursor, OWN_PALETTE, ALL_PALETTES, ALL_PALETTES);
            shown = cursor;
        }
        else
        {
            fader->anim_stop(0, 1);
        }

        /* the next press of A does the other action */
        loaded ^= 1;
    }

    if (gSys.keys[KEY_SLOT_PAD].pressed & R_BUTTON)
    {
        fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK, 8, BG_PALETTES_BUT_TEXT, ALL_PALETTES, NULL, NULL);
    }

    if (gSys.keys[KEY_SLOT_PAD].pressed & B_BUTTON)
        toggle->toggle();
    if (gSys.keys[KEY_SLOT_PAD].pressed & START_BUTTON)
        delete this;
}

void PaletteTestView::toggle()
{
    drawn ^= 1;
}

/* Draws the sprites of the frame. */
void PaletteTestView::run()
{
    u16 *oam = gSys.oamCur;

    sprites_step_anims();
    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oam = gWriteOamNodes(gObjLists.oamNodes, oam);
    gSys.oamCur = oam;
}
