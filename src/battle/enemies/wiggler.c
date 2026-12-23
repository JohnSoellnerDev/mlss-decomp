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
#include "struct/battle_work.h"
#include "struct/obj_list_head.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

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
    u32 active;             /* 0 ends the task */
    struct Actor *owner;
};

#define WAVE_SHOW_ALL(node)

#define WIGGLER_DISTANCE (80 << 8)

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
        if ((self->timer << 7) >= distance)                                          \
        {                                                                            \
            play_sound(0xD5, -1);                                                    \
            sprite_set_action(self, 3, 0, 0);                                        \
            self->timer = 0;                                                         \
            target = self->target;                                                   \
            self->posX = target->baseX + WIGGLER_DISTANCE;                           \
            self->posY = target->baseY;                                              \
            self->state = next;                                                      \
        }                                                                            \
    }

/* After a moment all parts of the body run, and all of them can hit a bro and be jumped on. */
#define WIGGLER_START_RUNNING(self, frames, next)                                          \
    {                                                                                      \
        struct ActorPart *entry;                                                           \
        struct Actor *part;                                                                \
                                                                                           \
        if (++self->timer >= frames)                                                       \
        {                                                                                  \
            sprite_set_action(self, 5, 0, 0);                                              \
            play_sound(0x11A, -1);                                                         \
            entry = self->part->link;                                                      \
            while (1)                                                                      \
            {                                                                              \
                part = &entry->body;                                                       \
                actor_load_touch_box(part, 0);                                             \
                part->target = self->target;                                               \
                part->touchFlags.bits.hitMario = 0;                                        \
                part->touchFlags.bits.hitLuigi = 0;                                        \
                pass_hit_flags(part, self);                                                \
                part->attack = self->attack;                                               \
                part->part->attackFlags.bits.attack = self->part->attackFlags.bits.attack; \
                part->work.vars[0] = self->work.vars[0];                                   \
                part->work.vars[1] = self->work.vars[1];                                   \
                part->work.vars[2] = self->work.vars[2];                                   \
                contact_list_add_enemy(part);                                              \
                part->handlers[1] = wiggler_part_contact_jump;                             \
                part->handlers[2] = NULL;                                                  \
                if (entry == self->part)                                                   \
                    break;                                                                 \
                entry = entry->link;                                                       \
            }                                                                              \
            self->timer = 0;                                                               \
            self->state = next;                                                            \
        }                                                                                  \
    }

/* Off to the left, then in again from the right to its place */
#define WIGGLER_RUN_THROUGH(self)                                                      \
    {                                                                                  \
        struct ActorPart *node;                                                        \
        struct Actor *part;                                                            \
        s32 stopX;                                                                     \
                                                                                       \
        self->posX -= 0x2CC;                                                           \
        self->timer += 1;                                                              \
        if (self->timer > 5)                                                           \
        {                                                                              \
            self->timer = 0;                                                           \
            effect_spawn_at(0xD1D, BASE_PX(self), self);                               \
        }                                                                              \
        if (self->sprite->x < -0x30)                                                   \
        {                                                                              \
            self->posX = (battle_map_camera_x(gWorld->battleMap) << 8) + (0x120 << 8); \
            self->posY = self->part->homeY;                                            \
            node = self->part->link;                                                   \
            for (;;)                                                                   \
            {                                                                          \
                part = &node->body;                                                    \
                contact_list_remove(part);                                             \
                part->mode.bits.noContact = 0;                                         \
                part->target = 0;                                                      \
                part->attack = 0;                                                      \
                if (node == self->part)                                                \
                    break;                                                             \
                node = node->link;                                                     \
            }                                                                          \
        }                                                                              \
        if (self->baseX >= self->part->homeX)                                          \
        {                                                                              \
            stopX = self->part->homeX;                                                 \
            if (stopX >= self->posX)                                                   \
            {                                                                          \
                self->posX = stopX;                                                    \
                sprite_set_action(self, -1, 0, 0);                                     \
                sound_stop_song(0x11A);                                                \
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
    WIGGLER_START_RUNNING(self, 0x20, wiggler_run_slow_over);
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
             0x20);
    gSys.objPalDirty |= 1 << palette;
}

void wiggler_run_come(struct Actor *self)
{
    WIGGLER_STEP_TO_BRO(self, wiggler_run_wait);
}

void wiggler_run_wait(struct Actor *self)
{
    WIGGLER_START_RUNNING(self, 0x10, wiggler_run_over);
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
        tile = 0x200;
        /* the trail object itself starts like a node (its nodes, then its position) */
        for (node = (struct TileNode *)&owner->child->nodes; node != NULL; node = node->next)
        {
            place_layer_tile(node->x / 0x100, node->y / 0x100, node->z / 0x100, 0, tile);
            tile += 2;
        }
    }
    else
    {
        MEM_COPY(gWorkBuf->savedPalettes[15], OBJ_PALETTE(15), 0x20);
        gSys.objPalDirty |= 0x8000;
        gModelCtx->palSlots[15] = gModelCtx->palSlots[14];
        gModelCtx->palSlots[14] = gModelCtx->palSlots[13];
        for (i = 0; i < 15; i++)
        {
            if (gModelCtx->palSlots[i] == 0x1FFF)
                gModelCtx->palSlots[i] = 0xFFFF;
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

    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 0xB, 0, 0);
        effect_spawn_at(0xD5F, BASE_PX(self), self);
        trail = actor_spawn(self->part, 0, self->baseX / 0x100 - 0x14, self->baseY / 0x100 - 8,
                            self->baseZ / 0x100, 1, 1);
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
        play_sound(0x8C, -1);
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

    WAVE_WIDEN(self, 0x14, 20, WAVE_SHOW_ALL);

    bro = self->target;
    WAVE_DISTANCE(self, bro);
    WAVE_HITS(self, bro, !bro->mode.bits.hurt);
    other = other_active_hero(bro->part);
    if (other != NULL)
    {
        bro = &other->body;
        WAVE_DISTANCE(self, bro);
        WAVE_HITS(self, bro, !other->body.mode.bits.hurt);
    }
    if (radius > 0xC7)
    {
        sound_stop_song(0x8C);
        actor_release(self);
    }
}

/* The ring takes the picture palette 15 while it is drawn from the tiles of the BG. */
void wiggler_wave_start_draw(struct Actor *self)
{
    MEM_COPY(OBJ_PALETTE(15), gWorkBuf->savedPalettes[15], 0x20);
    gModelCtx->palSlots[14] = gModelCtx->palSlots[15];
    gModelCtx->palSlots[15] |= 0xFFFF;
    draw_task_add(wiggler_wave_draw_task, self);
    self->state = wiggler_stamp_end;
}

s32 wiggler_part_contact_jump(struct Actor *body, struct Actor *partner, s32 kind)
{
    u32 found;

    body->savedState = body->state;
    found = enemy_hit_by_jump(body, partner, kind);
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
    if (self->sprite->flags.bits.animDone)
        actor_end_attack(self);
}

void wiggler_stamp_rear_up(struct Actor *self)
{
    sprite_set_action(self, 6, 0, 0);
    self->state = wiggler_stamp_wave_feet;
}

void wiggler_run_approach(struct Actor *self)
{
    sprite_set_action(self, 2, 0, 0);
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
    if (self->sprite->anim == 0)
    {
        sprite_set_action(self, 5, 0, 0);
        self->state = self->savedState;
    }
}

void wiggler_run_slow_approach(struct Actor *self)
{
    sprite_set_action(self, 2, 0, 0);
    self->timer = 0;
    self->targetX = self->baseX;
    self->targetY = self->baseY;
    self->state = wiggler_run_slow_come;
}

void wiggler_stamp_wave_feet(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 7, 0, 0);
        effect_spawn_at(0xD26, BASE_PX(self), self);
        self->state = wiggler_stamp_wave_feet_2;
    }
}

void wiggler_stamp_wave_feet_2(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 8, 0, 0);
        self->state = wiggler_stamp_wave_feet_3;
    }
}

void wiggler_stamp_wave_feet_3(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 9, 0, 0);
        self->state = wiggler_stamp_drop;
    }
}

void wiggler_stamp_drop(struct Actor *self)
{
    if (self->sprite->flags.bits.animDone)
    {
        sprite_set_action(self, 0xA, 0, 0);
        self->state = wiggler_stamp_wave;
    }
}
