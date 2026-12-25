#ifndef GUARD_MENU_MENU_SPRITES_H
#define GUARD_MENU_MENU_SPRITES_H

/* The sprites of the menus (sprite_new). Each has an animation for every picture. */
#define SPRITE_PAUSE_MENU       0x6000 /* the cursors and the titles; the shop has them too */
#define SPRITE_PAUSE_PAGE_TITLE 0x6001
#define SPRITE_PAUSE_BROS       0x6002 /* who walks on the map: both, */
#define SPRITE_PAUSE_MARIO      0x6003 /* or one alone */
#define SPRITE_PAUSE_LUIGI      0x6004
#define SPRITE_SAVE_MENU        0x6005 /* the cursor, the signs, and what covers, writes and erases a slot */
#define SPRITE_MISSING_BRO      0x6006 /* in the place of a bro who isn't there */
#define SPRITE_MAP_BRO          0x80D8 /* on the map of the pause menu: where the bros are, */
#define SPRITE_MAP_NEON_EGG     0x80D9 /* what they look for, */
#define SPRITE_MAP_STAR_PIECE   0x80DA
#define SPRITE_MAP_GOAL         0x80DB /* and where they should go */

/* Their palettes (obj_palettes_load) */
#define PALETTES_PAUSE_MENU      0x6000
#define PALETTES_MENU_BROS       0x6002
#define PALETTES_SAVE_MENU       0x6003
#define PALETTES_MAP_BROS        0x80B2
#define PALETTES_MAP_NEON_EGGS   0x80B3
#define PALETTES_MAP_STAR_PIECES 0x80B4

#define MENU_SPRITE_DEPTH 0xEFFF

/* Places a sprite of a menu, drawn with one of the background layers' priorities and moved by nothing else */
#define MENU_SPRITE_PLACE(sprite, posX, posY, prio) \
    {                                               \
        (sprite)->x = (posX);                       \
        (sprite)->y = (posY);                       \
        (sprite)->depth = MENU_SPRITE_DEPTH;        \
        SPRITE_SET_PRIORITIES(sprite, prio);        \
        SPRITE_PLAIN(sprite);                       \
    }

#define MENU_SPRITE_SHOW(sprite, posX, posY, prio)  \
    {                                               \
        sprite_turn_on(sprite);                     \
        MENU_SPRITE_PLACE(sprite, posX, posY, prio) \
    }

/* Animations of SPRITE_SAVE_MENU */
enum SaveMenuAnim
{
    SAVE_ANIM_CURSOR = 0,
    SAVE_ANIM_WRITER = 1,
    SAVE_ANIM_COVER = 2, /* five parts; the file selection leaves the first one out */
    SAVE_ANIM_ERASER = 7,
    SAVE_ANIM_WRITER_DONE = 8
};

#endif /* GUARD_MENU_MENU_SPRITES_H */
