/* Attacks of Wiggler: the two runs over the bros and the wave when it stamps on the ground. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_screen.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/ground_wave.h"
#include "battle/enemies/wiggler.h"
#include "effect/battle_effects.h"
#include "gfx/archive.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/battle_work.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum WigglerAction
{
    WIGGLER_STANDS = 0,
    WIGGLER_WALKS_UP = 2,
    WIGGLER_RUNS_ON_THE_SPOT = 3,
    WIGGLER_RUNS = 5,
    WIGGLER_LIFTS_HEAD = 6,
    WIGGLER_STEAMS = 7, /* its head bobs up and down */
    WIGGLER_REARS_UP = 8,
    WIGGLER_STANDS_UPRIGHT = 9,
    WIGGLER_DROPS = 10,
    WIGGLER_LANDS = 11
};

enum WigglerEffect
{
    EFFECT_WIGGLER_RUNS = 0xD1D,   /* dust behind it */
    EFFECT_WIGGLER_STEAMS = 0xD26, /* smoke to both sides, with a sound */
    EFFECT_WIGGLER_LANDS = 0xD5F   /* a ring of dust, the map shakes, with a sound */
};

struct TileNode
{
    struct TileNode *next;
    s32 x;
    s32 y;
    s32 z;
};

/* The task wiggler_wave_start_draw starts for wiggler_wave_draw_task. */
struct LayerTileTask
{
    u8 filler0[4];
    u32 active; /* 0 ends the task */
    struct Actor *owner;
};

#define WAVE_SHOW_ALL(node)

#define WIGGLER_DISTANCE PIXELS(80)

/* One of the steps of 1/8 pixel towards the bro (both runs take them alike); it stops WIGGLER_DISTANCE right
 * of it. */
#define WIGGLER_STEP_TO_BRO(self, next)                                              \
    {                                                                                \
        s16 offset[2]; /* in quarters */                                             \
        s16 *offsetY;                                                                \
        struct Actor *target;                                                        \
        s32 fromX;                                                                   \
        s32 distance;                                                                \
                                                                                     \
        self->timer += 1;                                                            \
        offsetY = &offset[1];                                                        \
        target = self->target;                                                       \
        fromX = self->targetX - WIGGLER_DISTANCE;                                    \
        distance = set_velocity_2d(&offset[0], offsetY, target->baseX - fromX,       \
                                   target->baseY - self->targetY, self->timer << 7); \
        self->posX = self->targetX + (offset[0] << 2);                               \
        self->posY = self->targetY + (*offsetY << 2);                                \
                                                                                     \
        if ((self->timer << 7) >= distance)                                          \
        {                                                                            \
            play_sound(SE_APPARITION, -1);                                           \
            PLAY(self, WIGGLER_RUNS_ON_THE_SPOT);                                    \
            self->timer = 0;                                                         \
            target = self->target;                                                   \
            self->posX = target->baseX + WIGGLER_DISTANCE;                           \
            self->posY = target->baseY;                                              \
                                                                                     \
            self->state = next;                                                      \
        }                                                                            \
    }

/* After a moment all parts of the body run, and all of them can hit a bro and be jumped on. */
#define WIGGLER_START_RUNNING(self, frames, next)                                \
    {                                                                            \
        struct ActorPart *entry;                                                 \
        struct Actor *part;                                                      \
                                                                                 \
        if (++self->timer >= frames)                                             \
        {                                                                        \
            PLAY(self, WIGGLER_RUNS);                                            \
            play_sound(SE_ENEMY_ROLL, -1);                                       \
                                                                                 \
            entry = self->part->link;                                            \
            while (1)                                                            \
            {                                                                    \
                part = &entry->body;                                             \
                actor_load_touch_box(part, 0);                                   \
                part->target = self->target;                                     \
                part->touchFlags.hitMario = 0;                                   \
                part->touchFlags.hitLuigi = 0;                                   \
                pass_hit_flags(part, self);                                      \
                part->attack = self->attack;                                     \
                part->part->attackFlags.attack = self->part->attackFlags.attack; \
                part->work.vars[0] = self->work.vars[0];                         \
                part->work.vars[1] = self->work.vars[1];                         \
                part->work.vars[2] = self->work.vars[2];                         \
                contact_list_add_enemy(part);                                    \
                part->handlers[CONTACT_JUMP] = wiggler_part_contact_jump;        \
                part->handlers[CONTACT_HAMMER] = NULL;                           \
                                                                                 \
                if (entry == self->part)                                         \
                    break;                                                       \
                entry = entry->link;                                             \
            }                                                                    \
                                                                                 \
            self->timer = 0;                                                     \
            self->state = next;                                                  \
        }                                                                        \
    }

/* Off to the left, then in again from the right to its place */
#define WIGGLER_RUN_THROUGH(self)                                                      \
    {                                                                                  \
        struct ActorPart *node;                                                        \
        struct Actor *part;                                                            \
        s32 stopX;                                                                     \
                                                                                       \
        self->posX -= FIXED(2.8);                                                      \
        self->timer += 1;                                                              \
        if (self->timer > 5)                                                           \
        {                                                                              \
            self->timer = 0;                                                           \
            effect_spawn_at(EFFECT_WIGGLER_RUNS, BASE_PX(self), self);                 \
        }                                                                              \
                                                                                       \
        if (self->sprite->x < -48)                                                     \
        {                                                                              \
            self->posX = PIXELS(battle_map_camera_x(gWorld->battleMap)) + PIXELS(288); \
            self->posY = self->part->homeY;                                            \
                                                                                       \
            node = self->part->link;                                                   \
            for (;;)                                                                   \
            {                                                                          \
                part = &node->body;                                                    \
                contact_list_remove(part);                                             \
                part->mode.noContact = 0;                                              \
                part->target = 0;                                                      \
                part->attack = 0;                                                      \
                                                                                       \
                if (node == self->part)                                                \
                    break;                                                             \
                node = node->link;                                                     \
            }                                                                          \
        }                                                                              \
                                                                                       \
        if (self->baseX >= self->part->homeX)                                          \
        {                                                                              \
            stopX = self->part->homeX;                                                 \
            if (stopX >= self->posX)                                                   \
            {                                                                          \
                self->posX = stopX;                                                    \
                PLAY(self, REST_ACTION);                                               \
                sound_stop_song(SE_ENEMY_ROLL);                                        \
                self->state = NULL;                                                    \
            }                                                                          \
        }                                                                              \
    }

void wiggler_run_slow_come(struct Actor *self)
{
    WIGGLER_STEP_TO_BRO(self, wiggler_run_slow_wait);
}

void wiggler_run_slow_wait(struct Actor *self)
{
    WIGGLER_START_RUNNING(self, 32, wiggler_run_slow_over);
}

void wiggler_run_slow_over(struct Actor *self)
{
    WIGGLER_RUN_THROUGH(self);
}

/* Loads picture gPictureOffsets[picture] (the next one when gSys.gbPlayer is set) as a 16-colour palette
 * into OBJ palette (first palette of entry `entry`'s part) + entry, and marks that palette dirty
 * in gSys.objPalDirty. */
void load_obj_palette_picture(s32 entry, s32 picture)
{
    s32 paletteMask;
    s32 palette;

    paletteMask = gWorld->slots[entry]->body.sprite->palMask; /* bit n set: OBJ palette n is the sprite's */
    palette = 0;
    while (((paletteMask >> palette) & 1) == 0)
        palette++;

    palette += entry;
    MEM_COPY(picture_entry(gPictureOffsets[gSys.gbPlayer != 0 ? picture + 1 : picture]), OBJ_PALETTE(palette),
             PALETTE_SIZE);
    gSys.objPalDirty |= 1 << palette;
}

void wiggler_run_come(struct Actor *self)
{
    WIGGLER_STEP_TO_BRO(self, wiggler_run_wait);
}

void wiggler_run_wait(struct Actor *self)
{
    WIGGLER_START_RUNNING(self, 16, wiggler_run_over);
}

void wiggler_run_over(struct Actor *self)
{
    WIGGLER_RUN_THROUGH(self);
}

void wiggler_wave_draw_task(struct LayerTileTask *task)
{
    struct Actor *owner = task->owner;
    struct TileNode *node;
    u32 tile;
    s32 i;

    if (owner->child != NULL)
    {
        layer_tile_find_free_palettes();
        tile = 512;

        /* the trail object itself starts like a node (its nodes, then its position) */
        for (node = (struct TileNode *)&owner->child->nodes; node != NULL; node = node->next)
        {
            place_layer_tile(TO_PIXELS(node->x), TO_PIXELS(node->y), TO_PIXELS(node->z), 0, tile);
            tile += 2;
        }
    }
    else
    {
        MEM_COPY(gWorkBuf->savedPalettes[15], OBJ_PALETTE(15), PALETTE_SIZE);
        gSys.objPalDirty |= 1 << 15;
        gModelCtx->palSlots[15] = gModelCtx->palSlots[14];
        gModelCtx->palSlots[14] = gModelCtx->palSlots[13];

        for (i = 0; i < 15; i++)
        {
            if (gModelCtx->palSlots[i] == PAL_SLOT_LENT)
                gModelCtx->palSlots[i] = OBJ_SLOT_FREE;
        }

        task->active = 0;
    }
}

typedef void (*BodyFunc)(struct Actor *);

void wiggler_stamp_wave(struct Actor *self)
{
    struct Actor *trail;
    struct SpriteNode *node;
    s32 i;

    if (self->sprite->flags.animDone)
    {
        PLAY(self, WIGGLER_LANDS);
        effect_spawn_at(EFFECT_WIGGLER_LANDS, BASE_PX(self), self);

        trail = actor_spawn(self->part, 0, TO_PIXELS(self->baseX) - 20, TO_PIXELS(self->baseY) - 8,
                            TO_PIXELS(self->baseZ), 1, 1);
        self->child = trail;
        trail->work.circle.radius = 0;
        trail->attack = self->attack;
        trail->target = self->target;
        trail->targetX = trail->posX;
        trail->targetY = trail->posY;
        trail->u.dx = 0;

        for (i = 0; i < 19; i++)
        {
            node = sprite_node_alloc(trail->baseX, trail->baseY, trail->baseZ);
            node->next = trail->nodes;
            trail->nodes = node;
        }

        trail->state = wiggler_wave_spread;
        self->state = wiggler_wave_start_draw;
        play_sound(SE_QUAKE, -1);
    }
}

void wiggler_wave_spread(struct Actor *self)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Actor *bro;
    struct ActorPart *other;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dx;
    s32 dy;
    s32 distance;

    WAVE_WIDEN(self, 20, 20, WAVE_SHOW_ALL);

    bro = self->target;
    WAVE_DISTANCE(self, bro);
    WAVE_HITS(self, bro, !bro->mode.hurt);

    other = other_active_hero(bro->part);
    if (other != NULL)
    {
        bro = &other->body;
        WAVE_DISTANCE(self, bro);
        WAVE_HITS(self, bro, !other->body.mode.hurt);
    }

    if (radius >= 200)
    {
        sound_stop_song(SE_QUAKE);
        actor_release(self);
    }
}

/* The ring takes the picture palette 15 while it is drawn from the tiles of the BG. */
void wiggler_wave_start_draw(struct Actor *self)
{
    MEM_COPY(OBJ_PALETTE(15), gWorkBuf->savedPalettes[15], PALETTE_SIZE);
    gModelCtx->palSlots[14] = gModelCtx->palSlots[15];
    gModelCtx->palSlots[15] |= OBJ_SLOT_FREE;
    draw_task_add(wiggler_wave_draw_task, self);

    self->state = wiggler_stamp_end;
}

s32 wiggler_part_contact_jump(struct Actor *body, struct Actor *partner, s32 face)
{
    u32 found;

    body->savedState = body->state;
    found = enemy_hit_by_jump(body, partner, face);
    if (found == 0)
        body->state = wiggler_hurt_run;

    return found;
}

u32 wiggler_stamp_start(struct Actor *self)
{
    self->state = wiggler_stamp_rear_up;
    return 1;
}

u32 wiggler_run_start(struct Actor *self)
{
    self->state = wiggler_run_approach;
    return 1;
}

u32 wiggler_run_slow_start(struct Actor *self)
{
    self->state = wiggler_run_slow_approach;
    return 1;
}

void wiggler_stamp_end(struct Actor *self)
{
    if (self->sprite->flags.animDone)
        actor_end_attack(self);
}

void wiggler_stamp_rear_up(struct Actor *self)
{
    PLAY(self, WIGGLER_LIFTS_HEAD);
    self->state = wiggler_stamp_wave_feet;
}

void wiggler_run_approach(struct Actor *self)
{
    PLAY(self, WIGGLER_WALKS_UP);
    self->timer = 0;
    self->targetX = self->baseX;
    self->targetY = self->baseY;

    self->state = wiggler_run_come;
}

/* After a jump on it it goes on with the state it had (savedState). */
void wiggler_hurt_run(struct Actor *self)
{
    BodyFunc prevState = self->state;

    if (self->savedState != NULL)
        self->savedState(self);
    if (prevState != self->state)
    {
        self->savedState = self->state;
        self->state = wiggler_hurt_run;
    }

    if (self->sprite->anim == WIGGLER_STANDS)
    {
        PLAY(self, WIGGLER_RUNS);
        self->state = self->savedState;
    }
}

void wiggler_run_slow_approach(struct Actor *self)
{
    PLAY(self, WIGGLER_WALKS_UP);
    self->timer = 0;
    self->targetX = self->baseX;
    self->targetY = self->baseY;

    self->state = wiggler_run_slow_come;
}

void wiggler_stamp_wave_feet(struct Actor *self)
{
    if (self->sprite->flags.animDone)
    {
        PLAY(self, WIGGLER_STEAMS);
        effect_spawn_at(EFFECT_WIGGLER_STEAMS, BASE_PX(self), self);
        self->state = wiggler_stamp_wave_feet_2;
    }
}

void wiggler_stamp_wave_feet_2(struct Actor *self)
{
    if (self->sprite->flags.animDone)
    {
        PLAY(self, WIGGLER_REARS_UP);
        self->state = wiggler_stamp_wave_feet_3;
    }
}

void wiggler_stamp_wave_feet_3(struct Actor *self)
{
    if (self->sprite->flags.animDone)
    {
        PLAY(self, WIGGLER_STANDS_UPRIGHT);
        self->state = wiggler_stamp_drop;
    }
}

void wiggler_stamp_drop(struct Actor *self)
{
    if (self->sprite->flags.animDone)
    {
        PLAY(self, WIGGLER_DROPS);
        self->state = wiggler_stamp_wave;
    }
}
