#ifndef GUARD_STRUCT_WINDOW_OBJ_H
#define GUARD_STRUCT_WINDOW_OBJ_H

#include "global.h"

struct WindowObj
{
    u8 state;
    u8 filler1[0x14 - 0x1];
    struct MenuParent *parent14;
    const void *cls18;
    struct WindowChild *child1C;
    void *menu20;
    void *owner24;
    struct MapLoaderObj *sub28;
    void *buf2C;
    struct Sprite *sprite30;
    struct Sprite *sprite34;
    struct Sprite *sprite38;
    struct Sprite *page3C;
    void *icon40;
    u8 filler44[0x4C - 0x44];
    u32 words4C[2];
    u32 unk54;
    u32 words58[4];
    u32 words68[7];
    struct Sprite *sprite84;
    struct WindowSlide *slide88;
    u8 list8C[26]; /* build_menu_list buffers */
    u8 kindA6[56]; /* kind of each entry (index into gSymbolTable) */
    u8 textDE[46]; /* char_menu_cell rows, picked by b19E bits 0-6 */
    u8 text10C[44];
    u8 text138[12];
    void *lineTable;
    u8 filler148[0x14A - 0x148];
    u8 slideMax14A;
    u8 slideStep14B;
    u8 slideMin14C;
    u8 b14D;
    u8 b14E;
    u8 state14F;
    u8 unk150;
    u8 flags151;
    u8 redraw152;
    u8 redraw153;
    u8 byte154;
    u8 b155;
    u8 sub156;
    u8 filler157;
    void *buf158;
    void *unk15C;
    u8 filler160[0x164 - 0x160];
    u16 unk164;
    u8 filler166;
    u8 unk167;
    u8 b168;
    u8 filler169[0x16C - 0x169];
    s32 size16C; /* size of the unpacked graphics in work174 */
    void *packed170; /* packed ROM data being loaded */
    void *work174; /* work buffer */
    s32 size178;
    u16 vram17C;
    u16 blend17E;
    /* gKeySettings: [8] key repeat delay, [9] repeat rate, +0x3C enabled keys (10 bits) */
    struct MenuKeys *keys180;
    u16 shadow184; /* enabled keys before the window opened */
    u8 unk186; /* key repeat delay before the window opened */
    u8 unk187; /* key repeat rate before the window opened */
    u8 b188;
    u8 cursor189;
    u8 count18A;
    u8 symbol18B[3]; /* entry of each place (index into list8C), bit 7: chosen */
    u8 row18E[3]; /* cursor row of each place */
    u8 count191[3]; /* entries of each place */
    u8 place194; /* place under the cursor */
    u8 filler195;
    u8 mark196; /* target of the chosen entry (0xFD both bros, 0xFF none) */
    u8 rebuild197; /* the icon sprite has to be set up again */
    u8 mode198; /* 0 rolling, 1 stopped, 2 holding */
    u8 pick199; /* stat picked by the reel (0xFF: none) */
    u8 pickPrev19A;
    u8 timer19B;
    u8 filler19C[0x19E - 0x19C];
    u8 sel19E; /* category (bits 0-6), bit 7: the category is entered */
    u8 side19F; /* page side */
    u8 mode1A0; /* 0 browse, 1 switch page side, 2 open */
    u8 counts1A1[3]; /* rows of each category */
    u8 row1A4;
    u8 column1A5;
    u8 b1A6;
    u8 filler1A7;
    s32 path1A8; /* poll_spline_path outputs */
    s32 path1AC;
    s16 anim1B0[6];
    u8 b1BC;
    u8 b1BD;
    u8 b1BE;
    u8 area1BF[2]; /* area ids of the two map labels */
    u8 labelWidth[2]; /* pixel width of each label, rounded up */
    u8 labelX1C3[2];
    u8 labelY1C5[2];
    u8 filler1C7;
    u16 h1C8[12];
    void *screenGfx[11];
    u8 filler20C[0x220 - 0x20C];
    void *ptr220;
    u8 filler224[0x258 - 0x224];
    void *labelGfx[2]; /* rendered label tiles, 0x20-aligned inside */
};

#endif // GUARD_STRUCT_WINDOW_OBJ_H
