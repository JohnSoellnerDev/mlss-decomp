#ifndef GUARD_MINIGAME_MINIGAME_START_H
#define GUARD_MINIGAME_MINIGAME_START_H

#include "global.h"

/* The minigames (minigame_start, Room.minigame) */
enum Minigame
{
    MINIGAME_CART,
    MINIGAME_STACHE_SMASH,
    MINIGAME_BORDER_JUMP,
    MINIGAME_BARREL,
    MINIGAME_CHUCKOLA_BOUNCE,
};

#define CART_VAR_MODE 0x1E         /* 0: the tutorial, else the game goes on at the level reached */
#define VAR_CART_LEVEL 0x1CD9      /* the level reached, 1-6 */

void minigame_start(s32 minigame);
void save_set_minigame_byte(s32 index, u8 value);
u8 game_var_read(s32 index);
void game_var_write(s32 index, u8 value);
void minigame_free_sprites(void);

#endif /* GUARD_MINIGAME_MINIGAME_START_H */
