/* agbcc: -fno-builtin */
/* The core of the battle: numbers that pop up, the VBlank and scanline tasks, how the bros and enemies are
 * hurt, the contact list, button and word sprites, the steps of a battle's setup, the openings, what gets
 * loaded for an attack, the camera and what a sprite shows. */

#include <string.h>
#include "global.h"
#include "struct/palette_fader.h"
#include "struct/battle_work.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_template.h"
#include "struct/task.h"
#include "struct/battle_params.h"
#include "gfx/archive.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "battle/battle_display.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/tile_slots.h"
#include "struct/tile_window.h"
#include "system/agb_main.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "text/text_window.h"
#include "battle/partner_contact.h"
#include "menu/menu_objects.h"
#include "scene/world_task.h"
#include "script/part_cmds.h"
#include "script/scene_task.h"
#include "script/slot_values.h"
#include "actor/actor_motion.h"
#include "battle/turn_states.h"
#include "field/map_loader.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "hero/hero_moves.h"

#define IRQ_SLOT_VCOUNT 3 /* for set_irq_callback */

/* OBJ palettes of the number popups (number_popup's kind) */
#define POPUP_PAL_NUMBER 11
#define POPUP_PAL_SPECIAL 14 /* OBJ_PALETTE(14), loaded before use */

/* The number of number_popup or heal_popup_spawn, from World.nodePool */
struct PopupNode
{
    struct PopupNode *next;
    s32 x;      /* screen position, 8.8 fixed point */
    s32 y;
    u8 *out;    /* 1 while the number shows, then 0; may be NULL */
    s16 vx;     /* speed per frame, 8.8 fixed point */
    u16 vy;
    u8 filler14[2];
    u16 life;   /* frames left in the current step */
    s16 kind;   /* OBJ palette (POPUP_PAL_*) */
};

extern const u8 gBattleWordRecords[];
extern const u16 gBattleWordSounds[];
extern const u8 gBattleWordHalfWidths[];
extern const u16 gBattleWordSprites[];
extern const u8 gBrosMoveCounters[];
extern const u8 gBrosMoveHintCounts[];
extern const u8 gBrosMoveHints[];
extern const u8 gHeapTagBattleMap[];
extern const u8 gHeapTagBattleFader[];
extern const u8 gHeapTagTileWindow[];
extern const u8 gHeapTagBattleScript[];
extern const struct BattleGfxSizes gBattleGfxSizes[];
extern u16 gItemSpriteList[];

/* draw_number for the functions of this file: writes the digits of a BCD number from right to left */
static inline void draw_digits(u32 tiles, s32 x, s32 y, u32 prio, u32 right)
{
    u16 *oam;

    if (right != 0)
    {
        x = number_right_edge(tiles, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (tiles & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | (prio << 12);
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
    {
        return number_popup_left(value, x, y, z, kind);
    }
    pworld = &gWorld;
    task = new_draw_task(*pworld, number_popup_wait_right);
    node = new_popup(pworld);
    /* world point to screen */
    battle_map_world_to_screen((*pworld)->battleMap, &x, &y, &z, 0);
    if (out != NULL)
        *out = 1;
    node->out = out;
    node->x = (x + 8) << 8;
    node->vx = 0x100;
    node->y = (y - 0x10) << 8;
    node->vy = 0xFD9A;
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
    node->vx = (node->vx * 0xFA) / 0x100;
    node->vy += 0x3D;
    node->x += node->vx;
    node->y += (s16)node->vy;
    draw_number((u32)task->obj, node->x / 0x100, node->y / 0x100, node->kind, 0);
    gWorld->displayFlags.bits.popupBusy = 1;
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

    draw_number((u32)task->obj, node->x / 0x100, node->y / 0x100, node->kind, 0);
    gWorld->displayFlags.bits.popupBusy = 1;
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
    node->x = (x - 12) << 8;
    node->vx = -0xCC;
    node->y = (y - 24) << 8;
    node->vy = -0x166;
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

    MEM_COPY(map_table_palette(13), OBJ_PALETTE(14), 0x20);
    gSys.objPalDirty |= 0x4000;
    pworld = &gWorld;
    task = new_draw_task(*pworld, heal_popup_wait);
    node = new_popup(pworld);
    battle_map_world_to_screen((*pworld)->battleMap, &x, &y, &z, 0);
    if (digit <= 9)
        node->x = x + 4;
    else
        node->x = x + 8;
    node->x = node->x << 8;
    node->y = y << 8;
    node->vy = 0xFF00;
    node->life = 0xA;
    task->obj = (u8 *)to_bcd(digit);
    task->data = node;
    return task;
}

/* The number speeds up and shrinks, and ends above the screen. */
void heal_popup_fly_off(struct TaskNode *task)
{
    struct PopupNode *node = task->data;
    s32 life;

    node->vy -= 0xB4;
    node->y += (s16)node->vy;
    life = node->life - 1;
    node->life = life;
    draw_number_scaled((u32)task->obj, node->x / 0x100, node->y / 0x100,
                       ((s16)node->life * 2 + (s16)node->life) * 4, 0);
    gWorld->displayFlags.bits.popupBusy = 1;
    if (node->y / 0x100 <= -16)
    {
        free_popup(node);
        task->fn = NULL;
    }
}

/* Draws a BCD number at (x, y) at scale / 0x100 of its size; from 0x100 on at full size. With rightAlign
 * set x is where it starts from the left. */
void draw_number_scaled(u32 digits, s32 x, s32 y, s32 scale, s32 rightAlign)
{
    u16 *oam;
    s32 affineSlot;
    s32 invScale;
    struct OamAffineParams *params;

    if (scale <= 0)
        return;
    if (scale > 0xFF)
    {
        draw_digits(digits, x, y, 0xE, 0);
        return;
    }
    oam = gSys.oamCur;
    affineSlot = gWorld->affine.bits.affineNext--;
    invScale = DIV(0x10000, scale);
    params = OAM_AFFINE(affineSlot);
    params->pa = invScale;
    params->pb = 0;
    params->pc = 0;
    params->pd = scale;
    y = (y - 8) & 0xFF;
    x -= 4;
    if (rightAlign != 0)
        x = number_right_edge(digits, x);
    do
    {
        s32 tile = (digits & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8300;
        oam[1] = x | (affineSlot << 9);
        oam[2] = tile | 0xE000;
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
    vu16 *irqReg;

    set_irq_callback(IRQ_SLOT_VCOUNT, raster_irq_vcount);
    REG_IME = 0;
    REG_BUF_DISPSTAT &= 0xFF; // clear the VCOUNT line setting
    REG_BUF_DISPSTAT |= DISPSTAT_VCOUNT_IRQ;
    irqReg = (vu16 *)REG_ADDR_IE;
    *irqReg |= IRQ_VCOUNT;
    irqReg++; // REG_IF
    *irqReg |= IRQ_VCOUNT;
    REG_IME = 1;

    node = (struct RasterNode *)gWorld->taskFree;
    gWorld->taskFree = ((struct TaskNode *)node)->next;

    cur = gWorld->rasterList;
    prev = NULL;
    while (1)
    {
        if (cur == NULL || line < cur->line)
        {
            node->next = cur;
            if (prev == NULL)
            {
                gWorld->rasterList = node;
                break;
            }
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
        {
            node->fn(node);
        }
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
        flush_copy_queue(gWorld->tileWindow);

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

/* Shows a number for a hit (kinds 0-2 in white, 4 in the colours of palette 17) or for healing (3). It flies to
 * the left for a bro (side->id < 0) */
#define SHOW_NUMBER(value, kind, x, y, z, side, shown)                 \
    switch (kind)                                                      \
    {                                                                  \
    case 0:                                                            \
    case 1:                                                            \
    case 2:                                                            \
        if ((side)->id < 0)                                            \
            number_popup(value, x, y, z, 1, POPUP_PAL_NUMBER, shown);  \
        else                                                           \
            number_popup(value, x, y, z, 0, POPUP_PAL_NUMBER, shown);  \
        break;                                                         \
    case 4:                                                            \
        gWorld->usedPalettes |= 0x4000;                                \
        if ((side)->id < 0)                                            \
            number_popup(value, x, y, z, 1, POPUP_PAL_SPECIAL, shown); \
        else                                                           \
            number_popup(value, x, y, z, 0, POPUP_PAL_SPECIAL, shown); \
        MEM_COPY(map_table_palette(17), OBJ_PALETTE(14), 0x20);        \
        gSys.objPalDirty |= 0x4000;                                    \
        break;                                                         \
    case 3:                                                            \
        if ((side)->id < 0)                                            \
            heal_popup_spawn(value, x, y, z, 1);                       \
        else                                                           \
            heal_popup_spawn(value, x, y, z, 0);                       \
        break;                                                         \
    }

/* Pops `value` up at the actor's position plus (x, y, z); kind as for SHOW_NUMBER. Nothing for a negative
 * value. */
void actor_show_number(struct Actor *obj, s32 value, s32 kind, s32 x, s32 y, s32 z)
{
    if (value < 0)
        return;
    x += obj->baseX / 0x100 + obj->ofsX;
    y += obj->baseY / 0x100 + obj->ofsY;
    z += obj->baseZ / 0x100 + obj->ofsZ;
    SHOW_NUMBER(value, kind, x, y, z, obj->part, &obj->popupY.shown)
}

/* A bro without HP who carries the other one drops him */
#define DROP_CARRIED_HERO(world, part_)                                  \
    if ((world)->brosFlags.bits.carrying && part_->hp == 0)              \
    {                                                                    \
        (world)->brosFlags.bits.carrying = 0;                            \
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
    u8 busy;
    s8 action;
    s32 shift;

    pose = obj->jumpInit;
    popupValue = obj->damage;
    posX = obj->popupX;
    posY = obj->popupY.start;
    posZ = obj->popupZ;
    kind = obj->popupKind;
    ring = obj->part;
    if (popupValue >= 0 && !obj->showFlags.bits.noPopup)
    {
        SHOW_NUMBER(popupValue, kind, posX, posY, posZ, ring, &obj->popupY.shown)
    }
    if (pose != 0 && !obj->showFlags.bits.noPose)
    {
        if (ring->id < 0)
        {
            DROP_CARRIED_HERO(gWorld, ring)
            new_late_task(hero_hurt_step, gWorld)->obj = obj;
            shift = ring->id + 1;
            sprite_set_action(obj, 0, pose - shift, 0);
            obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            obj->mode.bits.hold = 1;
        }
        else
        {
            if (!ring->battleFlags.bits.bit3)
                effect_spawn_at(pose, posX, posY, posZ, obj);
            busy = obj->sprite->flags.byte & 0x20;
            if (busy == 0)
            {
                if (ring->battleFlags.bits.bit3)
                {
                    struct TaskNode *task;

                    action = ring->setup->filler9;
                    task = new_late_task(enemy_hurt_wait, gWorld);
                    task->obj = obj;
                    task->timer = 12;
                }
                else
                {
                    action = ring->setup->mode8;
                }
                if (action != -1)
                    sprite_set_action(obj, action, 0, 0);
                ring->battleFlags.bits.bit3 = 0;
                obj->mode.bits.hold = 1;
            }
        }
    }
    switch (kind)
    {
    case 0:
        break;
    case 1:
        battle_word_show(4, obj, -0x20, -0x13);
        break;
    case 2:
        battle_word_show(5, obj, -0x20, -0x13);
        break;
    case 3:
        break;
    case 4:
        break;
    }
    obj->showFlags.bits.noPopup = obj->showFlags.bits.noPopupNext;
    obj->showFlags.bits.noPose = obj->showFlags.bits.noPoseNext;
    obj->attacker = 0;
}

/* Lets a bro show how he is hurt: 0x100 down, 0x200 tripped, 1 and 2 the two hurt poses. */
void hero_hurt_start(struct Actor *obj, s32 mode)
{
    struct ActorPart *ring = obj->part;
    struct World **worldSlot;
    void *step;

    switch (mode)
    {
    case 0x100:
        if (ring->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, 1, SPRITE_MARIO_DOWN, 0);
            play_sound(0x148, -1);
        }
        else
        {
            sprite_set_action(obj, 1, SPRITE_LUIGI_DOWN, 0);
            play_sound(0x14C, -1);
        }
        break;
    case 0x200:
        if (ring->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, 1, SPRITE_MARIO_TRIPPED, 0);
            play_sound(0xE7, -1);
        }
        else
        {
            sprite_set_action(obj, 1, SPRITE_LUIGI_TRIPPED, 0);
            play_sound(0x14B, -1);
        }
        break;
    case 1:
        if (ring->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, 0, 0x202A, 0);
            play_sound(0x149, -1);
        }
        else
        {
            sprite_set_action(obj, 0, 0x2059, 0);
            play_sound(0x104, -1);
        }
        break;
    case 2:
        if (ring->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, 0, 0x202C, 0);
            play_sound(0x149, -1);
        }
        else
        {
            sprite_set_action(obj, 0, 0x205B, 0);
            play_sound(0x104, -1);
        }
        break;
    default:
        return;
    }
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    obj->mode.bits.hold = 1;
    obj->jumpInit = 0;
    step = hero_hurt_step;
    worldSlot = &gWorld;
    new_late_task(step, *worldSlot)->obj = obj;
    DROP_CARRIED_HERO(*worldSlot, ring)
}

/* Task: the bro is over the hit. He gets up, or is knocked out when he has no HP left. */
void hero_hurt_end(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    obj->mode.bits.hold = 0;
    if (obj->part->hp == 0)
    {
        obj->part->battleFlags.bits.goingDown = 1;
        hero_ko_start(task);
        load_effect_sprites(0x24);
        return;
    }
    HERO_SET_ACTION(obj, HERO_STAND);
    if (obj->part->status & STATUS_TRIPPED)
    {
        if (obj->part->id == PART_ID_MARIO)
            play_sound(0x47, -1);
        else
            play_sound(0x47, -1);
    }
    task->fn = NULL;
}

/* Task: knocks a bro out. He flies 22 pixels back. */
void hero_ko_start(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    release_object(obj->part);
    obj->state = NULL;
    obj->handler68 = NULL;
    if (obj->part->id == PART_ID_MARIO)
    {
        sprite_set_action(obj, 1, SPRITE_MARIO_DOWN, 0);
        play_sound(0x71, -1);
    }
    else
    {
        sprite_set_action(obj, 1, SPRITE_LUIGI_DOWN, 0);
        play_sound(0x71, -1);
    }
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    path_set_end(obj, obj->baseX / 0x100 - 0x16, obj->baseY / 0x100, obj->baseZ / 0x100, 0x100);
    path_set_speed(obj, 0x80);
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
            if (cur == actor)                       \
            {                                       \
                if (prev != NULL)                   \
                    prev->link.activeNext = next;   \
                else                                \
                    gWorld->objs = next;            \
                actor->handlers[0] = NULL;          \
                actor->handlers[1] = NULL;          \
                actor->handlers[2] = NULL;          \
                actor->handlers[3] = NULL;          \
                actor->link.activeNext = NULL;      \
                break;                              \
            }                                       \
            prev = cur;                             \
            cur = next;                             \
        } while (cur != NULL);                      \
    }

/* Checks an object of the contact list against a bro. How the bro moves (part->touchFlags.contact) picks
 * the handler: 1 for a jump, 2 and 3 for tools. If it returns 0 the object is done and leaves the list,
 * -1 ends the check. Otherwise handlers[0] runs too: the object hits the bro. An effect that follows an
 * actor (hitbox_follow) stands for that actor. */
void contact_check_hero(struct Actor *obj, struct Actor *part)
{
    struct Actor *owner;
    struct Actor *cur;
    struct Actor *prev;
    struct Actor *next;
    ContactHandler handler;
    u32 handlerIndex;
    s32 frames;
    s32 handlerResult;
    u32 levelBit;

    if (obj->state == hitbox_follow)
        owner = obj->child;
    else
        owner = obj;
    handlerIndex = part->touchFlags.bits.contact;
    handler = owner->handlers[handlerIndex];
    if (part->mode.bits.hold)
        return;
    if (owner->touchFlags.bits.skipHurt && part->mode.bits.hurt)
        return;
    if (owner->touchFlags.bits.hitOnce)
    {
        if (part->part->id == PART_ID_LUIGI)
        {
            if (owner->touchFlags.bits.hitLuigi)
                return;
        }
        else if (part->part->id == PART_ID_MARIO)
        {
            if (owner->touchFlags.bits.hitMario)
                return;
        }
    }
    frames = actors_touch(obj, part);
    if (frames == 0)
        return;
    if (owner != obj)
        owner->handler54 = NULL;
    if (handlerIndex != 0 && handler != NULL)
    {
        if (handlerIndex != 1)
        {
            handlerResult = handler(owner, part, frames);
            if (handlerResult == -1)
                return;
            if (handlerResult == 0)
            {
                CONTACT_LIST_UNLINK(obj, prev, cur, next)
            }
            if (handlerResult <= 0)
                return;
        }
        else
        {
            if (part == &gWorld->slots[SLOT_MARIO]->body)
                levelBit = 1;
            else
                levelBit = 2;
            if (gWorld->flags.bits.heroDone & levelBit)
                return;
            handlerResult = handler(owner, part, frames);
            if (handlerResult == -1)
                return;
            if (handlerResult == 0)
            {
                CONTACT_LIST_UNLINK(obj, prev, cur, next)
                gWorld->flags.bits.heroDone |= levelBit;
            }
            if (handlerResult <= 0)
            {
                if (frames != 3)
                    return;
                if (part->dhStep > -0x30)
                    part->dhStep = -0x30;
                part->dh = -part->dhStep * 10;
                sprite_set_action(part, 7, -1, 0);
                return;
            }
        }
    }
    if (owner->handlers[0] != NULL)
        owner->handlers[0](owner, &part->part->body, frames);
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
    s32 kind;

    if (part->touchFlags.bits.contact != 0)
    {
        if (obj->state == hitbox_follow)
            owner = obj->child;
        else
            owner = obj;
        handler = owner->handlers[part->touchFlags.bits.contact];
        if (handler != NULL)
        {
            kind = actors_touch(obj, part);
            if (kind != 0)
            {
                if (owner != obj)
                    owner->handler54 = NULL;
                if (handler(owner, part, kind) == 0)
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

    gWorld->flags.bits.heroDone = 0;
    obj = gWorld->objs;
    while (obj != NULL)
    {
        next = obj->link.activeNext; /* contact_check_tool may unlink obj */
        for (i = 0; i < 2; i++)
        {
            slot = gWorld->fig[i];
            if (slot != NULL && slot->body.mode.bits.side == SIDE_HERO)
            {
                link = slot->body.child;
                if (link == NULL || link->mode.bits.side != SIDE_HERO)
                    contact_check_hero(obj, &slot->body);
                else if (contact_check_tool(obj, link) == 0)
                    contact_check_hero(obj, &slot->body);
            }
        }
        obj = next;
    }
}

/* Draws the front and the back face of a box with one stretched sprite of objW x objH pixels each */
#define DRAW_BOX(objW, objH, widthScale, attr0, attr1) \
    struct OamAffineParams *affine = OAM_AFFINE(slot); \
    affine->pa = DIV(widthScale, w);                   \
    affine->pb = 0;                                    \
    affine->pc = 0;                                    \
    affine->pd = DIV(0x2000, h);                       \
    x = (x - (objW - w) / 2) & 0x1FF;                  \
    y = (y - (objH - h) / 2) & 0xFF;                   \
    oam[0] = y | attr0;                                \
    oam[1] = (slot << 9) | x | attr1;                  \
    oam[2] = 0xBBB0;                                   \
    y = (y - depthY) & 0xFF;                           \
    oam[4] = y | attr0;                                \
    oam[5] = (slot << 9) | x | attr1;                  \
    slot--;                                            \
    oam[6] = 0xCBB0;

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
    if (obj->sprite->oam.bits.flipX)
        x = -obj->boxMaxX;
    else
        x = obj->boxMinX;
    x += obj->baseX / 256;
    y += obj->baseY / 256;
    z += obj->baseZ / 256;
    battle_map_world_to_screen(gWorld->battleMap, &x, &y, &z, 0);
    if (w <= 8 && h <= 32)
    {
        DRAW_BOX(8, 32, 0x800, 0x8500, 0x4000)
    }
    else if (w <= 16)
    {
        DRAW_BOX(16, 64, 0x800, 0x8700, 0x4000)
    }
    else if (w <= 32)
    {
        DRAW_BOX(32, 64, 0x1000, 0x8700, 0x8000)
    }
    else if (w <= 64)
    {
        DRAW_BOX(64, 64, 0x2000, 0x700, 0x8000)
    }
    else
    {
        oam -= 8;
    }
    gSys.oamCur = oam + 8;
    return slot;
}

struct SpriteNode;

/* The hero a body sprite belongs to, as an index into gWorld->partsA/partsB: its part's hero index
   (slot: -1 Mario, -2 Luigi) + 2, so Luigi's parts are at 0 and Mario's at 1. */
#define HERO_PART_SLOT(obj) ((obj)->part->id + 2)

/* Darkens the background by step / total of the way, or takes back the darkness of the last step. Only
 * while the bros' move dims at all. */
void bros_dim_background(u32 tileCol, u32 tileRow)
{
    if (gWorld->brosFlags.bits.dims)
    {
        if ((u8)display_fade_running(gWorld->fader) == 1)
        {
            u16 savedFrames = gWorld->fader->fadeFrames;

            display_run_update(gWorld->fader, 1);
            gWorld->fader->fadeFrames = savedFrames;
        }
        else
        {
            u8 zero = display_fade_running(gWorld->fader);

            if (zero != 0)
                return;
            display_start_fade(gWorld->fader, PALETTE_FADE_OUT, 0,
                               UDIV((tileRow << 8) + ((s32)tileCol / 2), tileCol), 0xFF, 0, NULL, NULL);
        }
        gWorld->fader->fadeLevel = tileRow;
        obj_draw_tile_rows(gWorld->fader, gWorld->fader->palettes, BG_PALETTE(0),
                           UDIV(gWorld->fader->fadeLevel << 5, gWorld->fader->fadeFrames),
                           gWorld->fader->fadeBgRows, gWorld->fader->fadeColour, 0);
        gSys.bgPalDirty |= gWorld->fader->fadeBgRows;
        display_save_frame_count(gWorld->fader);
        gWorld->brosFlags.bits.dimmed = 1;
    }
}

static inline u32 part_key(struct Sprite *part)
{
    return SPRITE_ID(part);
}

static inline void part_copy_flags(struct Actor *body, struct Sprite *part)
{
    part->priority.bits.prio0 = body->sprite->priority.bits.prio0;
    part->priority.bits.prio1 = body->sprite->priority.bits.prio1;
    part->priority.bits.prio2 = body->sprite->priority.bits.prio2;
    part->priority.bits.prio3 = body->sprite->priority.bits.prio3;
    part->depth = body->sprite->depth + 0xFF;
}

/* Gives a sprite that is not on the active list another sprite id (all is -1) */
#define SET_HIDDEN_SPRITE_ID(sprite, id, all)             \
    obj_bind_slots(sprite);                               \
    (sprite)->flags13.bits.ownsTiles = 0;                 \
    (sprite)->flags13.bits.ownsTileMap = 0;               \
    setup_obj_10bc(sprite, 0, id, 1, all, all, all, all); \
    (sprite)->flags13.bits.ownsTiles = 1;                 \
    (sprite)->flags13.bits.ownsTileMap = 1;               \
    obj_load_record(sprite, 0, all, NULL, 0);             \
    list_remove_active(sprite);

/* Shows which button a bro has to press: a mark at the bro (A or B) and, at (dx, dy) from him, the
 * picture of the button. kind is the key mask, 3 both buttons, -1 an arrow in the direction of (dx, dy),
 * -2 nothing; with 0xFF in the top byte it depends on whether the move is known. step 1 shows the button
 * pressed. */
void hero_show_button(struct Actor *body, s32 kind, s32 dx, s32 dy, s32 step)
{
    struct Sprite *pose_part;
    struct Sprite *side_part;
    s32 side;
    s32 pose_index;
    s32 aim_dir;

    side_part = gWorld->partsA[HERO_PART_SLOT(body)];
    if ((kind & 0xFF000000) == 0xFF000000)
    {
        if (gWorld->mode.bits.advance == ADVANCE_KNOWN)
            kind &= 0x00FFFFFF;
        else
        {
            kind = -2;
            if (gWorld->mode.bits.advance == ADVANCE_HINT)
                kind++;
        }
    }
    side = -1;
    if (kind != -1)
    {
        if (kind == 1)
            side = 0;
        else if (kind == 2)
            side = 1;
        if (side != -1)
        {
            if (side_part == NULL)
            {
                side_part = spawn_obj_by_id(0x20B1, side, 0, 1);
                sprite_entry_update(side_part);
                part_copy_flags(body, side_part);
            }
            else if (side_part->anim != side)
            {
                obj_load_record(side_part, side, -1, NULL, 0);
                sprite_entry_update(side_part);
            }
        }
    }
    if (kind != -2)
    {
        side_part->x = body->sprite->x;
        side_part->y = body->sprite->y;
        gWorld->partsA[HERO_PART_SLOT(body)] = side_part;
    }
    if (!gWorld->brosFlags.bits.showButtons)
        return;
    pose_part = gWorld->partsB[HERO_PART_SLOT(body)];
    if ((kind & 0xFF000000) == 0xFF000000)
    {
        if (gWorld->mode.bits.advance == ADVANCE_KNOWN)
            kind &= 0x00FFFFFF;
        else
        {
            if (gWorld->mode.bits.advance != ADVANCE_HINT)
                return;
            kind = -1;
        }
    }
    if (kind == -1)
    {
        s32 angle = atan2_angle(dx, dy);

        aim_dir = ((angle / 16 + 5) / 2) & 7;
        if (pose_part == NULL)
        {
            pose_part = spawn_obj_by_id(0x20B2, aim_dir, 0, 1);
            sprite_entry_update(pose_part);
            pose_part->depth = 0;
        }
        else if (part_key(pose_part) != 0x20B2)
        {
            SET_HIDDEN_SPRITE_ID(pose_part, 0x20B2, kind)
            obj_load_record(pose_part, aim_dir, kind, NULL, 0);
            sprite_entry_update(pose_part);
        }
        else if (pose_part->anim != aim_dir)
        {
            obj_load_record(pose_part, aim_dir, kind, NULL, 0);
            sprite_entry_update(pose_part);
        }
    }
    else
    {
        pose_index = 0;
        switch (kind)
        {
        case 1:
            pose_index = 2;
            break;
        case 2:
            pose_index = 3;
            break;
        case 3:
            pose_index = 0x1A - (step << 1);
            break;
        case 0:
            pose_index = 0xA;
            break;
        case 0x40:
            pose_index = 0xB;
            break;
        case 0x10:
            pose_index = 0xC;
            break;
        case 0x80:
            pose_index = 0xD;
            break;
        case 0x20:
            pose_index = 0xE;
            break;
        case 0x50:
            pose_index = 0xF;
            break;
        case 0xC0:
            pose_index = 0x10;
            break;
        case 0x60:
            pose_index = 0x11;
            break;
        case 0x90:
            pose_index = 0x12;
            break;
        case 0x30:
            pose_index = 0x13;
            break;
        case 0xA0:
            pose_index = 0x14;
            break;
        case 0xD0:
            pose_index = 0x15;
            break;
        case 0x70:
            pose_index = 0x16;
            break;
        case 0xE0:
            pose_index = 0x17;
            break;
        case 0xB0:
            pose_index = 0x18;
            break;
        case 0xF0:
            pose_index = 0x19;
            break;
        }
        pose_index += step << 1;
        if (pose_part == NULL)
        {
            pose_part = spawn_obj_by_id(0x2083, pose_index, 0, 1);
            sprite_entry_update(pose_part);
            pose_part->depth = 0;
        }
        else if (pose_part->anim != pose_index)
        {
            obj_load_record(pose_part, pose_index, -1, NULL, 0);
            sprite_entry_update(pose_part);
        }
    }
    pose_part->x = body->sprite->x + dx;
    pose_part->y = body->sprite->y + dy;
    gWorld->partsB[HERO_PART_SLOT(body)] = pose_part;
}

/* Releases a sprite that is not on the active list. */
static inline void release_hidden_sprite(struct Sprite *sprite)
{
    obj_bind_slots(sprite);
    sprite->flags13.bits.ownsTiles = 0;
    sprite->flags13.bits.ownsTileMap = 0;
    list_push_active(sprite);
    release_obj_131c(sprite);
}

/* Takes away what hero_show_button shows. */
void hero_hide_button(struct Actor *obj)
{
    struct Sprite *part;

    part = gWorld->partsA[HERO_PART_SLOT(obj)];
    if (part != NULL)
    {
        release_hidden_sprite(part);
        gWorld->partsA[HERO_PART_SLOT(obj)] = NULL;
    }
    part = gWorld->partsB[HERO_PART_SLOT(obj)];
    if (part != NULL)
    {
        release_hidden_sprite(part);
        gWorld->partsB[HERO_PART_SLOT(obj)] = NULL;
    }
}

/* An advanced move was done right: the bro knows it now and needs no hint any more. */
#define LEARN_ADVANCED(bro, move, bit)         \
    gParty->bros[bro].advanced##move |= (bit); \
    gParty->bros[bro].hint##move &= ~(bit)

/* Shows a word like the ones for a well timed press at (x, y) from the actor, in the game's language, and
 * plays its sound. Word 2 is the best one: it also marks the attack as perfect, and with the advanced
 * form of a move the bro knows that form from now on. */
void battle_word_show(u32 art, struct Actor *body, s32 x, s32 y)
{
    u8 unitByArt[8];
    u16 slotByArt[8];
    u8 limitByArt[8];
    u16 poseKeys[5][8];
    struct Sprite *part;
    s32 z;
    s32 xLimit;

    part = gWorld->sprites[body->part->slot];
    if (art == 6 && !part->flags.bits.refresh)
        return;
    memcpy(unitByArt, gBattleWordRecords, 8);
    memcpy(slotByArt, gBattleWordSounds, 0x10);
    memcpy(limitByArt, gBattleWordHalfWidths, 8);
    memcpy(poseKeys, gBattleWordSprites, 0x50);
    z = body->posZ / 0x100 - y + 0x40;
    x += body->posX / 0x100;
    y = body->posY / 0x100 + 0x40;
    xLimit = limitByArt[art];
    battle_map_world_to_screen(gWorld->battleMap, &x, &y, &z, 0);
    if (x < xLimit)
        x = xLimit;
    else if (0xF0 - xLimit < x)
        x = 0xF0 - xLimit;
    if (y < 0x1C)
        y = 0x1C;
    if (part_key(part) != poseKeys[UMOD(gSys.lang, 5)][art])
    {
        u16 key = poseKeys[gSys.lang][art];

        SET_HIDDEN_SPRITE_ID(part, key, -1)
    }
    obj_load_record(part, unitByArt[art], -1, NULL, 0);
    sprite_entry_update(part);
    part->x = x;
    part->y = y;
    part->depth = z;
    part->flags.bits.mode = ANIM_HOLD_LAST;
    play_sound(slotByArt[art], -1);
    if (art == 2)
    {
        gWorld->displayFlags.bits.perfect = 1;
        if (gWorld->mode.bits.advance == ADVANCE_RUNNING)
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

/* Hints at the advanced form of move n once it was perfect often enough, unless the hint was given or the form is
 * known */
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

    if (!gWorld->displayFlags.bits.perfect)
        return 0;
    memcpy(counterIds, gBrosMoveCounters, 8);
    memcpy(thresholds, gBrosMoveHintCounts, 8);
    memcpy(indices, gBrosMoveHints, 8);
    count = 0;
    if (gWorld->active->id == PART_ID_MARIO)
    {
        switch (gWorld->lastPick[1][0])
        {
        case 0:
            count = inc_counter(counterIds[0] + 0x1CD8);
            break;
        case 1:
            count = inc_counter(counterIds[1] + 0x1CD8);
            break;
        case 3:
            count = inc_counter(counterIds[2] + 0x1CD8);
            break;
        case 6:
            count = inc_counter(counterIds[3] + 0x1CD8);
            break;
        }
    }
    else
    {
        switch (gWorld->lastPick[1][1])
        {
        case 0:
            count = inc_counter(counterIds[4] + 0x1CD8);
            break;
        case 3:
            count = inc_counter(counterIds[5] + 0x1CD8);
            break;
        case 4:
            count = inc_counter(counterIds[6] + 0x1CD8);
            break;
        case 6:
            count = inc_counter(counterIds[7] + 0x1CD8);
            break;
        }
    }
    if (!test_flag(gSaveData->roomFlags, NULL, 0x22F))
        return 0;
    if (gWorld->active->id == PART_ID_MARIO)
    {
        switch (gWorld->lastPick[1][0])
        {
        case 0:
            HINT_IF_DUE(0, gParty->bros[0].hintJump, (gParty->bros[0].advancedJump & 1), 1)
            break;
        case 1:
            HINT_IF_DUE(1, gParty->bros[0].hintJump, (gParty->bros[0].advancedJump & 2), 2)
            break;
        case 3:
            HINT_IF_DUE(2, gParty->bros[0].hintHammer, flags_test(gParty->bros[0].advancedHammer, 1), 1)
            break;
        case 6:
            HINT_IF_DUE(3, gParty->bros[0].hintHand, flags_test(gParty->bros[0].advancedHand, 1), 1)
            break;
        }
    }
    else
    {
        switch (gWorld->lastPick[1][1])
        {
        case 0:
            HINT_IF_DUE(4, gParty->bros[1].hintJump, (gParty->bros[1].advancedJump & 1), 1)
            break;
        case 3:
            HINT_IF_DUE(5, gParty->bros[1].hintHammer, flags_test(gParty->bros[1].advancedHammer, 1), 1)
            break;
        case 4:
            HINT_IF_DUE(6, gParty->bros[1].hintHammer, flags_test(gParty->bros[1].advancedHammer, 2), 2)
            break;
        case 6:
            HINT_IF_DUE(7, gParty->bros[1].hintHand, flags_test(gParty->bros[1].advancedHand, 1), 1)
            break;
        }
    }
    return 0;
}

#define HIT_EFFECT_DEFAULT 0x193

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
    apply_partner_effect(attacker, body, damage, 0, body->posX / 0x100 + body->ofsX,
                         body->posZ / 0x100 + body->ofsZ, 0);
    body->jumpInit = HIT_EFFECT_DEFAULT;
    if (owner->battleFlags.bits.staysUp)
        return 0;
    if (owner->hp != 0)
        return 0;
    enemy_defeat(&owner->body);
    return -1;
}

/* Lets the background get bright again after bros_dim_background. */
void bros_undim_background(void)
{
    if (gWorld->brosFlags.bits.dimmed)
    {
        display_run_update(gWorld->fader, 1);
        gWorld->brosFlags.bits.dimmed = 0;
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
        obj->handlers[0] = partner_link_update;
        obj->handlers[1] = handler;
        obj->handlers[2] = handler;
        obj->handlers[3] = handler;
        obj->touchFlags.bits.contact = CONTACT_BODY;
    }
}

/* Puts an enemy on the contact list that jumps and hammers can hit. */
void contact_list_add_enemy(struct Actor *obj)
{
    if (obj->link.activeNext == NULL)
    {
        obj->link.activeNext = gWorld->objs;
        gWorld->objs = obj;
        obj->handlers[0] = partner_link_update;
        obj->handlers[1] = enemy_hit_by_jump;
        obj->handlers[2] = enemy_hit_by_hammer;
        obj->touchFlags.bits.contact = CONTACT_BODY;
    }
}

/* The bro who was carried falls, as the other one is knocked out now. */
void hero_dropped_start(struct Actor *obj)
{
    sprite_set_action(obj, 0xB, obj->part->id == PART_ID_MARIO ? SPRITE_MARIO_KO : SPRITE_LUIGI_KO, 0);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    path_set_end(obj, obj->baseX / 0x100 - 0x18, obj->baseY / 0x100 + 6, 0, 0x100);
    path_set_jump(obj, 0x400, 0x10);
    obj->state = hero_dropped_fall;
}

/* Task: once the bro has landed he collapses. */
void hero_ko_move(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (path_step(obj) == 0)
    {
        if (obj->part->id == PART_ID_MARIO)
            sprite_set_action(obj, 0, SPRITE_MARIO_KO, 0);
        else
            sprite_set_action(obj, 0, SPRITE_LUIGI_KO, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        effect_spawn_at(0x33, BASE_PX(obj), obj);
        task->fn = hero_ko_lie;
    }
}

/* Task: waits for the end of the hurt pose, and for the bro to land. */
void hero_hurt_step(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    u8 inAir = hero_hurt_fall(obj);

    if (obj->sprite->flags.bits.animDone)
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
    u16 timer = task->timer;

    if (task->timer > 0)
    {
        s32 t = timer - 1;

        task->timer = t;
        if ((t << 16) == 0)
            obj->mode.bits.hold = 0;
    }
    else if (obj->baseZ >= obj->posZ && obj->baseZ <= 0xC00)
    {
        sprite_set_action(obj, 0, 0, 0);
        task->fn = NULL;
    }
}

/* Holds the running fade where it is. */
void battle_fade_hold(void)
{
    display_save_frame_count(gWorld->fader);
}

/* Goes on with a fade that is on hold; fade set: in the other direction. */
void battle_fade_resume(u32 fade, s32 b)
{
    display_run_update(gWorld->fader, fade);
}

/* Fades the palettes in the masks to or from a colour (see display_start_fade). */
void battle_fade_start(u32 kind, u32 x, u32 y, u32 w, u32 h)
{
    u16 left = x;
    u16 width = w;
    u16 height = h;

    display_start_fade(gWorld->fader, kind, left, y, width, height, NULL, NULL);
}

/* The same for all BG palettes and those of OBJ palettes 13 and 14 that are in use. */
void battle_fade_start_background(u32 kind, u32 x, u32 y)
{
    u16 px = x;

    display_start_fade(gWorld->fader, kind, px, y, 0xFF, gSys.objPalDirty & 0x6000, NULL, NULL);
}

/* Nonzero during the HBlank. */
s32 in_hblank(void)
{
    return REG_DISPSTAT & DISPSTAT_HBLANK_FLAG;
}

void raster_frame_nop(void)
{
}

/* Draws a BCD number whose last digit ends at x, in OBJ palette prio. With rightAlign set x is where it
 * starts from the left. */
void draw_number(u32 digits, s32 x, s32 y, u32 prio, u32 rightAlign)
{
    u16 *oam;

    if (rightAlign != 0)
    {
        x = number_right_edge(digits, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (digits & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | (prio << 12);
        oam += 4;
        digits >>= 4;
    } while (digits != 0);
    gSys.oamCur = oam;
}

void heal_popup_wait(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    gWorld->displayFlags.bits.popupBusy = 1;

    if (--node->life == 0)
    {
        node->life = 0x14;
        task->fn = heal_popup_rise;
    }
}

void number_popup_wait_left(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    draw_number((u32)task->obj, node->x / 0x100, node->y / 0x100, node->kind, 0);
    gWorld->displayFlags.bits.popupBusy = 1;
    if (--node->life == 0)
    {
        node->life = 0xE;
        task->fn = number_popup_fly_left;
    }
}

/* The popups start with the flight, so nothing runs this wait. */
void number_popup_wait_right(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    draw_number((u32)task->obj, node->x / 0x100, node->y / 0x100, node->kind, 0);
    gWorld->displayFlags.bits.popupBusy = 1;
    if (--node->life == 0)
    {
        node->life = 0xE;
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
        *out++ = *(u8 *)row - 0x50;
        *out++ = (yAttr & 0xFF00) | 0x100;
        xAttr = row->attr1;
        *out++ = (xAttr & 0x1FF) - 0x78;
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
        *dst++ = (u8)attr - 0x50;
        *dst++ = attr & 0xFF00;
        attr = row->attr1;
        *dst++ = (attr & 0x1FF) - 0x78;
        *dst++ = attr & 0xFE00;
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
    {
        release_hidden_sprite(obj);
    }
}

/* Takes a sprite off the active list, so that it is only shown where something draws it. */
void sprite_hide(void *obj)
{
    // Frees the object's slots, then takes it off the active list.
    obj_bind_slots(obj);
    list_remove_active(obj);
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
void actor_place_sprite(struct Actor *value)
{
    battle_map_place_actor_sprite(gWorld->battleMap, value);
}

/* Puts a sprite at a point of the battle. */
void sprite_place_at(u16 *entry, u32 x, u32 y, u32 z, u32 unused)
{
    battle_map_place_sprite(gWorld->battleMap, entry, x, y, z, unused);
}

/* The slot of the first enemy that is hidden and has the given id (any id when it is negative), or -1. */
s32 find_enemy_slot(s32 kind)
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
            if (part->body.sprite->flags.bits.refresh)
            {
                if (kind < 0)
                    return i;
                if (part->id == kind)
                    return i;
            }
        }
    }
    return -1;
}

/* How many battlers of a side can be aimed at. */
u32 count_targets_on_side(u32 mode)
{
    u32 count = 0;
    struct World *world = gWorld;
    s32 i;

    for (i = 0; i < 8; i++)
    {
        struct ActorPart *part = world->slots[i];

        if (((((u32)part->body.mode.byte << 29) >> 30) == mode) && !part->attackFlags.bits.untargetable)
        {
            count++;
        }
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
        {
            next_a = head_a;
        }
        if (link_b == NULL)
        {
            link_b = head_b;
        }
        head_b->link = next_a;
        head_a->link = link_b;
    }

    node = head_a;
    for (;;)
    {
        if (node->setup->spriteId != 0)
        {
            break;
        }
        node = node->link;
        if (node == head_a)
        {
            return;
        }
    }
    if (head_a->setup->spriteId == 0)
    {
        head_a->body.sprite = node->sprite;
    }
    if (head_b->setup->spriteId == 0)
    {
        head_b->body.sprite = node->sprite;
    }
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
                {
                    node->body.sprite = node->sprite;
                }
                next = node->link;
                if (next == head)
                {
                    break;
                }
                node = next;
            }
            node->link = first;
            head->link = NULL;
        }
        obj_release(&head->body);
    }
}

/* Lets a task move the actor until it has arrived and landed. */
void actor_start_motion_task(struct Actor *obj)
{
    struct World *world;

    obj->flags.bits.taskMoves = 1;
    world = gWorld;
    new_late_task(actor_motion_task, world)->obj = obj;
}

void actor_motion_task(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    obj->flags.bits.taskMoves = 0;
    if (obj->motionLeft != 0 && motion_step(obj) == 0)
    {
        obj->flags.bits.taskMoves = 1;
    }
    if (obj->dhStep != 0 && actor_fall_step(obj) == 0)
    {
        obj->flags.bits.taskMoves = 1;
    }
    if (!obj->flags.bits.taskMoves)
    {
        task->fn = NULL;
    }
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
void *vblank_task_add(void *next, void *obj)
{
    struct TaskNode *node;

    PUSH_TASK(node, gWorld->frameTasks, next)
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
        if (obj->part->id == -1)
        {
            anim = SPRITE_MARIO_KO;
        }
        else
        {
            anim = SPRITE_LUIGI_KO;
        }
        sprite_set_action(obj, 0xC, anim, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        effect_spawn_at(0x33, BASE_PX(obj), obj);
        obj->state = hero_dropped_lie;
    }
}

/* Task: the bro stays down, and the scripts learn that he is out. */
void hero_ko_lie(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->part->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, 1, SPRITE_MARIO_KO, 0);
            play_sound(0x14A, -1);
        }
        else
        {
            sprite_set_action(obj, 1, SPRITE_LUIGI_KO, 0);
            play_sound(0x14E, -1);
        }
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        set_cur_flags_pending(0x80000);
        obj->part->battleFlags.bits.goingDown = 0;
        task->fn = NULL;
    }
}

/* Lets the bro fall for one frame. Returns 0 once he is on the ground. */
u8 hero_hurt_fall(struct Actor *obj)
{
    u8 inAir;

    if (obj->baseZ <= 0)
    {
        inAir = 0;
    }
    else
    {
        s32 newZ;

        obj->dh -= 0x5E;
        newZ = obj->baseZ + obj->dh;
        obj->posZ = newZ;
        if (newZ <= 0)
        {
            obj->dh = 0;
            obj->posZ = 0;
            inAir = 0;
        }
        else
        {
            inAir = 1;
        }
    }
    return inAir;
}

/* Task: waits until the bro has landed. */
void hero_hurt_land(struct TaskNode *task)
{
    if (hero_hurt_fall(task->obj) == 0)
    {
        hero_hurt_end(task);
    }
}

void heal_popup_rise(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    node->y += (s16)node->vy;
    draw_number((u32)task->obj, node->x / 0x100, node->y / 0x100, 0xE, 0);
    gWorld->displayFlags.bits.popupBusy = 1;
    node->life -= 1;
    if (node->life == 0)
    {
        node->life = 0x1E;
        task->fn = heal_popup_rest;
    }
}

/* The bro stays down. */
void hero_dropped_lie(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->part->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, 1, SPRITE_MARIO_KO, 0);
        }
        else
        {
            sprite_set_action(obj, 1, SPRITE_LUIGI_KO, 0);
        }
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        obj->state = NULL;
    }
}

void heal_popup_rest(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    draw_number((u32)task->obj, node->x / 0x100, node->y / 0x100, 0xE, 0);
    gWorld->displayFlags.bits.popupBusy = 1;
    if ((s16)node->life > 0)
    {
        node->life = node->life - 1;
    }
    else
    {
        node->vy = 0;
        node->life = 0x16;
        task->fn = heal_popup_fly_off;
    }
}

/* First step of a battle's setup: the fader, the pools of nodes, the VBlank callback, the tile window and
 * the sprites. Each step is a state of World.stateTask and hands on to the next one. */
void battle_setup_start(struct TaskNode *task)
{
    struct PaletteFader **slot;
    s32 i;

    {
        struct Sys *sys = &gSys;
        sys->palMask = 0;
    }
    slot = &gWorld->fader;
    *slot = menu_obj_init(heap_alloc2(sizeof(struct PaletteFader), 0, gHeapTagBattleFader, 0), 8,
                          gHeapTagBattleFader, 8);
    gWorld->tally = 0;
    gWorld->uploadState = 0x10;

    gWorld->taskFree = gWorkBuf->tasks;
    for (i = 0; i < 71; i++)
    {
        struct TaskNode *pool = gWorkBuf->tasks;
        struct TaskNode *node = pool + i;

        node->next = &gWorkBuf->tasks[i] + 1;
    }
    gWorkBuf->tasks[i].next = NULL;

    gWorld->nodeFree = gWorkBuf->drawNodes;
    for (i = 0; i < 15; i++)
        gWorkBuf->drawNodes[i].next = &gWorkBuf->drawNodes[i] + 1;
    gWorkBuf->drawNodes[i].next = NULL;

    gWorld->nodePool.points = gWorkBuf->spriteNodes;
    for (i = 0; i < 127; i++)
    {
        struct SpriteNode *pool = gWorkBuf->spriteNodes;
        struct SpriteNode *node = pool + i;

        node->next = &gWorkBuf->spriteNodes[i] + 1;
    }
    gWorkBuf->spriteNodes[i].next = NULL;

    {
        struct Sys *sys = &gSys;
        gWorld->frameHook = sys->irqCallback;
    }
    set_irq_callback(2, battle_vblank);
    STORE_NEW(gWorld->tileWindow,
              init_sprite_object(heap_alloc2(sizeof(struct TileWindow), 0, gHeapTagTileWindow, 0)));
    battle_create_sprites();
    battle_fill_palettes();
    task->fn = battle_setup_load_map;
}

/* Makes the map of the battle's background. */
void battle_setup_load_map(struct TaskNode *task)
{
    if (battle_setup_busy() == 0)
    {
        struct BattleMap **slot;
        void *mem;
        struct BattleMap *map;

        reset_display(gWorld->tileWindow);
        battle_clear_bg_vram();
        if (gWorld->battleMap != NULL)
        {
            battle_map_destroy(gWorld->battleMap, 3);
        }
        slot = &gWorld->battleMap;
        mem = heap_alloc2(0x77C, 0, gHeapTagBattleMap, 0);
        map = battle_map_init(mem, 9, gHeapTagBattleMap, gWorld->background, 0x10, 0x50, (u32)gWorld->fader);
        *slot = map;
        task->fn = battle_setup_pick_battle;
    }
}

/* the tiles of the first enemy that uses tile set `set`, or an empty block when there is none */
#define LOAD_ENEMY_TILES(set)                                                                                \
    {                                                                                                        \
        s32 i = 0;                                                                                           \
        while (1)                                                                                            \
        {                                                                                                    \
            if (enemies[i].gfx == set)                                                                       \
            {                                                                                                \
                partTiles[set] = (u32)lookup_or_alloc_13b4(0, gPartTemplates[enemies[i].id].setup->spriteId, \
                                                           sizes->size##set, 1);                             \
                break;                                                                                       \
            }                                                                                                \
            if (i == 5)                                                                                      \
            {                                                                                                \
                partTiles[set] = (u32)alloc_list_entry(2, (sizes->size##set << 5) + 0x10, 0, 0);             \
                break;                                                                                       \
            }                                                                                                \
            i++;                                                                                             \
        }                                                                                                    \
    }

/* Picks one of the battles that follow World.battle in gBattles by their chances, starts the script task
 * and loads the tiles of the enemies and of the bros. */
void battle_setup_pick_battle(struct TaskNode *task)
{
    struct BattleScript **slot;
    void *stateMem;
    const struct BattleEntry *first;
    const struct BattleEntry *entry;
    const struct BattleEnemy *enemies;
    u32 *partTiles;
    const struct BattleGfxSizes *sizes;
    s32 pickLeft;
    u32 pickWeight;
    u32 objSlotOut;

    if (gWorld->battleMap->phase != 0)
    {
        return;
    }
    if (gWorld->cur != NULL)
    {
        free_task_state(gWorld->cur, 3);
    }
    slot = &gWorld->cur;
    stateMem = heap_alloc2(0x34, 0, gHeapTagBattleScript, 0);
    *slot = owner_init_state(stateMem, 7, gHeapTagBattleScript);
    set_flag_2_2(&gWorld->cur->task);
    first = &gBattles[gWorld->battle];
    gWorld->pickedBattle = first;
    pickWeight = first->flags & BATTLE_CHANCE;
    pickLeft = 0x64;
    while (pickWeight < rand_below(pickLeft, mt19937_next()))
    {
        gWorld->battle++;
        gWorld->pickedBattle++;
        pickLeft -= pickWeight;
        if (pickLeft < 0)
        {
            pickLeft = 0;
        }
        pickWeight = gWorld->pickedBattle->flags & BATTLE_CHANCE;
    }

    entry = gWorld->pickedBattle;
    sizes = &gBattleGfxSizes[entry->gfxSizes];
    partTiles = gWorld->partGfx;
    enemies = entry->enemies;
    gWorld->gfxSizes = *sizes;

    LOAD_ENEMY_TILES(0)
    LOAD_ENEMY_TILES(1)
    LOAD_ENEMY_TILES(2)

    if (gWorld->party != 3)
    {
        load_sprite_tiles(gPartSetupB.spriteId);
    }
    if (gWorld->party != 2)
    {
        load_sprite_tiles(gPartSetupA.spriteId);
    }
    find_or_alloc_obj_slots(0, 0x7000, 0, 0, 0, &objSlotOut, 0xB);
    task->fn = battle_setup_place_parts;
}

/* Puts the enemies and the bros in their slots and joins the parts of one enemy to rings. */
void battle_setup_place_parts(struct TaskNode *task)
{
    const struct BattleEnemy *slots;
    struct ActorPart **parts;
    s32 i;
    s32 j;

    if ((u8)is_unpacking())
        return;
    slots = gWorld->pickedBattle->enemies;
    for (i = 0; i < 6; i++)
    {
        if (!slots[i].later)
            place_from_table(i, slots[i].id, 1);
    }
    for (i = 0; i < 6; i++)
    {
        parts = gWorld->slots;
        if (slots[i].ring != 0 && parts[i]->template->status.bits.mainPart)
        {
            for (j = 0; j < 6; j++)
            {
                if (i != j && slots[j].ring == slots[i].ring)
                    part_rings_join(parts[i], parts[j]);
            }
        }
    }
    switch (gWorld->party)
    {
    case 0:
        place_part_in_slot(6, -1, 0x36, 0x5C, 0, 0, 0);
        place_part_in_slot(7, -2, 0x28, 0x7C, 0, 0, 0);
        gWorld->fig[0] = gWorld->slots[SLOT_MARIO];
        gWorld->fig[1] = gWorld->slots[SLOT_LUIGI];
        break;
    case 1:
        place_part_in_slot(6, -1, 0x36, 0x5C, 0, 0, 0);
        place_part_in_slot(7, -2, 0x28, 0x7C, 0, 0, 0);
        gWorld->fig[0] = gWorld->slots[SLOT_MARIO];
        gWorld->fig[1] = gWorld->slots[SLOT_LUIGI];
        break;
    case 2:
        place_part_in_slot(6, -1, 0x2F, 0x73, 0, 0, 0);
        gWorld->fig[0] = gWorld->slots[SLOT_MARIO];
        gWorld->fig[1] = NULL;
        break;
    case 3:
        place_part_in_slot(7, -2, 0x2F, 0x73, 0, 0, 0);
        gWorld->fig[0] = gWorld->slots[SLOT_LUIGI];
        gWorld->fig[1] = NULL;
        break;
    }
    task->timer = 0;
    task->fn = battle_setup_init_parts;
}

/* Runs the init function of each part, one after the other (battle_setup_wait_part waits for it), then
 * loads the tiles of the shadows. */
void battle_setup_init_parts(struct TaskNode *task)
{
    s32 index;
    struct ActorPart *part;

    for (index = task->timer; index < 6; index++)
    {
        part = gWorld->slots[index];
        if (part->template != NULL && part->template->init != NULL)
        {
            part->template->init(part);
            task->timer = index + 1;
            task->data = &part->body;
            task->fn = battle_setup_wait_part;
            return;
        }
    }
    gWorld->screen.tiles = lookup_or_alloc_13b4(0, 0x700A, -1, 1);
    task->fn = battle_setup_make_shadows;
    task->timer = 0;
    queue_tile_upload(2, picture_entry(gPictureOffsets[54]), (void *)0x06016800, 0x200, NULL, 0);
    MEM_COPY(picture_entry(gPictureOffsets[gSys.gbPlayer != 0 ? 56 : 55]), OBJ_PALETTE(10), 0x20);
    gSys.objPalDirty |= 0x400;
    task->fn = battle_setup_make_shadows;
}

/* Makes the pictures of the eight sizes of shadows from sprites 0x700A to 0x7011, and lets the battlers
 * start at a random frame. */
void battle_setup_make_shadows(struct TaskNode *task)
{
    u8 frameCount;
    u32 span;
    u16 *out;
    s32 i;
    struct ActorPart *part;
    struct Actor *pose;
    s32 poseFrames;
    s32 randomPose;
    struct OamNode *node;

    if ((u8)is_unpacking() == 0)
    {
        out = gWorkBuf->frameLists;
        for (i = 0; i < 8; i++)
        {
            struct Sprite *obj = create_obj_de4(0, i + 0x700A, 0, -1, -1, -1, -1);

            obj_load_record(obj, 0, -1, NULL, 0);
            sprite_update_cd0(obj);
            obj->x = 0x78;
            obj->y = 0x50;
            frameCount = 0;
            obj_gfx_step(obj, gModelCtx->oamNodes, &frameCount);
            span = obj->vramSize;
            obj->flags13.bits.ownsTiles = 0;
            release_obj_131c(obj);
            gWorld->shadows[i] = out;
            *out = frameCount;
            out++;
            node = gModelCtx->oamNodes;

            frameCount--;
            if (frameCount != 0xFF)
            {
                u16 attr;
                u16 pos;

                do
                {
                    attr = node->attr0;
                    *out = (u8)node->attr0 - 0x50;
                    out++;
                    *out = (attr & 0xFF00) | 0x400;
                    out++;
                    pos = node->attr1;
                    *out = (pos & 0x1FF) - 0x78;
                    out++;
                    *out = pos & 0xFE00;
                    out++;
                    *out = ((s16)node->attr2 & 0xFFF) | -0x4800;
                    out++;
                    node = node->next;
                    frameCount--;
                } while (frameCount != 0xFF);
            }
        }
        gModelCtx->rangeEnd += span;
        release_block(gWorld->screen.tiles);
        for (i = 0; i < 8; i++)
        {
            part = gWorld->slots[i];
            if (part->body.mode.bits.side == 2 || part->body.mode.bits.side == 1)
            {
                pose = &part->body;
                poseFrames = part->body.sprite->frameCount;
                randomPose = rand_below(poseFrames, mt19937_next());
                sprite_set_action(pose, 0, 0, randomPose);
            }
        }
        task->fn = battle_setup_load_sprites;
    }
}

/* Loads the sprites the enemies' templates name and those of the bros in this battle. */
void battle_setup_load_sprites(struct TaskNode *task)
{
    s32 i;

    if ((u8)is_unpacking() == 0)
    {
        for (i = 0; i < 6; i++)
        {
            struct ActorPart *part = gWorld->slots[i];

            if (part->body.mode.bits.side == 2)
                load_template_sprites(part->id);
        }
        load_sprite_tiles(0x7001);
        load_sprite_tiles(0x2083);
        if (gWorld->party != 3)
        {
            s32 j;

            load_sprite_tiles(SPRITE_MARIO_KO);
            load_sprite_tiles(0x2025);
            load_sprite_tiles(0x203A);
            load_sprite_tiles(0x203B);
            load_sprite_tiles(0x203C);
            load_sprite_tiles(0x203D);
            load_sprite_tiles(SPRITE_MARIO_REST);
            load_sprite_tiles(SPRITE_MARIO_TRIPPED);
            load_sprite_tiles(0x203F);
            load_sprite_tiles(SPRITE_MARIO_DOWN);
            load_sprite_tiles(0x203E);
            load_sprite_tiles(0x202A);
            load_sprite_tiles(0x202C);
            load_sprite_tiles(0x2020);
            for (j = 0; j < 6; j++)
            {
                load_sprite_tiles(gHeroPoseSprites[0][j][0]);
                load_sprite_tiles(gHeroPoseSprites[0][j][1]);
                load_sprite_tiles(gHeroPoseSprites[0][j][2]);
                load_sprite_tiles(gHeroPoseSprites[1][j][0]);
                load_sprite_tiles(gHeroPoseSprites[1][j][1]);
                load_sprite_tiles(gHeroPoseSprites[1][j][2]);
            }
        }
        if (gWorld->party != 2)
        {
            s32 k;

            load_sprite_tiles(SPRITE_LUIGI_KO);
            load_sprite_tiles(0x2054);
            load_sprite_tiles(0x2069);
            load_sprite_tiles(0x206A);
            load_sprite_tiles(0x206B);
            load_sprite_tiles(0x206C);
            load_sprite_tiles(SPRITE_LUIGI_REST);
            load_sprite_tiles(SPRITE_LUIGI_TRIPPED);
            load_sprite_tiles(0x206E);
            load_sprite_tiles(SPRITE_LUIGI_DOWN);
            load_sprite_tiles(0x206D);
            load_sprite_tiles(0x2059);
            load_sprite_tiles(0x205B);
            load_sprite_tiles(0x2021);
            for (k = 0; k < 6; k++)
            {
                load_sprite_tiles(gHeroPoseSprites[0][k][0] + 1);
                load_sprite_tiles(gHeroPoseSprites[0][k][1] + 1);
                load_sprite_tiles(gHeroPoseSprites[0][k][2] + 1);
                load_sprite_tiles(gHeroPoseSprites[1][k][0] + 1);
                load_sprite_tiles(gHeroPoseSprites[1][k][1] + 1);
                load_sprite_tiles(gHeroPoseSprites[1][k][2] + 1);
            }
        }
        load_effect_sprites(0x17B);
        load_effect_sprites(0x172);
        lookup_or_alloc_14b8(0, 0x8004, -1, 1);
        task->fn = battle_setup_make_sprites;
    }
}

/* Sets the text layer up and starts the script of the battle. */
void battle_setup_start_script(struct TaskNode *task)
{
    u8 busy = is_unpacking();

    if (busy == 0)
    {
        release_block(gWorld->screen.sprite->tileJob->dst);
        set_flags_2_3(&gWorld->cur->task);
        gWorld->tileWindow->tileHeaps[0] = create_text_entry(gWorld->cur, 0, 0x06004020, 0x3FE0, 0xC);
        gWorld->tileWindow->tileHeaps[1] = create_text_entry(gWorld->cur, 1, 0x060082C0, 0x3D40, 0xC);
        setup_bg_entry(gWorld->cur, 0, 2, 0xF, gWorld->tileWindow->tilemap, 0, 0x7000, 0xF);
        gWorld->turnFlags.bits.menuOpen = 0;
        reset_root_params(gWorld->cur, gBattles[gWorld->battle].script);
        task->fn = battle_setup_wait_script;
    }
}

/* Starts the opening World.opening names: how the bros ran into the enemies on the field. */
void battle_opening_start(struct TaskNode *task)
{
    u8 busy = is_unpacking();

    if (busy == 0)
    {
        struct ActorPart *part;
        struct Actor *partObj;
        struct Actor *obj;
        u8 stateIndex;
        u32 animValue;
        s32 *animSlot;

        gWorld->mode.bits.phase = 1;
        task->obj = NULL;
        part = !gWorld->status.bits.luigiLeads ? gWorld->slots[SLOT_MARIO] : gWorld->slots[SLOT_LUIGI];
        partObj = &part->body;
        if (part->body.mode.bits.side == SIDE_HERO)
        {
            task->obj = partObj;
        }
        obj = task->obj;
        if (obj == NULL)
        {
            task->fn = battle_opening_end;
            battle_fade_in((u32)battle_opening_end);
            late_task_add(owner_wait_entry, NULL);
        }
        else
        {
            switch (gWorld->opening)
            {
            case 0:
                task->fn = battle_opening_end;
                battle_fade_in((u32)battle_opening_end);
                late_task_add(owner_wait_entry, NULL);
                break;
            case 1:
                animSlot = &obj->work.vars[0];
                animValue = 0;
                *animSlot = animValue;
                task->fn = opening_jump_start;
                break;
            case 2:
                task->fn = opening_stun_start;
                break;
            case 3:
                obj->work.vars[0] = 0;
                task->fn = opening_hurt_start;
                break;
            case 5:
                animSlot = &obj->work.vars[0];
                animValue = 1;
                *animSlot = animValue;
                task->fn = opening_jump_start;
                break;
            case 4:
                task->fn = opening_trip_start;
                break;
            default:
                task->fn = battle_opening_end;
                battle_fade_in((u32)battle_opening_end);
                late_task_add(owner_wait_entry, NULL);
                break;
            }
        }
    }
}

/* Loads the hit effects of all battlers. */
void load_all_slot_effects(void)
{
    s32 partIndex;

    load_effect_sprites(0x17B);
    for (partIndex = 0; partIndex < 8; partIndex++)
    {
        if (gWorld->loadedBlocks != NULL && partIndex >= 0 && partIndex <= 5)
        {
            struct ActorPart *part = gWorld->slots[partIndex];

            if ((part->body.mode.bits.side == SIDE_ENEMY || part->body.mode.bits.side == SIDE_HERO) &&
                part->setup != NULL)
            {
                load_effect_sprites(part->setup->tileBlockList);
            }
        }
    }
}

/* Puts the actor above the middle of the enemies, at the height of the tallest one. */
void actor_move_above_enemies(struct Actor *obj)
{
    s32 sumX = 0;
    s32 sumY = 0;
    s32 top = 0;
    s32 count = 0;
    s32 i;

    for (i = 0; i < 6; i++)
    {
        struct ActorPart *part = gWorld->slots[i];
        struct Actor *pose = &part->body;

        if (part->body.mode.bits.side == 2)
        {
            s32 partTop;

            sumX += pose->baseX;
            sumY += pose->baseY;
            partTop = pose->baseZ + (part->body.ofsZ << 8);
            if (top < partTop)
            {
                top = partTop;
            }
            count++;
        }
    }
    sumX = DIV(sumX, count);
    sumY = DIV(sumY, count);
    obj->posX = sumX;
    obj->baseX = sumX;
    obj->posY = sumY;
    obj->baseY = sumY;
    obj->posZ = top;
    obj->baseZ = top;
}

/* Resource ids (lookup_or_alloc_14b8): bits 12-15 pick the bank ((id >> 12) - 1), bits 0-11 the entry. */
#define RES_BANK_MASK 0xF000
/* Banks whose resources aren't preloaded with lookup_or_alloc_14b8. */
#define RES_BANK_PRELOADS(bank) ((bank) != 0x2000 && (bank) != 0xB000 && (bank) != 0x4000 && (bank) != 0x7000)
/* In a preload list: ends the resource groups; single resource ids follow. */
#define PRELOAD_GROUPS_END 0xFFFF
/* Ends the single ids of a preload list. */
#define PRELOAD_LIST_END 0

/* The bonus from the party's four gear slots (0xFF: empty), weighted 0x33, 0x33, 0x40, 0x4C, / 0x100. */
static inline s32 party_gear_bonus(void)
{
    s32 first = (gParty->items[0] != 0xFF) ? gParty->items[0] * 0x33 : 0;
    s32 sum = first;
    s32 total;

    if (gParty->items[1] != 0xFF)
        sum += gParty->items[1] * 0x33;
    if (gParty->items[2] != 0xFF)
        sum += gParty->items[2] * 0x40;
    if (gParty->items[3] != 0xFF)
        total = sum + gParty->items[3] * 0x4C;
    else
        total = sum;
    return total / 0x100;
}

/* Damage of an attack: (attack * 0x66 - defense * 0x33) / 0x200, at least 2. */
static inline s32 hit_damage(s32 attack, s32 defense)
{
    s32 damage = attack * 0x66;

    damage -= defense * 0x33;
    damage /= 0x200;
    if (damage < 2)
        damage = 2;
    return damage;
}

/* The first strike hits all enemies, twice as hard in the opening with the hammer (obj->work.vars[0]). */
void opening_hit_enemies(struct Actor *obj)
{
    s32 slot;
    struct ActorPart *slotPart;
    struct Actor *target;
    s32 damage;
    s8 hitAction;

    for (slot = 0; slot < 6; slot++)
    {
        slotPart = gWorld->slots[slot];
        target = &slotPart->body;
        if (slotPart->body.mode.bits.side == 2)
        {
            damage = hit_damage(obj->part->pow, target->part->def);
            if (obj->work.vars[0] != 0)
                damage *= 2;
            if (obj->part->gearEffect[0] == GEAR_EFFECT_MUSHROOM_POW)
                damage = (damage > 0) ? damage + party_gear_bonus() : damage - party_gear_bonus();
            if (gWorld->flags.bits.doubleDamage)
                damage *= 2;
            if (target->part->hp <= damage)
            {
                target->part->hp = 0;
                enemy_defeat(target);
            }
            else
            {
                target->part->hp -= damage;
            }
            number_popup(damage, target->baseX / 0x100, target->baseY / 0x100,
                         target->baseZ / 0x100 + target->ofsZ, 0, 0xB, NULL);
            effect_spawn_at(0x17B, BASE_PX(target), target);
            hitAction = target->part->setup->mode8;
            if (hitAction != -1)
                hitAction = 1;
            sprite_set_action(target, hitAction, 0, 0);
        }
    }
}

static inline void show_part_scaled(struct Actor *obj, s32 index)
{
    struct ActorPart *part = gWorld->slots[index];
    struct Actor *slotObj = &part->body;
    s32 objSize;
    s32 slotSize;
    s32 scale;
    s32 ratio;
    s16 kind;

    if ((part->body.mode.byte & MODE_SIDE) == 4)
    {
        objSize = obj->part->stache;
        slotSize = slotObj->part->stache;
        kind = *&obj->part->id;
        scale = (kind == -1) ? 0x78 : 0x8C;
        ratio = (scale * objSize) / slotSize;
        anim_bit100_step(slotObj->part, ratio);
        sprite_set_action(slotObj, 0, -1, 0);
    }
}

/* Fades the battle in, with its music after that. */
static inline void opening_fade_in(struct TaskNode *task)
{
    battle_fade_in((u32)task);
    late_task_add(owner_wait_entry, NULL);
    gWorld->holdTimer = 4;
    gSys.oamHold = 1;
}

/* Counts the timer down; the enemies are hit when it runs out. */
static inline void opening_count_to_hit(struct TaskNode *task, struct Actor *obj)
{
    if (task->timer > 0)
    {
        if (--task->timer == 0)
        {
            opening_hit_enemies(obj);
        }
    }
}

/* Opening 2: the bro has stunned the enemies. How likely each one stays down depends on his stache and
 * theirs. */
void opening_stun_start(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    s32 variant;
    s32 anim;
    s32 part;

    variant = gWorld->status.byte & 1;
    anim = 0x2054;
    if (variant == 0)
    {
        anim -= 0x2F;
    }
    sprite_set_action(obj, 3, anim, 0);
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    effect_spawn_at(0x1E0, BASE_PX(obj), obj);
    for (part = 0; part < 6; part++)
        show_part_scaled(obj, part);
    task->timer = 0x1E;
    task->fn = opening_stun_fade_in;
}

/* Opening 3: the enemies have hit the bro. It costs him 1 to 3 HP, and he bounces home from the enemies
 * in four hops. */
void opening_hurt_start(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    s32 damage;
    s32 hpLeft;
    s32 hopX;
    s32 hopY;
    s32 anim;
    s16 *hp;
    s32 three;
    s32 *homeX;
    s32 (*div)(s32, s32);

    actor_move_above_enemies(obj);
    damage = rand_below(3, mt19937_next()) + 1;
    if (gWorld->flags.bits.doubleDamage)
    {
        damage <<= 1;
    }
    hp = &obj->part->hp;
    if (*hp <= damage)
    {
        hpLeft = 0;
    }
    else
    {
        hpLeft = (u16)*hp - damage;
    }
    *hp = hpLeft;
    number_popup(damage, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100 + obj->ofsZ, 1, 0xB,
                 NULL);
    anim = gHeroPoseSprites[0][1][2];
    if (gWorld->status.bits.luigiLeads)
    {
        anim++;
    }
    sprite_set_action(obj, 0, anim, 0);
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    task->timer = 4;
    /* first hop: (home + 3 * position) / 4 */
    div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    homeX = &obj->part->homeX;
    three = 3;
    hopX = div((*homeX + obj->baseX * three) / 0x100, 4);
    hopY = DIV((obj->part->homeY + obj->baseY * three) / 0x100, 4);
    path_set_end(obj, hopX, hopY, 0, 0x100);
    path_set_jump(obj, 0x700, obj->baseZ / 0x100 + 0x18);
    task->timer--;
    task->fn = opening_hurt_fade_in;
}

/* Each hop takes the bro 1/n of the way that is left, n being the hops left (task->timer). */
void opening_hurt_hop_home(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    s32 hopsLeft;
    s32 hopX;
    s32 hopY;
    if (path_step(obj) != 0)
    {
        return;
    }
    if (task->timer != 0)
    {
        hopsLeft = task->timer;
        /* (home + position * (n - 1)) / n, in whole pixels */
        hopX = DIV((obj->part->homeX + obj->baseX * (hopsLeft - 1)) / 0x100, hopsLeft);
        hopY = DIV((obj->part->homeY + obj->baseY * (hopsLeft - 1)) / 0x100, hopsLeft);
        path_set_end(obj, hopX, hopY, 0, 0x100);
        path_set_jump(obj, 0x700, obj->baseZ / 0x100 + 0x14);
        task->timer--;
    }
    else
    {
        task->timer = 0x14;
        task->fn = opening_hurt_arrive;
    }
}

/* The bro is home: the battle starts, unless he had no HP left. */
void opening_hurt_arrive(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    struct ActorPart *head = obj->part;

    if (head->hp == 0)
    {
        head->battleFlags.bits.goingDown = 1;
        late_task_add(hero_ko_start, obj);
        task->fn = opening_hurt_wait_ko;
        task->timer = 0;
        gWorld->ko.bits.state = KO_DOWN;
        gWorld->ko.bits.hero = ~obj->part->id;
    }
    else if (task->timer > 0)
    {
        task->timer = task->timer - 1;
    }
    else
    {
        sprite_set_action(obj, 0, -1, 0);
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        task->fn = battle_opening_end;
    }
}

/* Opening 4: the bro has tripped. */
void opening_trip_start(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    s32 effectType;
    s32 flag;

    anim_bit200_step(obj->part, 0xC8);
    flag = gWorld->status.byte & 1;
    effectType = 0x166;
    if (flag == 0)
    {
        effectType -= 0xC;
    }
    effect_spawn_at(effectType, BASE_PX(obj), obj);
    task->timer = 0x3C;
    task->fn = opening_trip_fade_in;
}

/* Waits until the bro is out. */
void opening_hurt_wait_ko(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (!obj->part->battleFlags.bits.goingDown)
    {
        task->fn = battle_opening_end;
    }
}

void opening_hurt_fade_in(struct TaskNode *task)
{
    opening_fade_in(task);
    task->fn = opening_hurt_hop_home;
}

void opening_stun_fade_in(struct TaskNode *task)
{
    opening_fade_in(task);
    task->fn = opening_stun_wait;
}

/* Openings 1 and 5: the bro jumps from above the enemies to his place, and the enemies are hit after 20
 * frames. */
void opening_jump_start(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    struct ActorPart *head;
    s32 x;
    s32 y;

    actor_move_above_enemies(obj);
    head = obj->part;
    x = head->homeX / 0x100;
    y = head->homeY / 0x100;
    path_set_end(obj, x, y, 0, 0x100);
    path_set_jump(obj, 0x600, obj->baseZ / 0x100 + 0x20);
    sprite_set_action(obj, 5, 0, 0);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    task->timer = 0x14;
    task->fn = opening_jump_fade_in;
}

/* Loads the effects of a list up to 0xFFFF, then its sprites up to 0, and returns from the function there. id is the
 * first entry, list the rest */
#define LOAD_SPRITE_LIST(list, id)   \
    if (id == PRELOAD_LIST_END)      \
    {                                \
        return;                      \
    }                                \
    while (id != PRELOAD_GROUPS_END) \
    {                                \
        load_effect_sprites(id);     \
        id = *list;                  \
        list++;                      \
        if (id == PRELOAD_LIST_END)  \
        {                            \
            return;                  \
        }                            \
    }                                \
    for (;;)                         \
    {                                \
        id = *list;                  \
        list++;                      \
        if (id == PRELOAD_LIST_END)  \
        {                            \
            return;                  \
        }                            \
        load_sprite_tiles(id);       \
    }

/* Loads the effects and sprites a part template needs. Its first list, up to 0xFFFF, is skipped. */
void load_template_sprites(s32 index)
{
    const struct PartTemplate *tpl = &gPartTemplates[index];
    u16 *list = tpl->sequence;
    u16 entry;

    if (list == NULL)
    {
        return;
    }
    do
    {
        entry = *list;
        list++;
        if (entry == 0)
        {
            return;
        }
    } while (entry != 0xFFFF);
    entry = *list;
    list++;
    LOAD_SPRITE_LIST(list, entry)
}

/* Does nothing. */
void world_slot_cmd_nop(void)
{
}

/* Loads the effects and sprites of the actor's attack, whose list starts after its first word. */
void load_attack_sprites(struct Actor *obj)
{
    u16 *base = *((u16 **)obj->attack);
    u16 *cursor = base + 1;
    u16 item;

    if (cursor == NULL)
    {
        return;
    }
    item = base[1];
    cursor++;
    LOAD_SPRITE_LIST(cursor, item)
}

/* The same for a list without that word. */
void load_actor_sprites(struct Actor *obj)
{
    u16 *cursor = *((u16 **)obj->attack);
    u16 id;

    if (cursor == NULL)
    {
        return;
    }
    id = *cursor;
    cursor++;
    LOAD_SPRITE_LIST(cursor, id)
}

/* Does nothing. */
void load_next_action_nop(void)
{
}

/* Loads the sprites of the bros running away. */
void load_flee_sprites(void)
{
    load_sprite_tiles(0x2027);
    load_sprite_tiles(0x2046);
    load_sprite_tiles(0x2056);
    load_sprite_tiles(0x2075);
    load_sprite_tiles(0x2089);
}

/* Loads the picture and the effects of the item in use. index is not used. */
void load_item_sprites(u32 index)
{
    u32 effectIndex;
    u16 *preload;
    u16 resId;

    effectIndex = gWorld->usedItem->icon;
    load_sprite_tiles(effectIndex + 0x4188);
    effectIndex = gWorld->item;
    load_effect_sprites(gItemEffects[effectIndex]);
    load_effect_sprites(gItemEffects[effectIndex]);
    preload = gItemSpriteList;
    if (preload == NULL)
    {
        return;
    }
    resId = *preload;
    preload++;
    LOAD_SPRITE_LIST(preload, resId)
}

/* Loads the hit effects of the enemy in a slot. */
void load_slot_effects(s32 slot)
{
    struct ActorPart *part;

    if (gWorld->loadedBlocks == NULL)
    {
        return;
    }
    if (slot < 0)
    {
        return;
    }
    if (slot > 5)
    {
        return;
    }
    part = gWorld->slots[slot];
    if ((part->body.mode.bits.side == SIDE_ENEMY || part->body.mode.bits.side == SIDE_HERO) &&
        part->setup != NULL)
    {
        load_effect_sprites(part->setup->tileBlockList);
    }
}

/* The scripts go on, and so does the battle. */
void battle_opening_end(struct TaskNode *task)
{
    set_flags_2_3(&gWorld->cur->task);
    task->fn = world_begin_scene;
    task->fn(task);
}

/* Loads the hit effects. What was loaded before stays for the whole battle (mark_loaded_tiles). */
void battle_setup_load_effects(struct TaskNode *task)
{
    if (!(u8)is_unpacking())
    {
        mark_loaded_tiles();
        load_all_slot_effects();
        task->fn = battle_opening_start;
    }
}

/* Waits until the battle's script lets the battle start. */
void battle_setup_wait_script(struct TaskNode *task)
{
    if (gWorld->turnFlags.bits.menuOpen)
    {
        gWorld->turnFlags.bits.menuOpen = 0;
        set_flag_2_2(&gWorld->cur->task);
        task->fn = battle_setup_load_effects;
        task->fn(task);
    }
}

/* Puts sprite 0x2091 in the place of the one that held World.screen. */
void battle_setup_swap_sprite(struct TaskNode *task)
{
    u8 busy = is_unpacking();

    if (busy == 0)
    {
        struct Sprite *node = gWorld->screen.sprite;

        release_block(node->tileJob->dst);
        node = create_obj_de4(0, 0x2091, 0, -1, -1, -1, -1);
        obj_load_record(node, 0, -1, NULL, 0);
        gWorld->screen.sprite = node;
        task->fn = battle_setup_start_script;
    }
}

/* Makes the eight sprites for the words (battle_word_show). */
void battle_setup_make_sprites(struct TaskNode *task)
{
    s32 i;
    struct Sprite *sceneObj;

    if (!(u8)is_unpacking())
    {
        for (i = 0; i < 8; i++)
        {
            gWorld->sprites[i] = spawn_obj_by_id(0x2084, 0, 2, 1);
        }
        sceneObj = create_obj_de4(0, 0x7000, 0, -1, -1, -1, -1);
        obj_load_record(sceneObj, 0, -1, NULL, 0);
        gWorld->screen.sprite = sceneObj;
        task->fn = battle_setup_swap_sprite;
    }
}

/* Lets the actor's state function run until it is done, then the next part is set up. */
void battle_setup_wait_part(struct TaskNode *task)
{
    struct Actor *actor = task->data;

    if (actor->state != NULL)
    {
        actor->state(actor);
        if (actor->state != NULL)
        {
            return;
        }
    }
    task->fn = battle_setup_init_parts;
}

void opening_trip_fade_in(struct TaskNode *task)
{
    opening_fade_in(task);
    task->fn = opening_trip_wait;
}

/* Then the bro stands again and the battle starts. */
void opening_stun_wait(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (task->timer > 0)
    {
        task->timer = task->timer - 1;
    }
    else
    {
        sprite_set_action(obj, 0, -1, 0);
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        task->fn = battle_opening_end;
    }
}

/* The timer stops at 1, so the enemies are hit in the first frame after the fade began. */
void opening_jump_fade_in(struct TaskNode *task)
{
    if (task->timer > 1)
        task->timer--;
    else
        task->timer = 1;
    ((void (*)(void))battle_fade_in)();
    late_task_add(owner_wait_entry, NULL);
    gWorld->holdTimer = 4;
    gSys.oamHold = 1;
    task->fn = opening_jump_rise;
}

void opening_trip_wait(struct TaskNode *task)
{
    if (task->timer > 0)
    {
        task->timer = task->timer - 1;
    }
    else
    {
        task->fn = battle_opening_end;
    }
}

/* Until the bro is at the top of his jump. */
void opening_jump_rise(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    path_step(obj);

    opening_count_to_hit(task, obj);
    if (obj->baseZ >= obj->posZ)
    {
        sprite_set_action(obj, 6, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        task->fn = opening_jump_fall;
    }
}

/* Until he lands. */
void opening_jump_fall(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    opening_count_to_hit(task, obj);
    if (!path_step(obj))
    {
        sprite_set_action(obj, 8, 0, 0);
        task->fn = opening_jump_land;
    }
}

/* Until he stands. */
void opening_jump_land(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    opening_count_to_hit(task, obj);
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        task->fn = opening_jump_wait_numbers;
    }
}

/* Waits until the enemies' numbers are gone. */
void opening_jump_wait_numbers(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    u16 t = task->timer;

    if (task->timer > 0)
    {
        s32 left = t - 1;

        task->timer = left;
        if ((u16)left == 0)
        {
            opening_hit_enemies(obj);
        }
    }
    else if (gWorld->displayFlags.bits.popupBusy)
    {
        gWorld->displayFlags.bits.popupBusy = 0;
    }
    else
    {
        task->fn = battle_opening_end;
    }
}

/* Makes the sprites of the battlers, the fixed actors and the pool of actors, all hidden. */
void battle_create_sprites(void)
{
    struct ActorPart *parts;
    struct Actor *objs;
    s32 i;

    parts = gWorkBuf->parts;
    for (i = 0; i < 8; i++)
    {
        struct Sprite *sprite = create_obj_de4(0, -1, 1, -1, -1, -1, -1);
        sprite->gfx.bits.ownPalette = 1;
        parts[i].sprite = sprite;
        parts[i].body.sprite = sprite;
        list_remove_active(sprite);
    }
    objs = gWorkBuf->fixedObjs;
    for (i = 0; i < 8; i++)
    {
        struct Sprite *sprite = create_obj_de4(0, -1, 1, -1, -1, -1, -1);
        objs[i].sprite = sprite;
        list_remove_active(sprite);
    }
    objs = gWorkBuf->objPool;
    for (i = 0; i < 16; i++)
    {
        struct Sprite *sprite = create_obj_de4(0, -1, 1, -1, -1, -1, -1);
        objs[i].sprite = sprite;
        list_remove_active(sprite);
    }
}

/* Once a frame: copies the OBJ palettes the fader changed, moves the topmost tile upload on by a step
 * (unpacking, then copying), and sees whether anything is being unpacked. startLine is not used. */
void battle_update_vram(u8 startLine)
{
    u32 dirty;
    u16 *palDst;
    u16 *palSrc;
    u16 *palMask;
    struct Sys *sys;
    struct DispEntry *upload;
    s32 state;
    s32 i;

    if ((u8)display_fade_running(gWorld->fader) != 0)
    {
        sys = &gSys;
        palMask = (u16 *)&sys->palMask;
        dirty = palMask[1]; /* of the OBJ palettes */
        dirty &= sys->objPalDirty;
        dirty &= gWorld->usedPalettes;
        palDst = OBJ_PALETTE(0);
        palSrc = gWorld->fader->palettes + 16 * 16;
        while (dirty != 0)
        {
            if ((dirty & 1) != 0)
            {
                MEM_COPY(palDst, palSrc, 0x20);
            }
            dirty >>= 1;
            palDst += 16;
            palSrc += 16;
        }
    }
    gWorld->usedPalettes = 0;
    upload = gWorld->uploadTop;
    if (upload != NULL)
    {
        state = upload->job.state;
        if (state != 0)
        {
            if (state == 1)
            {
                submit_unpack_job(&upload->job);
            }
        }
        else
        {
            switch (upload->mode)
            {
            case UPLOAD_CPU:
                MEM_COPY((u8 *)upload->job.dst + upload->srcOffset, upload->dst, upload->tiles << 5);
                break;
            case UPLOAD_DMA: /* at the next VBlank */
                dma_copy_or_queue((u8 *)upload->job.dst + upload->srcOffset, upload->dst, upload->tiles << 5,
                                  0x20, 0);
                break;
            case UPLOAD_NONE:
                break;
            }
            if (upload == gWorkBuf->uploads)
            {
                gWorld->uploadTop = NULL;
            }
            else
            {
                gWorld->uploadTop = gWorld->uploadTop - 1;
            }
        }
    }
    gWorld->displayFlags.bits.unpackBusy = 0;
    for (i = 0; i < 0x20; i++)
    {
        if (gUnpackQueue[i] != NULL)
        {
            gWorld->displayFlags.bits.unpackBusy = 1;
            break;
        }
    }
}

/* Loads the tile maps of a list: effects up to PRELOAD_GROUPS_END, then sprites up to 0. */
void load_listed_tile_maps(u16 *list)
{
    s32 count;
    s32 stop;
    s32 none;
    u32 mask;
    u32 bank;
    u16 *group;
    u16 code;
    u16 id;

    if (list == NULL)
    {
        return;
    }
    code = *list;
    list++;
    if (code == 0)
    {
        return;
    }
    if (code != PRELOAD_GROUPS_END)
    {
        none = -1;
        stop = PRELOAD_GROUPS_END;
        do
        {
            group = (u16 *)fx_script_word(&count, code);
            count--;
            while (count != none)
            {
                id = group[count];
                if (id != 0)
                {
                    mask = RES_BANK_MASK;
                    bank = mask & id;

                    if (RES_BANK_PRELOADS(bank))
                    {
                        lookup_or_alloc_14b8(0, id, -1, 1);
                    }
                }
                count--;
            }
            code = *list;
            list++;
            if (code == 0)
            {
                return;
            }
        } while (code != stop);
    }
    for (;;)
    {
        id = *list;
        list++;
        if (id == 0)
        {
            return;
        }
        mask = RES_BANK_MASK;
        bank = mask & id;

        if (RES_BANK_PRELOADS(bank))
        {
            lookup_or_alloc_14b8(0, id, -1, 1);
        }
    }
}

/* Unpacks tiles and copies them to VRAM: `packed` goes to `unpackBuf` (NULL: World.tileBank), and from
 * srcOffset on to `dst` in the way `mode` says. With UPLOAD_NONE it is unpacked straight to `dst`. A
 * negative size means all of it. */
void queue_tile_upload(u32 mode, void *packed, void *dst, s32 size, void *unpackBuf, u32 srcOffset)
{
    struct DispEntry **top;
    struct DispEntry *next;
    struct DispEntry *entry;

    top = &gWorld->uploadTop;
    next = *top;
    if (next != NULL)
    {
        next = next + 1;
    }
    else
    {
        next = gWorkBuf->uploads;
    }
    *top = next;
    entry = gWorld->uploadTop;
    entry->mode = mode;
    entry->dst = dst;
    entry->srcOffset = srcOffset;
    entry->tiles = (size < 0 ? read_varlen_plus1(packed) : size) >> 5;
    entry->job.src = packed;
    if (mode != UPLOAD_NONE)
    {
        if (unpackBuf == NULL)
        {
            entry->job.dst = gWorld->tileBank;
        }
        else
        {
            entry->job.dst = unpackBuf;
        }
    }
    else
    {
        entry->job.dst = dst;
    }
    entry->job.state = UNPACK_PENDING;
}

/* loads a block and puts it on the block list, unless it is there already */
static inline void load_listed_block(u32 id)
{
    struct BlockListEntry *entry;
    void *block;

    for (entry = &gWorkBuf->blocks[47]; entry->unk0 != 0; entry--)
        if (entry->unk0 == id)
            return;
    block = lookup_or_alloc_13b4(0, id, -1, 0);
    if (block != NULL && (u32)block <= 0x07FFFFFF)
    {
        entry->unk0 = id;
        entry->block = block;
    }
}

/* Loads the tiles of all sprites an effect script uses. */
void load_effect_sprites(u16 code)
{
    s32 index;
    u16 id;
    u16 *table = (u16 *)fx_script_word(&index, code);

    for (index--; index != -1; index--)
    {
        id = table[index];
        if (id != 0)
            load_listed_block(id);
    }
}

/* Loads the tile maps of all sprites an effect script uses. */
void load_effect_tile_maps(u16 code)
{
    s32 count;
    u16 *table;

    table = (u16 *)fx_script_word(&count, code);
    count--;
    while (count != -1)
    {
        u32 item = table[count];

        if (item != 0)
        {
            u32 kind = item & RES_BANK_MASK;

            if (RES_BANK_PRELOADS(kind))
            {
                lookup_or_alloc_14b8(0, item, -1, 1);
            }
        }
        count--;
    }
}

/* Releases the tiles loaded since mark_loaded_tiles. */
void release_added_tiles(void)
{
    struct BlockListEntry *entry = gWorld->loadedBlocks;

    if (entry != NULL && entry->unk0 != 0)
    {
        do
        {
            if (entry->block != NULL)
            {
                release_block(entry->block);
            }
            entry->unk0 = 0;
            entry->block = NULL;
            entry--;
        } while (entry->unk0 != 0);
    }
}

s32 always_true(void)
{
    return 1;
}

/* Releases the tiles of one sprite if they were loaded since mark_loaded_tiles. Returns whether they
 * were. */
s32 release_sprite_tiles(u32 code)
{
    struct BlockListEntry *entry;
    struct BlockListEntry *head = gWorld->loadedBlocks;

    if (head != NULL)
    {
        for (entry = head; entry->unk0 != 0; entry--)
        {
            if (entry->unk0 == code)
            {
                struct BlockListEntry *prev;

                release_block(entry->block);
                while (entry->unk0 != 0)
                {
                    prev = entry - 1;
                    entry->unk0 = prev->unk0;
                    entry->block = prev->block;
                    entry = prev;
                }
                return 1;
            }
        }
    }
    return 0;
}

/* What is loaded now stays when release_added_tiles runs. Returns 1, and does nothing, while something is
 * being unpacked. */
s32 mark_loaded_tiles(void)
{
    struct BlockListEntry *freeEntry;

    if (gWorld->displayFlags.bits.unpackBusy)
    {
        return 1;
    }
    freeEntry = &gWorkBuf->blocks[47];
    while (freeEntry->unk0 != 0)
    {
        freeEntry--;
    }
    gWorld->loadedBlocks = freeEntry;
    return 0;
}

/* Loads the tile map of a sprite, unless its kind has none. */
void load_sprite_tile_map(u32 code)
{
    if (code != 0)
    {
        u32 kind = code & RES_BANK_MASK;

        if (RES_BANK_PRELOADS(kind))
        {
            lookup_or_alloc_14b8(0, code, -1, 1);
        }
    }
}

/* Loads the tiles of a sprite, unless they are there. */
void load_sprite_tiles(u32 key)
{
    struct BlockListEntry *entry;
    u32 block;

    if (key != 0)
    {
        for (entry = &gWorkBuf->blocks[47]; entry->unk0 != 0; entry--)
        {
            if (entry->unk0 == key)
            {
                return;
            }
        }
        block = (u32)lookup_or_alloc_13b4(0, key, -1, 0);

        if (block != 0)
        {
            if (block <= 0x07FFFFFF)
            {
                entry->unk0 = key;
                entry->block = (void *)block;
            }
        }
    }
}

/* Whether tiles are still being unpacked. */
u32 is_unpacking(void)
{
    if (gWorld->displayFlags.bits.unpackBusy)
    {
        return 1;
    }
    return 0;
}

/* Scrolls the map to where the camera is to go. */
void battle_map_scroll(struct BattleMap *obj)
{
    u32 target = *(u32 *)&obj->targetX;

    if (target != *(u32 *)&obj->cameraX)
    {
        s32 dx = (s16)(obj->targetX - obj->cameraX);
        s16 dy = obj->targetY - obj->cameraY;

        map_obj_set_impulse(obj, dx, dy);
        obj->cameraX = obj->targetX;
        obj->cameraY = obj->targetY;
    }
}

/* Puts the actor's sprite where the actor is on the screen. Its depth follows from the actor's y, unless
 * the actor sets it itself. */
void battle_map_place_actor_sprite(struct BattleMap *camera, struct Actor *obj)
{
    struct Sprite *entry;
    s32 px;
    s32 py;
    s32 pz;
    s32 screenY;
    s32 order;
    s32 base;

    entry = obj->sprite;
    if (entry == NULL)
    {
        return;
    }
    px = obj->baseX / 0x100;
    py = obj->baseY / 0x100;
    pz = obj->baseZ / 0x100;
    screenY = py - pz;
    entry->x = px - camera->cameraX;
    entry->y = screenY - camera->cameraY;
    if (!obj->flags.bits.ownDepth)
    {
        base = 0x1F0;
        order = obj->drawGroup + base - py + (s8)obj->drawDepth;
        if (order < 0)
        {
            entry->depth = 0;
        }
        else
        {
            entry->depth = order;
        }
    }
}

void battle_map_screen_to_map(struct BattleMap *camera, s32 *x, s32 *y)
{
    *x += camera->cameraX;
    *y += camera->cameraY;
}

void battle_map_point_to_screen(struct BattleMap *camera, s32 *x, s32 *y, s32 *z, u32 e)
{
    *x -= camera->cameraX;
    *y -= camera->cameraY;
    *z += 0x1F0;
}

void battle_map_world_to_screen(struct BattleMap *camera, s32 *a, s32 *b, s32 *d, u32 hide)
{
    s32 x = *a;
    s32 oldY = *b;
    s32 y = oldY - *d;

    x -= camera->cameraX;
    *a = x;
    y -= camera->cameraY;
    *b = y;
    *d = 0x1F0 - oldY;
}

/* Puts a sprite at a point of the map, with a depth of its own. */
void battle_map_place_sprite_flat(struct BattleMap *camera, u16 *entry, s32 x, s32 y, s32 z)
{
    entry[0] = x - camera->cameraX;
    entry[1] = y - camera->cameraY;
    entry[7] = z + 0x1F0;
}

/* Puts a sprite at a point of the battle, behind what is further down. */
void battle_map_place_sprite(struct BattleMap *camera, u16 *entry, u32 x, u32 y, u32 z, u32 f)
{
    s32 relY = y - z;

    entry[0] = x - camera->cameraX;
    entry[1] = relY - camera->cameraY;
    entry[7] = 0x1F0 - y;
}

void battle_map_move_camera(struct BattleMap *obj, s32 dx, s32 dy)
{
    obj->targetX += dx;
    obj->targetY += dy;
}

void battle_map_set_camera(struct BattleMap *obj, s32 x, s32 y)
{
    obj->targetX = x;
    obj->targetY = y;
}

s16 battle_map_camera_y(struct BattleMap *obj)
{
    return obj->cameraY;
}

s16 battle_map_camera_x(struct BattleMap *obj)
{
    return obj->cameraX;
}

/* Destructor of the battle's map. */
void battle_map_destroy(struct BattleMap *obj, u32 kind)
{
    obj->task.vtable = gBattleMapClass;
    map_loader_map_obj_destroy(obj, kind);
}

static inline struct BattleMap *battle_map_setup(struct BattleMap *obj, u8 prio, const u8 *tag, u8 cfg, s16 x,
                                                 s16 y, u32 ptr)
{
    obj_setup_map_object(obj, prio, tag, cfg, x, y, (void *)ptr);
    obj->task.vtable = gBattleMapClass;
    obj->targetX = 0;
    obj->cameraX = 0;
    obj->targetY = 0;
    obj->cameraY = 0;
    return obj;
}

/* Constructor of the battle's map. */
struct BattleMap *battle_map_init(struct BattleMap *obj, u8 prio, const u8 *tag, u8 cfg, s16 x, s16 y,
                                  u32 ptr)
{
    return battle_map_setup(obj, prio, tag, cfg, x, y, ptr);
}

struct BattleMap *battle_map_init_at_origin(struct BattleMap *obj, u8 prio, const u8 *tag, u8 cfg, u32 ptr)
{
    return battle_map_setup(obj, prio, tag, cfg, 0, 0, ptr);
}

static inline void sprite_update_part(struct Sprite *p, s32 mode, u32 flags, s32 flip, s32 bit4, s32 anim)
{
    u16 img = p->depth;
    obj_load_record(p, mode, flags, NULL, 0);
    p->depth = img;
    p->flags.bits.animDone = 0;
    p->oam.bits.flipX = flip;
    sprite_entry_update(p);
    p->animSpeed = anim;
    p->flags.bits.hold = bit4;
}

/* Shows action `mode` of sprite id `image` (negative or 0: the ones the actor has). A bro who is down or
 * tripped gets that sprite in place of his usual one, and a bro at less than 15% of his HP stands
 * differently. While one bro carries the other both change to their sprites for that. An actor that is
 * one of several parts changes all of them, with their attached children. */
void sprite_set_action(struct Actor *obj, s32 mode, s32 image, s32 flags)
{
    struct Sprite *part;
    struct ActorPart *node;
    struct ActorPart *scan;
    struct Actor *child;
    s32 poseAnim;
    s32 defImage;
    s32 defMode;
    s32 bit4;
    s32 flip;
    s32 headImage;
    s32 altA;
    s32 altB;
    struct ActorPart *ring;

    if (obj->mode.bits.hold && obj->part->id < 0)
    {
        return;
    }

    part = obj->sprite;
    poseAnim = part->animSpeed;
    defImage = SPRITE_ID(part);
    defMode = obj->defMode;
    bit4 = 0;
    flip = part->oam.bits.flipX;
    if (obj->part == NULL || obj != &obj->part->body)
    {
        headImage = 0;
    }
    else
    {
        headImage = obj->part->setup->spriteId;
        if (headImage == 0)
        {
            scan = obj->part->link;
            while (!scan->template->status.bits.mainPart)
            {
                scan = scan->link;
            }
            headImage = scan->setup->spriteId;
        }
    }

    if (image < 0)
    {
        image = headImage;
    }
    if (image == 0)
    {
        image = defImage;
    }
    if (mode < 0)
    {
        mode = defMode;
    }

    if (obj == &obj->part->body)
    {
        if (obj->mode.bits.side == SIDE_HERO)
        {
            s16 anim;
            /* both are set again before they are used */
            if (obj->part != NULL)
            {
                node = obj->part;
                child = node->body.child;
            }
            else
            {
                node = NULL;
                child = NULL;
            }
            anim = obj->part->id;
            if (anim == -1)
            {
                altA = SPRITE_MARIO_TRIPPED;
                altB = SPRITE_MARIO_DOWN;
            }
            else if (anim == -2)
            {
                altA = SPRITE_LUIGI_TRIPPED;
                altB = SPRITE_LUIGI_DOWN;
            }
            if (image == headImage)
            {
                if (mode == 0)
                {
                    if (obj->part->status & STATUS_TRIPPED)
                    {
                        image = altA;
                    }
                    else if (obj->part->status & STATUS_DOWN)
                    {
                        image = altB;
                    }
                }
                if (image == headImage && obj->part->hp * 100 < obj->part->maxHp * 15 && mode == 0)
                {
                    mode = 0xE;
                }
            }

            if (gWorld->brosFlags.bits.carrying)
            {
                switch (image)
                {
                case SPRITE_MARIO:
                    image = 0x203A;
                    break;
                case SPRITE_LUIGI:
                    image = 0x2069;
                    break;
                case 0x2025:
                    image = 0x203C;
                    break;
                case 0x2054:
                    image = 0x206B;
                    break;
                }
                if (image != 0 && image != defImage)
                {
                    hidden_sprite_set_id(part, image);
                }

                sprite_update_part(part, mode, flags, flip, bit4, poseAnim);

                if (obj != &gWorld->slots[SLOT_MARIO]->body)
                {
                    part = gWorld->slots[SLOT_MARIO]->body.sprite;
                }
                else
                {
                    part = gWorld->slots[SLOT_LUIGI]->body.sprite;
                }

                defImage = SPRITE_ID(part);
                switch (image)
                {
                case 0x203A:
                    image = 0x206A;
                    break;
                case 0x2069:
                    image = 0x203B;
                    break;
                case 0x203C:
                    if (mode == 6)
                    {
                        return;
                    }
                    image = 0x206C;
                    break;
                case 0x206B:
                    if (mode == 6)
                    {
                        return;
                    }
                    image = 0x203D;
                    break;
                case SPRITE_MARIO_TRIPPED:
                    image = 0x206E;
                    break;
                case SPRITE_LUIGI_TRIPPED:
                    image = 0x203F;
                    break;
                case SPRITE_MARIO_DOWN:
                    image = 0x206D;
                    break;
                case SPRITE_LUIGI_DOWN:
                    image = 0x203E;
                    break;
                case 0x2027:
                    image = 0x2075;
                    break;
                case 0x2056:
                    image = 0x2046;
                    break;
                case 0x2010:
                    image = 0x206F;
                    break;
                case 0x2011:
                    image = 0x2040;
                    break;
                case 0x2008:
                    image = 0x2070;
                    break;
                case 0x2009:
                    image = 0x2041;
                    break;
                case 0x200C:
                    image = 0x2071;
                    break;
                case 0x200D:
                    image = 0x2042;
                    break;
                case 0x2006:
                    image = 0x2072;
                    break;
                case 0x2007:
                    image = 0x2043;
                    break;
                case 0x200A:
                    image = 0x2073;
                    break;
                case 0x200B:
                    image = 0x2044;
                    break;
                case 0x200E:
                    image = 0x2074;
                    break;
                case 0x200F:
                    image = 0x2045;
                    break;
                case 0x2016:
                    image = 0x2077;
                    break;
                case 0x201A:
                    image = 0x2078;
                    break;
                case 0x2014:
                    image = 0x2079;
                    break;
                case 0x2018:
                    image = 0x207A;
                    break;
                case 0x201C:
                    image = 0x207B;
                    break;
                case 0x2012:
                case 0x201E:
                    image = 0x2076;
                    break;
                case 0x2017:
                    image = 0x2048;
                    break;
                case 0x201B:
                    image = 0x2049;
                    break;
                case 0x2015:
                    image = 0x204A;
                    break;
                case 0x2019:
                    image = 0x204B;
                    break;
                case 0x201D:
                    image = 0x204C;
                    break;
                case 0x2013:
                case 0x201F:
                    image = 0x2047;
                    break;
                default:
                    return;
                }
                if (image != defImage)
                {
                    hidden_sprite_set_id(part, image);
                }
                sprite_update_part(part, mode, flags, flip, bit4, poseAnim);
                return;
            }
        }
        else if (obj->mode.bits.side == SIDE_ENEMY)
        {
            if (image == headImage && mode == 0)
            {
                if (obj->part->status & STATUS_DOWN)
                {
                    mode = obj->part->setup->mode8;
                    if (mode == -1)
                    {
                        mode = 1;
                    }
                    bit4 = 1;
                }
                obj->mode.bits.hold = 0;
            }
        }
    }

    if (image != defImage)
    {
        hidden_sprite_set_id(part, image);
    }
    ring = obj->part;
    if (ring != NULL && (&ring->body == obj || obj->flags.bits.attached))
    {
        sprite_update_part(ring->body.sprite, mode, flags, flip, bit4, poseAnim);
        for (child = ring->body.child; child != NULL; child = child->child)
        {
            if (child->flags.bits.attached)
            {
                sprite_update_part(child->sprite, mode, flags, flip, bit4, poseAnim);
            }
        }

        node = ring->link;
        if (node == NULL)
        {
            return;
        }
        while (node != ring)
        {
            sprite_update_part(node->body.sprite, mode, flags, flip, bit4, poseAnim);
            for (child = node->body.child; child != NULL; child = child->child)
            {
                if (child->flags.bits.attached)
                {
                    sprite_update_part(child->sprite, mode, flags, flip, bit4, poseAnim);
                }
            }
            node = node->link;
        }
        return;
    }
    sprite_update_part(part, mode, flags, flip, bit4, poseAnim);
}

/* Gives part p the pose values of another part (see sprite_copy_pose_to_ring). */
static inline void sprite_copy_pose(struct Sprite *p, s32 a, s32 b, s32 c, s32 d, s32 e, s32 flip, s32 mid,
                                    s32 bit4, s32 anim)
{
    p->scaleX = a;
    p->scaleY = b;
    p->stretchX = c;
    p->stretchY = d;
    p->rotation = e;
    p->oam.bits.flipX = flip;
    p->flags.bits.mode = mid;
    p->flags.bits.hold = bit4;
    p->animSpeed = anim;
}

/* Gives the actor's scale, rotation, flip and speed to all parts of its ring and their attached children. */
void sprite_copy_pose_to_ring(struct Actor *obj)
{
    struct Sprite *part;
    struct ActorPart *ring;
    struct ActorPart *node;
    struct Actor *child;
    s32 a;
    s32 b;
    s32 c;
    s32 d;
    s32 e;
    s32 flip;
    s32 mid;
    s32 bit4;
    s32 anim;

    part = obj->sprite;
    a = part->scaleX;
    b = part->scaleY;
    c = part->stretchX;
    d = part->stretchY;
    e = part->rotation;
    flip = part->oam.bits.flipX;
    mid = ((u32)part->flags.byte << 29) >> 30;
    bit4 = part->flags.bits.hold;
    anim = part->animSpeed;
    ring = obj->part;
    if (ring == NULL)
        return;
    if (&ring->body != obj)
    {
        if (!obj->flags.bits.attached)
            return;
        sprite_copy_pose(ring->body.sprite, a, b, c, d, e, flip, mid, bit4, anim);
    }
    for (child = ring->body.child; child != NULL; child = child->child)
    {
        if (child->flags.bits.attached)
            sprite_copy_pose(child->sprite, a, b, c, d, e, flip, mid, bit4, anim);
    }

    node = ring->link;
    if (node == NULL)
        return;
    while (node != ring)
    {
        sprite_copy_pose(node->body.sprite, a, b, c, d, e, flip, mid, bit4, anim);
        for (child = node->body.child; child != NULL; child = child->child)
        {
            if (child->flags.bits.attached)
                sprite_copy_pose(child->sprite, a, b, c, d, e, flip, mid, bit4, anim);
        }
        node = node->link;
    }
}

u8 filler0[0x40];
