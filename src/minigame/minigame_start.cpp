/* Starts a minigame by its number, and what a minigame may read and write of the game's variables. */

#include "global.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "minigame/barrel_game.h"
#include "minigame/border_jump.h"
#include "minigame/cart_game.h"
#include "minigame/chuckola_bounce.h"
#include "minigame/minigame_start.h"
#include "minigame/stache_smash.h"
#include "script/script_vars.h"
#include "struct/cart_game.h"
#include "struct/cart_mode.h"
#include "struct/chuckola_game.h"
#include "struct/game_vars.h"
#include "struct/rope_jump.h"
#include "struct/stache_game.h"
#include "system/heap.h"

CartMode gCartMode;

static u8 game_var_read(s32 index);

/* Starts a minigame once the room before it is unloaded. The mine cart game begins with its tutorial or at
 * the level reached. */
void minigame_start(s32 minigame)
{
    switch (minigame)
    {
    case MINIGAME_CART:
        sprites_init(0, 0, 0, 191);
        gCartMode.level = game_var_read(CART_VAR_MODE);

        /* not the tutorial: the level reached, and level 1 when none is reached yet */
        if (gCartMode.level != 0)
        {
            if (read_var(VAR_CART_LEVEL) == 0)
                gCartMode.level = 1;
            else
                gCartMode.level = read_var(VAR_CART_LEVEL);
        }

        /* the cart game's screen settings */
        gCartMode.bg2On = 1;
        gCartMode.lightMoves = 1;
        gCartMode.shade = 0;
        gCartMode.alpha = 8;
        gCartMode.keepBlend = 0;
        new (HEAP_EWRAM, "MTRK", false) CartGame(8, "MTRK");
        break;

    /* the other games start with fresh sprites and their own object */
    case MINIGAME_STACHE_SMASH:
        sprites_init(0, 0, 0, 0);
        new (HEAP_IWRAM, "PACH", false) StacheGame(8, "PACH");
        break;

    case MINIGAME_BORDER_JUMP:
        sprites_init(0, 0, 0, 0);
        new (HEAP_IWRAM, "ROPE", false) BorderJump(8, "ROPE");
        break;

    case MINIGAME_BARREL:
        sprites_init(0, 0, 0, 0);
        new (HEAP_IWRAM, "K_OR", false) BarrelGame(8, "K_OR");
        break;

    case MINIGAME_CHUCKOLA_BOUNCE:
        sprites_init(0, 0, 0, 0);
        new (HEAP_IWRAM, "K_R4", false) ChuckolaGame(8, "K_R4");
        break;
    }
}

/* Frees the sprite list of a minigame that ends. */
void minigame_free_sprites(void)
{
    sprites_free();
}

/* Sets one of the first game variables by its number. */
void game_var_write(s32 index, u8 value)
{
    write_var(index + VAR8_FIRST, value);
}

/* Reads one of the first game variables by its number. */
static u8 game_var_read(s32 index)
{
    return read_var(index + VAR8_FIRST);
}

void save_set_minigame_byte(s32 index, u8 value)
{
    gGameVars->roomVars8[index] = value;
}
