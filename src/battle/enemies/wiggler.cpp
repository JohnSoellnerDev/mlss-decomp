/* Attacks of Wiggler: the two runs over the bros and the wave when it stamps on the ground. */

#include "global.h"
#include "battle/actor.h"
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
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/sound_ids.h"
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

/* The task wiggler_wave_start_draw starts for wiggler_wave_draw_task. */
struct LayerTileTask
{
    u8 filler0[4]; /* unknown */
    u32 active;    /* 0 ends the task */
    Actor *owner;
};

#define WIGGLER_DISTANCE (80 * ONE_PIXEL)

typedef void (*BodyFunc)(Actor *);

static void wiggler_run_slow_wait(Actor *self);
static void wiggler_run_slow_over(Actor *self);
static void wiggler_run_slow_approach(Actor *self);
static s32 wiggler_part_contact_jump(Actor *body, Actor *partner, s32 face);
static void wiggler_hurt_run(Actor *self);
static void wiggler_run_approach(Actor *self);
static void wiggler_stamp_rear_up(Actor *self);
static void wiggler_stamp_wave_feet(Actor *self);
static void wiggler_stamp_wave_feet_2(Actor *self);
static void wiggler_stamp_wave_feet_3(Actor *self);

static void wiggler_stamp_drop(Actor *self);
static void wiggler_stamp_end(Actor *self);
static void wiggler_run_come(Actor *self);
static void wiggler_run_wait(Actor *self);
static void wiggler_run_over(Actor *self);
static void wiggler_wave_draw_task(LayerTileTask *task);
static void wiggler_stamp_wave(Actor *self);
static void wiggler_wave_spread(Actor *self);

/* One of the steps of 1/8 pixel toward the bro (both runs take them alike); it stops WIGGLER_DISTANCE
 * right of it. */
static void wiggler_run_slow_come(Actor *self)
{
    s16 offset[2]; /* in quarters */

    self->timer += 1;
    s16 *offsetY = &offset[1];
    Actor *target = self->target;
    s32 fromX = self->targetX - WIGGLER_DISTANCE;
    s32 distance = set_velocity_2d(&offset[0], offsetY, target->baseX - fromX, target->baseY - self->targetY,
                                   self->timer << 7);

    self->pos.x = self->targetX + (offset[0] << 2);
    self->pos.y = self->targetY + (*offsetY << 2);

    if ((self->timer << 7) >= distance)
    {
        play_sound(SE_APPARITION, -1);
        sprite_set_action(self, WIGGLER_RUNS_ON_THE_SPOT, SAME_SPRITE, 0);
        self->timer = 0;

        target = self->target;
        self->pos.x = target->baseX + WIGGLER_DISTANCE;
        self->pos.y = target->baseY;
        self->state = wiggler_run_slow_wait;
    }
}

/* ==========================================================================
 * The slow run: the body runs and comes back
 * ========================================================================== */

/* Wiggler waits for a moment. Then its whole body starts to run, and each part can hit a bro and be jumped
 * on. */
static void wiggler_run_slow_wait(Actor *self)
{
    /* After a moment all parts of the body run, and all of them can hit a bro and be jumped on. */
    if (++self->timer >= 32)
    {
        /* the body shows the run, and the rolling sound starts */
        sprite_set_action(self, WIGGLER_RUNS, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_ROLL, -1);
        ActorPart *entry = self->part->link;

        /* every part of the body is set up to touch the bros */
        while (1)
        {
            Actor *part = &entry->body;

            actor_load_touch_box(part, 0);
            part->target = self->target;
            part->hitMario = 0;
            part->hitLuigi = 0;
            part->hitOnce = self->hitOnce;
            part->skipHurt = self->skipHurt;

            /* each part takes the attack and the target of Wiggler */
            part->attack = self->attack;
            part->part->attackIndex = self->part->attackIndex;

            /* the attack's own values go on with it (Actor.work) */
            part->work[0] = self->work[0];
            part->work[1] = self->work[1];
            part->work[2] = self->work[2];

            /* the part can now hit a bro and be jumped on */
            contact_list_add_enemy(part);
            part->handlers[CONTACT_JUMP] = wiggler_part_contact_jump;
            part->handlers[CONTACT_HAMMER] = NULL;

            if (entry == self->part)
                break;

            entry = entry->link;
        }

        /* next: Wiggler goes off to the left and comes back */
        self->timer = 0;
        self->state = wiggler_run_slow_over;
    }
}

/* Wiggler runs off the screen to the left, comes back in from the right, and stops at its place. */
static void wiggler_run_slow_over(Actor *self)
{
    /* Off to the left, then in again from the right to its place */
    self->pos.x -= Q8(2.8);
    self->timer += 1;

    /* every six frames a running effect is shown at its place */
    if (self->timer > 5)
    {
        self->timer = 0;
        effect_spawn_at(EFFECT_WIGGLER_RUNS, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                        self->baseZ / ONE_PIXEL, self);
    }

    /* it has left the screen on the left */
    if (self->sprite->x < -48)
    {
        /* it comes back at the right edge of the screen */
        self->pos.x = gWorld->battleMap->camera_x() * ONE_PIXEL + 288 * ONE_PIXEL;
        self->pos.y = self->part->homeY;
        ActorPart *node = self->part->link;

        for (;;)
        {
            Actor *part = &node->body;

            /* while they come back the parts cannot hurt anyone */
            contact_list_remove(part);
            part->noContact = 0;
            part->target = 0;
            part->attack = 0;

            if (node == self->part)
                break;

            node = node->link;
        }
    }

    /* when it is back home, it stops there */
    if (self->baseX >= self->part->homeX)
    {
        s32 stopX = self->part->homeX;

        if (stopX >= self->pos.x)
        {
            self->pos.x = stopX;
            sprite_set_action(self, REST_ACTION, SAME_SPRITE, 0);
            sound_stop_song(SE_ENEMY_ROLL);
            self->state = NULL;
        }
    }
}

/* ==========================================================================
 * Starts of the runs, and jumps on the body
 * ========================================================================== */

bool wiggler_run_slow_start(Actor *self)
{
    self->state = wiggler_run_slow_approach;
    return true;
}

static void wiggler_run_slow_approach(Actor *self)
{
    sprite_set_action(self, WIGGLER_WALKS_UP, SAME_SPRITE, 0);
    self->timer = 0;
    self->targetX = self->baseX;
    self->targetY = self->baseY;
    self->state = wiggler_run_slow_come;
}

bool wiggler_run_start(Actor *self)
{
    self->state = wiggler_run_approach;
    return true;
}

bool wiggler_stamp_start(Actor *self)
{
    self->state = wiggler_stamp_rear_up;
    return true;
}

static s32 wiggler_part_contact_jump(Actor *body, Actor *partner, s32 face)
{
    u32 found;

    body->savedState = body->state;
    found = enemy_hit_by_jump(body, partner, face);
    if (found == 0)
        body->state = wiggler_hurt_run;

    return found;
}

/* After a jump on it it goes on with the state it had (savedState). */
static void wiggler_hurt_run(Actor *self)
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
        sprite_set_action(self, WIGGLER_RUNS, SAME_SPRITE, 0);
        self->state = self->savedState;
    }
}

static void wiggler_run_approach(Actor *self)
{
    sprite_set_action(self, WIGGLER_WALKS_UP, SAME_SPRITE, 0);
    self->timer = 0;
    self->targetX = self->baseX;
    self->targetY = self->baseY;
    self->state = wiggler_run_come;
}

/* ==========================================================================
 * The stamp: rear up, feet wave, drop
 * ========================================================================== */

static void wiggler_stamp_rear_up(Actor *self)
{
    sprite_set_action(self, WIGGLER_LIFTS_HEAD, SAME_SPRITE, 0);
    self->state = wiggler_stamp_wave_feet;
}

static void wiggler_stamp_wave_feet(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, WIGGLER_STEAMS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_WIGGLER_STEAMS, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                        self->baseZ / ONE_PIXEL, self);
        self->state = wiggler_stamp_wave_feet_2;
    }
}

static void wiggler_stamp_wave_feet_2(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, WIGGLER_REARS_UP, SAME_SPRITE, 0);
        self->state = wiggler_stamp_wave_feet_3;
    }
}

static void wiggler_stamp_wave_feet_3(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, WIGGLER_STANDS_UPRIGHT, SAME_SPRITE, 0);
        self->state = wiggler_stamp_drop;
    }
}

static void wiggler_stamp_drop(Actor *self)
{
    if (self->sprite->animDone)
    {
        sprite_set_action(self, WIGGLER_DROPS, SAME_SPRITE, 0);
        self->state = wiggler_stamp_wave;
    }
}

/* The ring takes the picture palette 15 while it is drawn from the tiles of the BG. */
static void wiggler_wave_start_draw(Actor *self)
{
    MEM_COPY(OBJ_PALETTE(15), gWorkBuf->savedPalettes[15], PALETTE_SIZE);
    gActiveObjList->palSlots[14] = gActiveObjList->palSlots[15];
    gActiveObjList->palSlots[15] |= OBJ_SLOT_FREE;
    draw_task_add(wiggler_wave_draw_task, self);
    self->state = wiggler_stamp_end;
}

static void wiggler_stamp_end(Actor *self)
{
    if (self->sprite->animDone)
        actor_end_attack(self);
}

/* Loads picture gEffectPictureIds[picture] (the next one when gSys.gbPlayer is set) as a 16-color palette
 * into OBJ palette (first palette of entry `entry`'s part) + entry, and marks that palette dirty
 * in gSys.objPalDirty. */
void load_obj_palette_picture(s32 entry, s32 picture)
{
    s32 paletteMask =
        gWorld->slots[entry]->body.sprite->palMask; /* bit n set: OBJ palette n is the sprite's */
    s32 palette = 0;

    while (((paletteMask >> palette) & 1) == 0)
        palette++;

    palette += entry;
    MEM_COPY(ARCHIVE_ENTRY(gEffectPictures, gEffectPictureIds[picture + (gSys.gbPlayer != 0)]),
             OBJ_PALETTE(palette), PALETTE_SIZE);
    gSys.objPalDirty |= 1 << palette;
}

/* ==========================================================================
 * The run at the bro: come, wait, run over
 * ========================================================================== */

/* Wiggler comes toward its bro in small steps, and stops a set distance to the bro's right. */
static void wiggler_run_come(Actor *self)
{
    /* One of the steps of 1/8 pixel toward the bro (both runs take them alike); it stops WIGGLER_DISTANCE
     * right of it. */
    s16 offset[2]; /* in quarters */

    self->timer += 1;
    s16 *offsetY = &offset[1];
    Actor *target = self->target;
    s32 fromX = self->targetX - WIGGLER_DISTANCE;
    s32 distance = set_velocity_2d(&offset[0], offsetY, target->baseX - fromX, target->baseY - self->targetY,
                                   self->timer << 7);

    self->pos.x = self->targetX + (offset[0] << 2);
    self->pos.y = self->targetY + (*offsetY << 2);

    /* Wiggler has arrived: it appears with a sound and runs on the spot */
    if ((self->timer << 7) >= distance)
    {
        play_sound(SE_APPARITION, -1);
        sprite_set_action(self, WIGGLER_RUNS_ON_THE_SPOT, SAME_SPRITE, 0);
        self->timer = 0;

        /* it is placed right of the bro */
        target = self->target;
        self->pos.x = target->baseX + WIGGLER_DISTANCE;
        self->pos.y = target->baseY;
        self->state = wiggler_run_wait;
    }
}

/* Wiggler runs on the spot for a moment, and then it runs over the screen. */
static void wiggler_run_wait(Actor *self)
{
    /* After a moment all parts of the body run, and all of them can hit a bro and be jumped on. */
    if (++self->timer >= 16)
    {
        /* the run starts, with the rolling sound */
        sprite_set_action(self, WIGGLER_RUNS, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_ROLL, -1);
        ActorPart *entry = self->part->link;

        while (1)
        {
            Actor *part = &entry->body;

            actor_load_touch_box(part, 0);
            part->target = self->target;
            part->hitMario = 0;
            part->hitLuigi = 0;
            part->hitOnce = self->hitOnce;
            part->skipHurt = self->skipHurt;

            part->attack = self->attack;
            part->part->attackIndex = self->part->attackIndex;

            /* the attack's own values go on with it (Actor.work) */
            part->work[0] = self->work[0];
            part->work[1] = self->work[1];
            part->work[2] = self->work[2];
            contact_list_add_enemy(part);
            part->handlers[CONTACT_JUMP] = wiggler_part_contact_jump;
            part->handlers[CONTACT_HAMMER] = NULL;

            if (entry == self->part)
                break;

            entry = entry->link;
        }

        /* next: the body goes off to the left and comes back */
        self->timer = 0;
        self->state = wiggler_run_over;
    }
}

/* Wiggler runs off the screen to the left and comes back from the right to its place, as in the slow run. */
static void wiggler_run_over(Actor *self)
{
    /* Off to the left, then in again from the right to its place */
    self->pos.x -= Q8(2.8);
    self->timer += 1;

    if (self->timer > 5)
    {
        self->timer = 0;
        effect_spawn_at(EFFECT_WIGGLER_RUNS, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                        self->baseZ / ONE_PIXEL, self);
    }

    /* it has left the screen on the left */
    if (self->sprite->x < -48)
    {
        self->pos.x = gWorld->battleMap->camera_x() * ONE_PIXEL + 288 * ONE_PIXEL;
        self->pos.y = self->part->homeY;
        ActorPart *node = self->part->link;

        /* the parts cannot hurt anyone while they come back */
        for (;;)
        {
            Actor *part = &node->body;

            contact_list_remove(part);
            part->noContact = 0;
            part->target = 0;
            part->attack = 0;

            if (node == self->part)
                break;

            node = node->link;
        }
    }

    /* when it is back home, it stops there */
    if (self->baseX >= self->part->homeX)
    {
        s32 stopX = self->part->homeX;

        if (stopX >= self->pos.x)
        {
            self->pos.x = stopX;
            sprite_set_action(self, REST_ACTION, SAME_SPRITE, 0);
            sound_stop_song(SE_ENEMY_ROLL);
            self->state = NULL;
        }
    }
}

/* ==========================================================================
 * The stamp's wave: drawing and spreading
 * ========================================================================== */

/* Draws the trail of the stamp wave while it spreads, and hands back the picture palettes when it is over. */
static void wiggler_wave_draw_task(LayerTileTask *task)
{
    Actor *owner = task->owner;

    if (owner->child != NULL)
    {
        /* the trail points are placed as background tiles */
        layer_tile_find_free_palettes();
        u32 tile = 512;

        /* the trail itself is the first point */
        for (SpriteNode *node = &owner->child->pos; node != NULL; node = node->next)
        {
            place_layer_tile(node->x / ONE_PIXEL, node->y / ONE_PIXEL, node->z / ONE_PIXEL, 0, tile);
            tile += 2;
        }
    }
    else
    {
        /* palette 15 is saved, and the palette slots are shifted */
        MEM_COPY(gWorkBuf->savedPalettes[15], OBJ_PALETTE(15), PALETTE_SIZE);
        gSys.objPalDirty |= 1 << 15;
        gActiveObjList->palSlots[15] = gActiveObjList->palSlots[14];
        gActiveObjList->palSlots[14] = gActiveObjList->palSlots[13];

        /* palettes that were lent are made free again */
        for (s32 i = 0; i < 15; i++)
        {
            if (gActiveObjList->palSlots[i] == PAL_SLOT_LENT)
                gActiveObjList->palSlots[i] = OBJ_SLOT_FREE;
        }

        /* the task is finished */
        task->active = 0;
    }
}

/* When the stamp has landed, a trail actor is made and spreads the wave around Wiggler. */
static void wiggler_stamp_wave(Actor *self)
{
    if (self->sprite->animDone)
    {
        /* Wiggler lands with an effect */
        sprite_set_action(self, WIGGLER_LANDS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_WIGGLER_LANDS, self->baseX / ONE_PIXEL, self->baseY / ONE_PIXEL,
                        self->baseZ / ONE_PIXEL, self);

        /* the trail is a new actor at the feet of Wiggler */
        Actor *trail = actor_spawn(self->part, 0, self->baseX / ONE_PIXEL - 20, self->baseY / ONE_PIXEL - 8,
                                   self->baseZ / ONE_PIXEL, 1, 1);
        self->child = trail;

        /* the wave starts small, at the center */
        trail->work[CIRCLE_RADIUS] = 0;
        trail->attack = self->attack;
        trail->target = self->target;
        trail->targetX = trail->pos.x;
        trail->targetY = trail->pos.y;
        trail->dx = 0;

        /* the trail gets 19 more points */
        for (s32 i = 0; i < 19; i++)
        {
            SpriteNode *node = sprite_node_alloc(trail->baseX, trail->baseY, trail->baseZ);

            node->next = trail->pos.next;
            trail->pos.next = node;
        }

        /* the trail spreads, and the wave is drawn */
        trail->state = wiggler_wave_spread;
        self->state = wiggler_wave_start_draw;
        play_sound(SE_QUAKE, -1);
    }
}

/* The ring of the stamp wave grows around Wiggler. A bro standing on the ground when the ring passes is
 * hit, and the wave ends when it is big enough. */
static void wiggler_wave_spread(Actor *self)
{
    self->dx += 20;
    self->work[CIRCLE_RADIUS] += self->dx;
    s32 radius = self->work[CIRCLE_RADIUS] / ONE_PIXEL;
    SpriteNode *node = &self->pos;
    SpriteNode *prev = node;
    s32 i = 0;

    /* the points of the trail are placed on the ring */
    while (node != NULL)
    {
        s32 angle = DIV(i * 96, 20) + 80;

        node->x = self->targetX + radius * (gCosineTable[angle & 0xFF] / 64);
        node->y = self->targetY + (radius * (gSineTable[angle & 0xFF] / 64)) / 2;

        /* points that are too high are cut off the trail */
        if (node->y <= 64 * ONE_PIXEL)
        {
            prev->next = NULL;
            while (node != NULL)
                node = sprite_node_release(node);

            break;
        }

        i++;
        prev = node;
        node = node->next;
    }

    /* the ring hits the bro it is aimed at, if he is on the ground */
    Actor *bro = self->target;
    s32 dx = (bro->baseX - self->targetX) / ONE_PIXEL;

    s32 dy = (bro->baseY - self->targetY) / ONE_PIXEL;
    s32 distance = gSqrt(dx * dx + dy * (dy << 2));
    if (distance - 8 < radius && radius < distance - 8 + 0x10 && bro->baseZ >= 0 &&
        bro->baseZ < 8 * ONE_PIXEL && !bro->hurt)
    {
        enemy_attack_hit(self, bro, FACE_UNKNOWN);
    }

    /* the other bro gets the same check */
    ActorPart *other = other_active_hero(bro->part);
    if (other != NULL)
    {
        bro = &other->body;
        dx = (bro->baseX - self->targetX) / ONE_PIXEL;

        dy = (bro->baseY - self->targetY) / ONE_PIXEL;
        distance = gSqrt(dx * dx + dy * (dy << 2));
        if (distance - 8 < radius && radius < distance - 8 + 0x10 && bro->baseZ >= 0 &&
            bro->baseZ < 8 * ONE_PIXEL && !other->body.hurt)
        {
            enemy_attack_hit(self, bro, FACE_UNKNOWN);
        }
    }

    /* the wave has spread far enough: it ends */
    if (radius >= 200)
    {
        sound_stop_song(SE_QUAKE);
        actor_release(self);
    }
}
