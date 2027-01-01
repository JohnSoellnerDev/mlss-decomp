/* The trash can in a battle between two players. Its lid opens and closes; who is thrown into it finds
 * something that helps him, but he cannot jump out again for five seconds. */

#include "mario_bros/player_motion.h"
#include "mario_bros/trash_can.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/battle_result.h"
#include "mario_bros/pow_block.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/egg.h"
#include "mario_bros/fish_bone.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/shell.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite_list.h"

#define LID_FRAMES       300 /* the lid stays open or closed */
#define CAN_MIN_FRAMES   300 /* a player cannot leave the can earlier */
#define CAN_GRAVITY      0x60
#define CAN_BOUNCE_SPEED 0x400

/* ==========================================================================
 * Falling and catching
 * ========================================================================== */

#include "data/mario_bros/trash_can/gTrashCanPictures_refs.inc"

/* sprite lists: enum MbCanPicture */
const struct MbOam *const gTrashCanPictures[6] = {
#include "data/mario_bros/trash_can/gTrashCanPictures.inc"
};

/* enum MbCanPicture */
const u16 gTrashCanWobbles[3][4] = {
#include "data/mario_bros/trash_can/gTrashCanWobbles.inc"
};

/* enum MbCanItem: for a small and a super player; when he has more coins than the other one, as many or
 * fewer; chosen by the frame counter */
const u8 gTrashCanItems[2][3][10] = {
#include "data/mario_bros/trash_can/gTrashCanItems.inc"
};

MbCanGiveFn *const gTrashCanGiveTable[7] = {
#include "data/mario_bros/trash_can/gTrashCanGiveTable.inc"
};

MbActorFn *const gTrashCanStateTable[5] = {
#include "data/mario_bros/trash_can/gTrashCanStateTable.inc"
};

/* The POW block or a hit from below throws it up. */
void mb_trash_can_bounce(struct MbActor *actor)
{
    if (!actor->inAir)
    {
        actor->inAir = true;
        actor->vy = -CAN_BOUNCE_SPEED;
        m4a_song_start(SONG_CAN);
    }
}

/* CAN_SETUP */
void mb_trash_can_init(struct MbActor *actor)
{
    struct MbCanWork *work;

    if (actor->work.can == NULL)
    {
        work = mb_heap_alloc(&gMb.heap, sizeof(struct MbCanWork));
        actor->work.can = work;
    }

    work = actor->work.can;
    work->unused0 = 0;
    work->hasItem = false;
    work->wobble = WOBBLE_NONE;
    work->inside = NULL;
    work->onLid = NULL;
    work->opened = false;
    work->timer = LID_FRAMES;

    actor->x = 123 << 8;
    actor->y = 456 << 8;
    actor->boxX = 12;
    actor->boxY = 16;
    actor->boxW = 8;
    actor->boxH = 15;
    actor->onPow = mb_trash_can_bounce;
    actor->state++;
}

/* Lets it fall onto the floor below it. */
void mb_trash_can_fall(struct MbActor *actor)
{
    s16 x = (actor->x >> 8) + actor->boxX;
    s32 y = actor->y;

    /* the can falls, speeding up with gravity each frame */
    y += actor->vy;
    actor->vy += CAN_GRAVITY;
    actor->y = y;

    if (actor->vy >= 0)
    {
        u8 (*tileKindAt)(s16 x, s16 y);
        u8 cell;
        u8 floor;

        y += (actor->boxY + actor->boxH) << 8;
        cell = gMb.game->tileKindAt(x, y >> 8);
        if (cell != CELL_AIR)
        {
            /* a bump tile under it: the can bounces up, with a sound */
            if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
            {
                actor->inAir = true;
                actor->vy = -CAN_BOUNCE_SPEED;
                m4a_song_start(SONG_CAN);
            }
            else
            {
                tileKindAt = gMb.game->tileKindAt;
                floor = cell;

                /* the can is moved up until it is out of the floor tile */
                do
                {
                    actor->y -= 16;
                    y -= 16;
                    cell = tileKindAt(x, y >> 8);
                } while (cell == floor);

                /* if it was in the air, it lands with a sound */
                if (actor->inAir)
                    m4a_song_start(SONG_CAN);

                actor->inAir = false;
                actor->vy = 0;
            }
        }
    }
}

/* CAN_WAIT: it opens for a player who is thrown and comes near, otherwise from time to time. While somebody
 * stands on the lid it stays closed. */
void mb_trash_can_wait(struct MbActor *actor)
{
    s32 x = actor->x + (actor->boxX << 8);
    s32 y = actor->y - 0x800;
    struct MbCanWork *work = actor->work.can;
    u16 picture;
    u8 i;

    /* the can falls first, if it is in the air */
    mb_trash_can_fall(actor);
    picture = CAN_CLOSED;

    /* every player is looked at: one who is thrown near the can opens it */
    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        struct MbPlayer *player = gMb.players[i];
        s32 distance = player->x + (player->boxX << 8) - x;

        if (distance < 0)
            distance = -distance;

        if (distance <= 0x4000)
        {
            /* and not too far up or down */
            distance = player->y + (player->boxY << 8) - y;
            if (distance < 0)
                distance = -distance;

            /* a player who is thrown, and helpless, opens the lid */
            if (distance <= 0x4000 && player->helpless)
            {
                picture = CAN_OPEN;
                work->opened = true;
            }
        }
    }

    /* the lid closes: the timer starts for the next time it opens */
    if (work->opened && actor->tile == CAN_OPEN && picture == CAN_CLOSED)
    {
        work->timer = LID_FRAMES;
        work->opened = false;
    }
    else if (gMb.phase == BATTLE_PLAY && picture == CAN_CLOSED)
    {
        /* in the battle the lid opens and shuts by the timer */
        work->timer--;
        picture = actor->tile;

        if (work->timer == 0)
        {
            /* somebody stands on the lid: it stays shut */
            if (picture == CAN_CLOSED && work->onLid != NULL)
            {
                work->timer = 1;
            }
            else
            {
                /* the lid switches: open, or closed again */
                picture ^= CAN_OPEN;
                work->timer = LID_FRAMES;
            }
        }
    }

    /* the picture changed: the can makes its sound */
    if (actor->tile != picture)
        m4a_song_start(SONG_CAN);

    actor->tile = picture;
}

/* CAN_CATCH */
void mb_trash_can_catch(struct MbActor *actor)
{
    struct MbCanWork *work = actor->work.can;
    struct MbPlayer *player = work->inside;
    s32 canY, y, vy;

    mb_trash_can_fall(actor);
    canY = actor->y;
    y = player->y;
    vy = player->vy;
    if (vy < 0x280)
        vy = 0x280;

    y += vy;
    player->y = y;

    if (canY <= y)
    {
        player->vy = 0;
        player->y = canY;
        player->hidden = true;

        actor->goesRight = player->goesRight;
        actor->timer = 0;
        actor->state++;

        player->state = PLAYER_FINISHED;
        m4a_song_start(SONG_CAN);
        work->hasItem = true;
    }
}

/* ==========================================================================
 * What comes out
 * ========================================================================== */

/* CAN_FISH_BONE */
void mb_can_give_fish_bone(struct MbActor *actor, struct MbPlayer *player)
{
    u16 index = mb_fish_bone_spawn(player);

    if (index != NO_ACTOR_U16)
    {
        struct MbActor *item = gMb.actors[index];

        player->holds = HOLDS_ACTOR;
        player->held.actor = item;
    }
}

/* CAN_NOTHING */
void mb_can_give_nothing(struct MbActor *actor, struct MbPlayer *player) {}

/* CAN_COIN_EGG */
void mb_can_give_coin_egg(struct MbActor *actor, struct MbPlayer *player)
{
    u16 index = mb_egg_spawn(player, EGG_COIN);

    if (index != NO_ACTOR_U16)
    {
        struct MbActor *item = gMb.actors[index];

        player->holds = HOLDS_ACTOR;
        player->held.actor = item;
    }
}

/* CAN_STAR_EGG: not while Bowser or a star is there or a player still has the power of one */
void mb_can_give_star_egg(struct MbActor *actor, struct MbPlayer *player)
{
    u16 star;
    u16 refused = mb_actor_find_kind(ACTOR_BOWSER);
    u8 i;

    refused++; /* 0: there is no such actor */
    for (i = 0; i <= gMb.game->playerMax; i++)
        refused |= gMb.players[i]->starTimer;

    star = mb_actor_find_kind(ACTOR_STAR);
    star++;
    if (refused | star)
    {
        mb_can_give_fish_bone(actor, player);
    }
    else
    {
        u16 index = mb_egg_spawn(player, EGG_STAR);

        if (index != NO_ACTOR_U16)
        {
            struct MbActor *item = gMb.actors[index];

            player->holds = HOLDS_ACTOR;
            player->held.actor = item;
        }
    }
}

/* CAN_HEART_EGG */
void mb_can_give_heart_egg(struct MbActor *actor, struct MbPlayer *player)
{
    u16 index = mb_egg_spawn(player, EGG_HEART);

    if (index != NO_ACTOR_U16)
    {
        struct MbActor *item = gMb.actors[index];

        player->holds = HOLDS_ACTOR;
        player->held.actor = item;
    }
}

/* CAN_POW */
void mb_can_give_pow(struct MbActor *actor, struct MbPlayer *player)
{
    u16 index = mb_pow_lift(player, 0, player->y >> 8, NO_CELL);

    if (index != NO_ACTOR_U16)
    {
        struct MbActor *item = gMb.actors[index];

        item->vy = 0;
        player->holds = HOLDS_ACTOR;
        player->held.actor = item;
    }
}

/* CAN_SHELL: only one at a time, otherwise a POW block */
void mb_can_give_shell(struct MbActor *actor, struct MbPlayer *player)
{
    u16 shell = mb_actor_find_kind(ACTOR_SHELL);

    shell++; /* 0: there is no such actor */
    if (shell)
    {
        mb_can_give_pow(actor, player);
    }
    else
    {
        u16 index = mb_shell_spawn_carried(player);

        if (index != NO_ACTOR_U16)
        {
            struct MbActor *item = gMb.actors[index];

            player->holds = HOLDS_ACTOR;
            player->held.actor = item;
        }
    }
}

/* Gives the player who jumps out something into his hands. Who has fewer coins gets the better things. */
void mb_can_give_item(struct MbActor *actor, struct MbPlayer *player)
{
    u8 size = player->size - 1;

    /* only a player with empty hands gets something */
    if (player->holds == HOLDS_NOTHING)
    {
        struct MbPlayer *other;
        u8 id = player->id;
        u8 rank;
        u8 luck;
        u8 item;

        other = gMb.players[(id ^ 1) & 1];

        /* the rank: 0 when the other is out or he has more coins, 1 when even, 2 when fewer */
        if (other->size == SIZE_OUT)
            rank = 0;
        else if (player->coins > other->coins)
            rank = 0;
        else if (player->coins == other->coins)
            rank = 1;
        else
            rank = 2;

        luck = gMb.frameCounter / 26;
        if (luck > 9)
            luck = 0;

        /* the item from the table; a number out of range gives the fish bone */
        item = gTrashCanItems[size][rank][luck];
        if (item < CAN_COIN_EGG || item > CAN_FISH_BONE)
            item = CAN_FISH_BONE;
        gTrashCanGiveTable[item](actor, player);
    }
}

/* ==========================================================================
 * A player inside
 * ========================================================================== */

/* CAN_OCCUPIED: left, right and A shake the can; after five seconds A lets the player jump out. */
void mb_trash_can_occupied(struct MbActor *actor)
{
    struct MbCanWork *work = actor->work.can;
    struct MbPlayer *player = work->inside;
    u8 goesRight = actor->goesRight;
    u8 charged = player->charged;
    u8 wobble = work->wobble;

    u16 timer = actor->timer;
    u16 pressed = gMb.pressedKeys;
    u16 held = gMb.heldKeys;
    mb_trash_can_fall(actor);

    /* left or right shakes the can */
    if (wobble == WOBBLE_NONE && (pressed & (DPAD_LEFT | DPAD_RIGHT)))
    {
        goesRight ^= 1;
        actor->frame = 0;
        wobble = WOBBLE_LEFT;
        if (pressed & DPAD_RIGHT)
            wobble = WOBBLE_RIGHT;

        m4a_song_start(SONG_CAN);
    }

    /* the time inside counts up; after five seconds A lets the player out */
    timer++;
    actor->timer = timer;

    if (timer < CAN_MIN_FRAMES)
    {
        /* before the time is up, A shakes the can, too */
        if (wobble == WOBBLE_NONE && (pressed & A_BUTTON))
        {
            goesRight ^= 1;
            actor->frame = 0;
            wobble = WOBBLE_LEFT;
            if (goesRight)
                wobble = WOBBLE_RIGHT;

            m4a_song_start(SONG_CAN);
        }

        /* the time is not up: the A press cannot let the player out */
        pressed = 0;
    }
    else
    {
        timer = CAN_MIN_FRAMES;
    }

    /* A, or a shake of the POW block, lets the player jump out */
    if (((pressed & A_BUTTON) || gMb.game->powShake) && (charged || work->onLid == NULL))
    {
        mb_player_set_posture(player, POSTURE_STAND);

        /* an item in the can is handed over */
        if (work->hasItem)
            mb_can_give_item(actor, player);

        work->hasItem = false;
        player->state = PLAYER_WALK;
        player->airMode = AIR_JUMP;
        player->untouchable = true;
        player->safeTimer = 127;
        player->helpless = false;
        player->hidden = false;

        /* a charged player jumps with the big jump */
        if (charged)
        {
            player->vy = -RUN_JUMP_SPEED;
            charged = false;

            /* a player who holds something does not get the high jump */
            if (player->holds != HOLDS_NOTHING)
                player->airMode = AIR_JUMP;
            else
                player->airMode = AIR_HIGH_JUMP;
        }
        else
        {
            player->vy = -JUMP_SPEED;
        }

        m4a_song_start(SONG_JUMP);
        player->vx = 0;
        timer = 0;
        actor->state++;
    }
    else
    {
        u8 chargeTimer;

        /* A while somebody stands on the lid: he is thrown up */
        if (work->onLid != NULL && (pressed & A_BUTTON) && wobble == WOBBLE_NONE)
        {
            struct MbPlayer *other;
            s32 vx;

            actor->frame = 0;
            wobble = WOBBLE_LID;
            other = work->onLid;
            other->vy = -0x104;
            vx = other->vx;
            if (vx == 0)
                vx = other->facesRight ? 0x47 : -0x47;

            other->vx = vx;
        }

        /* holding down charges the jump; after 47 frames the player is charged */
        chargeTimer = player->chargeTimer;

        if (held & DPAD_DOWN)
        {
            chargeTimer++;
            if (chargeTimer > 47)
            {
                if (!charged)
                    m4a_song_start(SONG_CHARGED);

                charged = true;
                player->spinTimer = 0;
                player->spinFrame = 0;
                chargeTimer = 0;
            }
        }
        else
        {
            chargeTimer = 0;
        }

        player->chargeTimer = chargeTimer;
    }

    actor->timer = timer;
    actor->goesRight = goesRight;
    player->charged = charged;
    work->wobble = wobble;
}

/* CAN_LET_OUT: the lid stays open until the player is gone. */
void mb_trash_can_let_out(struct MbActor *actor)
{
    u16 timer = actor->timer;
    struct MbCanWork *work = actor->work.can;
    struct MbPlayer *player = work->inside;

    mb_trash_can_fall(actor);

    if (player->vy >= 0)
    {
        player->priority = 1;
        player->untouchable = false;
    }

    timer++;
    if (timer > 47)
    {
        actor->state = CAN_WAIT;
        work->inside = NULL;
        actor->tile = CAN_OPEN;
        work->timer = LID_FRAMES;
    }

    actor->timer = timer;
}

/* ==========================================================================
 * Animation and the update
 * ========================================================================== */

/* Chooses the picture. */
void mb_trash_can_animate(struct MbActor *actor)
{
    struct MbCanWork *work = actor->work.can;
    u8 state = actor->state;
    u8 frameTimer = actor->frameTimer;
    u8 frame = actor->frame;
    u8 wobble = work->wobble;

    /* in the air: the head shows while it falls with a player inside */
    if (actor->inAir)
    {
        if (actor->vy >= 0)
        {
            if (state == CAN_OCCUPIED)
                actor->tile = CAN_WITH_HEAD;

            return;
        }

        actor->tile = CAN_CLOSED;
    }

    /* inside a player: the can wobbles, one picture after the other */
    if (state == CAN_OCCUPIED)
    {
        actor->tile = CAN_CLOSED;

        if (wobble != WOBBLE_NONE)
        {
            actor->tile = gTrashCanWobbles[wobble - 1][frame];

            /* every wobble picture stays for two frames, four pictures in all */
            frameTimer++;
            if (frameTimer > 1)
            {
                frameTimer = 0;
                frame++;
                if (frame > 3)
                    wobble = WOBBLE_NONE;
            }

            actor->frameTimer = frameTimer;
            actor->frame = frame;
            work->wobble = wobble;
        }
    }

    /* the can opens to let the player out */
    if (state == CAN_LET_OUT)
        actor->tile = CAN_OPEN;
}

/* The keys of the player inside count here, not those of the player on this console. The original does not
 * look whether somebody is inside: the keys that it reads through a null pointer are not used then. */
void mb_trash_can_update(struct MbActor *actor)
{
    struct MbCanWork *work = actor->work.can;
    u8 state = actor->state;
    struct MbPlayer *player;

    /* the can acts while the game is not frozen, or when it is set up */
    if (!gMb.game->frozen || state == CAN_SETUP)
    {
        if (gMb.game->playerMax != 0)
        {
            u8 localPlayer = gMb.game->localPlayer;

            /* the keys of the player inside come in for this can */
            if (work != NULL)
            {
                player = work->inside;
                gMb.pressedKeys = gMb.playerKeys[player->id][KEYS_PRESSED];
                gMb.heldKeys = gMb.playerKeys[player->id][KEYS_HELD];
            }

            /* the routine of the state runs with those keys */
            gTrashCanStateTable[state](actor);

            /* the keys of this console come back */
            gMb.pressedKeys = gMb.playerKeys[localPlayer][KEYS_PRESSED];
            gMb.heldKeys = gMb.playerKeys[localPlayer][KEYS_HELD];
        }
        else
        {
            gTrashCanStateTable[state](actor);
        }

        /* then the picture is chosen */
        mb_trash_can_animate(actor);
    }

    /* the head of the player inside, drawn over the can */
    if (actor->tile == CAN_WITH_HEAD)
    {
        struct MbSprite sprite;

        player = work->inside;
        sprite.x = (actor->x >> 8) - gMb.scroll[1].x + 4;
        sprite.y = (actor->y >> 8) - gMb.scroll[1].y - 8;
        sprite.hFlip = player->facesRight;
        sprite.vFlip = false;
        sprite.palette = player->palette;
        sprite.tile = 0;

        /* a small player gets a different head picture */
        if (player->size <= SIZE_SMALL)
        {
            sprite.tile = 0x92;
            sprite.y += 3;
        }

        sprite.priority = 0;
        sprite.objMode = 0;
        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.size = 1;
        mb_sprite_add(&sprite);
    }

    /* the can is drawn at its place on the screen */
    mb_sprite_add_list(gTrashCanPictures[actor->tile], (actor->x >> 8) - gMb.scroll[1].x,
                       (actor->y >> 8) - gMb.scroll[1].y);

    /* the lid is empty again, unless the game is frozen */
    if (!gMb.game->frozen || state == CAN_SETUP)
        work->onLid = NULL;
}
