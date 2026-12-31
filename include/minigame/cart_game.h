#ifndef GUARD_MINIGAME_CART_GAME_H
#define GUARD_MINIGAME_CART_GAME_H

#include "global.h"
#include "struct/dialog_window.h"
#include "struct/task.h"

struct CartGame;
struct CartObj;
struct CartSpawn;
struct Task;

/* Sounds of the mine cart game */
#define SOUND_CART_HIT     0x46
#define SOUND_CART_BATTERY 0x49
#define SOUND_CART_WINDOW  0x6F

/* Variables of the mine cart game: game variables (game_var_read) and script variables (read_var) */
#define CART_VAR_RESULT_LEVEL   0x1C /* the level that was played last */
#define CART_VAR_WON            0x1D /* 1: the level was cleared */
#define VAR_CART_DIAMONDS       0x1CDA
#define VAR_CART_LEVEL_RECORD   0x1CDF
#define VAR_CART_DIAMOND_RECORD 0x1CE0

/* Draws the sprites of the cart game */
class CartDrawTask : public Task
{
public:
    CartDrawTask(u8 prio, const char *tag);
    virtual void run();
};

#endif /* GUARD_MINIGAME_CART_GAME_H */
