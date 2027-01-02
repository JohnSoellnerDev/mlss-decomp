#ifndef GUARD_STRUCT_GAME_VARS_H
#define GUARD_STRUCT_GAME_VARS_H

#include "global.h"

/* The game's flags and variables (gGameVars), as the scripts number them. All of it is saved except for
 * words, roomFlags, roomVars8 and the command tables. */
struct GameVars
{
    s32 words[8];           /* script variables 53-60 */
    u32 flags[0x1B60 / 32]; /* flags 0-0x1B5F */
    u32 roomFlags[2];       /* flags 0x1B60-0x1B8F, cleared with each room */
    u16 vars16[0x40];       /* game variables 0x1CD8-0x1D17 */
    u8 vars8[0x128];        /* 0x1B90-0x1CB7 */
    u8 roomVars8[0x20];     /* 0x1CB8-0x1CD7 */

    /* the running kind of script's command tables, by opcode */
    u8 *cmdHasExtraArg; /* nonzero: a 13-bit argument comes first */
    u8 *cmdArgCount;
    u8 *cmdArgWidth; /* bits per argument, 0x80: a 4-byte literal */
    u8 *cmdArgSigned;
    u16 *cmdFirstArg; /* where the command's entries start in cmdArgWidth and cmdArgSigned */
};

/* Numbers of the flags and game variables. Threads of a script have flags of their own; a script variable is
 * meant by a number up to VAR_GAME_LAST, behind which script commands count the flags and game variables. */
#define FLAG_LAST         0x1B5F
#define ROOM_FLAG_FIRST   0x1B60
#define ROOM_FLAG_LAST    0x1B7F
#define THREAD_FLAG_FIRST 0x1B80
#define THREAD_FLAG_LAST  0x1B8F
#define VAR8_FIRST        0x1B90
#define VAR8_LAST         0x1CB7
#define ROOM_VAR8_FIRST   0x1CB8
#define ROOM_VAR8_LAST    0x1CD7
#define VAR16_FIRST       0x1CD8
#define VAR16_LAST        0x1D17

#define VAR_THREAD_LAST 15
#define VAR_SCRIPT_LAST 52
#define VAR_GAME_LAST   60

/* Flags and variables the code itself uses */
#define FLAG_HAMMERS       0x203 /* the bros have their hammers */
#define FLAG_SUPER_HAMMERS 0x204
#define FLAG_ULTRA_HAMMERS 0x205

/* Flags that come in rows: base + number */
#define FLAG_SHOP_TIER_BASE      0x227  /* + 1 to 5: the shops sell more, the highest one set counts */
#define FLAG_SHOP_NEW_GOODS_BASE 0x237  /* + ShopMenu.shop: it has goods the bros have not seen */
#define FLAG_ENEMY_DEFEATED_BASE 0x960  /* + the flagId of the enemy's object definition */
#define FLAG_OBJ_BROKEN_BASE     0x1160 /* + the flagId of a rock's object definition: it is broken */
#define FLAG_BLOCK_HIT_BASE      0x1360 /* + the id of a block or bean spot: it is used up */

/* techniques with the hammer and the hand of the bro behind */
#define FLAG_BURY        0x206
#define FLAG_RESIZE      0x207
#define FLAG_FIREBRAND   0x208
#define FLAG_THUNDERHAND 0x209
#define FLAG_DASH        0x20A
#define FLAG_SYNC        0x20B

#define FLAG_BADGES             0x220 /* the bros can wear badges */
#define FLAG_ACCESSORIES        0x222
#define FLAG_MENU_ON            0x224 /* the menu can be opened */
#define FLAG_MAP                0x225 /* the menu has a map */
#define FLAG_MAP_BG0            0x226 /* the map uses a third background layer */
#define FLAG_ADVANCED_HINTS     0x22F /* perfect Bros. Attacks lead to hints at their advanced forms */
#define FLAG_DODGE_WITH_HAMMERS 0x230 /* in battle */
#define FLAG_BROS_ATTACKS       0x232 /* the commands of a battle that can be chosen */
#define FLAG_ITEMS              0x233
#define FLAG_FLEE               0x234
#define FLAG_HERMIE_STAR        0x297 /* Hermie has got a star for his decoration */

#define FLAG_ACTIONS_OFF 0x2A2 /* the bros can do nothing with their buttons */
#define FLAG_MENU_SCRIPT 0x700 /* for the scripts of the menus: off again when a script is stopped */

#define VAR_STAR_PIECES   0x1B9A /* pieces of the Beanstar: bits 0-3: found */
#define VAR_NEON_EGGS     0x1B9E /* bits 0-6: found */
#define FIRST_PIECE_MOVED 0x40   /* the first piece is at another place */
#define THINGS_SEARCHED   0x80   /* the pieces or eggs are on the map */
#define VAR_MAP_GOAL      0x1BC8 /* place on the map where to go, 0: none */
#define VAR_GAME_OVER     0x1BE5 /* which Game Over screen comes, 0: none */

extern GameVars *gGameVars;

#endif /* GUARD_STRUCT_GAME_VARS_H */
