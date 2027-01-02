#ifndef GUARD_MENU_PALETTE_TEST_H
#define GUARD_MENU_PALETTE_TEST_H

#include "global.h"
#include "struct/palette_fader.h"
#include "struct/sprite.h"
#include "struct/task.h"

/* What B switches on and off in the palette test screen (PaletteTestView()) */
class PaletteTestView : public Task
{
public:
    u8 drawn;

    PaletteTestView(u8 prio, const char *tag);
    virtual void run();
    void toggle();
};

/* A test screen for palette animations (PaletteTest(), PaletteTest::run). */
class PaletteTest : public Task
{
public:
    Sprite *sprite;
    u16 loaded;   /* 1 while the palette `shown` is loaded into slot 0 of the fader */
    u16 unused22; /* these two are only cleared */
    u16 unused24;
    u8 filler26[0x46 - 0x26]; /* unknown */

    u8 cursor;                /* palette 0-7 to load */
    u8 shown;                 /* the palette that was loaded */
    u8 filler48[0x4C - 0x48]; /* unknown */

    PaletteTestView *toggle;
    PaletteFader *fader;

    PaletteTest(u8 prio, const char *tag);
    ~PaletteTest();
    virtual void run();
};

#endif /* GUARD_MENU_PALETTE_TEST_H */
