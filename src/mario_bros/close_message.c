/* "P1 CLOSE!": in a battle it runs over the screen when a player needs only one more coin. */

#include "mario_bros/close_message.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/battle_result.h"
#include "mario_bros/main.h"
#include "mario_bros/player_draw.h"

#define MESSAGE_SPEED 0x140
#define MESSAGE_WIDTH 112
#define BLINK_FRAMES  10

/* tiles: "1" to "4" */
const u16 gCloseMessageNumbers[4] = {
#include "data/mario_bros/close_message/gCloseMessageNumbers.inc"
};

/* 24.8, every player has a line of his own */
const u16 gCloseMessageY[4] = {
#include "data/mario_bros/close_message/gCloseMessageY.inc"
};

void mb_close_message_spawn(struct MbPlayer *player)
{
    u16 index = mb_effect_spawn(EFFECT_CLOSE_MESSAGE, 256 << 8, 80 << 8);

    if (index != NO_EFFECT)
    {
        struct MbEffect *effect = gMb.effects[index];

        effect->y = gCloseMessageY[player->id];
        effect->vx = -MESSAGE_SPEED;
        if (effect->work.any == NULL)
            effect->work.any = mb_heap_alloc(&gMb.heap, sizeof(struct MbCloseWork));

        effect->work.close->player = player;
    }
}

/* EFFECT_CLOSE_MESSAGE */
void mb_close_message_update(struct MbEffect *effect)
{
    u8 frame = effect->frame;
    u8 dark = effect->picture;
    s32 x = effect->x;
    s32 y;
    u8 id = effect->work.close->player->id;
    struct MbSprite sprite;

    if (gMb.phase != BATTLE_PLAY)
    {
        mb_effect_remove(effect);
        return;
    }

    if (!gMb.game->frozen)
    {
        x += effect->vx;
        effect->x = x;
    }

    /* Never the case after the test above */
    if (gMb.phase == BATTLE_RESULT_SLIDE_IN)
        effect->y += 4 << 8;

    frame++;
    if (frame >= BLINK_FRAMES)
    {
        frame = 0;
        dark = (dark + 17) & 1;
    }

    effect->frame = frame;
    effect->picture = dark;

    if (dark)
        sprite.palette = 7;
    else
        sprite.palette = 15;

    y = effect->y >> 8;
    sprite.x = x >> 8;
    sprite.y = y;
    sprite.hFlip = false;
    sprite.vFlip = false;

    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 1;
    sprite.tile = 0x2F3; /* "P" */
    gMb.game->drawSprite(&sprite);

    sprite.x += gSignNumberX[id];
    sprite.tile = gCloseMessageNumbers[id];
    gMb.game->drawSprite(&sprite);

    sprite.x += 20;
    sprite.tile = 0x232; /* "CLOSE" in three parts */
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 1;
    gMb.game->drawSprite(&sprite);
    sprite.x += 16;
    sprite.tile = 0x235;

    gMb.game->drawSprite(&sprite);
    sprite.x += 16;
    sprite.tile = 0x237;
    sprite.shape = OAM_SHAPE_TALL;
    sprite.size = 0;
    gMb.game->drawSprite(&sprite);

    sprite.x += 8;
    sprite.tile = 0x2F6;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 1;
    gMb.game->drawSprite(&sprite);

    sprite.x += 16;
    sprite.tile = 0x16A; /* "!" */
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 1;
    gMb.game->drawSprite(&sprite);

    if (x <= -MESSAGE_WIDTH << 8)
        mb_effect_remove(effect);
}
