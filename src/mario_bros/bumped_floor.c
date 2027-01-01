/* The floors that a player hits from below: a piece of three cells is pushed up for a moment and throws what
 * stands on it into the air. */

#include "mario_bros/bumped_floor.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/classic.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player_collision.h"
#include "mario_bros/song.h"

/* MbActor.state: columns that are missing because the floor ends there */
#define BUMP_NO_LEFT  1
#define BUMP_NO_RIGHT 2

/* floor and ice, two rows with three columns */
const u16 gBumpedFloorTiles[2][BUMP_FRAMES][2 * 3] = {
#include "data/mario_bros/bumped_floor/gBumpedFloorTiles.inc"
};

/* A player hits the floor above him, once in a jump. */
void mb_floor_bump(u8 cell, struct MbPlayer *player)
{
    if (cell >= CELL_FLOOR && cell <= CELL_ICE + 1)
    {
        s16 x = (player->x >> 8) + player->boxX;
        s16 boxY = player->boxY;
        s16 boxH = player->boxH;
        s16 y = (player->y >> 8) + boxY - boxH;

        /* only the first hit of a jump makes a bumped floor */
        if (!player->bumped)
        {
            u16 index;

            player->bumped = true;

            /* the bumped floor is spawned in the cell of the floor above the player */
            index = mb_actor_spawn(ACTOR_BUMPED_FLOOR, player->x & ~0x7FF,
                                   (player->y + (boxY << 8) - (boxH << 8)) & ~0x7FF);
            if (index != NO_ACTOR)
            {
                struct MbActor *actor = gMb.actors[index];

                /* the box the floor is found by: 12 pixels sideways, 8 up or down */
                actor->boxX = 12;
                actor->boxW = 12;
                actor->boxH = 8;
                actor->timer = player->id;

                /* the bump's work record is made the first time */
                if (actor->work.any == NULL)
                    actor->work.any = mb_heap_alloc(&gMb.heap, sizeof(struct MbBumpWork));

                actor->work.bump->cell = cell;

                /* the floor of the three cells is turned into bumped cells: left, middle, right */
                x -= 8;
                cell = gMb.game->tileKindAt(x, y);
                if (cell >= CELL_FLOOR && cell <= CELL_ICE + 1)
                {
                    /* ice gets its own bumped cells, the other floors theirs */
                    if (cell >= CELL_ICE && cell <= CELL_ICE + 1)
                        cell = CELL_BUMP_LEFT + 1;
                    else
                        cell = CELL_BUMP_LEFT;

                    mb_cell_set(cell, x, y);
                }
                else
                {
                    /* no floor on the left: that side is not drawn */
                    actor->state = BUMP_NO_LEFT;
                }

                /* the middle cell becomes the bump's middle, ice or floor */
                x += 8;
                cell = gMb.game->tileKindAt(x, y);
                if (cell == CELL_FLOOR)
                    cell = CELL_BUMP_MIDDLE;
                else
                    cell = CELL_BUMP_MIDDLE + 1;

                mb_cell_set(cell, x, y);

                /* the right cell is set like the left one */
                x += 8;
                cell = gMb.game->tileKindAt(x, y);
                if (cell >= CELL_FLOOR && cell <= CELL_ICE + 1)
                {
                    if (cell >= CELL_ICE && cell <= CELL_ICE + 1)
                        cell = CELL_BUMP_RIGHT + 1;
                    else
                        cell = CELL_BUMP_RIGHT;

                    mb_cell_set(cell, x, y);
                }
                else
                {
                    actor->state |= BUMP_NO_RIGHT;
                }
            }
        }
    }
}

/* Draws one of the three columns in the tilemap of the field. The last frame is the floor as it was
 * before. */
void mb_bumped_floor_draw_column(u16 mapOffset, u16 frame, u16 column, u8 cell)
{
    u16 *map = (u16 *)(VRAM + mapOffset);

    if ((cell >= CELL_ICE && cell <= CELL_ICE + 1) || cell == CELL_BUMP_LEFT + 1 ||
        cell == CELL_BUMP_MIDDLE + 1 || cell == CELL_BUMP_RIGHT + 1)
    {
        map[0] = gBumpedFloorTiles[1][frame][column];

        if (frame <= 4)
            map[32] = gBumpedFloorTiles[1][frame][column + 3];
        else
            map[32] = gCellTiles[cell + (column & 1)];
    }
    else
    {
        map[0] = gBumpedFloorTiles[0][frame][column];
        map[32] = gBumpedFloorTiles[0][frame][column + 3];
    }
}

/* 0 when the actor touches the box, otherwise BOX_MISSED */
#define BOX_MISSED 0xFF

u8 mb_actor_misses_box(struct MbActor *actor, s32 x, s32 y, s32 halfWidth, s32 halfHeight)
{
    x = (actor->x >> 8) + actor->boxX - x;
    if (x < 0)
        x = ~x + 1;
    if (halfWidth + actor->boxW < x)
        return BOX_MISSED;

    y = (actor->y >> 8) + actor->boxY - y;
    if (y < 0)
        y = ~y + 1;
    if (halfHeight + actor->boxH < y)
        return BOX_MISSED;

    return 0;
}

/* The next coin above a bumped floor, NO_ACTOR if there is none. The field is closed to a ring. */
u8 mb_bumped_floor_find_coin(struct MbActor *actor, u8 first)
{
    s32 x = (actor->x >> 8) + actor->boxX;
    s32 y = (actor->y >> 8) + actor->boxY;
    u8 w = actor->boxW;
    u8 h = actor->boxH;

    for (; first < ACTOR_COUNT; first++)
    {
        struct MbActor *other = gMb.actors[first];
        u16 kind = other->kind;

        if (kind == ACTOR_NONE)
            continue;

        if (kind == ACTOR_COIN && !other->untouchable)
        {
            if (mb_actor_misses_box(other, x, y, w, h) != BOX_MISSED)
                return first;
            if (x + 264 <= FIELD_WIDTH && mb_actor_misses_box(other, x + 264, y, w, h) != BOX_MISSED)
                return first;
            if (x - 264 >= -8 && mb_actor_misses_box(other, x - 264, y, w, h) != BOX_MISSED)
                return first;
        }
    }

    return NO_ACTOR;
}

/* One column to the right in the tilemap of the field; after the last one of a block it goes on in the other
 * block. */
u16 mb_next_map_column(u16 mapOffset)
{
    mapOffset = (mapOffset + 2) & (FIELD_MAP_BLOCK_RIGHT | 0x3E);
    if (!(mapOffset & 0x3E))
    {
        mapOffset += FIELD_MAP_BLOCK_RIGHT;
        mapOffset &= FIELD_MAP_BLOCK_RIGHT;
    }

    return mapOffset;
}

/* A frame of the bumped floor: it changes the tilemap of the field, and for the last picture the cells come
 * back. Alone every column is drawn after the cell at its place, over the link cable all three after the one
 * in the middle. From then on it collects the coins above it; only coins are looked for, so the other kinds
 * of actors never get here. */
void mb_bumped_floor_update(struct MbActor *actor)
{
    u8 frameTimer = actor->frameTimer;
    u8 middle = actor->work.bump->cell;
    u16 frame = actor->frame;
    s16 x = actor->x >> 8;
    s16 y = actor->y >> 8;
    u16 column;
    u16 row;
    u16 tilemap;
    u8 cell;

    /* nothing moves while the game is frozen */
    if (gMb.game->frozen)
        return;

    /* the column and the row of the bump in the field's tile map */
    column = ((x >> 3) * 2) & 0x3E;
    if (x > 255)
        column |= FIELD_MAP_BLOCK_RIGHT;

    row = ((y & 0xF8) << 3) - 0x40;
    if (y > 255)
        row += FIELD_MAP_BLOCK_DOWN;
    tilemap = row + FIELD_MAP_OFFSET;

    /* columns are only drawn for a floor at x 0 or more */
    if (x >= 0)
    {
        /* alone, or without a cartridge, each column takes the cell at its own place */
        if (gMb.game->playerMax == 0 || gMbNoCartridge == true)
        {
            s16 cellX = x;

            /* a side with no floor is not drawn */
            if (!(actor->state & BUMP_NO_LEFT))
            {
                cell = gMb.game->tileKindAt(cellX, y);
                mb_bumped_floor_draw_column(tilemap + column, frame, 0, cell);
            }

            /* the next column of the map is the middle one */
            column = mb_next_map_column(column);
            cellX += 8;
            cell = gMb.game->tileKindAt(cellX, y);
            mb_bumped_floor_draw_column(tilemap + column, frame, 1, cell);

            if (!(actor->state & BUMP_NO_RIGHT))
            {
                column = mb_next_map_column(column);
                cellX += 8;
                cell = gMb.game->tileKindAt(cellX, y);
                mb_bumped_floor_draw_column(tilemap + column, frame, 2, cell);
            }
        }
        else
        {
            /* over the link cable all three columns show the middle cell */
            cell = middle;
            if (!(actor->state & BUMP_NO_LEFT))
                mb_bumped_floor_draw_column(tilemap + column, frame, 0, cell);

            column = mb_next_map_column(column);
            mb_bumped_floor_draw_column(tilemap + column, frame, 1, cell);

            if (!(actor->state & BUMP_NO_RIGHT))
            {
                column = mb_next_map_column(column);
                mb_bumped_floor_draw_column(tilemap + column, frame, 2, cell);
            }
        }
    }

    /* after the last picture the bumped floor is removed */
    if (frame > 4)
    {
        mb_actor_remove(actor);
        return;
    }

    /* each picture lasts four frames */
    frameTimer++;
    actor->frameTimer = frameTimer;

    if (frameTimer > 3)
    {
        actor->frameTimer = 0;
        frame++;
        actor->frame = frame;

        /* the last picture: the cells come back to floor or ice */
        if (frame > 4)
        {
            if (!(actor->state & BUMP_NO_LEFT))
            {
                cell = gMb.game->tileKindAt(x, y);
                if (cell == CELL_BUMP_LEFT + 1 || cell == CELL_BUMP_RIGHT + 1 || cell == CELL_ICE ||
                    cell == CELL_ICE + 1)
                {
                    cell = CELL_ICE;
                }
                else
                {
                    cell = CELL_FLOOR;
                }

                mb_cell_set(cell, x, y);
            }

            /* the middle cell is set back to the cell that the bump hit */
            x += 8;
            mb_cell_set(middle, x, y);

            /* the right cell comes back too: ice or floor */
            if (!(actor->state & BUMP_NO_RIGHT))
            {
                x += 8;
                cell = gMb.game->tileKindAt(x, y);
                if (cell == CELL_BUMP_LEFT + 1 || cell == CELL_BUMP_RIGHT + 1 || cell == CELL_ICE ||
                    cell == CELL_ICE + 1)
                {
                    cell = CELL_ICE + 1;
                }
                else
                {
                    cell = CELL_FLOOR;
                }

                mb_cell_set(cell, x, y);
            }
        }

        /* while the floor is up, the actors on it are hit: coins go to the player, others give points */
        if (frame <= 5)
        {
            u8 player;
            u8 i;

            /* the player who hit the floor is the one who gets the bumped actors */
            for (i = 0, player = actor->timer; i < ACTOR_COUNT; i++)
            {
                struct MbActor *other;

                i = mb_bumped_floor_find_coin(actor, i);
                if (i == NO_ACTOR)
                    break;

                other = gMb.actors[i];

                /* only actors that are on the floor are hit, not those in the air */
                if (!other->inAir)
                {
                    u16 kind;

                    /* the bump song plays for each hit */
                    m4a_song_start(SONG_BUMP);

                    /* a coin goes to the player who hit the floor; an enemy gives him points */
                    kind = other->kind;
                    if (kind == ACTOR_COIN)
                    {
                        struct MbPlayer *winner = gMb.players[player];

                        /* a player who is out gets no coin: the coin flies up */
                        if (winner->size != SIZE_OUT)
                        {
                            struct MbCoinWork *coin;

                            /* the coin is counted for the player, and his coins are shown */
                            winner->coins++;
                            mb_player_show_coins(winner);

                            /* the coin remembers who took it and its number */
                            coin = other->work.coin;
                            if (coin != NULL)
                            {
                                coin->player = player;
                                coin->number = winner->coins;
                            }

                            /* the coin does its own reaction to the bump */
                            other->onBump(other);
                        }
                        else
                        {
                            other->vy = -0x200;
                            other->inAir = true;
                        }
                    }
                    else
                    {
                        /* an enemy on its back gives no points */
                        if (!other->onBack)
                            mb_add_score(player, POINTS_10);

                        /* a fireball or a freezie remembers the player who bumped it */
                        if (kind == ACTOR_FIREBALL)
                            other->work.fireball->player = player;
                        if (kind == ACTOR_FREEZIE)
                            other->work.freezie->player = player;

                        other->onBump(other);
                    }
                }
            }
        }
    }
}
