/* The POW block: a hit from below shakes the whole field and makes the block flatter, the third hit uses it
 * up. A player can also lift it and throw it. */

#include "mario_bros/pow_block.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/classic.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player_motion.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/song.h"

#define POW_TILE           0x1BC
#define POW_HIT_ONCE_TILE  0x1BE
#define POW_HIT_TWICE_TILE 0x1DA
#define POW_PALETTE        9

#define SHOCK_FRAMES 48

/* enum MbCell: the block after the first, the second and the third hit */
const u8 gPowCells[3][4] = {
#include "data/mario_bros/pow_block/gPowCells.inc"
};

/* enum MbPowState */
MbActorFn *const gPowHandlers[4] = {
#include "data/mario_bros/pow_block/gPowHandlers.inc"
};

/* The other players who stand on something are thrown up. */
void mb_players_pow(u8 id)
{
    u8 i;

    for (i = 0; i < PLAYER_COUNT; i++)
    {
        struct MbPlayer *player = gMb.players[i];

        if (player->state <= PLAYER_LIFT_PLAYER && player->id != id && player->airMode == AIR_NONE)
        {
            if (player->starTimer == 0)
            {
                mb_player_squash(player);
                player->shockTimer = SHOCK_FRAMES;
            }

            player->charged = false;
            player->airMode = AIR_JUMP;
            player->vx = 0;
            player->vy = -0x208;
        }
    }
}

/* A player hits the block from below: it leaves the field for a moment as an actor that is not drawn, and its
 * cells become those of the flatter block. The original does not check whether there is a free actor. */
void mb_pow_hit(struct MbPlayer *player, s16 x, s16 y, u8 cell)
{
    /* the block is hit only when no shake runs and the player rises into it */
    if (gMb.game->powShake == SHAKE_NONE && (cell >= CELL_POW && cell <= CELL_POW_HIT_TWICE + 3) &&
        player->vy <= 0)
    {
        u8 hits;
        u8 boxH;
        u16 index;
        struct MbActor *actor;
        u16 column;
        u16 row;
        u8 variant;
        u8 cells[4];
        u8 i;
        u16 *map;
        u32 address;

        /* the block starts to shake */
        gMb.game->powShake = SHAKE_HIT;
        hits = 0;
        boxH = 0;
        x &= ~7;

        /* the box and the number of hits depend on the picture of the block */
        switch (cell)
        {
        case CELL_POW + 1:
        case CELL_POW + 3:
            x -= 8;

        case CELL_POW:
        case CELL_POW + 2:
            boxH = 7;
            hits = 0;
            break;

        case CELL_POW_HIT_ONCE + 1:
        case CELL_POW_HIT_ONCE + 3:
            x -= 8;

        case CELL_POW_HIT_ONCE:
        case CELL_POW_HIT_ONCE + 2:
            boxH = 6;
            hits = 1;
            break;

        case CELL_POW_HIT_TWICE + 1:
        case CELL_POW_HIT_TWICE + 3:
            x -= 8;

        case CELL_POW_HIT_TWICE:
        case CELL_POW_HIT_TWICE + 2:
            boxH = 4;
            hits = 2;
            break;
        }

        /* the block's position is snapped to the grid of cells */
        y &= ~7;
        if ((cell >= CELL_POW + 2 && cell <= CELL_POW + 3) || cell == CELL_POW_HIT_ONCE + 2 ||
            cell == CELL_POW_HIT_ONCE + 3 || cell == CELL_POW_HIT_TWICE + 2 || cell == CELL_POW_HIT_TWICE + 3)
            y -= 8;

        /* the block leaves the field for a moment as an actor */
        index = mb_actor_spawn(ACTOR_POW, x << 8, y << 8);
        actor = gMb.actors[index];
        actor->vy = -0x200;
        actor->boxX = 8;
        actor->boxY = 8;
        actor->boxW = 6;
        actor->boxH = boxH;
        actor->frame = hits;
        actor->palette = POW_PALETTE;

        /* the actor's work space is allocated once */
        if (actor->work.any == NULL)
            actor->work.any = mb_heap_alloc(&gMb.heap, sizeof(struct MbPowWork));

        actor->work.pow->player = player;
        actor->timer = player->id;
        x = actor->x >> 8;
        y = actor->y >> 8;

        /* the cell map position of the block: column and row */
        column = ((x >> 3) * 2) & 0x3E;

        if (x > 255)
            column |= FIELD_MAP_BLOCK_RIGHT;

        row = (y & 0xF8) << 3;
        if (y > 255)
            row |= FIELD_MAP_BLOCK_DOWN;

        /* the four cells of the block, from the table of its picture */
        variant = actor->frame;
        for (i = 0; i < 4; i++)
            cells[i] = gPowCells[variant][i];

        /* the four cells of the block are put into the field */
        mb_cell_set(cells[0], x, y);
        mb_cell_set(cells[1], x, y + 8);
        x += 8;
        mb_cell_set(cells[2], x, y);
        mb_cell_set(cells[3], x, y + 8);

        /* the map gets the left column of the block */
        address = VRAM + FIELD_MAP_OFFSET + column;
        map = (u16 *)(row + address);
        *map = gCellTiles[cells[0]];
        map += 32;
        *map = gCellTiles[cells[1]];
        column = (column + 2) & (FIELD_MAP_BLOCK_RIGHT | 0x3E);

        /* BUG: `+=` as in mb_next_map_column is missing, so it stays in the same block */
        if (!(column & 0x3E))
            column &= FIELD_MAP_BLOCK_RIGHT;

        address = VRAM + FIELD_MAP_OFFSET + column;
        map = (u16 *)(row + address);
        *map = gCellTiles[cells[2]];
        map += 32;
        *map = gCellTiles[cells[3]];
        m4a_song_start(SONG_POW);
    }
}

/* ==========================================================================
 * Lifting the block
 * ========================================================================== */

/* A player takes the block from the field, x and y is one of its cells; NO_CELL: it comes out of the trash
 * can. Returns the index of the actor in gMb.actors, NO_ACTOR_U16 when there is no room. */
u16 mb_pow_lift(struct MbPlayer *player, s16 x, s16 y, u8 cell)
{
    u16 index;
    struct MbActor *actor;
    u8 boxY;
    u8 boxH;
    u16 tile;

    /* a block taken from the field leaves an air cell behind */
    if (cell != NO_CELL)
    {
        if (cell == CELL_POW + 1 || cell == CELL_POW + 3 || cell == CELL_POW_HIT_ONCE + 1 ||
            cell == CELL_POW_HIT_ONCE + 3 || cell == CELL_POW_HIT_TWICE + 1 || cell == CELL_POW_HIT_TWICE + 3)
            x -= 8;
        if ((cell >= CELL_POW + 2 && cell <= CELL_POW + 3) || cell == CELL_POW_HIT_ONCE + 2 ||
            cell == CELL_POW_HIT_ONCE + 3 || cell == CELL_POW_HIT_TWICE + 2 || cell == CELL_POW_HIT_TWICE + 3)
            y -= 8;
        mb_cell_set_block(CELL_AIR, x, y);
    }

    /* the block is created at the player's position */
    x = (player->x >> 8) + player->boxX - 8;
    index = mb_actor_spawn(ACTOR_POW, x << 8, y << 8);
    if (index == NO_ACTOR_U16)
        return index;

    /* the box and the picture depend on the hits the block has had */
    boxY = 8;
    boxH = 7;
    tile = POW_TILE;

    /* a block that was hit shows its damaged picture */
    if (cell >= CELL_POW_HIT_ONCE && cell <= CELL_POW_HIT_ONCE + 3)
    {
        boxH = 6;
        tile = POW_HIT_ONCE_TILE;
    }

    if (cell >= CELL_POW_HIT_TWICE && cell <= CELL_POW_HIT_TWICE + 3)
    {
        boxH = 4;
        tile = POW_HIT_TWICE_TILE;
        boxY = 4;
    }

    /* the block is carried by the player: it rises and keeps the carried state */
    actor = gMb.actors[index];
    actor->vy = -0x180;
    actor->boxX = 8;
    actor->boxY = boxY;
    actor->boxW = 6;
    actor->boxH = boxH;
    actor->tile = tile;
    actor->palette = POW_PALETTE;

    actor->state = POW_CARRIED;
    actor->priority = 0;
    if (actor->work.any == NULL)
        actor->work.any = mb_heap_alloc(&gMb.heap, sizeof(struct MbPowWork));

    actor->work.pow->player = player;
    actor->timer = player->id;
    return index;
}

/* The camera moves by the speed of the block, so the field jumps and falls back. Returns the new speed. */
s32 mb_pow_shake(struct MbActor *actor)
{
    s32 vy = actor->vy;
    struct MbPlayer *player = gMb.players[gMb.game->localPlayer];
    u16 y = player->cameraY - (vy >> 8);

    if (y & 0x8000)
        y = 0;

    gMb.scroll[1].y = gMb.scroll[2].y = player->cameraY = y;
    vy += 0x60;
    actor->vy = vy;
    return vy;
}

/* Draws the POW block at the position of its actor. */
void mb_pow_draw(struct MbActor *actor)
{
    struct MbSprite sprite;
    u16 tile = actor->tile;

    sprite.x = (actor->x >> 8) - gMb.scroll[1].x;
    sprite.y = (actor->y >> 8) - gMb.scroll[1].y;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = actor->palette;
    sprite.tile = tile;
    sprite.priority = actor->priority;
    sprite.objMode = 0;

    /* the block that is hit twice is wide, the others square */
    if (tile != POW_HIT_TWICE_TILE)
    {
        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.size = 1;
    }
    else
    {
        sprite.shape = OAM_SHAPE_WIDE;
        sprite.size = 0;
    }

    gMb.game->drawSprite(&sprite);
}

/* POW_HIT: when the field is at its lowest, all enemies, coins and other players on a floor are shaken. */
void mb_pow_state_hit(struct MbActor *actor)
{
    if (!gMb.game->frozen)
    {
        s32 vy = mb_pow_shake(actor);

        if (vy >= 0)
        {
            u8 id;
            u8 i;

            gMb.game->powShake = SHAKE_FIELD;
            m4a_song_start(SONG_POW);
            id = actor->timer;

            for (i = 0; i < ACTOR_COUNT; i++)
            {
                u16 kind = gMb.actorKinds[i];

                if (kind != ACTOR_NONE && (kind <= ACTOR_FREEZIE || kind == ACTOR_FIREBALL))
                    mb_actor_pow(gMb.actors[i], id);
            }

            mb_players_pow(id);
            actor->state++;
        }
    }
}

/* POW_SETTLE */
void mb_pow_state_settle(struct MbActor *actor)
{
    if (!gMb.game->frozen)
    {
        s32 vy = mb_pow_shake(actor);

        if ((vy & 0xFFFFFF00) > 0x200)
        {
            if (gMb.scroll[1].y > CAMERA_Y_MAX)
            {
                gMb.players[gMb.game->localPlayer]->cameraY = CAMERA_Y_MAX;
                gMb.scroll[2].y = CAMERA_Y_MAX;
                gMb.scroll[1].y = CAMERA_Y_MAX;
            }

            gMb.game->powShake = SHAKE_NONE;
            mb_actor_remove(actor);
        }
    }
}

/* POW_CARRIED: over the head of the player */
void mb_pow_state_carried(struct MbActor *actor)
{
    struct MbPlayer *player = actor->work.pow->player;

    if (player->state == PLAYER_WINNER)
    {
        mb_actor_remove(actor);
        return;
    }

    if (!gMb.game->frozen)
    {
        if (player->state > PLAYER_SHRINK)
            return;

        if (player->state == PLAYER_LIFT_THING)
        {
            actor->y -= 0x180;
        }
        else
        {
            actor->y =
                player->y + (player->boxY << 8) - (player->boxH << 8) - ((actor->boxH + 1) << 9) + 0x200;

            /* The flat block should lie deeper, but this is not its tile any more. */
            if (actor->tile == 0xE4)
                actor->y += 0x200;
            if (player->pose == POSE_CARRY_1)
                actor->y -= 0x100;
        }

        actor->x = player->x + (player->boxX << 8) - (actor->boxX << 8);
    }

    if (player->hidden && player->state == PLAYER_FINISHED)
        return;

    mb_pow_draw(actor);
}

/* POW_THROWN: it falls until it lands on something and shakes the field like after a hit. */
void mb_pow_state_thrown(struct MbActor *actor)
{
    s32 vy = actor->vy;
    s16 x, y;

    if (!gMb.game->frozen)
    {
        mb_actor_move(actor);
        if (vy < 0x600)
            vy += 0x80;
        actor->vy = vy;
        actor->priority = 2;
    }

    x = (actor->x >> 8) + actor->boxX;
    y = (actor->y >> 8) + (actor->boxY + actor->boxH);
    mb_pow_draw(actor);

    if (vy >= 0x300 || (y & 0xF) <= 8)
    {
        u8 cell = gMb.game->tileKindAt(x, y);

        if (cell != CELL_AIR && (cell < CELL_BACKGROUND || cell > CELL_BACKGROUND_LAST))
        {
            actor->vy = -0x200;
            actor->state = POW_HIT;

            /* y is 24.8 now and does not fit into 16 bits; for the hardware only its lower 8 pixel bits
             * count. */
            if (actor->tile == POW_HIT_TWICE_TILE)
                y = actor->y & ~0xFFF;
            else
                y = (actor->y & ~0xFFF) + 0x1000;

            mb_effect_spawn(EFFECT_POW_DUST, actor->x, y);
        }
    }
}

/* ACTOR_POW */
void mb_pow_update(struct MbActor *actor)
{
    gPowHandlers[actor->state](actor);
}
