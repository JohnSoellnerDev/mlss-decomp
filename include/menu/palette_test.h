#ifndef GUARD_MENU_PALETTE_TEST_H
#define GUARD_MENU_PALETTE_TEST_H

#include "global.h"
#include "struct/palette_fader.h"
#include "struct/sprite.h"
#include "struct/task.h"

/* What B switches on and off in the palette test screen (palette_test_view_init) */
struct PaletteTestView
{
    struct Task task;
    u8 drawn;
};

/* A test screen for palette animations (palette_test_init, palette_test_step). */
struct PaletteTest
{
    struct Task task;
    struct Sprite *sprite;
    u16 loaded;   /* 1 while the palette `shown` is loaded into slot 0 of the fader */
    u16 unused22; /* these two are only cleared */
    u16 unused24;
    u8 filler26[0x46 - 0x26];

    u8 cursor; /* palette 0-7 to load */
    u8 shown;  /* the palette that was loaded */
    u8 filler48[0x4C - 0x48];

    struct PaletteTestView *toggle;
    struct PaletteFader *fader;
};

struct PaletteTest *palette_test_init(struct PaletteTest *test, u8 prio, const u8 *tag);
void palette_test_step(struct PaletteTest *test);
void palette_test_view_draw(void);
void palette_test_view_toggle(struct PaletteTestView *view);
void palette_test_destroy(struct PaletteTest *test, u32 flags);
struct PaletteTestView *palette_test_view_init(struct PaletteTestView *view, u8 prio, const u8 *tag);

#endif /* GUARD_MENU_PALETTE_TEST_H */
