/* agbcc: -fno-builtin */
/* Party stats screen: tweens, window waves, stat numbers, OAM sprite helpers, and opening of
 * party menus. */

#include "global.h"
#include "struct/gear_row.h"
#include "struct/window_obj.h"
#include "struct/spr_flags12.h"
#include "struct/screen_view.h"
#include "struct/view_owner.h"
#include "struct/sys_view.h"
#include "struct/party_state.h"
#include "struct/sys.h"
#include "struct/party_member.h"
#include "struct/tile_info.h"
#include "ram_routines.h"
#include "gfx/sprite_parts.h"
#include "menu/menu_objects.h"
#include "menu/party_overview.h"
#include "menu/party_stats.h"
#include "menu/screen_redraw.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "menu/draw_sprite_inline.h"
#include "structs.h"
#include "menu/char_menu.h"
#include "system/save_game.h"

extern struct Sys gSys;

// A sprite a menu screen moves around (ScreenView.tweens[12], 0x40 bytes each).
struct TweenEntry
{
    struct SpriteObj *sprite;
    // 0x04-0x13: copy of the sprite's drawing state (unknown_thumb_08121e42)
    u16 savedX;
    u16 savedY;
    u16 savedAttr2; // tile | (palette + 1) << 12
    u16 savedUnkA; // copy of unk3A
    u8 savedUnk24;
    u8 savedUnk25;
    u8 savedUnk3D;
    u8 savedUnk20;
    u16 savedBits; // struct TweenSavedBits16 / TweenSavedBits8
    u16 savedUnkE;
    s32 x; // position, 24.8 fixed point
    s32 y;
    s32 startX;
    s32 startY;
    s32 endX;
    s32 endY;
    s16 velX; // per-frame step in velocity mode
    s16 velY;
    u16 frame;
    u16 duration; // frames from start to end in interpolate mode
    u8 angle; // direction of travel, 256 steps (tween_move_to)
    u8 filler35;
    u16 unk36;
    u16 unk38;
    u16 unk3A;
    u8 flags3C; // struct TweenFlags
    u8 unk3D;
    u8 filler3E[2];
};

// TweenEntry.flags3C
struct TweenFlags
{
    u8 active : 1; // drawn each frame; its sprite's slots are released while clear
    u8 mode : 2; // 0: idle, 2: interpolate start->end over duration, else: step by vel until end
    u8 rest : 5;
} __attribute__((packed));

// A TweenEntry seen through the bitfields of its savedBits, read and written
// as a halfword
struct TweenSavedBits16
{
    u8 filler0[0x10];
    u16 active : 1; // TweenFlags.active
    u16 flag12_4 : 1; // SpriteObj.flags12 bit 4
    u16 flag11_6 : 1; // SpriteObj.flags11 bit 6
    u16 bits1F_0 : 2; // the four 2-bit fields of SpriteObj.bits1F
    u16 bits1F_2 : 2;
    u16 bits1F_4 : 2;
    u16 bits1F_6 : 2;
};

// The same, written a byte at a time
struct TweenSavedBits8
{
    u8 filler0[0x10];
    u8 active : 1;
    u8 flag12_4 : 1;
    u8 flag11_6 : 1;
    u8 bits1F_0 : 2;
    u8 bits1F_2 : 2;
    u16 bits1F_4 : 2;
    u8 bits1F_6 : 2;
};

struct StatsCtx
{
    u8 filler0[0x20];
    void *sub20;
    u8 filler24[0x30 - 0x24];
    void *sprite30;
    u8 filler34[0x156 - 0x34];
    u8 flag156; // 1 while the palette fade started by start_sub_obj runs
    u8 filler157;
    struct TweenEntry *tweens;
    u8 filler15C[0x17E - 0x15C];
    u16 displayShadow17E;
};

struct SpriteObj
{
    u16 oam0; // x
    u16 oam1; // y
    u8 filler4[0xE - 4];
    u16 unkE;
    u8 filler10;
    u8 flags11; // struct SprFlags11Word
    u8 flags12; // struct SprFlags12 / SprFlags12Word
    u8 filler13[0x16 - 0x13];
    u16 tile16;
    u8 filler18[0x1E - 0x18];
    u8 palette1E; // low 4 bits: palette
    u8 bits1F; // struct SprBits1F
    u8 unk20;
    u8 filler21[0x24 - 0x21];
    u8 unk24;
    u8 unk25;
};

struct SprFlags11Word
{
    u32 b0_5 : 6;
    u32 b6 : 1;
    u32 b7 : 1;
} __attribute__((packed));

struct SprFlags12Word
{
    u32 b0_3 : 4;
    u32 b4 : 1;
    u32 b5_7 : 3;
} __attribute__((packed));

struct SprBits1F
{
    u32 f0 : 2;
    u32 f2 : 2;
    u32 f4 : 2;
    u32 f6 : 2;
} __attribute__((packed));

struct SlideObj
{
    u8 filler0[0xC];
    u8 state;
};

// ScreenView.mode: which page of the screen is shown, named after the function
// that draws it.
enum ScreenMode
{
    SCREEN_MODE_PARTY_OVERVIEW = 0,
    SCREEN_MODE_CURSOR_ROW = 1,
    SCREEN_MODE_SCROLL_LIST = 2,
    SCREEN_MODE_MEMBER_STATUS = 3,
    SCREEN_MODE_GRID = 4,
};

// SlideObj.state: odd while the slider moves, even while it rests.
enum SlideState
{
    SLIDE_MOVE_LEFT = 1,
    SLIDE_MOVE_RIGHT = 3,
};

extern u16 gUnk_02000008;
extern u8 gUnk_03000C80[];
extern u32 gUnk_03000FE4;
extern const u8 gWindowChildClass[];


// One OAM entry (attributes 0-2 and the affine parameter), as draw_number_tiles writes it
struct OamAttrs
{
    u32 y : 8;
    u32 affineMode : 2;
    u32 objMode : 2;
    u32 mosaic : 1;
    u32 bpp : 1;
    u32 shape : 2;
    u32 x : 9;
    u32 matrixNum : 5;
    u32 size : 2;
    u16 tileNum : 10;
    u16 priority : 2;
    u16 paletteNum : 4;
    u16 affineParam;
};

// First digit tile of each digit font (draw_decimal_sprites flags & 3)
struct DigitTileBases
{
    u32 tile[3];
};
extern const struct DigitTileBases gDigitTileBases;

extern u8 *gParty;
extern u16 gUnk_02000044[];
extern const u16 gScreenLangTileTable[];
extern u8 *gUnk_03000FC0;
struct ObjListRootX
{
    u8 filler0[0x3C];
    u32 root;
};
extern struct ObjListRootX gUnk_0203FFB8;
extern u32 (*gUnk_03000D48)();
extern u32 (*gUnk_03000D4C)();

u32 test_flag(u8 *table, u8 *tableB, u16 id);
void *memcpy(void *dst, const void *src, unsigned long n);
extern const u8 gTimeTemplate[];

/* draw_sprite, inlined where it's called with constants: writes one OAM entry and returns the
 * next one, unless the sprite is entirely above the screen (y negative and below its height
 * from gTimeTemplate[shape][size]). */
static inline u16 *draw_sprite_inline_u(u16 *oam, s16 x, u16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio, u8 palette, u8 flipH, u8 flipV)
{
    u8 heights[3][4];
    u16 attrY;
    u16 attrX;
    u8 flip;

    memcpy(heights, gTimeTemplate, sizeof(heights));
    if ((s16)y < 0 && (s16)y < heights[shape][size])
        return oam;
    attrY = y & 0xFF;
    attrX = x & 0x1FF;
    flip = flipV << 4 | flipH << 3;
    oam[0] = attrY | (shape << 14 | mode << 10);
    oam[1] = attrX | (size << 14 | flip << 9);
    oam[2] = (palette << 12 | prio << 10) | tile;
    oam += 4;
    return oam;
}

extern const u8 gWindowWaveTable[];
extern u16 gUnk_02000050[];
extern u16 gUnk_02000052;
extern u16 gUnk_02000012;
/* One frame of the screen's window wave (drawn while waveFlag is set). The I/O register shadows at
   0x02000000 get: WIN0V (gUnk_02000044) top = gWindowWaveTable[frame of waveSrc] down to line 160;
   every 5th frame BLDALPHA (gUnk_02000052) one more step of EVB (blendHi, up to 8); and BG0VOFS
   (gUnk_02000012) 0xE0, which after 16 frames speeds up on a parabola. After 26 frames the wave
   ends: BG0CNT (gUnk_02000008) = 0x1A08 and BLDCNT/BLDALPHA (gUnk_02000050) cleared. Returns the
   frame mod 5. */
u32 screen_wave_frame(struct ScreenView *screen)
{
    u8 wave[20];
    s32 scroll_y;
    u8 *frame;
    u8 *counter;
    u16 *blend;
    u16 win0v;
    u32 step;
    register u32 phase asm("r0");

    memcpy(wave, gWindowWaveTable, 0x14);
    scroll_y = 0xE0;
    frame = screen->waveSrc + 0x23;
    win0v = (wave[*frame] << 8) | 0xA0;
    *gUnk_02000044 = win0v;
    step = *frame;
    step %= 5;
    phase = step;
    if ((u8)step == 0)
    {
        counter = &screen->blendHi;
        if (++*counter > 8)
            *counter = 8;
        gUnk_02000052 = (*counter << 8) | screen->blendLo;
    }
    counter = &screen->waveTimer;
    if (++*counter > 0x10)
    {
        scroll_y = (*counter - 0x10) * (*counter - 0x10) + 0xE0;
        if (scroll_y > 0x60 && *counter > 0x1A)
        {
            screen->waveActive = 0;
            gUnk_02000008 = 0x1A08;
            scroll_y = 0;
            blend = gUnk_02000050;
            *blend++ = 0;
            *blend = 0;
        }
    }
    gUnk_02000012 = scroll_y;
    return phase;
}

u16 arc_tan2(s16 y, s16 x);
void tween_move_to(screen, index, mode, relative, x, y, speed)
    struct ScreenView *screen;
    u8 index;
    u32 mode;
    u32 relative;
    s32 x;
    s32 y;
    u16 speed;
{
    s32 dx;
    s32 dy;
    s32 dxPixels;
    s32 dyPixels;
    s32 angle;
    u32 spd = speed;

    x <<= 8;
    y <<= 8;
    if (relative == 1)
    {
        x += screen->tweens[index].x;
        y += screen->tweens[index].y;
    }
    screen->tweens[index].startX = screen->tweens[index].x;
    screen->tweens[index].startY = screen->tweens[index].y;
    screen->tweens[index].endX = x;
    screen->tweens[index].endY = y;
    dx = screen->tweens[index].endX - screen->tweens[index].startX;
    dy = screen->tweens[index].startY - screen->tweens[index].endY;
    dxPixels = dx / 0x100;
    dyPixels = dy / 0x100;
    if (dx < -0x1000 || dx > 0x1000 || dy < -0x1000 || dy > 0x1000)
    {
        dx = dxPixels;
        dy = dyPixels;
    }
    angle = arc_tan2(dy, dx);
    screen->tweens[index].angle = angle / 0x100 + ((angle / 0x80) & 1);
    if (mode == 1)
    {
        u16 s;
        s32 vel;
        s16 v;

        if ((s16)spd == 0)
            s = screen->tweens[index].unk3A;
        else
            s = spd;
        vel = (s16)s;
        v = (gSineTable[screen->tweens[index].angle] * vel) / 0x4000 + (((gSineTable[screen->tweens[index].angle] * vel) / 0x2000) & 1);
        screen->tweens[index].velX = v;
        v = -((gCosineTable[screen->tweens[index].angle] * vel) / 0x4000 + (((gCosineTable[screen->tweens[index].angle] * vel) / 0x2000) & 1));
        screen->tweens[index].velY = v;
        screen->tweens[index].unk36 = screen->tweens[index].velX;
        screen->tweens[index].unk38 = screen->tweens[index].velY;
    }
    else
    {
        s32 vel;

        screen->tweens[index].duration = spd;
        vel = (s16)((MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dxPixels * dxPixels + dyPixels * dyPixels) << 8) / screen->tweens[index].duration);
        screen->tweens[index].unk36 = (gSineTable[screen->tweens[index].angle] * vel) / 0x4000;
        screen->tweens[index].unk38 = -((gCosineTable[screen->tweens[index].angle] * vel) / 0x4000);
    }
    do
    {
        screen->tweens[index].frame = 0;
    } while (0);
    ((struct TweenFlags *)&screen->tweens[index].flags3C)->mode = mode;
}

/*
 * Advances one of the screen's tweens by a frame. Mode 2 (interpolate) moves from start to end over
 * `duration` frames; any other active mode moves by its velocity, and each axis stops at its end once it
 * gets there. Returns 1 when the tween has just finished, 0 while it is still moving, and 0xFF when it is
 * idle (no mode set).
 */
u8 tween_step(struct ScreenView *screen, u8 index)
{
    u8 done;

    if ((screen->tweens[index].flags3C & 1) && (screen->tweens[index].flags3C & 6))
    {
        screen->tweens[index].frame++;
        if ((screen->tweens[index].flags3C & 6) == 4)
        {
            screen->tweens[index].x = screen->tweens[index].startX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((screen->tweens[index].endX - screen->tweens[index].startX) * screen->tweens[index].frame, screen->tweens[index].duration);
            screen->tweens[index].y = screen->tweens[index].startY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((screen->tweens[index].endY - screen->tweens[index].startY) * screen->tweens[index].frame, screen->tweens[index].duration);
            screen->tweens[index].sprite->oam0 = screen->tweens[index].x / 256;
            screen->tweens[index].sprite->oam1 = screen->tweens[index].y / 256;
            if (screen->tweens[index].frame >= screen->tweens[index].duration)
            {
                screen->tweens[index].duration = 0;
                screen->tweens[index].unk36 = 0;
                screen->tweens[index].unk38 = 0;
                ((struct TweenFlags *)&screen->tweens[index].flags3C)->mode = 0;
                return 1;
            }
        }
        else
        {
            screen->tweens[index].x += screen->tweens[index].velX;
            screen->tweens[index].y += screen->tweens[index].velY;
            screen->tweens[index].sprite->oam0 = screen->tweens[index].x / 256;
            screen->tweens[index].sprite->oam1 = screen->tweens[index].y / 256;
            done = 0;
            if ((screen->tweens[index].endX >= screen->tweens[index].startX && screen->tweens[index].endX - 0x100 <= screen->tweens[index].x)
                || (screen->tweens[index].endX <= screen->tweens[index].startX && screen->tweens[index].endX + 0x100 >= screen->tweens[index].x))
            {
                screen->tweens[index].x = screen->tweens[index].endX;
                screen->tweens[index].sprite->oam0 = screen->tweens[index].x / 256;
                done = 1;
            }
            if ((screen->tweens[index].endY >= screen->tweens[index].startY && screen->tweens[index].endY - 0x100 <= screen->tweens[index].y)
                || (screen->tweens[index].endY <= screen->tweens[index].startY && screen->tweens[index].endY + 0x100 >= screen->tweens[index].y))
            {
                screen->tweens[index].y = screen->tweens[index].endY;
                screen->tweens[index].sprite->oam1 = screen->tweens[index].y / 256;
                done |= 2;
            }
            if (done == 3)
            {
                screen->tweens[index].duration = 0;
                screen->tweens[index].unk36 = 0;
                screen->tweens[index].unk38 = 0;
                ((struct TweenFlags *)&screen->tweens[index].flags3C)->mode = 0;
                return 1;
            }
        }
    }
    return (screen->tweens[index].flags3C & 6) == 0 ? 0xFF : 0;
}

// Copies the drawing state of each of the screen's 12 tweens' sprites (position,
// tile and palette, flag bits) into the tween's saved fields.
void unknown_thumb_08121e42(struct ScreenView *screen)
{
    s32 i;
    u8 bits;

    for (i = 0; i < 12; i++)
    {
        if (screen->tweens[i].unk3D != 0)
        {
            screen->tweens[i].savedX = screen->tweens[i].sprite->oam0;
            screen->tweens[i].savedY = screen->tweens[i].sprite->oam1;
            screen->tweens[i].savedAttr2 = ((((u32)screen->tweens[i].sprite->palette1E << 28) >> 16) + 0x1000) | screen->tweens[i].sprite->tile16;
            screen->tweens[i].savedUnkA = screen->tweens[i].unk3A;
            screen->tweens[i].savedUnk24 = screen->tweens[i].sprite->unk24;
            screen->tweens[i].savedUnk25 = screen->tweens[i].sprite->unk25;
            screen->tweens[i].savedUnk3D = screen->tweens[i].unk3D;
            screen->tweens[i].savedUnk20 = screen->tweens[i].sprite->unk20;
            ((struct TweenSavedBits8 *)&screen->tweens[i])->active = ((struct TweenFlags *)&screen->tweens[i].flags3C)->active;
            ((struct TweenSavedBits16 *)&screen->tweens[i])->flag12_4 = ((struct SprFlags12Word *)&screen->tweens[i].sprite->flags12)->b4;
            ((struct TweenSavedBits16 *)&screen->tweens[i])->flag11_6 = ((struct SprFlags11Word *)&screen->tweens[i].sprite->flags11)->b6;
            bits = ((struct SprBits1F *)&screen->tweens[i].sprite->bits1F)->f0 & 3;
            ((struct TweenSavedBits8 *)&screen->tweens[i])->bits1F_0 = bits;
            bits = ((struct SprBits1F *)&screen->tweens[i].sprite->bits1F)->f2 & 3;
            ((struct TweenSavedBits8 *)&screen->tweens[i])->bits1F_2 = bits;
            ((struct TweenSavedBits16 *)&screen->tweens[i])->bits1F_4 = ((struct SprBits1F *)&screen->tweens[i].sprite->bits1F)->f4 & 3;
            bits = ((struct SprBits1F *)&screen->tweens[i].sprite->bits1F)->f6 & 3;
            ((struct TweenSavedBits8 *)&screen->tweens[i])->bits1F_6 = bits;
            screen->tweens[i].savedUnkE = screen->tweens[i].sprite->unkE;
        }
    }
}

#define SYS_VIEW ((struct SysView *)&gSys)

/* Draws the level of both brothers (party entries 0x3C bytes apart). */
static inline u32 bro_levels_draw(u32 oam)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        oam = draw_decimal_sprites(8, gParty[0x30 + i * 0x3C], oam, 0xA8 - i * 0x60, 0x38, 2, -1, -1);
    }
    return oam;
}

// Per-frame update of the menu screen: steps transitions, slides the slider,
// repositions the current page's sprites, then draws the page into OAM.
void screen_view_update(struct ViewOwner *owner)
{
    struct ScreenView *screen;
    u16 langTiles[5];
    u32 oam;
    s32 i;
    s32 j;
    s32 k;
    u32 flag222a;
    u32 flag220;
    u32 flag222b;

    memcpy(langTiles, gScreenLangTileTable, 0xA);
    screen = owner->screen;
    oam = SYS_VIEW->oam880;
    if (screen->state <= 4)
    {
        return;
    }
    if (screen->transActive != 0)
    {
        menu_transition_step((struct MenuScreen *)screen);
    }
    if (screen->transPending != 0)
    {
        screen_pending_redraw((struct MenuScreen *)screen);
    }
    if (!gSys.oamHold)
    {
        if (screen->slide->state == SLIDE_MOVE_LEFT)
        {
            if (!(screen->cursor->flags12 & 0x20))
            {
                obj_release_slots((struct ObjNode *)screen->cursor);
            }
            obj_release_slots((struct ObjNode *)screen->sideL);
            obj_release_slots((struct ObjNode *)screen->sideR);
            screen->slider->oam1 -= screen->slideStep;
            if (screen->slideMin > (s16)screen->slider->oam1)
            {
                screen->slider->oam1 = screen->slideMin;
            }
        }
        else if (screen->slide->state == SLIDE_MOVE_RIGHT)
        {
            obj_release_slots((struct ObjNode *)screen->cursor);
            obj_release_slots((struct ObjNode *)screen->sideL);
            obj_release_slots((struct ObjNode *)screen->sideR);
            screen->slider->oam1 += screen->slideStep;
            if (screen->slideMax < (s16)screen->slider->oam1)
            {
                screen->slider->oam1 = screen->slideMax;
            }
        }

        if (screen->transActive != 0)
        {
            switch (screen->mode)
            {
            case SCREEN_MODE_CURSOR_ROW:
                screen->cursor->oam0 = 0x4E;
                screen->cursor->oam1 = screen->values[screen->index] * 0xB + 0xC;
                if (screen->flagsTbl[screen->index] != 0)
                {
                    sprite_update_cd0((struct ObjNode *)screen->cursor);
                }
                screen->sideL->oam0 = 0x84;
                screen->sideR->oam0 = 0x14;
                screen->sideL->oam1 = 0x7C;
                screen->sideR->oam1 = 0x7C;
                sprite_update_cd0((struct ObjNode *)screen->sideL);
                sprite_update_cd0((struct ObjNode *)screen->sideR);
                break;
            case SCREEN_MODE_SCROLL_LIST:
                obj_load_record(screen->item, screen->page + 1, 0, 0, 0);
                sprite_update_cd0(screen->item);
                screen->cursor->oam0 = 0x68;
                flag222a = test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222);
                flag220 = test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220);
                flag222b = test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222);
                {
                    s32 left = 0x2C;

                    screen->cursor->oam1 = left - (u8)flag222a * 8 - (u8)flag220 * 16 + screen->category * (0x20 - (u8)flag222b * 8);
                }
                sprite_update_cd0((struct ObjNode *)screen->cursor);
                break;
            case SCREEN_MODE_MEMBER_STATUS:
                obj_load_record(screen->item, screen->member + 1, 0, 0, 0);
                sprite_update_cd0(screen->item);
                break;
            case SCREEN_MODE_GRID:
                for (i = 0; i < 2; i++)
                {
                    if (screen->texts[i] != 0)
                    {
                        sprite_update_cd0(screen->texts[i]);
                    }
                }
                if (screen->objE != 0)
                {
                    sprite_update_cd0(screen->objE);
                }
                for (j = 0; j < 4; j++)
                {
                    if (screen->four[j] != 0)
                    {
                        sprite_update_cd0(screen->four[j]);
                    }
                }
                for (k = 0; k < 7; k++)
                {
                    if (screen->seven[k] != 0)
                    {
                        sprite_update_cd0(screen->seven[k]);
                    }
                }
                if (screen->pick != 0xFF)
                {
                    setup_obj_10bc((struct ObjNode *)screen->cursor, 7, langTiles[gSys.lang], 1, -1, -1, -1, -1);
                    obj_load_record((struct RecObj *)screen->cursor, screen->pick, -1, (void (*)(void *, s32))0, 0);
                    sprite_update_cd0((struct ObjNode *)screen->cursor);
                    screen->cursor->oam0 = 0xDA;
                    screen->cursor->oam1 = 0xA;
                }
                break;
            case SCREEN_MODE_PARTY_OVERVIEW:
                if (screen->cursor->tile16 == (langTiles[gSys.lang] & 0xFFF)
                    && screen->pick != 0xFF)
                {
                    setup_obj_10bc((struct ObjNode *)screen->cursor, 5, 0x6000, 1, -1, -1, -1, -1);
                }
                obj_load_record((struct RecObj *)screen->cursor, 0, -1, (void (*)(void *, s32))0, 0);
                screen->cursor->oam0 = 0x18;
                screen->cursor->oam1 = screen->cursorIdx * 0x18 + 0x46 - screen->count * 8;
                sprite_update_cd0((struct ObjNode *)screen->cursor);
                ((struct SprFlags12 *)&screen->cursor->flags12)->b4 = 0;
                ((struct SprFlags12 *)&screen->cursor->flags12)->mode = 0;
                screen->sideL->oam0 = 0xCC;
                screen->sideR->oam0 = 0x6C;
                screen->sideL->oam1 = 0x50;
                screen->sideR->oam1 = 0x50;
                sprite_update_cd0((struct ObjNode *)screen->sideL);
                sprite_update_cd0((struct ObjNode *)screen->sideR);
                ((struct SprFlags12 *)&screen->slider->flags12)->b4 = 0;
                break;
            }
        }

        if (screen->mode == SCREEN_MODE_PARTY_OVERVIEW && !(screen->slide->state % 2) && screen->waveFlag == 0)
        {
            oam = bro_levels_draw(oam);
        }
        if (screen->mode == SCREEN_MODE_CURSOR_ROW && !(screen->slide->state % 2))
        {
            oam = obj_draw_list((struct ListWindow *)screen, oam);
        }
        if (screen->mode == SCREEN_MODE_GRID && !(screen->slide->state % 2))
        {
            oam = screen_helpers_obj_draw_grid((struct GridWindow *)screen, oam);
        }
        if (screen->entryMark != 0xFF)
        {
            for (j = 0; j < 12; j++)
            {
                if (screen->tweens[j].sprite != 0)
                {
                    if (screen->tweens[j].flags3C & 1)
                    {
                        sprite_update_cd0((struct ObjNode *)screen->tweens[j].sprite);
                    }
                    else
                    {
                        obj_release_slots((struct ObjNode *)screen->tweens[j].sprite);
                    }
                }
            }
        }

        update_obj_list();
        obj_list_pass_0a8c();
        gUnk_03000D48(gUnk_0203FFB8.root, gUnk_0203FFB8.root + 0xA14);
        oam = gUnk_03000D4C(gUnk_0203FFB8.root, oam);
        if (!(screen->slide->state % 2))
        {
            switch (screen->mode)
            {
            case SCREEN_MODE_PARTY_OVERVIEW:
                oam = draw_party_overview((u8 *)screen, oam);
                break;
            case SCREEN_MODE_CURSOR_ROW:
                oam = draw_cursor_row((struct ListWindow *)screen, oam);
                break;
            case SCREEN_MODE_SCROLL_LIST:
                oam = obj_draw_scroll_list((struct ScrollWindow *)screen, oam);
                break;
            case SCREEN_MODE_MEMBER_STATUS:
                oam = draw_member_status_page((struct StatusScreen *)screen, oam);
                break;
            }
        }
        SYS_VIEW->oam880 = oam;
    }
    if (screen->waveFlag != 0)
    {
        screen_wave_frame(screen);
    }
}

/* Fills the w x h block of tiles at (x, y) of a 64-byte-wide tilemap, in pixels /8. With mode 0 every
 * cell gets 0; otherwise the cells get start, start+1, ... in row order. */
void unknown_thumb_081225d0(void *unused, u16 *map, s32 x, s32 y, s32 w, s32 h, u16 start, u8 mode)
{
    u16 i;
    u16 j;
    u16 *row;

    x = x >> 3;
    y = y >> 3;
    w = w + x;
    h = h + y;

    for (i = y; i < h; i++)
    {
        for (j = x; j < w; j++)
        {
            row = (u16 *)((u32)(i << 6) + (u32)map);
            if (mode == 0)
            {
                row[j] = mode;
            }
            else
            {
                row[j] = start++;
            }
        }
    }
}

/* Returns the 4bpp tile number (0-1023, 32 bytes each) of VRAM address addr, relative to the char base block that BG0CNT selects. Same as vram_tile_index in code_08128B60.c. */
u32 sub_08122654(u32 unused, u32 addr)
{
    return ((addr - ((gUnk_02000008 & 0xC) << 12)) << 17) >> 22;
}

/* Releases the object slots held by the stats screen's sprite (ctx->sprite30). */
void release_obj_slots(struct StatsCtx *ctx)
{
    obj_release_slots(ctx->sprite30);
}

/* Refreshes the stats screen's sprite (ctx->sprite30) with its current state. */
void update_sprite_obj(struct StatsCtx *ctx)
{
    sprite_update_cd0(ctx->sprite30);
}

/* Stub that always returns 0 (false / no action). */
u32 stub_return_0(struct ObjList *list)
{
    return 0;
}

/* Loads animation record animId, at frame cell, into the sprite of tween slot tweenIndex. */
void set_tween_anim(struct StatsCtx *ctx, u8 tweenIndex, u32 animId, s32 cell)
{
    obj_load_record((struct RecObj *)ctx->tweens[tweenIndex].sprite, animId, cell, (void (*)(void *, s32))0, 0);
}

/* Makes sure tween slot idx has a sprite for spriteId (bank = (spriteId >> 12) - 1). A missing sprite is created
 * and loads record 0; an existing one is set up again for spriteId. */
void ensure_tween_sprite(struct StatsCtx *ctx, u8 idx, s32 spriteId)
{
    struct TweenEntry *entry = &ctx->tweens[idx];
    void *sprite = entry->sprite;

    if (sprite == 0)
    {
        void *created = create_obj_de4((spriteId >> 12) - 1, spriteId, 1, -1, -1, -1, -1);
        entry->sprite = created;
        obj_load_record(created, 0, -1, 0, (u32)sprite);
    }
    else
    {
        setup_obj_10bc(sprite, (spriteId >> 12) - 1, spriteId, 1, -1, -1, -1, -1);
    }
}

/* Returns 1 when the unpack queue is empty (gUnk_03000C80 is the number of jobs waiting in it), else 0. */
u32 unknown_thumb_08122714(void)
{
    if (gUnk_03000C80[0] == 0)
    {
        return 1;
    }
    return 0;
}

/* Gives stats tween `index` a sprite for resource id `resourceId` (bits 12-15: bank + 1, bits 0-11: entry). */
void sub_08122730(struct StatsCtx *stats, u8 index, s32 resourceId)
{
    stats->tweens[index].sprite = (struct SpriteObj *)create_obj_de4((resourceId >> 12) - 1, resourceId, 1, -1, -1, -1, -1);
}

/* Checks the palette fade that start_sub_obj started (flag156). Returns 1 while
 * sub_obj_running still reports it busy; once it has finished, clears flag156 and returns 0. */
u8 sub_08122768(struct StatsCtx *ctx)
{
    u32 busy;

    if ((u8)sub_obj_running(ctx->sub20) != 0)
    {
        busy = 1;
    }
    else
    {
        ctx->flag156 = 0;
        busy = 0;
    }
    return busy;
}

/* Starts the stats screen's sub-object: fades its palette out to the fade colour over 8 frames on all
 * BG and OBJ rows (mode 4 = PALETTE_FADE_OUT), and marks the context as running (flag156). */
void start_sub_obj(struct StatsCtx *ctx)
{
    sub_08115F54(ctx->sub20, 4 /* PALETTE_FADE_OUT */, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
    ctx->flag156 = 1;
}

// Starts the stats screen's sub-object display: flags every palette bank for reload (gSys +0x884 = -1),
// fades the sub-object's palette back in from colour 0 over 8 frames on all BG and OBJ rows, writes the
// saved display word to 0x02000000 and marks the context as running.
void start_sub_obj_display(struct StatsCtx *ctx)
{
    u32 paletteReloadOff = 0x884;

    *(s32 *)(((u8 *)&gSys) + paletteReloadOff) = -1;
    sub_08115F54(ctx->sub20, 0, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
    *(vu16 *)0x02000000 = ctx->displayShadow17E;
    ctx->flag156 = 1;
}

/* Sets one entry of the window-V shadow (gUnk_02000044, 16-bit per scanline index) from a signed value.
 * Zero or negative stores the magnitude alone; positive packs the window edges as (0xA0 - magnitude) on top
 * and 0xA0 (the bottom of the 160-line screen) below. */
void unknown_thumb_08122818(void *unused, s16 value, u8 index)
{
    s32 absValue = value;
    u16 magnitude;

    if (value < 0)
    {
        absValue = -value;
    }
    magnitude = absValue;
    if (value <= 0)
    {
        ((u16 *)gUnk_02000044)[index] = magnitude;
    }
    else
    {
        u32 off = index << 1;
        register u32 base asm("r1") = (u32)gUnk_02000044;
        u16 *p = (u16 *)(off + base);
        u32 w;

        w = ((0xA0 - magnitude) << 8) | 0xA0;
        *p = w;
    }
}

/* Draw callback for the brothers' level numbers. The screen argument is unused; the sprites go
   into the OAM list at oam, and the next free OAM index is returned. */
u32 draw_bro_levels(void *unused, u32 oam)
{
    return bro_levels_draw(oam);
}

/* HBlank interrupt: stops DMA0, then restarts it to write the window value at gUnk_03000FE4 into WIN0H (0x04000040) on every line (repeat, destination fixed). */
void window_irq_callback(void)
{
    vu32 *dma = (vu32 *)REG_ADDR_DMA0SAD;
    vu16 *cntH = (vu16 *)REG_ADDR_DMA0CNT_H;

    *cntH = 0;
    dma[0] = gUnk_03000FE4;
    dma[1] = 0x04000040;
    dma[2] = 0xA2400001;
}

/* Adds a window child to the task list at priority kind, gives it the window child class and returns it. */
struct WindowObj *sub_081228E4(struct WindowObj *window, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)window, kind, data);
    window->cls18 = gWindowChildClass;
    return window;
}

u32 draw_decimal_sprites(u32 flags, u32 value, u32 oam, u32 x, u32 y, u32 width, u32 palette, u32 spacing)
{
    u8 fl = flags;
    u16 left = x;
    u16 top = y;
    u16 w = width;
    u16 count;
    u8 step;
    s32 i;
    s32 pad;
    s32 half;
    u32 attr0;

    count = decimal_digits(value);
    if (spacing == -1)
        step = 8;
    else
        step = spacing;
    i = 0;
    if (i < count)
    {
        pad = (w - count) * step;
        half = pad >> 1;
        attr0 = 0x8000;
        attr0 |= top;
        do
        {
            s32 place = 1;
            struct DigitTileBases bases = gDigitTileBases;
            u16 px = left + i * step;
            s32 j;
            u16 tile;
            u32 pal;
            u32 attr2;

            if (w != count)
            {
                switch (fl & 0x18)
                {
                case 0x10:
                    px += pad;
                    break;
                case 8:
                    px += half;
                    break;
                }
            }
            for (j = 0; j < count - i - 1; j++)
                place *= 10;
            tile = bases.tile[fl & 3] + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(value, place) * 2 + 0x20;
            value -= MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(value, place) * place;
            if (palette != -1)
                pal = (u8)palette;
            else if (fl & 4)
                pal = 4;
            else
            {
                u8 bit = fl & 2;

                pal = bit != 0;
            }
            ((u16 *)oam)[0] = attr0;
            ((u16 *)oam)[1] = px;
            attr2 = pal << 12;
            attr2 |= 0x400;
            attr2 |= tile;
            ((u16 *)oam)[2] = attr2;
            oam += 8;
            i++;
        } while (i < count);
    }
    return oam;
}

/*
 * Draws a decimal number as one OAM sprite per digit, starting at (x, y) and 8 pixels apart. The
 * number is shown in a field of `width` digits: flag 0x10 right-aligns it in that field, 0x08 centres it.
 * Flag 1 picks the second tile set (0x35 instead of 0x21) and flag 4 the palette 4. Returns the digit count.
 */
u8 draw_number_tiles(u8 flags, s32 value, struct OamAttrs *oam, u16 x, u16 y, u16 width)
{
    u16 digits;
    s32 i;
    u8 digitWidth = 8;

    digits = decimal_digits(value);
    for (i = 0; i < digits; i++)
    {
        s32 placeValue = 1;
        s32 j;

        oam->y = y;
        oam->objMode = 0;
        oam->bpp = 0;
        oam->shape = 2;
        oam->x = x + i * digitWidth;
        if (width != digits)
        {
            switch (flags & 0x18)
            {
            case 0x10:
                oam->x += (width - digits) * 8;
                break;
            case 8:
                oam->x += ((width - digits) * 8) >> 1;
                break;
            }
        }
        oam->size = 0;
        for (j = 0; j < digits - i - 1; j++)
            placeValue *= 10;
        if (flags & 1)
            oam->tileNum = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(value, placeValue) * 2 + 0x35;
        else
            oam->tileNum = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(value, placeValue) * 2 + 0x21;
        value -= MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(value, placeValue) * placeValue;
        oam->priority = 1;
        if (flags & 4)
            oam->paletteNum = 4;
        else
            oam->paletteNum = 0;
        oam++;
    }
    return digits;
}

/* Draws a save slot's play time as hh:mm (hours capped at 99, minutes at 59, both padded to two
   digits) with the slot's value (its unkA8) drawn before the clock. Returns the OAM cursor. */
u16 *text_sprites_b(u16 *oam, u8 hours, u8 minutes, u16 value)
{
    oam = (u16 *)draw_decimal_sprites(0x10, value, (u32)oam, 0x88, 0x28, 4, -1, 7);
    if (hours > 99)
        oam = (u16 *)draw_decimal_sprites(2, 99, (u32)oam, 0xBA, 0x28, 1, -1, -1);
    else
    {
        if (hours < 10)
            oam = (u16 *)draw_decimal_sprites(2, 0, (u32)oam, 0xBA, 0x28, 1, -1, -1);
        oam = (u16 *)draw_decimal_sprites(0x12, hours, (u32)oam, 0xBA, 0x28, 2, -1, 6);
    }
    if (minutes > 59)
        oam = (u16 *)draw_decimal_sprites(2, 59, (u32)oam, 0xC8, 0x28, 1, -1, -1);
    else
    {
        if (minutes < 10)
            oam = (u16 *)draw_decimal_sprites(2, 0, (u32)oam, 0xC8, 0x28, 1, -1, -1);
        oam = (u16 *)draw_decimal_sprites(0x12, minutes, (u32)oam, 0xC8, 0x28, 2, -1, 6);
    }
    oam = draw_sprite_inline(oam, 0xC5, 0x28, 0, 2, 0, 0x4A, 2, 1, 0, 0);
    oam = draw_sprite_inline(oam, 0x7C, 0x20, 0, 1, 3, 0xAC, 2, 1, 0, 0);
    oam = draw_sprite_inline(oam, 0xBC, 0x20, 0, 0, 2, 0xCC, 2, 1, 0, 0);
    return oam;
}

/* Draws the status icon for each of the two party members (column i, 0x28
   apart): a set flag picks the highlighted tile and palette 3 instead of
   tile 0xC0 and palette 2. Returns the advanced OAM pointer. */
u16 *draw_member_status(u16 *oam, u8 member0Active, u8 member1Active)
{
  u16 tiles[2] = {(member0Active) ? (0xD4) : (0xC0), (member1Active) ? (0xD4) : (0xC0)};
  u8 pals[2] = {(member0Active) ? (3) : (2), (member1Active) ? (3) : (2)};
  s32 i;
  int flip;
  flip = 0;
  for (i = 0; i < 2; i++)
  {
    oam = draw_sprite_inline_u(oam, 0xAC - (i * 0x28), 0x44, 0, flip, 2, tiles[i] + 0x20, 3, pals[i], 0, 0);
    oam = draw_sprite_inline_u(oam, 0xAC - (i * 0x28), 0x64, 0, 1, 1, tiles[i] + 0x30, 3, pals[i], 0, 0);
  }

  return oam;
}
/* Draws the two values as number boxes, the first one at the right (x 0xA0), the second 0x28 to its left.
 * With onlyFirst set, only the first is drawn. Returns the OAM pointer after the last sprite. */
u32 draw_two_values(u16 *oam, u8 first, u8 second, u8 onlyFirst)
{
    u8 values[2];
    s32 i;
    u16 y;

    values[0] = first;
    values[1] = second;
    for (i = 0; i < 2; i++)
    {
        if (i != 0 && onlyFirst)
            break;
        y = 0x60;
        oam = draw_sprite_inline_u(oam, 0xA0 - i * 0x28, y, 0, 1, 1, 0x98, 0, 0, 0, 0);
        oam = (u16 *)draw_decimal_sprites(0x10, values[i], (u32)oam, (u16)(0xB9 - i * 0x28), 0x59, 2, -1, -1);
    }
    return (u32)oam;
}

extern const struct GearRow gRowTable[];

#define PARTY ((struct PartyState *)gParty)

/* GearRow.stat1 / stat2 kinds used here: the max HP bonus. Kind 103 is the other bonus shown
   on the stats screen (unk22 plus gear). */
#define GEAR_STAT_HP_MAX 100
#define GEAR_STAT_UNK22 103

u16 *draw_stat(u16 *oam, u8 member, u8 stat)
{
    s32 x = (((stat - 100) & 2) >> 1) * 0x68;

    switch (stat)
    {
    case 100:
        oam = (u16 *)draw_decimal_sprites(8, PARTY->members[member].hpMax, (u32)oam, x + 0x48, 100, 3, -1, -1);
        break;
    case 103:
        oam = (u16 *)draw_decimal_sprites(8, PARTY->members[member].unk24, (u32)oam, x + 0x48, 100, 3, -1, -1);
        break;
    case 101:
        oam = (u16 *)draw_decimal_sprites(8, PARTY->members[member].bpMax, (u32)oam, x + 0x48, 100, 3, -1, -1);
        break;
    case 102:
        oam = (u16 *)draw_decimal_sprites(8, PARTY->members[member].unk1C, (u32)oam, x + 0x48, 100, 3, -1, -1);
        break;
    }
    oam = draw_sprite_inline(oam, x + 0x40, 100, 0, 2, 0, 0x6C, 2, 2, 0, 0);
    return oam;
}
// Draws the stats screen's two numbers for one bro in a gear row: max HP and the unk22 stat, each
// with the gear's bonus added, and an arrow up or down when it differs from the value in effect.
// The row's markers come last. Skipped when the bro doesn't wear that gear, or when it is
// already shown and nothing changed (unless forced).
u16 *draw_party_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 forceDraw)
{
    s32 value;

    if (PARTY->unkF2[gear] == 1 && PARTY->members[bro ^ 1].unk32 == gear && !forceDraw)
        return oam;
    if (((gRowTable[gear].wearers11 >> bro) & 1) == 0)
        return oam;

    if (gRowTable[gear].stat1 == GEAR_STAT_HP_MAX)
        value = PARTY->members[bro].hpMaxBase + gRowTable[gear].amount1;
    else if (gRowTable[gear].stat2 == GEAR_STAT_HP_MAX)
        value = PARTY->members[bro].hpMaxBase + gRowTable[gear].amount2;
    else
        value = PARTY->members[bro].hpMaxBase;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = (u16 *)draw_decimal_sprites(8, value, (u32)oam, 0x48, 100, 3, -1, -1);
        if (PARTY->members[bro].hpMax < value)
            oam = draw_sprite_inline_u(oam, 0x40, 100, 0, 2, 0, 0x6C, 2, 2, 0, 0);
        else if (PARTY->members[bro].hpMax > value)
            oam = draw_sprite_inline_u(oam, 0x40, 100, 0, 2, 0, 0x6E, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0x40, 0x6C, 0, 0, 0, 0x4D, 2, 0, 0, 0);
    }

    if (gRowTable[gear].stat1 == GEAR_STAT_UNK22)
        value = PARTY->members[bro].unk22 + gRowTable[gear].amount1;
    else if (gRowTable[gear].stat2 == GEAR_STAT_UNK22)
        value = PARTY->members[bro].unk22 + gRowTable[gear].amount2;
    else
        value = PARTY->members[bro].unk22;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = (u16 *)draw_decimal_sprites(8, value, (u32)oam, 0xB0, 100, 3, -1, -1);
        if (PARTY->members[bro].unk24 < value)
            oam = draw_sprite_inline_u(oam, 0xA8, 100, 0, 2, 0, 0x6C, 2, 2, 0, 0);
        else if (PARTY->members[bro].unk24 > value)
            oam = draw_sprite_inline_u(oam, 0xA8, 100, 0, 2, 0, 0x6E, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0xA8, 0x6C, 0, 0, 0, 0x4D, 2, 0, 0, 0);
    }

    oam = draw_markers(oam, gRowTable[prevGear].stat2, gRowTable[gear].stat2);
    return oam;
}
extern const u8 gPartyMenuObjTag[];
extern const u8 gMenuObjTagFlagged[];
extern const struct RowEntry gRowTableC[];
#define GEAR_KIND_BP_MAX 101
#define GEAR_KIND_STAT1A 102

/* Icons beside a number: the value is above, below or equal to the member's base. */
#define ICON_ABOVE_BASE 0x6C
#define ICON_BELOW_BASE 0x6E
#define ICON_EQUAL_BASE 0x4D

/*
 * Draws the BP and the second stat of a party member on the stats panel, adding the gear bonuses
 * of the member's gear row (gRowTableC) and marking the stat rows of the previous and current
 * gear. Each value is capped at 999; a value above or below the base gets an arrow icon. Nothing
 * is drawn when the other member wears the same gear and force is 0.
 */
u16 *draw_party_stats_2(u16 *oam, u8 member, u8 prevRow, u8 row, u8 force)
{
    s32 value;

    if (PARTY->unkBA[row] == 1 && PARTY->members[member ^ 1].unk31 == row && !force)
        return oam;

    if (gRowTableC[row].unk6 == GEAR_KIND_BP_MAX)
        value = PARTY->members[member].bpMaxBase + gRowTableC[row].unk8;
    else if (gRowTableC[row].unkA == GEAR_KIND_BP_MAX)
        value = PARTY->members[member].bpMaxBase + gRowTableC[row].unkC;
    else
        value = PARTY->members[member].bpMaxBase;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = (u16 *)draw_decimal_sprites(8, value, (u32)oam, 0x48, 100, 3, -1, -1);
        if (PARTY->members[member].bpMax < value)
            oam = draw_sprite_inline(oam, 0x40, 100, 0, 2, 0, ICON_ABOVE_BASE, 2, 2, 0, 0);
        else if (PARTY->members[member].bpMax > value)
            oam = draw_sprite_inline(oam, 0x40, 100, 0, 2, 0, ICON_BELOW_BASE, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0x40, 0x6C, 0, 0, 0, ICON_EQUAL_BASE, 2, 0, 0, 0);
    }

    if (gRowTableC[row].unk6 == GEAR_KIND_STAT1A)
        value = PARTY->members[member].unk1A + gRowTableC[row].unk8;
    else if (gRowTableC[row].unkA == GEAR_KIND_STAT1A)
        value = PARTY->members[member].unk1A + gRowTableC[row].unkC;
    else
        value = PARTY->members[member].unk1A;
    if (value > 999)
        value = 999;
    if (value != 0)
    {
        oam = (u16 *)draw_decimal_sprites(8, value, (u32)oam, 0xB0, 100, 3, -1, -1);
        if (PARTY->members[member].unk1C < value)
            oam = draw_sprite_inline(oam, 0xA8, 100, 0, 2, 0, ICON_ABOVE_BASE, 2, 2, 0, 0);
        else if (PARTY->members[member].unk1C > value)
            oam = draw_sprite_inline(oam, 0xA8, 100, 0, 2, 0, ICON_BELOW_BASE, 2, 2, 0, 0);
        else
            oam = draw_sprite_inline(oam, 0xA8, 0x6C, 0, 0, 0, ICON_EQUAL_BASE, 2, 0, 0, 0);
    }

    if (prevRow == 0xFF)
        oam = draw_markers(oam, 0xFF, gRowTableC[row].unkA);
    else
        oam = draw_markers(oam, gRowTableC[prevRow].unkA, gRowTableC[row].unkA);
    return oam;
}

extern const struct TileInfo gTileInfoTbl[];
/* Draws the gear markers of a stat row: the row being left (prev, 0xFF for none) gets its icon
 * and a cursor unless it is the current row (cur); the current row gets its icon too. An
 * index of 100 or more has no icon. */
u16 *draw_markers(u16 *oam, u8 prev, u8 cur)
{
    if (prev < 100)
    {
        if (prev != cur && prev != 0xFF)
            oam = draw_sprite_inline(oam, 0x20, 0x78, 0, 0, 1, 0x148, 0, 0, 0, 0);
        if (gTileInfoTbl[prev].unk4 != 0)
            oam = draw_sprite_inline(oam, 8, 0x74, 0, 1, 2, gTileInfoTbl[prev].unk4 * 8 - 0x260, 2, 2, 0, 0);
    }
    if (cur < 100 && prev != cur && gTileInfoTbl[cur].unk4 != 0)
        oam = draw_sprite_inline(oam, 0x70, 0x74, 0, 1, 2, gTileInfoTbl[cur].unk4 * 8 - 0x260, 2, 2, 0, 0);
    return oam;
}

/* Unpacks the HUD tile graphics for the current language (ROM table entry lang + 7) into the
   HUD context's tile buffer at +0x840. */
void refresh_hud_tiles(u8 *ctx)
{
    void *tiles = (void *)rom_table_entry(gSys.lang + 7, 0);
    unpack_to_block(tiles, ctx + 0x840, 0);
}
/* Writes one OAM entry for a sprite at (x, y) and returns the next entry. Nothing is written when the
   sprite lies entirely above the screen: y is negative and above the limit gTimeTemplate[shape][size]
   (sprite heights, indexed by shape and size). */
u16 *draw_sprite(oam, x, y, mode, shape, size, tile, prio, palette, flipH, flipV)
    u16 *oam; s16 x; s16 y; u8 mode; u8 shape; u8 size; u16 tile; u8 prio; u8 palette; u8 flipH; u8 flipV;
{
    u8 heights[3][4];
    u16 attrY;
    u16 attrX;
    u8 flip;

    memcpy(heights, gTimeTemplate, sizeof(heights));
    if ((s16)y < 0 && (s16)y < heights[shape][size])
        return oam;
    attrY = y & 0xFF;
    attrX = x & 0x1FF;
    flip = flipV << 4 | flipH << 3;
    oam[0] = attrY | (shape << 14 | mode << 10);
    oam[1] = attrX | (size << 14 | flip << 9);
    oam[2] = (palette << 12 | prio << 10) | tile;
    oam += 4;
    return oam;
}

/* Packs one GBA OAM entry's three attributes into oam[0..2] and returns the next entry (oam + 4,
 * skipping the affine parameter halfword). Each field is ORed in as given, unmasked. */
u16 *oam_write_attrs(u16 *oam, u16 y, u8 affineMode, u8 objMode, u8 mosaic, u8 is8bpp, u8 shape, u16 x, u8 matrixOrFlip, u8 size, u16 tile, u8 priority, u8 palette)
{
    /* attr0: Y 0-7, affine/double-size 8-9, mode 10-11, mosaic 12, 256 colours 13, shape 14-15 */
    oam[0] = y | (shape << 14 | is8bpp << 13 | mosaic << 12 | objMode << 10 | affineMode << 8);
    /* attr1: X 0-8, affine matrix (or H/V flip in bits 12-13) 9-13, size 14-15 */
    oam[1] = x | (size << 14 | matrixOrFlip << 9);
    /* attr2: tile 0-9, priority 10-11, palette 12-15 */
    oam[2] = tile | (palette << 12 | priority << 10);
    return oam + 4;
}

/* Opens a menu on a new heap object: the party menu window (flag 0), or the flagged menu (flag 1).
 * slot is the cursor's entry index, or -1 when none is selected. */
void create_menu_object(u32 slot, u32 flag)
{
    if (flag == 0)
    {
        void *window = heap_alloc2(0x260, 0, gPartyMenuObjTag, 0);
        window_obj_init(window, 8, (u8 *)gPartyMenuObjTag, slot, -2, flag);
    }
    else
    {
        void *menu = heap_alloc2(0x128, 0, gMenuObjTagFlagged, 0);
        menu_obj_open(menu, 8, (void *)gMenuObjTagFlagged, -2);
    }
}
