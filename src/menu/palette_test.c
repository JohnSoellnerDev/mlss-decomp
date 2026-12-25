/* A test screen for the moving palettes. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/palette_fader.h"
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

extern u8 gPaletteTestClass[];
extern u8 gPaletteTestViewClass[];
extern const u8 gHeapTagPaletteTestView[];
extern const u8 gTaskTagPaletteTestView[];
extern const u8 gHeapTagPaletteTestFader[];
extern const u8 gPaletteTestTiles[];
extern const u8 gPaletteTestMap[];
extern const u8 gPaletteTestPalette[];

/* Opens the palette test, a screen of the developers: the palettes, a cursor and a palette fader. */
struct PaletteTest *palette_test_init(struct PaletteTest *test, u8 prio, const u8 *tag)
{
    struct PaletteTestView *child;
    struct Sprite *sprite;

    task_insert(&test->task, prio, tag);
    test->task.vtable = gPaletteTestClass;
    test->loaded = 0;
    test->cursor = 0;
    test->unused24 = 0;
    test->unused22 = 0;

    child = heap_new(sizeof(struct PaletteTestView), 0, gHeapTagPaletteTestView, 0);
    task_insert(&child->task, 8, gTaskTagPaletteTestView);
    child->task.vtable = gPaletteTestViewClass;
    child->drawn = 0;
    test->toggle = child;

    test->fader = palette_fader_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagPaletteTestFader, 0), 8,
                                     gHeapTagPaletteTestFader, 16);
    test->toggle->task.parent = &test->task;

    sprites_init(0, 0, 0, 0);
    sprite = sprite_new(0, BRO_SPRITE_MARIO, 0, -1, -1, -1, -1);
    test->sprite = sprite;
    sprite_set_anim(sprite, 4, -1, NULL, 0);
    sprite_turn_on(test->sprite);
    test->sprite->flags.mode = ANIM_HOLD_LAST;
    test->sprite->x = 80;
    test->sprite->y = 120;

    CpuFastCopy(gPaletteTestTiles, BG_TILES(0, 0), 60 * PALETTE_SIZE);
    CpuFastCopy(gPaletteTestMap, BG_MAP(2), 44 * PALETTE_SIZE);
    CpuCopy32(gPaletteTestPalette, BG_PALETTE(0), PALETTE_SIZE);
    gSys.bgPalDirty = PALETTES_BELOW(8);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(1) | BGCNT_SCREENBASE(2);
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_ON;

    return test;
}

/* One frame of the palette test: Up and Down choose a palette, A starts or stops its animation, R fades
 * everything out, B switches the view on and off, START closes the test. */
void palette_test_step(struct PaletteTest *test)
{
    if (gSys.keys[0].pressed & DPAD_UP)
    {
        if (test->cursor != 7)
            test->cursor++;
    }
    else if (gSys.keys[0].pressed & DPAD_DOWN)
    {
        if (test->cursor != 0)
            test->cursor--;
    }

    if (gSys.keys[0].pressed & A_BUTTON)
    {
        if (test->loaded == 0)
        {
            palette_anim_start(test->fader, 0, test->cursor, OWN_PALETTE, ALL_PALETTES, ALL_PALETTES);
            test->shown = test->cursor;
        }
        else
        {
            palette_anim_stop(test->fader, 0, 1);
        }

        test->loaded ^= 1;
    }

    if (gSys.keys[0].pressed & R_BUTTON)
    {
        palette_fade_start(test->fader, PALETTE_FADE_OUT, RGB_BLACK, 8, BG_PALETTES_BUT_TEXT, ALL_PALETTES,
                           NULL, NULL);
    }

    if (gSys.keys[0].pressed & B_BUTTON)
        palette_test_view_toggle(test->toggle);
    if (gSys.keys[0].pressed & START_BUTTON && test != NULL)
    {
        test->task.vtable = gPaletteTestClass;
        sprites_free();
        if (test->fader != NULL)
            palette_fader_destroy(test->fader, 3);
        if (test->toggle != NULL)
            task_remove(&test->toggle->task, 3);
        task_remove(&test->task, 3);
    }
}

/* Draws the sprites of the frame. */
void palette_test_view_draw(void)
{
    u16 *oam;

    oam = gSys.oamCur;
    sprites_step_anims();
    sprites_draw();
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

void palette_test_view_toggle(struct PaletteTestView *view)
{
    view->drawn ^= 1;
}

void palette_test_destroy(struct PaletteTest *test, u32 flags)
{
    test->task.vtable = gPaletteTestClass;
    sprites_free();
    if (test->fader != NULL)
        palette_fader_destroy(test->fader, 3);
    if (test->toggle != NULL)
        task_remove(&test->toggle->task, 3);
    task_remove(&test->task, flags);
}

struct PaletteTestView *palette_test_view_init(struct PaletteTestView *view, u8 prio, const u8 *tag)
{
    task_insert(&view->task, prio, tag);
    view->task.vtable = gPaletteTestViewClass;
    view->drawn = 0;

    return view;
}
