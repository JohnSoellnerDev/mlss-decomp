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
#include "struct/game_vars.h"
#include "system/heap.h"

extern const u8 gHeapTagCartGame[];
extern const u8 gHeapTagStacheGame[];
extern const u8 gHeapTagBorderJump[];
extern const u8 gHeapTagBarrelGame[];
extern const u8 gHeapTagChuckolaGame[];

/* Starts a minigame once the room before it is unloaded. The mine cart game begins with its tutorial or at
 * the level reached. */
void minigame_start(s32 minigame)
{
    void *state;

    switch (minigame)
    {
    case MINIGAME_CART:
        sprites_init(0, 0, 0, 0xBF);
        gCartMode.level = game_var_read(CART_VAR_MODE);
        if (gCartMode.level != 0)
        {
            if (read_var(VAR_CART_LEVEL) == 0)
                gCartMode.level = 1;
            else
                gCartMode.level = read_var(VAR_CART_LEVEL);
        }
        gCartMode.bg2On = 1;
        gCartMode.lightMoves = 1;
        gCartMode.shade = 0;
        gCartMode.alpha = 8;
        gCartMode.keepBlend = 0;
        state = heap_new(sizeof(struct CartGame), 1, gHeapTagCartGame, 0);
        cart_game_init(state, 8, gHeapTagCartGame);
        break;
    case MINIGAME_STACHE_SMASH:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x70, 0, gHeapTagStacheGame, 0);
        stache_game_init(state, 8, gHeapTagStacheGame);
        break;
    case MINIGAME_BORDER_JUMP:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x70, 0, gHeapTagBorderJump, 0);
        border_jump_init(state, 8, gHeapTagBorderJump);
        break;
    case MINIGAME_BARREL:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x54, 0, gHeapTagBarrelGame, 0);
        barrel_game_init(state, 8, gHeapTagBarrelGame);
        break;
    case MINIGAME_CHUCKOLA_BOUNCE:
        sprites_init(0, 0, 0, 0);
        state = heap_new(0x494, 0, gHeapTagChuckolaGame, 0);
        chuckola_game_init(state, 8, gHeapTagChuckolaGame);
        break;
    }
}

void save_set_minigame_byte(s32 index, u8 value)
{
    gGameVars->roomVars8[index] = value;
}

/* Reads one of the first game variables by its number. */
u8 game_var_read(s32 index)
{
    return read_var(index + 0x1B90);
}

/* Sets one of the first game variables by its number. */
void game_var_write(s32 index, u8 value)
{
    write_var(index + 0x1B90, value);
}

/* Frees the sprite list of a minigame that ends. */
void minigame_free_sprites(void)
{
    sprites_free();
}
