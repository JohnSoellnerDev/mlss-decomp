/* The core of the battle: numbers that pop up, the VBlank and scanline tasks, how the bros and enemies are
 * hurt, the contact list, button and word sprites, and the task lists. */

#include <string.h>

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/bros/hero_moves.h"
#include "battle/damage.h"
#include "battle/tile_window.h"
#include "effect/battle_effects.h"
#include "gba/oam.h"
#include "gfx/archive.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "script/battle_values.h"
#include "script/script_vars.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_params.h"
#include "struct/battle_sound.h"
#include "struct/battle_work.h"
#include "struct/game_vars.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/hardware.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define IRQ_SLOT_VCOUNT 3 /* for set_irq_callback */

/* OBJ palettes of the number popups (number_popup's kind) */
#define POPUP_PAL_NUMBER  11
#define POPUP_PAL_SPECIAL 14 /* OBJ_PALETTE(14), loaded before use */

/* The number of number_popup or heal_popup_spawn, from World.nodePool */
struct PopupNode
{
    struct PopupNode *next;
    s32 x; /* screen position, 8.8 fixed point */
    s32 y;
    u8 *out; /* 1 while the number shows, then 0; may be NULL */
    s16 vx;  /* speed per frame, 8.8 fixed point */
    s16 vy;
    u8 filler14[2];
    u16 life; /* frames left in the current step */
    s16 kind; /* OBJ palette (POPUP_PAL_*) */
};

extern const u8 gBattleWordRecords[];
extern const u16 gBattleWordSounds[];
extern const u8 gBattleWordHalfWidths[];
extern const u16 gBattleWordSprites[];
extern const u8 gBrosMoveCounters[];
extern const u8 gBrosMoveHintCounts[];
extern const u8 gBrosMoveHints[];

/* draw_number for the functions of this file: writes the digits of a BCD number from right to left */
static inline void draw_digits(u32 tiles, s32 x, s32 y, u32 palette, u32 centred)
{
    u16 *oam;

    if (centred != 0)
        x = number_right_edge(tiles, x);

    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (tiles & 0xF) * 2 + 73;

        x = OAM_X(x - 8);
        oam[0] = y | OAM_TALL;
        oam[1] = x;
        oam[2] = tile | OAM_PALETTE(palette);
        oam += 4;
        tiles >>= 4;
    } while (tiles != 0);

    gSys.oamCur = oam;
}

/* As draw_task_add and late_task_add, for the functions of this file */
static inline struct TaskNode *new_draw_task(struct World *world, void *fn)
{
    struct TaskNode *task = world->taskFree;

    world->taskFree = task->next;
    task->next = world->drawTasks;
    task->fn = fn;
    task->timer = 0;
    world->drawTasks = task;

    return task;
}

static inline struct TaskNode *new_late_task(void *fn, struct World *world)
{
    struct TaskNode *task = world->taskFree;

    world->taskFree = task->next;
    task->next = world->lateTasks;
    task->fn = fn;
    task->timer = 0;
    world->lateTasks = task;

    return task;
}

/* Takes a cleared node for a popup number from the pool. */
static inline struct PopupNode *new_popup(struct World **world)
{
    struct PopupNode *node = (*world)->nodePool.popups;

    (*world)->nodePool.popups = node->next;
    MEM_FILL(0, node, sizeof(struct PopupNode));
    return node;
}

/* Shows `value` as a number that flies off from the world point (x, y, z), to the left for side 1, else
 * to the right. kind is its OBJ palette (POPUP_PAL_*); *out is 1 until it is gone. */
struct TaskNode *number_popup(u32 value, s32 x, s32 y, s32 z, s32 side, s32 kind, u8 *out)
{
    struct TaskNode *task;
    struct PopupNode *node;
    struct World **pworld;

    if (side == 1)
        return number_popup_left(value, x, y, z, kind);

    pworld = &gWorld;
    task = new_draw_task(*pworld, number_popup_wait_right);
    node = new_popup(pworld);

    /* world point to screen */
    battle_map_world_to_screen((*pworld)->battleMap, &x, &y, &z, 0);
    if (out != NULL)
        *out = 1;
    node->out = out;
    node->x = PIXELS(x + 8);
    node->vx = FIXED(1);
    node->y = PIXELS(y - 16);
    node->vy = -FIXED(2.4);
    node->kind = kind;
    node->life = 14;

    task->fn = number_popup_fly_right;
    task->obj = (u8 *)to_bcd(value);
    task->data = node;

    return task;
}

/* Gives a popup's node back to the pool. */
static inline void free_popup(struct PopupNode *node)
{
    if (node != NULL)
    {
        node->next = gWorld->nodePool.popups;
        gWorld->nodePool.popups = node;
    }
}

/* Moves and draws a flying number: it slows down sideways and falls ever faster. */
static inline void number_popup_fly(struct TaskNode *task, struct PopupNode *node)
{
    node->vx = (node->vx * 250) / 256;
    node->vy += FIXED(0.24);
    node->x += node->vx;
    node->y += node->vy;
    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), node->kind, 0);
    gWorld->displayFlags.popupBusy = 1;
}

/* After 14 frames of flying the number rests for 24 frames. */
void number_popup_fly_right(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    number_popup_fly(task, node);
    if (--node->life == 0)
    {
        node->life = 24;
        task->fn = number_popup_rest_right;
    }
}

/* Draws the number where it is until its time is over, then ends it. */
static inline void number_popup_rest(struct TaskNode *task)
{
    struct PopupNode *node = task->data;
    u8 *out;
    s16 life;
    s32 lifeLeft;

    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), node->kind, 0);
    gWorld->displayFlags.popupBusy = 1;
    lifeLeft = node->life - 1;

    node->life = lifeLeft;
    life = lifeLeft;
    if (life == 0)
    {
        out = node->out;
        if (out != NULL)
            *out = 0;

        free_popup(node);
        task->fn = NULL;
    }
}

void number_popup_rest_right(struct TaskNode *task)
{
    number_popup_rest(task);
}

/* number_popup's side 1. It has no `out`. */
struct TaskNode *number_popup_left(u32 value, s32 x, s32 y, s32 z, s32 kind)
{
    struct TaskNode *task;
    struct PopupNode *node;
    struct World **pworld;

    pworld = &gWorld;
    task = new_draw_task(*pworld, number_popup_wait_left);
    node = new_popup(pworld);

    /* world point to screen */
    battle_map_world_to_screen((*pworld)->battleMap, &x, &y, &z, 0);
    node->x = PIXELS(x - 12);
    node->vx = -FIXED(0.8);
    node->y = PIXELS(y - 24);
    node->vy = -FIXED(1.4);
    node->kind = kind;
    node->life = 14;

    task->fn = number_popup_fly_left;
    task->obj = (u8 *)to_bcd(value);
    task->data = node;

    return task;
}

void number_popup_fly_left(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    number_popup_fly(task, node);
    if (--node->life == 0)
    {
        node->life = 24;
        task->fn = number_popup_rest_left;
    }
}

void number_popup_rest_left(struct TaskNode *task)
{
    number_popup_rest(task);
}

/* Shows `value` as healed points: the number waits for 10 frames, rises for 20, rests for 30, then flies
 * off to the top while it shrinks. flag is not used. */
struct TaskNode *heal_popup_spawn(u32 digit, s32 x, s32 y, s32 z, u32 flag)
{
    struct World **pworld;
    struct PopupNode *node;
    struct TaskNode *task;

    MEM_COPY(battle_picture_palette(13), OBJ_PALETTE(14), PALETTE_SIZE);
    gSys.objPalDirty |= 1 << 14;
    pworld = &gWorld;
    task = new_draw_task(*pworld, heal_popup_wait);
    node = new_popup(pworld);
    battle_map_world_to_screen((*pworld)->battleMap, &x, &y, &z, 0);

    if (digit <= 9)
        node->x = x + 4;
    else
        node->x = x + 8;

    node->x = PIXELS(node->x);
    node->y = PIXELS(y);
    node->vy = -FIXED(1);
    node->life = 10;
    task->obj = (u8 *)to_bcd(digit);
    task->data = node;

    return task;
}

/* The number speeds up and shrinks, and ends above the screen. */
void heal_popup_fly_off(struct TaskNode *task)
{
    struct PopupNode *node = task->data;
    s32 life;

    node->vy -= 180;
    node->y += node->vy;
    life = node->life - 1;
    node->life = life;
    draw_number_scaled((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y),
                       ((s16)node->life * 2 + (s16)node->life) * 4, 0);
    gWorld->displayFlags.popupBusy = 1;

    if (TO_PIXELS(node->y) <= -16)
    {
        free_popup(node);
        task->fn = NULL;
    }
}

/* Draws a BCD number at (x, y) at scale / 256 of its size; from 256 on at full size. With centred
 * set x is its middle. */
void draw_number_scaled(u32 digits, s32 x, s32 y, s32 scale, s32 centred)
{
    u16 *oam;
    s32 affineSlot;
    s32 invScale;
    struct OamAffineParams *params;

    if (scale <= 0)
        return;
    if (scale >= FIXED(1))
    {
        draw_digits(digits, x, y, 14, 0);
        return;
    }

    oam = gSys.oamCur;
    affineSlot = gWorld->affine.affineNext--;
    invScale = DIV(FIXED(1) * 256, scale);
    params = OAM_AFFINE(affineSlot);
    params->pa = invScale;
    params->pb = 0;
    params->pc = 0;
    params->pd = scale;

    y = OAM_Y(y - 8);
    x -= 4;

    if (centred != 0)
        x = number_right_edge(digits, x);
    do
    {
        s32 tile = (digits & 0xF) * 2 + 73;

        x = OAM_X(x - 8);
        oam[0] = y | (OAM_TALL | OAM_AFFINE_DOUBLE);
        oam[1] = x | OAM_MATRIX(affineSlot);
        oam[2] = tile | OAM_PALETTE(14);
        oam += 4;
        digits >>= 4;
    } while (digits != 0);

    gSys.oamCur = oam;
}

/* Calls `handler` in every frame when the screen reaches scanline `line`. frameFn runs once a frame, and
 * the node ends when it sets node->fn to NULL; without one it stays. Nodes with the same line run in the
 * order they came. */
struct RasterNode *raster_line_add(void *handler, s32 line, void *frameFn)
{
    struct RasterNode *node;
    struct RasterNode *cur;
    struct RasterNode *prev;

    set_irq_callback(IRQ_SLOT_VCOUNT, raster_irq_vcount);
    REG_IME = 0;
    REG_BUF_DISPSTAT &= 0xFF; /* clear the VCOUNT line setting */
    REG_BUF_DISPSTAT |= DISPSTAT_VCOUNT_IRQ;
    REG_IE |= IRQ_VCOUNT;
    REG_IF |= IRQ_VCOUNT;
    REG_IME = 1;

    node = (struct RasterNode *)gWorld->taskFree;
    gWorld->taskFree = gWorld->taskFree->next;

    cur = gWorld->rasterList;
    prev = NULL;
    while (1)
    {
        if (cur == NULL || line < cur->line)
        {
            node->next = cur;
            if (prev == NULL)
                gWorld->rasterList = node;
            else
                prev->next = node;
            break;
        }

        prev = cur;
        cur = cur->next;
    }

    if (frameFn != NULL)
        node->fn = frameFn;
    else
        node->fn = (void *)raster_frame_nop;

    node->handler = handler;
    node->line = line;
    return node;
}

/* Runs every task of a list in order. The nodes whose fn is NULL afterwards go back to the pool. */
static inline void step_task_list(struct TaskNode **list)
{
    struct TaskNode *prev;
    struct TaskNode *node;
    struct TaskNode *next;

    prev = NULL;
    node = *list;
    while (node != NULL)
    {
        next = node->next;

        if (node->fn != NULL)
            node->fn(node);
        if (node->fn != NULL)
        {
            prev = node;
        }
        else
        {
            if (prev != NULL)
            {
                prev->next = next;
            }
            else if (*list == node)
            {
                *list = next;
            }
            else
            {
                struct TaskNode *cur = *list;

                do
                {
                    prev = cur;
                    cur = prev->next;
                } while (cur != node);

                prev->next = next;
            }

            node->next = gWorld->taskFree;
            gWorld->taskFree = node;
        }

        node = next;
    }
}

/* The battle's VBlank callback: runs the VBlank tasks and what the raster nodes do once a frame, sends
 * the tile window's changes, and sets the VCOUNT interrupt up for the first raster line. */
void battle_vblank(void)
{
    struct RasterNode *first;

    if (gWorld->frameHook != NULL)
        gWorld->frameHook();

    step_task_list(&gWorld->frameTasks);

    if (gWorld->tileWindow != NULL)
        tile_window_flush(gWorld->tileWindow);

    if (gWorld->rasterList != NULL)
    {
        step_task_list((struct TaskNode **)&gWorld->rasterList);

        first = gWorld->rasterList;
        if (first != NULL)
        {
            REG_IME = 0;
            REG_DISPSTAT &= 0xFF;
            REG_DISPSTAT = (first->line << DISPSTAT_VCOUNT_SHIFT) | DISPSTAT_VCOUNT_IRQ | REG_DISPSTAT;
            REG_IE |= IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = 1;
            gWorld->rasterCur = first;
        }
        else
        {
            set_irq_callback(IRQ_SLOT_VCOUNT, NULL);
            REG_IME = 0;
            REG_BUF_DISPSTAT &= ~DISPSTAT_VCOUNT_IRQ;
            REG_IE &= ~IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = 1;
        }
    }
}

/* VCOUNT interrupt: runs the raster nodes of this line and sets the interrupt up for the next line. It
 * waits for the HBlank before that, so what the handlers of the next line do starts between two lines. */
void raster_irq_vcount(void)
{
    struct RasterNode *node;
    struct RasterNode *next;
    s32 line;
    s32 nextLine;
    u32 dispstat;
    s32 (*hblankFlag)(void);

    node = gWorld->rasterCur;
    line = node->line;
    hblankFlag = in_hblank;
    for (;;)
    {
        if (node->handler != NULL)
            node->handler(node);

        next = node->next;
        if (next == NULL)
            return;

        nextLine = next->line;
        if (line < nextLine)
        {
            gWorld->rasterCur = next;
            dispstat = nextLine << DISPSTAT_VCOUNT_SHIFT;

            while (hblankFlag() == 0)
                ;

            REG_IME = 0;
            REG_DISPSTAT = REG_DISPSTAT & 0xFF;
            dispstat |= DISPSTAT_VCOUNT_IRQ;
            dispstat |= REG_DISPSTAT;
            REG_DISPSTAT = dispstat;
            REG_IE |= IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = 1;
            return;
        }

        node = next;
    }
}

/* Shows a number for a hit (kinds 0-2 in white, 4 in the colours of palette 17) or for healing (3). It flies
 * to the left for a bro (side->id < 0) */
#define SHOW_NUMBER(value, kind, x, y, z, side, shown)                       \
    switch (kind)                                                            \
    {                                                                        \
    case 0:                                                                  \
    case 1:                                                                  \
    case 2:                                                                  \
        if ((side)->id < 0)                                                  \
            number_popup(value, x, y, z, 1, POPUP_PAL_NUMBER, shown);        \
        else                                                                 \
            number_popup(value, x, y, z, 0, POPUP_PAL_NUMBER, shown);        \
        break;                                                               \
                                                                             \
    case 4:                                                                  \
        gWorld->usedPalettes |= 1 << 14;                                     \
                                                                             \
        if ((side)->id < 0)                                                  \
            number_popup(value, x, y, z, 1, POPUP_PAL_SPECIAL, shown);       \
        else                                                                 \
            number_popup(value, x, y, z, 0, POPUP_PAL_SPECIAL, shown);       \
                                                                             \
        MEM_COPY(battle_picture_palette(17), OBJ_PALETTE(14), PALETTE_SIZE); \
        gSys.objPalDirty |= 1 << 14;                                         \
        break;                                                               \
                                                                             \
    case 3:                                                                  \
        if ((side)->id < 0)                                                  \
            heal_popup_spawn(value, x, y, z, 1);                             \
        else                                                                 \
            heal_popup_spawn(value, x, y, z, 0);                             \
        break;                                                               \
    }

/* Pops `value` up at the actor's position plus (x, y, z); kind as for SHOW_NUMBER. Nothing for a negative
 * value. */
void actor_show_number(struct Actor *obj, s32 value, s32 kind, s32 x, s32 y, s32 z)
{
    if (value < 0)
        return;

    x += TO_PIXELS(obj->baseX) + obj->ofsX;
    y += TO_PIXELS(obj->baseY) + obj->ofsY;
    z += TO_PIXELS(obj->baseZ) + obj->ofsZ;
    SHOW_NUMBER(value, kind, x, y, z, obj->part, &obj->popupY.shown)
}

/* A bro without HP who carries the other one drops him */
#define DROP_CARRIED_HERO(world, part_)                                  \
    if ((world)->brosFlags.carrying && part_->hp == 0)                   \
    {                                                                    \
        (world)->brosFlags.carrying = 0;                                 \
        if (part_->id == PART_ID_MARIO)                                  \
            (world)->slots[SLOT_LUIGI]->body.state = hero_dropped_start; \
        else                                                             \
            (world)->slots[SLOT_MARIO]->body.state = hero_dropped_start; \
    }

/* Shows what the last hit did: the number at the point it was given, then the hurt pose of a bro, or for
 * an enemy the hit effect and its hurt action, and the word for a lucky or critical hit. */
void actor_show_hit(struct Actor *obj)
{
    u32 pose;
    s32 popupValue;
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 kind;
    struct ActorPart *ring;
    s8 action;
    s32 shift;

    pose = obj->hitEffect;
    popupValue = obj->damage;
    posX = obj->popupX;
    posY = obj->popupY.start;
    posZ = obj->popupZ;
    kind = obj->popupKind;
    ring = obj->part;

    if (popupValue >= 0 && !obj->showFlags.noPopup)
    {
        SHOW_NUMBER(popupValue, kind, posX, posY, posZ, ring, &obj->popupY.shown)
    }

    if (pose != 0 && !obj->showFlags.noPose)
    {
        if (ring->id < 0)
        {
            DROP_CARRIED_HERO(gWorld, ring)
            new_late_task(hero_hurt_step, gWorld)->obj = obj;
            shift = ring->id + 1;
            PLAY_SPRITE_ONCE(obj, ONLY_ACTION, pose - shift)
            obj->mode.hold = 1;
        }
        else
        {
            if (!ring->battleFlags.tossed)
                effect_spawn_at(pose, posX, posY, posZ, obj);

            if (!obj->sprite->flags.hidden)
            {
                if (ring->battleFlags.tossed)
                {
                    struct TaskNode *task;

                    action = ring->setup->tossedAction;
                    task = new_late_task(enemy_hurt_wait, gWorld);
                    task->obj = obj;
                    task->timer = 12;
                }
                else
                {
                    action = ring->setup->hurtAction;
                }

                if (action != REST_ACTION)
                    PLAY(obj, action);
                ring->battleFlags.tossed = 0;
                obj->mode.hold = 1;
            }
        }
    }

    switch (kind)
    {
    case POPUP_NORMAL:
        break;
    case POPUP_LUCKY:
        battle_word_show(WORD_LUCKY, obj, -32, -19);
        break;
    case POPUP_CRITICAL:
        battle_word_show(WORD_CRITICAL, obj, -32, -19);
        break;
    case POPUP_HEALS:
        break;
    case POPUP_POISON:
        break;
    }

    obj->showFlags.noPopup = obj->showFlags.noPopupNext;
    obj->showFlags.noPose = obj->showFlags.noPoseNext;
    obj->attacker = 0;
}

/* Lets a bro show the status (enum BattleStatus) a hit has given him. */
void hero_hurt_start(struct Actor *obj, s32 status)
{
    struct ActorPart *ring = obj->part;
    struct World **worldSlot;
    void *step;

    switch (status)
    {
    case STATUS_DOWN:
        if (ring->id == PART_ID_MARIO)
        {
            PLAY_SPRITE(obj, DOWN_SPIN, SPRITE_MARIO_DOWN);
            play_sound(SE_MARIO_DOWN, -1);
        }
        else
        {
            PLAY_SPRITE(obj, DOWN_SPIN, SPRITE_LUIGI_DOWN);
            play_sound(SE_LUIGI_DOWN, -1);
        }
        break;

    case STATUS_TRIPPED:
        if (ring->id == PART_ID_MARIO)
        {
            PLAY_SPRITE(obj, TRIPPED_SLIP, SPRITE_MARIO_TRIPPED);
            play_sound(SE_MARIO_OUCH, -1);
        }
        else
        {
            PLAY_SPRITE(obj, TRIPPED_SLIP, SPRITE_LUIGI_TRIPPED);
            play_sound(SE_LUIGI_TRIPPED, -1);
        }
        break;

    case STATUS_POISON_SHORT:
        if (ring->id == PART_ID_MARIO)
        {
            PLAY_SPRITE(obj, ONLY_ACTION, SPRITE_MARIO_POISONED_SHORT);
            play_sound(SE_HERO_POISONED, -1);
        }
        else
        {
            PLAY_SPRITE(obj, ONLY_ACTION, SPRITE_LUIGI_POISONED_SHORT);
            play_sound(SE_BURNT, -1);
        }
        break;

    case STATUS_POISON:
        if (ring->id == PART_ID_MARIO)
        {
            PLAY_SPRITE(obj, ONLY_ACTION, SPRITE_MARIO_POISONED);
            play_sound(SE_HERO_POISONED, -1);
        }
        else
        {
            PLAY_SPRITE(obj, ONLY_ACTION, SPRITE_LUIGI_POISONED);
            play_sound(SE_BURNT, -1);
        }
        break;

    default:
        return;
    }

    obj->sprite->flags.mode = ANIM_LOOP;
    obj->mode.hold = 1;
    obj->hitEffect = 0;
    step = hero_hurt_step;
    worldSlot = &gWorld;
    new_late_task(step, *worldSlot)->obj = obj;
    DROP_CARRIED_HERO(*worldSlot, ring)
}

/* Task: the bro is over the hit. He gets up, or is knocked out when he has no HP left. */
void hero_hurt_end(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    obj->mode.hold = 0;

    if (obj->part->hp == 0)
    {
        obj->part->battleFlags.goingDown = 1;
        hero_ko_start(task);
        load_effect_sprites(EFFECT_KNOCKED_OUT);
        return;
    }

    HERO_SET_ACTION(obj, HERO_STAND);
    if (obj->part->status & STATUS_TRIPPED)
    {
        if (obj->part->id == PART_ID_MARIO)
            play_sound(SE_KNOCK, -1);
        else
            play_sound(SE_KNOCK, -1);
    }

    task->fn = NULL;
}

/* Task: knocks a bro out. He flies 22 pixels back. */
void hero_ko_start(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    part_release(obj->part);
    obj->state = NULL;
    obj->onEnd = NULL;

    if (obj->part->id == PART_ID_MARIO)
    {
        PLAY_SPRITE(obj, DOWN_SPIN, SPRITE_MARIO_DOWN);
        play_sound(SE_HERO_KO, -1);
    }
    else
    {
        PLAY_SPRITE(obj, DOWN_SPIN, SPRITE_LUIGI_DOWN);
        play_sound(SE_HERO_KO, -1);
    }

    obj->sprite->flags.mode = ANIM_LOOP;
    path_set_end(obj, TO_PIXELS(obj->baseX) - 22, TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ), FIXED(1));
    path_set_speed(obj, FIXED(0.5));
    task->fn = hero_ko_move;
}

/* Takes actor off the contact list and clears its handlers (prev, cur and next are scratch variables) */
#define CONTACT_LIST_UNLINK(actor, prev, cur, next) \
    prev = NULL;                                    \
    cur = gWorld->objs;                             \
    if (cur != NULL)                                \
    {                                               \
        do                                          \
        {                                           \
            next = cur->link.activeNext;            \
                                                    \
            if (cur == actor)                       \
            {                                       \
                if (prev != NULL)                   \
                    prev->link.activeNext = next;   \
                else                                \
                    gWorld->objs = next;            \
                                                    \
                actor->handlers[0] = NULL;          \
                actor->handlers[1] = NULL;          \
                actor->handlers[2] = NULL;          \
                actor->handlers[3] = NULL;          \
                actor->link.activeNext = NULL;      \
                break;                              \
            }                                       \
                                                    \
            prev = cur;                             \
            cur = next;                             \
        } while (cur != NULL);                      \
    }

/* Checks an object of the contact list against a bro. How the bro meets it (part->touchFlags.contact) picks
 * the handler. If he doesn't fend it off, handlers[CONTACT_BODY] runs too: the object hits the bro. An effect
 * that follows an actor (hitbox_follow) stands for that actor. */
void contact_check_hero(struct Actor *obj, struct Actor *part)
{
    struct Actor *owner;
    struct Actor *cur;
    struct Actor *prev;
    struct Actor *next;
    ContactHandler handler;
    u32 contact;
    s32 face;
    s32 result;
    u32 heroBit;

    if (obj->state == hitbox_follow)
        owner = obj->child;
    else
        owner = obj;

    contact = part->touchFlags.contact;
    handler = owner->handlers[contact];
    if (part->mode.hold)
        return;
    if (owner->touchFlags.skipHurt && part->mode.hurt)
        return;

    if (owner->touchFlags.hitOnce)
    {
        if (part->part->id == PART_ID_LUIGI)
        {
            if (owner->touchFlags.hitLuigi)
                return;
        }
        else if (part->part->id == PART_ID_MARIO)
        {
            if (owner->touchFlags.hitMario)
                return;
        }
    }

    face = actors_touch(obj, part);
    if (face == FACE_NONE)
        return;

    if (owner != obj)
        owner->onHit = NULL;

    if (contact != CONTACT_BODY && handler != NULL)
    {
        if (contact != CONTACT_JUMP)
        {
            result = handler(owner, part, face);
            if (result == CONTACT_IGNORED)
                return;

            if (result == CONTACT_PARRIED)
            {
                CONTACT_LIST_UNLINK(obj, prev, cur, next)
            }

            if (result <= CONTACT_PARRIED)
                return;
        }
        else
        {
            if (part == &gWorld->slots[SLOT_MARIO]->body)
                heroBit = 1;
            else
                heroBit = 2;

            if (gWorld->flags.heroDone & heroBit)
                return;

            result = handler(owner, part, face);
            if (result == CONTACT_IGNORED)
                return;

            if (result == CONTACT_PARRIED)
            {
                CONTACT_LIST_UNLINK(obj, prev, cur, next)
                gWorld->flags.heroDone |= heroBit;
            }

            if (result <= CONTACT_PARRIED)
            {
                if (face != FACE_TOP)
                    return;

                if (part->dhStep > -48)
                    part->dhStep = -48;
                part->dh = -part->dhStep * 10;
                PLAY_SPRITE(part, HERO_STOMP, OWN_SPRITE);
                return;
            }
        }
    }

    if (owner->handlers[CONTACT_BODY] != NULL)
        owner->handlers[CONTACT_BODY](owner, &part->part->body, face);
}

/* The same for a bro's tool, like his hammer. Returns 1 when the tool's handler ran and the object left
 * the list. */
s32 contact_check_tool(struct Actor *obj, struct Actor *part)
{
    struct Actor *owner;
    struct Actor *cur;
    struct Actor *prev;
    struct Actor *next;
    ContactHandler handler;
    s32 face;

    if (part->touchFlags.contact != CONTACT_BODY)
    {
        if (obj->state == hitbox_follow)
            owner = obj->child;
        else
            owner = obj;

        handler = owner->handlers[part->touchFlags.contact];
        if (handler != NULL)
        {
            face = actors_touch(obj, part);
            if (face != FACE_NONE)
            {
                if (owner != obj)
                    owner->onHit = NULL;

                if (handler(owner, part, face) == CONTACT_PARRIED)
                {
                    CONTACT_LIST_UNLINK(obj, prev, cur, next)
                    return 1;
                }
            }
        }
    }

    return 0;
}

/* Checks every object of the contact list against both bros, or first against the tool a bro uses. */
void contact_list_update(void)
{
    s32 i;
    struct Actor *obj;
    struct Actor *next;
    struct ActorPart *slot;
    struct Actor *link;

    gWorld->flags.heroDone = 0;
    obj = gWorld->objs;
    while (obj != NULL)
    {
        next = obj->link.activeNext; /* contact_check_tool may unlink obj */

        for (i = 0; i < 2; i++)
        {
            slot = gWorld->heroes[i];
            if (slot != NULL && slot->body.mode.side == SIDE_HERO)
            {
                link = slot->body.child;
                if (link == NULL || link->mode.side != SIDE_HERO)
                    contact_check_hero(obj, &slot->body);
                else if (contact_check_tool(obj, link) == 0)
                    contact_check_hero(obj, &slot->body);
            }
        }

        obj = next;
    }
}

/* Draws the front and the back face of a box, each with one sprite of `width` x 32 pixels that is stretched
 * within an area of areaW x areaH pixels */
#define DRAW_BOX(areaW, areaH, width, shape, size)         \
    struct OamAffineParams *affine = OAM_AFFINE(slot);     \
                                                           \
    affine->pa = DIV(PIXELS(width), w);                    \
    affine->pb = 0;                                        \
    affine->pc = 0;                                        \
    affine->pd = DIV(PIXELS(32), h);                       \
    x = OAM_X(x - (areaW - w) / 2);                        \
    y = OAM_Y(y - (areaH - h) / 2);                        \
    oam[0] = y | (shape);                                  \
    oam[1] = OAM_MATRIX(slot) | x | OAM_SIZE(size);        \
    oam[2] = OAM_PALETTE(11) | OAM_PRIORITY(2) | BOX_TILE; \
    y = OAM_Y(y - depthY);                                 \
    oam[4] = y | (shape);                                  \
    oam[5] = OAM_MATRIX(slot) | x | OAM_SIZE(size);        \
    slot--;                                                \
    oam[6] = OAM_PALETTE(12) | OAM_PRIORITY(2) | BOX_TILE;

/* Draws the front and the back of the actor's box, for looking at the boxes. slot is the first free
 * affine slot; returns the next one. */
s32 draw_actor_box(struct Actor *obj, s32 slot)
{
    u16 *oam;
    s32 x, y, z;
    s32 w, depthY, h;

    oam = gSys.oamCur;
    y = obj->boxMaxY;
    z = obj->boxMaxZ;
    w = obj->boxMaxX - obj->boxMinX;
    depthY = y - obj->boxMinY;
    h = z - obj->boxMinZ;

    if (obj->sprite->oam.flipX)
        x = -obj->boxMaxX;
    else
        x = obj->boxMinX;

    x += TO_PIXELS(obj->baseX);
    y += TO_PIXELS(obj->baseY);
    z += TO_PIXELS(obj->baseZ);
    battle_map_world_to_screen(gWorld->battleMap, &x, &y, &z, 0);

    if (w <= 8 && h <= 32)
    {
        DRAW_BOX(8, 32, 8, OAM_TALL | OAM_BLEND | OAM_AFFINE_ON, 1)
    }
    else if (w <= 16)
    {
        DRAW_BOX(16, 64, 8, OAM_TALL | OAM_BLEND | OAM_AFFINE_DOUBLE, 1)
    }
    else if (w <= 32)
    {
        DRAW_BOX(32, 64, 16, OAM_TALL | OAM_BLEND | OAM_AFFINE_DOUBLE, 2)
    }
    else if (w <= 64)
    {
        DRAW_BOX(64, 64, 32, OAM_BLEND | OAM_AFFINE_DOUBLE, 2)
    }
    else
    {
        oam -= 8;
    }

    gSys.oamCur = oam + 8;
    return slot;
}

struct SpriteNode;

/* The hero a body sprite belongs to, as an index into gWorld->buttonGlows/buttons: its part's hero index
   (ActorPart.id: -1 Mario, -2 Luigi) + 2, so Luigi's parts are at 0 and Mario's at 1. */
#define HERO_PART_SLOT(obj) ((obj)->part->id + 2)

/* Darkens the background at once by depth / 256; it takes `frames` frames to get bright again. Only while the
 * bros' move dims at all. */
void bros_dim_background(u32 depth, u32 frames)
{
    if (gWorld->brosFlags.dims)
    {
        if (palette_fade_state(gWorld->fader) == PALETTE_FADES_IN)
        {
            u16 savedFrames = gWorld->fader->fadeFrames;

            palette_fade_resume(gWorld->fader, 1);
            gWorld->fader->fadeFrames = savedFrames;
        }
        else
        {
            if (palette_fade_state(gWorld->fader) != PALETTE_FADE_NONE)
                return;
            palette_fade_start(gWorld->fader, PALETTE_FADE_OUT, RGB_BLACK,
                               UDIV((frames << 8) + ((s32)depth / 2), depth), PALETTES_BELOW(8), 0, NULL,
                               NULL);
        }

        gWorld->fader->fadeLevel = frames;
        palette_fader_blend_rows(gWorld->fader, gWorld->fader->palettes, BG_PALETTE(0),
                                 UDIV(gWorld->fader->fadeLevel << 5, gWorld->fader->fadeFrames),
                                 gWorld->fader->fadeBgMask, gWorld->fader->fadeColour, 0);
        gSys.bgPalDirty |= gWorld->fader->fadeBgMask;
        palette_fade_hold(gWorld->fader);
        gWorld->brosFlags.dimmed = 1;
    }
}

static inline u32 part_key(struct Sprite *part)
{
    return SPRITE_ID(part);
}

static inline void part_copy_flags(struct Actor *body, struct Sprite *part)
{
    part->priority.prio0 = body->sprite->priority.prio0;
    part->priority.prio1 = body->sprite->priority.prio1;
    part->priority.prio2 = body->sprite->priority.prio2;
    part->priority.prio3 = body->sprite->priority.prio3;
    part->depth = body->sprite->depth + 255;
}

/* Gives a sprite that is not on the active list another sprite id (all is -1) */
#define SET_HIDDEN_SPRITE_ID(sprite, id, all)            \
    sprite_release_palettes(sprite);                     \
    (sprite)->loadFlags.ownsTiles = 0;                   \
    (sprite)->loadFlags.ownsTileMap = 0;                 \
    sprite_change(sprite, 0, id, 1, all, all, all, all); \
    (sprite)->loadFlags.ownsTiles = 1;                   \
    (sprite)->loadFlags.ownsTileMap = 1;                 \
    sprite_set_anim(sprite, 0, all, NULL, 0);            \
    sprite_list_remove(sprite);

/* Shows which button a bro has to press: a mark at the bro (A or B) and, at (dx, dy) from him, the picture of
 * the button. kind is the key mask, both buttons for one after the other, or a BUTTON_... constant; way is an
 * enum ButtonWay. */
void hero_show_button(struct Actor *body, s32 kind, s32 dx, s32 dy, s32 way)
{
    struct Sprite *button;
    struct Sprite *glow;
    s32 side;
    s32 picture;
    s32 direction;

    glow = gWorld->buttonGlows[HERO_PART_SLOT(body)];

    if ((kind & BUTTON_IF_LEARNT) == BUTTON_IF_LEARNT)
    {
        if (gWorld->mode.advance == ADVANCE_KNOWN)
        {
            kind &= ~BUTTON_IF_LEARNT;
        }
        else
        {
            kind = BUTTON_NOTHING;
            if (gWorld->mode.advance == ADVANCE_HINT)
                kind++;
        }
    }

    side = -1;

    if (kind != BUTTON_ONLY_HINT)
    {
        if (kind == A_BUTTON)
            side = 0;
        else if (kind == B_BUTTON)
            side = 1;

        if (side != -1)
        {
            if (glow == NULL)
            {
                glow = sprite_create(SPRITE_BUTTON_GLOW, side, 0, 1);
                sprite_show(glow);
                part_copy_flags(body, glow);
            }
            else if (glow->anim != side)
            {
                sprite_set_anim(glow, side, -1, NULL, 0);
                sprite_show(glow);
            }
        }
    }

    if (kind != BUTTON_NOTHING)
    {
        glow->x = body->sprite->x;
        glow->y = body->sprite->y;
        gWorld->buttonGlows[HERO_PART_SLOT(body)] = glow;
    }

    if (!gWorld->brosFlags.showButtons)
        return;

    button = gWorld->buttons[HERO_PART_SLOT(body)];

    if ((kind & BUTTON_IF_LEARNT) == BUTTON_IF_LEARNT)
    {
        if (gWorld->mode.advance == ADVANCE_KNOWN)
        {
            kind &= ~BUTTON_IF_LEARNT;
        }
        else
        {
            if (gWorld->mode.advance != ADVANCE_HINT)
                return;
            kind = BUTTON_ONLY_HINT;
        }
    }

    if (kind == BUTTON_ONLY_HINT)
    {
        s32 angle = atan2_angle(dx, dy);

        direction = ((angle / 16 + 5) / 2) & 7;

        if (button == NULL)
        {
            button = sprite_create(SPRITE_BUTTON_HINT, direction, 0, 1);
            sprite_show(button);
            button->depth = 0;
        }
        else if (part_key(button) != SPRITE_BUTTON_HINT)
        {
            SET_HIDDEN_SPRITE_ID(button, SPRITE_BUTTON_HINT, kind)
            sprite_set_anim(button, direction, kind, NULL, 0);
            sprite_show(button);
        }
        else if (button->anim != direction)
        {
            sprite_set_anim(button, direction, kind, NULL, 0);
            sprite_show(button);
        }
    }
    else
    {
        picture = 0;

        switch (kind)
        {
        case A_BUTTON:
            picture = BUTTON_PICTURE_TAP_A;
            break;
        case B_BUTTON:
            picture = BUTTON_PICTURE_TAP_B;
            break;
        case A_BUTTON | B_BUTTON:
            picture = BUTTON_PICTURE_A_AND_B - way * 2;
            break;
        case 0:
            picture = BUTTON_PICTURE_NONE;
            break;
        case DPAD_UP:
            picture = BUTTON_PICTURE_UP;
            break;
        case DPAD_RIGHT:
            picture = BUTTON_PICTURE_RIGHT;
            break;
        case DPAD_DOWN:
            picture = BUTTON_PICTURE_DOWN;
            break;
        case DPAD_LEFT:
            picture = BUTTON_PICTURE_LEFT;
            break;
        case DPAD_UP | DPAD_RIGHT:
            picture = BUTTON_PICTURE_UP_RIGHT;
            break;
        case DPAD_UP | DPAD_DOWN:
            picture = BUTTON_PICTURE_UP_DOWN;
            break;
        case DPAD_UP | DPAD_LEFT:
            picture = BUTTON_PICTURE_UP_LEFT;
            break;
        case DPAD_DOWN | DPAD_RIGHT:
            picture = BUTTON_PICTURE_DOWN_RIGHT;
            break;
        case DPAD_LEFT | DPAD_RIGHT:
            picture = BUTTON_PICTURE_LEFT_RIGHT;
            break;
        case DPAD_DOWN | DPAD_LEFT:
            picture = BUTTON_PICTURE_DOWN_LEFT;
            break;
        case DPAD_ANY & ~DPAD_LEFT:
            picture = BUTTON_PICTURE_NOT_LEFT;
            break;
        case DPAD_ANY & ~DPAD_DOWN:
            picture = BUTTON_PICTURE_NOT_DOWN;
            break;
        case DPAD_ANY & ~DPAD_RIGHT:
            picture = BUTTON_PICTURE_NOT_RIGHT;
            break;
        case DPAD_ANY & ~DPAD_UP:
            picture = BUTTON_PICTURE_NOT_UP;
            break;
        case DPAD_ANY:
            picture = BUTTON_PICTURE_ALL_WAYS;
            break;
        }

        picture += way * 2;

        if (button == NULL)
        {
            button = sprite_create(SPRITE_BUTTONS, picture, 0, 1);
            sprite_show(button);
            button->depth = 0;
        }
        else if (button->anim != picture)
        {
            sprite_set_anim(button, picture, -1, NULL, 0);
            sprite_show(button);
        }
    }

    button->x = body->sprite->x + dx;
    button->y = body->sprite->y + dy;
    gWorld->buttons[HERO_PART_SLOT(body)] = button;
}

/* Releases a sprite that is not on the active list. */
static inline void release_hidden_sprite(struct Sprite *sprite)
{
    sprite_release_palettes(sprite);
    sprite->loadFlags.ownsTiles = 0;
    sprite->loadFlags.ownsTileMap = 0;
    sprite_list_push(sprite);
    sprite_delete(sprite);
}

/* Takes away what hero_show_button shows. */
void hero_hide_button(struct Actor *obj)
{
    struct Sprite *part;

    part = gWorld->buttonGlows[HERO_PART_SLOT(obj)];
    if (part != NULL)
    {
        release_hidden_sprite(part);
        gWorld->buttonGlows[HERO_PART_SLOT(obj)] = NULL;
    }

    part = gWorld->buttons[HERO_PART_SLOT(obj)];
    if (part != NULL)
    {
        release_hidden_sprite(part);
        gWorld->buttons[HERO_PART_SLOT(obj)] = NULL;
    }
}

/* An advanced move was done right: the bro knows it now and needs no hint any more. */
#define LEARN_ADVANCED(bro, move, bit)         \
    gParty->bros[bro].advanced##move |= (bit); \
    gParty->bros[bro].hint##move &= ~(bit)

/* Shows a word like the ones for a well timed press at (x, y) from the actor, in the game's language, and
 * plays its sound. WORD_GREAT also marks the attack as perfect, and with the advanced
 * form of a move the bro knows that form from now on. */
void battle_word_show(u32 word, struct Actor *body, s32 x, s32 y)
{
    u8 pictures[8];
    u16 sounds[8];
    u8 halfWidths[8];
    u16 sprites[5][8];
    struct Sprite *part;
    s32 z;
    s32 halfWidth;

    part = gWorld->sprites[body->part->slot];
    if (word == WORD_MISS && !part->flags.hidden)
        return;

    memcpy(pictures, gBattleWordRecords, sizeof(pictures));
    memcpy(sounds, gBattleWordSounds, sizeof(sounds));
    memcpy(halfWidths, gBattleWordHalfWidths, sizeof(halfWidths));
    memcpy(sprites, gBattleWordSprites, sizeof(sprites));
    z = TO_PIXELS(body->posZ) - y + 64;
    x += TO_PIXELS(body->posX);
    y = TO_PIXELS(body->posY) + 64;

    halfWidth = halfWidths[word];
    battle_map_world_to_screen(gWorld->battleMap, &x, &y, &z, 0);
    if (x < halfWidth)
        x = halfWidth;
    else if (240 - halfWidth < x)
        x = 240 - halfWidth;

    if (y < 28)
        y = 28;

    if (part_key(part) != sprites[UMOD(gSys.lang, 5)][word])
    {
        u16 key = sprites[gSys.lang][word];

        SET_HIDDEN_SPRITE_ID(part, key, -1)
    }

    sprite_set_anim(part, pictures[word], -1, NULL, 0);
    sprite_show(part);
    part->x = x;
    part->y = y;
    part->depth = z;
    part->flags.mode = ANIM_HOLD_LAST;

    play_sound(sounds[word], -1);
    if (word == WORD_GREAT)
    {
        gWorld->displayFlags.perfect = 1;

        if (gWorld->mode.advance == ADVANCE_RUNNING)
        {
            switch (gWorld->brosMove)
            {
            case BROS_SPLASH:
                LEARN_ADVANCED(0, Jump, 1);
                break;
            case BROS_SWING:
                LEARN_ADVANCED(0, Jump, 2);
                break;
            case BROS_CHOPPER:
                LEARN_ADVANCED(0, Hammer, 1);
                break;
            case BROS_FIRE:
                LEARN_ADVANCED(0, Hand, 1);
                break;
            case BROS_BOUNCE:
                LEARN_ADVANCED(1, Jump, 1);
                break;
            case BROS_KNOCKBACK:
                LEARN_ADVANCED(1, Hammer, 1);
                break;
            case BROS_CYCLONE:
                LEARN_ADVANCED(1, Hammer, 2);
                break;
            case BROS_THUNDER:
                LEARN_ADVANCED(1, Hand, 1);
                break;
            }
        }
    }
}

/* The bits of `mask` that are set in a byte-sized flag set. */
static inline u8 flags_test(u8 flags, u8 mask)
{
    return flags & mask;
}

/* Hints at the advanced form of move n once it was perfect often enough, unless the hint was given or the
 * form is known */
#define HINT_IF_DUE(n, hint, known, bit)                                      \
    if (indices[n] != 0 && !(hint & bit) && !known && thresholds[n] <= count) \
    {                                                                         \
        hint |= bit;                                                          \
        return indices[n];                                                    \
    }

/* Counts how often the bros move that just ended was done perfectly. Returns the number of the hint for
 * its advanced form when it is time for it, else 0. */
u16 bros_move_count_perfect(void)
{
    s32 count;
    u8 counterIds[8];
    u8 thresholds[8];
    u8 indices[8];

    if (!gWorld->displayFlags.perfect)
        return 0;

    memcpy(counterIds, gBrosMoveCounters, 8);
    memcpy(thresholds, gBrosMoveHintCounts, 8);
    memcpy(indices, gBrosMoveHints, 8);
    count = 0;

    if (gWorld->active->id == PART_ID_MARIO)
    {
        switch (gWorld->lastPick[LIST_BROS][PARTY_MARIO])
        {
        case MARIO_SPLASH_BROS:
            count = var_count_up(counterIds[BROS_SPLASH] + VAR16_FIRST);
            break;
        case MARIO_SWING_BROS:
            count = var_count_up(counterIds[BROS_SWING] + VAR16_FIRST);
            break;
        case MARIO_CHOPPER_BROS:
            count = var_count_up(counterIds[BROS_CHOPPER] + VAR16_FIRST);
            break;
        case MARIO_FIRE_BROS:
            count = var_count_up(counterIds[BROS_FIRE] + VAR16_FIRST);
            break;
        }
    }
    else
    {
        switch (gWorld->lastPick[LIST_BROS][PARTY_LUIGI])
        {
        case LUIGI_BOUNCE_BROS:
            count = var_count_up(counterIds[BROS_BOUNCE] + VAR16_FIRST);
            break;
        case LUIGI_KNOCKBACK_BROS:
            count = var_count_up(counterIds[BROS_KNOCKBACK] + VAR16_FIRST);
            break;
        case LUIGI_CYCLONE_BROS:
            count = var_count_up(counterIds[BROS_CYCLONE] + VAR16_FIRST);
            break;
        case LUIGI_THUNDER_BROS:
            count = var_count_up(counterIds[BROS_THUNDER] + VAR16_FIRST);
            break;
        }
    }

    if (!GAME_FLAG(FLAG_ADVANCED_HINTS))
        return 0;

    if (gWorld->active->id == PART_ID_MARIO)
    {
        switch (gWorld->lastPick[LIST_BROS][PARTY_MARIO])
        {
        case MARIO_SPLASH_BROS:
            HINT_IF_DUE(BROS_SPLASH, gParty->bros[PARTY_MARIO].hintJump,
                        (gParty->bros[PARTY_MARIO].advancedJump & 1), 1)
            break;
        case MARIO_SWING_BROS:
            HINT_IF_DUE(BROS_SWING, gParty->bros[PARTY_MARIO].hintJump,
                        (gParty->bros[PARTY_MARIO].advancedJump & 2), 2)
            break;
        case MARIO_CHOPPER_BROS:
            HINT_IF_DUE(BROS_CHOPPER, gParty->bros[PARTY_MARIO].hintHammer,
                        flags_test(gParty->bros[PARTY_MARIO].advancedHammer, 1), 1)
            break;
        case MARIO_FIRE_BROS:
            HINT_IF_DUE(BROS_FIRE, gParty->bros[PARTY_MARIO].hintHand,
                        flags_test(gParty->bros[PARTY_MARIO].advancedHand, 1), 1)
            break;
        }
    }
    else
    {
        switch (gWorld->lastPick[LIST_BROS][PARTY_LUIGI])
        {
        case LUIGI_BOUNCE_BROS:
            HINT_IF_DUE(BROS_BOUNCE, gParty->bros[PARTY_LUIGI].hintJump,
                        (gParty->bros[PARTY_LUIGI].advancedJump & 1), 1)
            break;
        case LUIGI_KNOCKBACK_BROS:
            HINT_IF_DUE(BROS_KNOCKBACK, gParty->bros[PARTY_LUIGI].hintHammer,
                        flags_test(gParty->bros[PARTY_LUIGI].advancedHammer, 1), 1)
            break;
        case LUIGI_CYCLONE_BROS:
            HINT_IF_DUE(BROS_CYCLONE, gParty->bros[PARTY_LUIGI].hintHammer,
                        flags_test(gParty->bros[PARTY_LUIGI].advancedHammer, 2), 2)
            break;
        case LUIGI_THUNDER_BROS:
            HINT_IF_DUE(BROS_THUNDER, gParty->bros[PARTY_LUIGI].hintHand,
                        flags_test(gParty->bros[PARTY_LUIGI].advancedHand, 1), 1)
            break;
        }
    }

    return 0;
}

/* Damages victim (or, when it has no sprite, the body of its part). Returns -1 when that defeats it, else
 * 0. */
s32 enemy_take_damage(void *attacker, struct Actor *victim, u32 damage)
{
    struct ActorPart *owner;
    struct Actor *body;

    body = victim;
    owner = victim->part;
    if (owner == NULL)
        return 0;

    if (victim->sprite == NULL)
        body = &owner->body;
    hit_apply(attacker, body, damage, 0, TO_PIXELS(body->posX) + body->ofsX,
              TO_PIXELS(body->posZ) + body->ofsZ, 0);
    body->hitEffect = HIT_EFFECT_DEFAULT;

    if (owner->battleFlags.staysUp)
        return 0;
    if (owner->hp != 0)
        return 0;

    enemy_defeat(&owner->body);
    return -1;
}

/* Lets the background get bright again after bros_dim_background. */
void bros_undim_background(void)
{
    if (gWorld->brosFlags.dimmed)
    {
        palette_fade_resume(gWorld->fader, 1);
        gWorld->brosFlags.dimmed = 0;
    }
}

/* Takes an actor off the contact list. */
void contact_list_remove(struct Actor *obj)
{
    struct Actor *prev;
    struct Actor *cur;
    struct Actor *next;

    CONTACT_LIST_UNLINK(obj, prev, cur, next)
}

/* Puts an actor on the contact list; handler is called for a jump and for the tools. */
void contact_list_add(struct Actor *obj, ContactHandler handler)
{
    if (obj->link.activeNext == NULL)
    {
        obj->link.activeNext = gWorld->objs;
        gWorld->objs = obj;
        obj->handlers[0] = enemy_attack_hit;
        obj->handlers[1] = handler;
        obj->handlers[2] = handler;
        obj->handlers[3] = handler;
        obj->touchFlags.contact = CONTACT_BODY;
    }
}

/* Puts an enemy on the contact list that jumps and hammers can hit. */
void contact_list_add_enemy(struct Actor *obj)
{
    if (obj->link.activeNext == NULL)
    {
        obj->link.activeNext = gWorld->objs;
        gWorld->objs = obj;
        obj->handlers[0] = enemy_attack_hit;
        obj->handlers[1] = enemy_hit_by_jump;
        obj->handlers[2] = enemy_hit_by_hammer;
        obj->touchFlags.contact = CONTACT_BODY;
    }
}

/* The bro who was carried falls, as the other one is knocked out now. */
void hero_dropped_start(struct Actor *obj)
{
    PLAY_SPRITE_ONCE(obj, KO_DROP, obj->part->id == PART_ID_MARIO ? SPRITE_MARIO_KO : SPRITE_LUIGI_KO);
    path_set_end(obj, TO_PIXELS(obj->baseX) - 24, TO_PIXELS(obj->baseY) + 6, 0, FIXED(1));
    path_set_jump(obj, PIXELS(4), 16);
    obj->state = hero_dropped_fall;
}

/* Task: once the bro has landed he collapses. */
void hero_ko_move(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (path_step(obj) == 0)
    {
        if (obj->part->id == PART_ID_MARIO)
            PLAY_SPRITE(obj, KO_COLLAPSE, SPRITE_MARIO_KO);
        else
            PLAY_SPRITE(obj, KO_COLLAPSE, SPRITE_LUIGI_KO);

        obj->sprite->flags.mode = ANIM_HOLD_LAST;
        effect_spawn_at(EFFECT_FALL_FLAT, BASE_PX(obj), obj);
        task->fn = hero_ko_lie;
    }
}

/* Task: waits for the end of the hurt pose, and for the bro to land. */
void hero_hurt_step(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    u8 inAir = hero_hurt_fall(obj);

    if (obj->sprite->flags.animDone)
    {
        if (inAir == 0)
            hero_hurt_end(task);
        else
            task->fn = hero_hurt_land;
    }
}

/* Task: ends the enemy's hold after a while and lets it stand again once it is near the ground. */
void enemy_hurt_wait(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (task->timer > 0)
    {
        if (--task->timer == 0)
            obj->mode.hold = 0;
    }
    else if (obj->baseZ >= obj->posZ && obj->baseZ <= PIXELS(12))
    {
        PLAY(obj, ENEMY_STANDS);
        task->fn = NULL;
    }
}

/* Holds the running fade where it is. */
void battle_fade_hold(void)
{
    palette_fade_hold(gWorld->fader);
}

/* Goes on with a reverse that is on hold; reverse set: in the other direction. */
void battle_fade_resume(u32 reverse, s32 unused)
{
    palette_fade_resume(gWorld->fader, reverse);
}

/* Fades the palettes in the masks to or from a colour (see palette_fade_start). */
void battle_fade_start(u32 kind, u16 colour, u32 frames, u16 bgMask, u16 objMask)
{
    palette_fade_start(gWorld->fader, kind, colour, frames, bgMask, objMask, NULL, NULL);
}

/* The same for all BG palettes and those of OBJ palettes 13 and 14 that are in use. */
void battle_fade_start_background(u32 kind, u16 colour, u32 frames)
{
    palette_fade_start(gWorld->fader, kind, colour, frames, PALETTES_BELOW(8), gSys.objPalDirty & 0x6000,
                       NULL, NULL);
}

/* Nonzero during the HBlank. */
s32 in_hblank(void)
{
    return REG_DISPSTAT & DISPSTAT_HBLANK_FLAG;
}

void raster_frame_nop(void)
{
}

/* Draws a BCD number whose last digit ends at x. With centred set x is its middle. */
void draw_number(u32 digits, s32 x, s32 y, u32 palette, u32 centred)
{
    u16 *oam;

    if (centred != 0)
        x = number_right_edge(digits, x);

    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (digits & 0xF) * 2 + 73;

        x = OAM_X(x - 8);
        oam[0] = y | OAM_TALL;
        oam[1] = x;
        oam[2] = tile | OAM_PALETTE(palette);
        oam += 4;
        digits >>= 4;
    } while (digits != 0);

    gSys.oamCur = oam;
}

void heal_popup_wait(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    gWorld->displayFlags.popupBusy = 1;

    if (--node->life == 0)
    {
        node->life = 20;
        task->fn = heal_popup_rise;
    }
}

void number_popup_wait_left(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), node->kind, 0);
    gWorld->displayFlags.popupBusy = 1;

    if (--node->life == 0)
    {
        node->life = 14;
        task->fn = number_popup_fly_left;
    }
}

/* The popups start with the flight, so nothing runs this wait. */
void number_popup_wait_right(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), node->kind, 0);
    gWorld->displayFlags.popupBusy = 1;

    if (--node->life == 0)
    {
        node->life = 14;
        task->fn = number_popup_fly_right;
    }
}

/* Writes a list of OAM nodes to BattleWork.oamRows, five halfwords each with the position from the middle
 * of the screen, as sprites with affine slot `layer`. The nodes count as drawn then. */
void oam_nodes_copy_affine(struct OamNode *row, u32 count, u32 layer)
{
    u16 *out;
    u32 layerBits;
    u16 yAttr;
    u16 xAttr;

    out = (u16 *)gWorkBuf->oamRows;
    layerBits = layer << 9;
    while (--count != -1)
    {
        yAttr = row->attr0;
        *out++ = (u8)row->attr0 - 80;
        *out++ = OAM_WITHOUT_Y(yAttr) | OAM_AFFINE_ON;
        xAttr = row->attr1;
        *out++ = OAM_X(xAttr) - 120;
        *out++ = (xAttr & 0xC000) | layerBits;
        *out++ = row->attr2;
        row->attr3 = 1;
        row = row->next;
    }
}

/* The same for sprites without an affine slot. */
void oam_nodes_copy(struct OamNode *row, u32 count)
{
    u16 *dst;
    u16 attr;

    dst = (u16 *)gWorkBuf->oamRows;
    while (--count != -1)
    {
        attr = row->attr0;
        *dst++ = (u8)attr - 80;
        *dst++ = OAM_WITHOUT_Y(attr);
        attr = row->attr1;
        *dst++ = OAM_X(attr) - 120;
        *dst++ = OAM_WITHOUT_X(attr);
        *dst++ = row->attr2;
        row->attr3 = 1;
        row = row->next;
    }
}

/* Takes a draw node that shows the actor's sprite at each point of its chain. */
struct DrawNode *draw_node_take_for_actor(struct Actor *actor)
{
    struct DrawNode *node;

    node = gWorld->nodeFree;
    gWorld->nodeFree = node->next;
    node->next = gWorld->nodeUsed;
    gWorld->nodeUsed = node;
    node->layer = 0;
    actor->node = node;
    node->sprite = actor->sprite;
    node->chain = ACTOR_NODE(actor);

    return node;
}

/* Takes a draw node from the free ones. */
struct DrawNode *draw_node_take(void)
{
    struct DrawNode *node = gWorld->nodeFree;

    gWorld->nodeFree = node->next;
    node->next = gWorld->nodeUsed;
    gWorld->nodeUsed = node;
    node->layer = 0;

    return node;
}

/* One of the 8 actors that are always there. */
u8 *fixed_actor(u32 slot)
{
    return (u8 *)&gWorkBuf->fixedObjs[slot];
}

/* Gives a point back to the pool and returns the next one of its chain. */
struct SpriteNode *sprite_node_release(struct SpriteNode *node)
{
    struct SpriteNode *rest;

    if (node == NULL)
        return NULL;

    rest = node->next;
    node->next = gWorld->nodePool.points;
    gWorld->nodePool.points = node;

    return rest;
}

/* Takes a cleared point at (x, y, z) from the pool. */
struct SpriteNode *sprite_node_alloc(s32 x, s32 y, s32 z)
{
    struct SpriteNode *node = gWorld->nodePool.points;

    gWorld->nodePool.points = node->next;
    MEM_FILL(0, node, sizeof(struct SpriteNode));
    node->x = x;
    node->y = y;
    node->z = z;

    return node;
}

/* Takes a cleared point from the pool. */
struct SpriteNode *sprite_node_alloc_empty(void)
{
    struct SpriteNode *node = gWorld->nodePool.points;

    gWorld->nodePool.points = node->next;
    MEM_FILL(0, node, sizeof(struct SpriteNode));
    return node;
}

void hidden_sprite_release(struct Sprite *obj)
{
    if (obj != NULL)
        release_hidden_sprite(obj);
}

/* Takes a sprite off the active list, so that it is only shown where something draws it. */
void sprite_hide(void *obj)
{
    /* Frees the object's slots, then takes it off the active list. */
    sprite_release_palettes(obj);
    sprite_list_remove(obj);
}

void hidden_sprite_set_id(struct Sprite *obj, u32 spriteId)
{
    SET_HIDDEN_SPRITE_ID(obj, spriteId, -1)
}

/* Turns a point on the battle's map into a screen position. */
void map_point_to_screen(s32 *x, s32 *y, s32 *z, u32 w)
{
    battle_map_point_to_screen(gWorld->battleMap, x, y, z, w);
}

/* Turns a point of the battle into a screen position (x, y) and a drawing depth (z). hide is not used. */
void world_to_screen(s32 *x, s32 *y, s32 *z, u32 hide)
{
    battle_map_world_to_screen(gWorld->battleMap, x, y, z, hide);
}

/* Puts the actor's sprite where the actor is. */
void actor_place_sprite(struct Actor *actor)
{
    battle_map_place_actor_sprite(gWorld->battleMap, actor);
}

/* Puts a sprite at a point of the battle. */
void sprite_place_at(struct Sprite *sprite, u32 x, u32 y, u32 z, u32 unused)
{
    battle_map_place_sprite(gWorld->battleMap, sprite, x, y, z, unused);
}

/* The slot of the first enemy that is hidden and has the given id (any id when it is negative), or -1. */
s32 find_enemy_slot(s32 id)
{
    struct World *world = gWorld;
    s32 i = 0;
    const struct BattleEnemy *enemies = world->pickedBattle->enemies;
    struct ActorPart **parts = world->slots;
    struct ActorPart *part;

    for (; i < 6; i++)
    {
        if ((u8)enemies[i].gfx <= 2)
        {
            part = parts[i];
            if (part->body.sprite->flags.hidden)
            {
                if (id < 0)
                    return i;
                if (part->id == id)
                    return i;
            }
        }
    }

    return -1;
}

/* How many battlers of a side can be aimed at. */
u32 count_targets_on_side(u32 side)
{
    u32 count = 0;
    struct ActorPart **slots = gWorld->slots;
    s32 i;

    for (i = 0; i < 8; i++)
    {
        struct ActorPart *part = slots[i];

        if (part->body.mode.side == side && !part->attackFlags.untargetable)
            count++;
    }

    return count;
}

/* Joins the rings of two parts of one enemy. A part without a sprite of its own shows the sprite of the
 * first part in the ring that has one. */
void part_rings_join(struct ActorPart *head_a, struct ActorPart *head_b)
{
    struct ActorPart *next_a = head_a->link;
    struct ActorPart *link_b = head_b->link;
    struct ActorPart *node;

    if (next_a == NULL || link_b == NULL)
    {
        if (next_a == NULL)
            next_a = head_a;
        if (link_b == NULL)
            link_b = head_b;

        head_b->link = next_a;
        head_a->link = link_b;
    }

    node = head_a;
    for (;;)
    {
        if (node->setup->spriteId != 0)
            break;

        node = node->link;
        if (node == head_a)
            return;
    }

    if (head_a->setup->spriteId == 0)
        head_a->body.sprite = node->sprite;
    if (head_b->setup->spriteId == 0)
        head_b->body.sprite = node->sprite;
}

/* Takes a part out of its ring and releases its body. Parts that showed its sprite get their own back. */
void part_leave_ring(struct ActorPart *head)
{
    if (head != NULL)
    {
        struct ActorPart *first = head->link;

        if (first != NULL)
        {
            struct ActorPart *node = first;
            struct ActorPart *next;

            for (;;)
            {
                if (node->body.sprite == head->sprite)
                    node->body.sprite = node->sprite;

                next = node->link;
                if (next == head)
                    break;
                node = next;
            }

            node->link = first;
            head->link = NULL;
        }

        actor_release(&head->body);
    }
}

/* Lets a task move the actor until it has arrived and landed. */
void actor_start_motion_task(struct Actor *obj)
{
    struct World *world;

    obj->flags.taskMoves = 1;
    world = gWorld;
    new_late_task(actor_motion_task, world)->obj = obj;
}

void actor_motion_task(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    obj->flags.taskMoves = 0;
    if (obj->motionLeft != 0 && !motion_step(obj))
        obj->flags.taskMoves = 1;
    if (obj->dhStep != 0 && !actor_fall_step(obj))
        obj->flags.taskMoves = 1;
    if (!obj->flags.taskMoves)
        task->fn = NULL;
}

/* Takes a node from the pool of free ones and puts it at the front of list */
#define PUSH_TASK(node, list, callback) \
    node = gWorld->taskFree;            \
    gWorld->taskFree = node->next;      \
    node->next = list;                  \
    node->fn = callback;                \
    node->timer = 0;                    \
    list = node;

/* The task runs in the VBlank. The functions below do the same for the other lists; see struct World for
 * when they run. */
void *vblank_task_add(void *fn, void *obj)
{
    struct TaskNode *node;

    PUSH_TASK(node, gWorld->frameTasks, fn)
    node->obj = obj;
    return node;
}

void *late_task_add(void *fn, void *obj)
{
    struct TaskNode *node;

    PUSH_TASK(node, gWorld->lateTasks, fn)
    node->obj = obj;
    return node;
}

void *draw_task_add(void *fn, void *obj)
{
    struct TaskNode *node;

    PUSH_TASK(node, gWorld->drawTasks, fn)
    node->obj = obj;
    return node;
}

void *model_task_add(void *fn)
{
    struct TaskNode *node;

    PUSH_TASK(node, gWorld->modelTasks, fn)
    return node;
}

void *blocking_task_add(void *fn)
{
    struct TaskNode *node;

    PUSH_TASK(node, gWorld->blockingTasks, fn)
    return node;
}

void *task_list_add(struct TaskNode **list, void *fn)
{
    struct TaskNode *node;

    PUSH_TASK(node, *list, fn)
    return node;
}

/* Runs every task of a list in order. */
void run_task_list(struct TaskNode **list)
{
    step_task_list(list);
}

/* Once the bro has hit the ground he collapses. */
void hero_dropped_fall(struct Actor *obj)
{
    u32 anim;

    if (path_step(obj) == 0)
    {
        if (obj->part->id == PART_ID_MARIO)
            anim = SPRITE_MARIO_KO;
        else
            anim = SPRITE_LUIGI_KO;

        PLAY_SPRITE_ONCE(obj, KO_DROP_COLLAPSE, anim);
        effect_spawn_at(EFFECT_FALL_FLAT, BASE_PX(obj), obj);
        obj->state = hero_dropped_lie;
    }
}

/* Task: the bro stays down, and the scripts learn that he is out. */
void hero_ko_lie(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (obj->sprite->flags.animDone)
    {
        if (obj->part->id == PART_ID_MARIO)
        {
            PLAY_SPRITE(obj, KO_LIE, SPRITE_MARIO_KO);
            play_sound(SE_MARIO_KO, -1);
        }
        else
        {
            PLAY_SPRITE(obj, KO_LIE, SPRITE_LUIGI_KO);
            play_sound(SE_LUIGI_KO, -1);
        }

        obj->sprite->flags.mode = ANIM_LOOP;
        battle_raise_events_and_pause(BATTLE_EVENT_BRO_DOWN);
        obj->part->battleFlags.goingDown = 0;
        task->fn = NULL;
    }
}

/* Lets the bro fall for one frame. Returns 0 once he is on the ground. */
bool hero_hurt_fall(struct Actor *obj)
{
    bool inAir;

    if (obj->baseZ <= 0)
    {
        inAir = false;
    }
    else
    {
        s32 newZ;

        obj->dh -= FIXED(0.37);
        newZ = obj->baseZ + obj->dh;
        obj->posZ = newZ;

        if (newZ <= 0)
        {
            obj->dh = 0;
            obj->posZ = 0;
            inAir = false;
        }
        else
        {
            inAir = true;
        }
    }

    return inAir;
}

/* Task: waits until the bro has landed. */
void hero_hurt_land(struct TaskNode *task)
{
    if (!hero_hurt_fall(task->obj))
        hero_hurt_end(task);
}

void heal_popup_rise(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    node->y += node->vy;
    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), 14, 0);
    gWorld->displayFlags.popupBusy = 1;

    node->life -= 1;
    if (node->life == 0)
    {
        node->life = 30;
        task->fn = heal_popup_rest;
    }
}

/* The bro stays down. */
void hero_dropped_lie(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        if (obj->part->id == PART_ID_MARIO)
            PLAY_SPRITE(obj, KO_LIE, SPRITE_MARIO_KO);
        else
            PLAY_SPRITE(obj, KO_LIE, SPRITE_LUIGI_KO);

        obj->sprite->flags.mode = ANIM_LOOP;
        obj->state = NULL;
    }
}

void heal_popup_rest(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), 14, 0);
    gWorld->displayFlags.popupBusy = 1;

    if ((s16)node->life > 0)
    {
        node->life = node->life - 1;
    }
    else
    {
        node->vy = 0;
        node->life = 22;
        task->fn = heal_popup_fly_off;
    }
}
