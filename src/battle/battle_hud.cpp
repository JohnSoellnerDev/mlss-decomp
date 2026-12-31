/* The jumps of the bros while they choose, and what the battle shows on top of the picture: the ring of
 * command blocks, the lists of attacks and items, the line at the top, the scrolling hint, the HP
 * panels and the dodge signs. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_rewards.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/tile_window.h"
#include "gfx/archive.h"
#include "gfx/sprite.h"
#include "math/motion.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_sound.h"
#include "struct/battle_work.h"
#include "struct/bros_attack.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/menu_sound.h"
#include "struct/obj_list_head.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_printer.h"
#include "struct/tile_window.h"
#include "struct/world.h"
#include "system/dma_queue.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "text/text_printer.h"

#define SE_BLOCKS_TURN 0x78

/* a figure jump's vertical speed (dh, added to its height) drops by this each frame */
#define KEY_JUMP_GRAVITY 0xB3

/* In a list of kinds: the blank block, which does not count from the base of the list */
#define KIND_BLANK 0x7F

/* work[ICON_STATE] of a command block (set by command_ring_update) */
#define CMD_BLOCK_STATE_NORMAL 0

#define CMD_BLOCK_STATE_DISABLED     1 /* greyed out: a jump bounces off it but can't pick it */
#define CMD_BLOCK_STATE_PASS_THROUGH 2 /* a jump goes through it */
#define COMMAND_GREYED               5 /* the first of the pictures of greyed out blocks */
#define RING_RADIUS                  (32 * ONE_PIXEL) /* when it is open */
#define RING_EYE_HEIGHT \
    (100 * ONE_PIXEL) /* of the one who looks at it; blocks further back are drawn higher */
#define RING_BLOCK_Z    (48 * ONE_PIXEL) /* the blocks float this high above the bro */
#define CMD_BLOCK_TOP_Z (48 * ONE_PIXEL) /* height (8.8) a bro's head reaches when it hits a command block */

extern u8 gCommandLabelTiles[];

/* Per list-window kind (ListWindow.kind & 0xF): the box's tile column, tile row, width and
   height in tiles. */
extern u8 gListWindowX[];

extern u8 gListWindowY[];
extern u8 gListWindowWidth[];
extern u8 gListWindowHeight[];

#define SMALL_DIGITS  0x49 /* first tile of the digits 0-9 */
#define BIG_DIGITS    0xC0
#define PALETTE_MARIO 11
#define PALETTE_LUIGI 12

#define LIST_ROW_HEIGHT 11
#define LIST_ROWS_SHOWN 5

/* A 2-frame OBJ tile animation: each frame is 8 tiles (0x100 bytes) of a 16-tile block in gWorkBuf,
 * copied to the same OBJ VRAM tiles. gWorld->uploadState counts the frames down. */
#define ANIM_TILES_VRAM OBJ_TILES(0x9D) /* OBJ VRAM the current frame is copied to */

#define ANIM_FRAME_BYTES 0x100 /* 8 tiles of 4bpp */
#define ANIM_PERIOD      0x26  /* frames per animation cycle */
#define ANIM_SECOND_HALF 0x13  /* countdown value that shows the second frame */

extern u32 *gTextLangTable[];

#define TEXT_NORMAL 1 /* palettes of the text */
#define TEXT_GREY   3

/* The same with the arguments as the panels need them */
static void bro_jump_wait(struct TaskNode *task);
static void bro_jump_start(struct TaskNode *task);
static void bro_jump_rise(struct TaskNode *task);
static void bro_jump_fall(struct TaskNode *task);
static void bro_jump_land(struct TaskNode *task);
static void command_ring_open(struct CommandRing *ring);
static void command_ring_update(struct CommandRing *ring);
static struct BlockFlight *command_block_fly(struct Actor *block, s32 x, s32 y, s32 height, s32 peak);
static void command_block_fly_step(struct BlockFlight *task);
static void command_ring_refill(struct CommandRing *ring);
static void command_ring_wait_block(struct CommandRing *ring);
static void cursor_glide_step(struct TaskNode *task);
static void list_window_fill(struct ListWindow *list);
static void list_window_draw_sprites(struct ListWindow *list);
static void hint_window_slide_in(struct RasterNode *line);
static void hint_window_step(struct HintWindow *window);
static void hint_window_slide_back(struct HintWindow *line);
static void hint_window_set_registers(struct RasterNode *line);
static void hint_window_end(struct HintWindow *window);
static void list_window_upload(struct ListWindow *list);
static void hp_panel_slide_in(struct TaskNode *panel);
static void info_line_slide_out(struct RasterNode *line);
static void info_line_slid_out(struct RasterNode *line);
static void info_line_slide_out_end(struct RasterNode *line);
static void hint_window_slid_out(struct RasterNode *line);
static void info_line_slide_in(struct RasterNode *line);
static void info_line_slide_in_gap(struct RasterNode *line);
static void info_line_slide_in_end(struct RasterNode *line);
static void dodge_sign_update(u32 index);
static void dodge_sign_release(s32 index);
static void dodge_sign_idle(struct TaskNode *sign);
static void dodge_sign_shrink(struct TaskNode *sign);

/* A bro that isn't there or can't jump only gets a buzz. */
static void bro_jump_try(s32 index)
{
    struct ActorPart *bro = gWorld->heroes[index];
    struct Sprite *sprite;

    if (bro == NULL)
    {
        if (!gWorld->blocksKeys)
            play_sound(SE_KEY_BLOCKED, -1);
        return;
    }

    /* only a bro who still fights */
    if (bro->body.side != SIDE_HERO)
    {
        if (!gWorld->blocksKeys)
            play_sound(SE_KEY_BLOCKED, -1);
        return;
    }

    sprite = bro->body.sprite;
    if ((sprite->anim == HERO_STAND || sprite->anim == HERO_STAND_WEAK || sprite->anim == HERO_CHOOSE) &&
        (bro->id != PART_ID_MARIO || (sprite->spriteId | ((sprite->bank + 1) << 12)) == SPRITE_MARIO) &&
        (bro->id != PART_ID_LUIGI || (sprite->spriteId | ((sprite->bank + 1) << 12)) == SPRITE_LUIGI))
    {
        gWorld->heroJumps = 1;
        late_task_add(bro_jump_wait, &bro->body);
    }
}

static void bro_jump_wait(struct TaskNode *task)
{
    struct Actor *bro = task->obj;
    struct Sprite *sprite;

    gWorld->heroJumps = 1;
    sprite = bro->sprite;
    if (!((sprite->anim == HERO_STAND || sprite->anim == HERO_STAND_WEAK || sprite->anim == HERO_CHOOSE) &&
          (bro->part->id != PART_ID_MARIO ||
           (sprite->spriteId | ((sprite->bank + 1) << 12)) == SPRITE_MARIO) &&
          (bro->part->id != PART_ID_LUIGI ||
           (sprite->spriteId | ((sprite->bank + 1) << 12)) == SPRITE_LUIGI)))
    {
        task->fn = NULL;
        gWorld->heroJumps = 0;
    }
    else
    {
        task->fn = bro_jump_start;
        task->fn(task);
    }
}

static void bro_jump_start(struct TaskNode *task)
{
    struct Actor *bro = task->obj;

    gWorld->heroJumps = 1;

    if (bro->state != 0)
    {
        gWorld->heroJumps = 0;
        task->fn = NULL;
        return;
    }

    play_sound(SE_BRO_JUMP, -1);
    bro->dh = jump_speed(32 * ONE_PIXEL, KEY_JUMP_GRAVITY);

    if (bro == &gWorld->active->body)
        sprite_set_action(bro, gWorld->active->body.hitMario ? HERO_JUMP : HERO_JUMP_UP, SAME_SPRITE, 0);
    else
        sprite_set_action(bro, HERO_JUMP, SAME_SPRITE, 0);

    bro->sprite->endMode = ANIM_HOLD_LAST;
    task->fn = bro_jump_rise;
}

static void bro_jump_rise(struct TaskNode *task)
{
    struct Actor *bro = task->obj;

    gWorld->heroJumps = 1;

    if (bro->state != 0)
    {
        gWorld->heroJumps = 0;
        task->fn = NULL;
        return;
    }

    bro->dh -= KEY_JUMP_GRAVITY;
    bro->posZ = bro->baseZ + bro->dh;
    if (bro->dh > 0)
        return;

    if (bro != &gWorld->active->body)
        sprite_set_action(bro, HERO_FALL, SAME_SPRITE, 0);

    bro->sprite->endMode = ANIM_HOLD_LAST;
    bro->contact = CONTACT_JUMP;
    task->fn = bro_jump_fall;
}

static void bro_jump_fall(struct TaskNode *task)
{
    struct Actor *bro = task->obj;

    gWorld->heroJumps = 1;

    if (bro->state != 0)
    {
        gWorld->heroJumps = 0;
        task->fn = NULL;
        return;
    }

    bro->dh -= KEY_JUMP_GRAVITY;
    bro->posZ = bro->baseZ + bro->dh;
    if (bro->posZ > bro->part->homeZ)
        return;

    bro->handlers[CONTACT_BODY] = NULL;
    bro->contact = CONTACT_BODY;
    bro->posZ = bro->part->homeZ;

    if (bro != &gWorld->active->body)
        sprite_set_action(bro, HERO_LAND, SAME_SPRITE, 0);
    task->fn = bro_jump_land;
}

static void bro_jump_land(struct TaskNode *task)
{
    struct Actor *bro = task->obj;

    gWorld->heroJumps = 1;

    if (bro->state != 0)
    {
        gWorld->heroJumps = 0;
        task->fn = NULL;
        return;
    }

    if (bro == &gWorld->active->body)
    {
        sprite_set_action(bro, gWorld->active->body.hitMario ? 0 : 1, SAME_SPRITE, 0);
    }
    else
    {
        if (!bro->sprite->animDone)
            return;
        sprite_set_action(bro, HERO_STAND, SAME_SPRITE, 0);
    }

    gWorld->heroJumps = 0;
    task->fn = NULL;
}

/* Gives the ring one block for each entry of `kinds` (KIND_BLANK: the blank block); without a list there is
 * just the block to go back. A block the bro has picked goes back to its place first. */
static void command_ring_fill(struct CommandRing *ring)
{
    s32 count;
    s32 kindBase;
    u8 *kinds;
    struct Actor *picked;
    struct Actor *slot;
    s32 kind;
    s32 i;

    count = ring->count;
    kindBase = ring->base;
    kinds = ring->kinds;

    if (gWorld->movingBlock)
    {
        picked = gWorld->takenBlock[gWorld->movingBlock - 5];
        for (i = 0;; i++)
        {
            /* The kind of the i-th block of the ring */
            if (kinds != NULL)
                kind = kinds[i];
            else
                kind = COMMAND_BACK;

            if (kind == KIND_BLANK)
                kind = COMMAND_BLANK;
            else if (kinds != NULL)
                kind += kindBase;

            if (kind == picked->work[ICON_KIND])
                break;
        }

        if (gWorld->commandBlocks[i] != NULL)
            actor_release(gWorld->commandBlocks[i]);

        gWorld->commandBlocks[i] = picked;
        gWorld->takenBlock[gWorld->movingBlock - 5] = NULL;
        gWorld->movingBlock = i + 1;
    }

    for (i = 0; i < count; i++)
    {
        slot = gWorld->commandBlocks[i];
        if (slot == NULL)
        {
            slot = actor_spawn(NULL, SPRITE_BATTLE_ICONS, gWorld->active->body.baseX / ONE_PIXEL,
                               gWorld->active->body.baseY / ONE_PIXEL, 48, 0, 1);
            slot->drawGroup = -1;
            slot->shadow = 1;
            gWorld->commandBlocks[i] = slot;
        }

        /* The kind of the i-th block of the ring */
        if (kinds != NULL)
            kind = kinds[i];
        else
            kind = COMMAND_BACK;

        if (kind == KIND_BLANK)
            kind = COMMAND_BLANK;
        else if (kinds != NULL)
            kind += kindBase;

        slot->work[ICON_KIND] = kind;
        slot->work[ICON_STATE] = 0;
    }

    for (i = count; i < 4; i++)
    {
        if (gWorld->commandBlocks[i] != NULL)
            actor_release(gWorld->commandBlocks[i]);
        gWorld->commandBlocks[i] = NULL;
    }

    ring->shown = count;
    gWorld->blockRadius = 0;
    gWorld->blockAngle = DIV(gWorld->commandRing->index << 8, count);
    ring->fn = command_ring_open;
}

static void command_ring_open(struct CommandRing *ring)
{
    command_ring_update(ring);

    if ((gWorld->blockRadius += 0x400) >= RING_RADIUS)
    {
        gWorld->blockRadius = RING_RADIUS;

        if (gWorld->commandBlocks[gWorld->commandRing->index]->state != NULL)
        {
            ring->fn = command_ring_wait_block;
        }
        else
        {
            gWorld->movingBlock = 0;
            ring->fn = command_ring_update;
        }
    }
}

void command_ring_close(struct CommandRing *ring)
{
    struct Actor *slot;
    s32 i;

    while (ring == NULL)
        ;

    command_ring_update(ring);
    ring->fn = command_ring_close;

    if ((gWorld->blockRadius -= 4 * ONE_PIXEL) <= 0)
    {
        for (i = 0; i < 5; i++)
        {
            slot = gWorld->commandBlocks[i];
            if (slot != NULL)
            {
                ((struct BlockFlight *)slot->state)->fn = NULL;
                actor_release(slot);
                gWorld->commandBlocks[i] = NULL;
            }
        }

        if (gWorld->commandRing != NULL)
        {
            ring->fn = NULL;
            gWorld->commandRing = NULL;
        }

        gSys.keys[1].interval = 4;
    }
}

/* Turns the ring until the chosen block is in front, places the blocks in perspective and greys out the
 * commands that are not possible now. The chosen one bobs. */
static void command_ring_update(struct CommandRing *ring)
{
    struct ActorPart *active;
    struct Actor *slot;
    struct ActorPart *bro;
    s32 activeX;
    s32 activeY;
    s32 count;
    s32 ringRadius;
    s32 index;
    s32 angle;
    s32 targetAngle;
    s32 diff;
    s32 step;
    s32 i;
    s32 state;
    s32 anim;
    s32 scale;
    s32 ownAngle;
    s32 dx;
    s32 dy;

    active = gWorld->active;
    activeX = active->body.posX;
    activeY = active->body.posY;
    count = ring->shown;
    ringRadius = gWorld->blockRadius;
    index = gWorld->commandRing->index;
    angle = gWorld->blockAngle;

    targetAngle = DIV(index << 8, count);
    diff = (targetAngle - angle) & 0xFF;
    step = DIV((count / 2) + 32, count);

    if (diff < 128)
    {
        if (diff < step)
            angle = targetAngle;
        else
            angle += step;
    }
    else
    {
        diff -= 256;
        if (diff > -step)
            angle = targetAngle;
        else
            angle -= step;
    }

    angle &= 0xFF;
    gWorld->blockAngle = angle;

    if (count > 1)
        gSys.keys[1].interval = 8;
    else
        gSys.keys[1].interval = 4;

    for (i = 0; i < 4; i++)
    {
        slot = gWorld->commandBlocks[i];
        if (slot == NULL)
            continue;

        state = CMD_BLOCK_STATE_NORMAL;

        switch (slot->work[ICON_KIND])
        {
        case COMMAND_SOLO:
        case COMMAND_BLANK:
            break;

        case COMMAND_BROS:
            bro = gWorld->heroes[0];
            if (bro->body.side != SIDE_HERO || gWorld->heroes[1]->body.side != SIDE_HERO ||
                gWorld->brosCount == 0 || (bro->status & STATUS_NO_TURN) != 0 ||
                (gWorld->heroes[1]->status & STATUS_NO_TURN) != 0)
            {
                state = CMD_BLOCK_STATE_DISABLED;
            }
            break;

        case COMMAND_ITEM:
            if (gWorld->itemCount == 0 || (active->status & STATUS_NO_ITEMS) != 0)
                state = CMD_BLOCK_STATE_DISABLED;
            break;

        case COMMAND_FLEE:
            if ((gWorld->pickedBattle->flags & BATTLE_NO_FLEE) != 0 ||
                (gWorld->heroes[0]->body.side == SIDE_HERO &&
                 (gWorld->heroes[0]->status & STATUS_NO_TURN) != 0) ||
                (gWorld->heroes[1]->body.side == SIDE_HERO &&
                 (gWorld->heroes[1]->status & STATUS_NO_TURN) != 0))
            {
                state = CMD_BLOCK_STATE_DISABLED;
            }
            break;

        case COMMAND_BACK:
            gWorld->commandRing->index = 0;
            index = 0;
            if (active->body.target != NULL)
                state = CMD_BLOCK_STATE_PASS_THROUGH;
            break;
        }

        slot->work[ICON_STATE] = state;
        if (i == gWorld->movingBlock - 1)
            continue;

        anim = slot->work[ICON_KIND];
        if (anim == COMMAND_BACK)
            anim = COMMAND_BLANK;
        if (state == CMD_BLOCK_STATE_DISABLED)
            anim += COMMAND_GREYED;
        if (slot->sprite->anim != anim)
            sprite_set_action(slot, anim, SAME_SPRITE, 0);

        if (count > 1)
        {
            ownAngle = DIV(i << 8, count) - angle;
            dx = (ringRadius * (gSineTable[ownAngle & 0xFF] / 64)) / 256;
            dy = (ringRadius * (gCosineTable[ownAngle & 0xFF] / 64)) / 256 - RING_RADIUS;
            scale = DIV(3200 * 4096, 3200 - dy / 16);

            slot->posX = activeX + (dx * scale) / 4096;
            slot->posY = activeY + (scale * RING_EYE_HEIGHT) / 4096 - RING_EYE_HEIGHT;
            slot->targetX = activeX + dx;
            slot->targetY = activeX + dy; /* a bug: activeY is meant; command_block_fly sets it anew */
        }
        else
        {
            scale = DIV(3200 * 4096, 3200 - (ringRadius - RING_RADIUS) / 16);
            slot->posX = activeX;
            slot->posY = activeY + (scale * RING_EYE_HEIGHT) / 4096 - RING_EYE_HEIGHT;
        }

        if (i == index && state == CMD_BLOCK_STATE_NORMAL)
        {
            if (ring->hopSpeed != 0)
            {
                slot->posZ += ring->hopSpeed;
                ring->hopSpeed -= 128;

                if (gSineTable[1] / 64 * 2 + RING_BLOCK_Z >= slot->posZ)
                {
                    slot->timer = 0;
                    ring->hopSpeed = 0;
                }
            }
            else
            {
                slot->posZ = gSineTable[(slot->timer++ * 4 + 1) & 0xFF] / 64 * 2 + RING_BLOCK_Z;
            }
        }
        else
        {
            slot->posZ = RING_BLOCK_Z;
        }

        if (state == CMD_BLOCK_STATE_PASS_THROUGH)
        {
            slot->sprite->objMode = OBJ_MODE_BLEND;
            slot->sprite->scaleX = 0x80;
            slot->sprite->scaleY = 0x80;
        }
        else
        {
            slot->sprite->objMode = 0;
            slot->sprite->scaleX = scale / 16;
            slot->sprite->scaleY = scale / 16;
        }

        if (i != index)
            slot->sprite->objMode = OBJ_MODE_BLEND;
    }
}

/* The words on the blocks: each goes right in front of the sprite of its block. */
void command_ring_draw_labels(void)
{
    struct OamNode *entry;
    struct OamNode *next;
    struct OamNode *prev;
    struct OamNode *anchorPrev;
    struct OamNode *anchor;
    struct Actor *slot;
    struct Sprite *pic;
    s32 i;
    s32 kind;
    s32 posX;
    s32 posY;
    s32 attrX;
    s32 tile;

    entry = gActiveObjList->oamCur;
    for (i = 0; i < 5; i++)
    {
        slot = gWorld->commandBlocks[i];
        if (slot != NULL)
        {
            pic = slot->sprite;
            kind = pic->anim;
            if (kind == COMMAND_BACK)
                kind = COMMAND_BLANK;
            if (kind > COMMAND_BLANK)
                kind -= COMMAND_GREYED;

            posX = pic->x;
            posY = pic->y;
            tile = gCommandLabelTiles[kind] + 93;

            if (kind == COMMAND_FLEE)
            {
                attrX = OAM_X(posX - 8);
                entry->attr0 = OAM_Y(posY - 4) | OAM_WIDE;
                entry->attr1 = attrX;
            }
            else
            {
                attrX = OAM_X(posX - 16);
                entry->attr0 = OAM_Y(posY - 4) | OAM_WIDE;
                entry->attr1 = attrX | OAM_SIZE(1);
            }

            entry->attr2 = tile | (OAM_PALETTE(13) | OAM_PRIORITY(2));

            next = entry->next;
            prev = entry->prev;
            anchor = slot->sprite->oamNodes;
            anchorPrev = anchor->prev;
            entry->attr3 = 0;
            entry->key = anchorPrev->key;
            next->prev = prev;
            prev->next = next;
            entry->prev = anchorPrev;
            entry->next = anchor;
            anchorPrev->next = entry;
            anchor->prev = entry;
            gActiveObjList->oamUsed++;
            entry = next;
        }
    }

    gActiveObjList->oamCur = entry;
}

static struct BlockFlight *command_block_fly(struct Actor *block, s32 x, s32 y, s32 height, s32 peak)
{
    struct BlockFlight *motion;
    s32 offsetX;
    s32 offsetY;

    motion = (struct BlockFlight *)block->state;
    if (motion == NULL)
    {
        motion = (struct BlockFlight *)late_task_add(command_block_fly_step, block);
        block->state = (void (*)(struct Actor *))motion;
    }

    arc_through_peak(&offsetX, &offsetY, block->posZ, height, peak);
    block->work[2] = offsetX;
    block->work[3] = offsetY;
    block->motionSpeed = DIV(0xB3 * 0x4000, offsetX / 32 * offsetX / 64);

    block->targetX = x;
    block->targetY = y;
    block->targetZ = height;
    block->ground = peak;
    block->dhStep = block->sprite->scaleX;

    motion->startX = block->baseX / ONE_PIXEL;
    motion->startY = block->baseY / ONE_PIXEL;
    motion->progress = 0;

    return motion;
}

/* On a straight line, in an arc and growing to full size */
static void command_block_fly_step(struct BlockFlight *task)
{
    struct Actor *block;
    struct Sprite *sprite;
    s32 t;
    s32 frac;
    s32 fromX;
    s32 fromY;
    s32 toX;
    s32 toY;
    s32 startScale;

    block = task->obj;
    task->progress += block->motionSpeed;
    if (task->progress > PATH_END)
    {
        block->posX = block->targetX;
        block->posY = block->targetY;
        block->posZ = block->targetZ;
        block->sprite->scaleX = 0x100;
        block->sprite->scaleY = 0x100;

        task->fn = NULL;
        block->state = NULL;
    }
    else
    {
        t = task->progress;
        fromX = task->startX * ONE_PIXEL;
        fromY = task->startY * ONE_PIXEL;
        toX = block->targetX;
        toY = block->targetY;

        /* the part of the way done, 0x100 = all */
        frac = t / 64;
        block->posX = fromX + (frac * (toX - fromX)) / 256;
        block->posY = fromY + (frac * (toY - fromY)) / 256;
        block->posZ = parabola_height(t, block->work[2], block->work[3], block->ground);
        startScale = block->dhStep;
        sprite = block->sprite;
        sprite->scaleY = sprite->scaleX = startScale + (frac * (0x100 - startScale)) / 256;
    }
}

/* Left and right turn the ring by one block. */
s32 command_ring_move_cursor(u32 cursor, u32 count)
{
    s32 sel;
    s32 next;

    sel = cursor & 0x7F;
    if (gWorld->movingBlock == 0 &&
        (gWorld->commandBlocks[sel] == NULL || gWorld->commandBlocks[sel]->state == NULL) &&
        gWorld->active->body.baseZ == 0)
    {
        if ((gSys.keys[1].fired & DPAD_LEFT) != 0 && count != 1)
        {
            next = count - 1;
            if (sel > 0)
                next = sel - 1;

            sel = next;
            gWorld->blockAngle -= 1;
            play_sound(SE_BLOCKS_TURN, -1);
        }

        if ((gSys.keys[1].fired & DPAD_RIGHT) != 0 && count != 1)
        {
            next = count - 1;
            sel = (sel < next) ? sel + 1 : 0;
            gWorld->blockAngle += 1;
            play_sound(SE_BLOCKS_TURN, -1);
        }
    }

    gWorld->commandRing->index = sel;
    return sel;
}

/* The bro that jumps bumps its head against the block. Returns 1 when that picks the block, -1 when it is the
 * one to go back, 0 otherwise. */
s32 command_block_check_hit(u32 slot)
{
    struct Actor *block;
    struct Actor *bro;
    s32 topZ;

    block = gWorld->commandBlocks[slot];
    if (gWorld->movingBlock != 0)
        return 0;
    if (block == NULL)
        return 0;
    if (block->state != NULL)
        return 0;
    if (block->work[ICON_STATE] == CMD_BLOCK_STATE_PASS_THROUGH)
        return 0;

    bro = &gWorld->active->body;
    if (bro->dh < 0)
        return 0;

    topZ = CMD_BLOCK_TOP_Z - part_height(bro->part) * ONE_PIXEL;
    if (bro->posZ < topZ)
        return 0;

    bro->posZ = topZ;
    bro->dh = -bro->dh / 2;
    if (block->work[ICON_STATE] == CMD_BLOCK_STATE_DISABLED)
        return 0;

    switch (block->work[ICON_KIND])
    {
    case COMMAND_SOLO:
    case COMMAND_BROS:
    case COMMAND_ITEM:
    case COMMAND_FLEE:
        break;
    case COMMAND_BACK:
        return -1;
    case COMMAND_BLANK:
        return -1;
    }

    play_sound(SE_MENU_PICK, -1);
    return 1;
}

/* Squeezes a digit that rolls to this part of its height (0x100 = all of it). */
static void digit_set_height(s32 affineSlot, s32 height)
{
    struct OamAffineParams *affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + affineSlot;
    affine->pa = 0x100;
    affine->pb = 0;
    affine->pc = 0;
    affine->pd = DIV(0x100 * 256, height);
}

/* While the player chooses, A makes Mario jump and B Luigi: that way the bro hits a command block. */
void bros_jump_by_buttons(void)
{
    if (gSys.keys[1].pressed & A_BUTTON)
    {
        if (gWorld->heroes[0]->id == PART_ID_MARIO)
            bro_jump_try(0);
        else
            bro_jump_try(1);
    }

    if (gSys.keys[1].pressed & B_BUTTON)
    {
        if (gWorld->heroes[0]->id == PART_ID_LUIGI)
            bro_jump_try(0);
        else
            bro_jump_try(1);
    }
}

/* Opens the ring, or closes it and opens it again with other blocks */
s32 command_ring_show(u32 count, u8 *kinds, u32 base)
{
    struct CommandRing *ring;

    ring = gWorld->commandRing;
    if (ring == NULL)
    {
        ring = (struct CommandRing *)late_task_add(NULL, NULL);
        gWorld->commandRing = ring;
        ring->count = count;
        ring->base = base;
        ring->kinds = kinds;
        ring->hopSpeed = 0;
        command_ring_fill(ring);
    }
    else
    {
        ring->count = count;
        ring->base = base;
        ring->kinds = kinds;
        ring->fn = command_ring_refill;
    }
}

static void command_ring_refill(struct CommandRing *ring)
{
    if ((gWorld->blockRadius -= 0x400) > 0)
    {
        command_ring_update(ring);
    }
    else
    {
        gWorld->blockRadius = 0;
        command_ring_fill(ring);
        command_ring_update(ring);
    }
}

/* Until the picked block has flown back */
static void command_ring_wait_block(struct CommandRing *ring)
{
    command_ring_update(ring);
    if (gWorld->commandBlocks[gWorld->commandRing->index]->state == NULL)
    {
        gWorld->movingBlock = 0;
        ring->fn = command_ring_update;
    }
}

void command_block_hop(void)
{
    gWorld->commandRing->hopSpeed = 577;
}

/* The picked block leaves the ring and waits at the bro's side. */
struct BlockFlight *command_block_take_out(void)
{
    s32 index = gWorld->commandRing->index;
    struct Actor *block = gWorld->commandBlocks[index];
    struct ActorPart *active = gWorld->active;
    s32 targetY = active->body.baseY - 8 * ONE_PIXEL;
    struct Actor *none = NULL;

    gWorld->takenBlock[0] = block;
    gWorld->commandBlocks[index] = none;
    return command_block_fly(block, active->body.baseX - 32 * ONE_PIXEL, targetY, 0, 56 * ONE_PIXEL);
}

struct BlockFlight *command_block_put_back(void)
{
    struct Actor *held = gWorld->takenBlock[0];

    gWorld->movingBlock = 5;

    while (held == NULL)
    {
    }

    return command_block_fly(held, gWorld->active->body.baseX, gWorld->active->body.baseY, RING_BLOCK_Z,
                             56 * ONE_PIXEL);
}

void draw_digits_mario(u32 value, u32 x, s32 y, s32 centred)
{
    if (centred != 0)
        x = number_right_edge(value, x);

    u16 *oam;

    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + SMALL_DIGITS;

        x = OAM_X(x - 8);
        oam[0] = y | OAM_TALL;
        oam[1] = x;
        oam[2] = tile | OAM_PALETTE(PALETTE_MARIO);
        oam += 4;
        value >>= 4;
    } while (value != 0);

    gSys.oamCur = oam;
}

void draw_big_digits_mario(u32 value, u32 x, s32 y, s32 centred)
{
    if (centred != 0)
        x = number_right_edge(value, x);

    u16 *oam;

    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + BIG_DIGITS;

        x = OAM_X(x - 8);
        oam[0] = y | OAM_TALL;
        oam[1] = x;
        oam[2] = tile | OAM_PALETTE(PALETTE_MARIO);
        oam += 4;
        value >>= 4;
    } while (value != 0);

    gSys.oamCur = oam;
}

/* One number rolls over to the next, as on a drum: the old one turns away while the new one turns in (`angle`
 * 0-0x40). */
void draw_big_number_rolling(u32 oldDigits, u32 newDigits, s32 x, s32 y, u32 angle)
{
    if (angle == 0)
    {
        draw_big_digits_mario(oldDigits, x, y, 0);
    }
    else
    {
        u16 *oam;
        s32 startX;
        s32 startY;
        s32 sine;
        s32 cosine;
        s32 affineSlot;

        oam = gSys.oamCur;
        startX = x;
        startY = y;
        sine = gSineTable[angle & 0xFF] / 64;
        cosine = gCosineTable[angle & 0xFF] / 64;
        affineSlot = gWorld->affineNext;

        digit_set_height(affineSlot, sine);

        y = OAM_Y(y - cosine * 5 / 256);
        do
        {
            s32 tile = (oldDigits & 0xF) * 2 + BIG_DIGITS;

            x = OAM_X(x - 8);
            oam[0] = y | (OAM_TALL | OAM_AFFINE_ON);
            oam[1] = x | OAM_MATRIX(affineSlot);
            oam[2] = tile | OAM_PALETTE(PALETTE_MARIO);
            oam += 4;
            oldDigits >>= 4;
        } while (oldDigits != 0);

        affineSlot--;
        digit_set_height(affineSlot, cosine);

        y = OAM_Y(startY + sine * 5 / 256);
        x = startX;
        do
        {
            s32 tile = (newDigits & 0xF) * 2 + BIG_DIGITS;

            x = OAM_X(x - 8);
            oam[0] = y | (OAM_TALL | OAM_AFFINE_ON);
            oam[1] = x | OAM_MATRIX(affineSlot);
            oam[2] = tile | OAM_PALETTE(PALETTE_MARIO);
            oam += 4;
            newDigits >>= 4;
        } while (newDigits != 0);

        gWorld->affineNext = affineSlot - 1;
        gSys.oamCur = oam;
    }
}

/* The same with small digits, and only the digits that change roll. */
static void draw_number_rolling(u32 oldDigits, u32 newDigits, s32 x, s32 y, u32 angle)
{
    angle &= 0x3F;
    if (angle == 0)
    {
        draw_digits_mario(oldDigits, x, y, 0);
    }
    else
    {
        u16 *oam;
        s32 startX;
        s32 startY;
        s32 sine;
        s32 cosine;
        s32 affineSlot;
        s32 attr0;
        s32 oldRest;
        s32 newRest;

        oam = gSys.oamCur;
        startX = x;
        startY = y;
        sine = gSineTable[angle & 0xFF] / 64;
        cosine = gCosineTable[angle & 0xFF] / 64;
        affineSlot = gWorld->affineNext;

        digit_set_height(affineSlot, sine);

        attr0 = OAM_Y(y - cosine * 7 / 256);
        oldRest = oldDigits;
        newRest = newDigits;
        do
        {
            if ((oldRest & 0xF) != (newRest & 0xF))
            {
                s32 tile = (oldRest & 0xF) * 2 + SMALL_DIGITS;

                x = OAM_X(x - 8);
                oam[0] = attr0 | (OAM_TALL | OAM_AFFINE_ON);
                oam[1] = x | OAM_MATRIX(affineSlot);
                oam[2] = tile | OAM_PALETTE(PALETTE_MARIO);
                oam += 4;
            }

            oldRest >>= 4;
            newRest >>= 4;
        } while (oldRest != 0);

        affineSlot--;
        digit_set_height(affineSlot, cosine);

        attr0 = OAM_Y(startY + sine * 7 / 256);
        x = startX;
        do
        {
            s32 tile = (newDigits & 0xF) * 2 + SMALL_DIGITS;

            x = OAM_X(x - 8);

            if ((oldDigits & 0xF) != (newDigits & 0xF))
            {
                oam[0] = attr0 | (OAM_TALL | OAM_AFFINE_ON);
                oam[1] = OAM_MATRIX(affineSlot) | x;
            }
            else
            {
                oam[0] = startY | OAM_TALL;
                oam[1] = x;
            }

            oam[2] = tile | OAM_PALETTE(PALETTE_MARIO);
            oam += 4;
            oldDigits >>= 4;
            newDigits >>= 4;
        } while (newDigits != 0);

        gWorld->affineNext = affineSlot - 1;
        gSys.oamCur = oam;
    }
}

void draw_battle_number_scaled(u32 digits, s32 x, s32 y, s32 scale, s32 centred)
{
    u16 *oam;
    s32 slot;
    s32 invScale;
    struct OamAffineParams *affine;

    if (scale <= 0)
        return;
    if (scale >= 0x100)
    {
        draw_digits_mario(digits, x, y, 0);
        return;
    }

    oam = gSys.oamCur;
    slot = gWorld->affineNext--;
    invScale = DIV(0x100 * 256, scale);
    affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + slot;
    affine->pa = invScale;
    affine->pb = 0;
    affine->pc = 0;
    affine->pd = scale;

    y = OAM_Y(y - 8);
    x -= 4;

    if (centred != 0)
        x = number_right_edge(digits, x);
    do
    {
        s32 tile = (digits & 0xF) * 2 + SMALL_DIGITS;

        x = OAM_X(x - 8);
        oam[0] = y | (OAM_TALL | OAM_AFFINE_DOUBLE);
        oam[1] = x | OAM_MATRIX(slot);
        oam[2] = tile | OAM_PALETTE(PALETTE_MARIO);
        oam += 4;
        digits >>= 4;
    } while (digits != 0);

    gSys.oamCur = oam;
}

void draw_digits_luigi(u32 value, u32 x, s32 y, s32 centred)
{
    if (centred != 0)
        x = number_right_edge(value, x);

    u16 *oam;

    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + SMALL_DIGITS;

        x = OAM_X(x - 8);
        oam[0] = y | OAM_TALL;
        oam[1] = x;
        oam[2] = tile | OAM_PALETTE(PALETTE_LUIGI);
        oam += 4;
        value >>= 4;
    } while (value != 0);

    gSys.oamCur = oam;
}

/* Digits are 8x16 sprites in the colours of the bro, drawn from the right end of the number; with `centred`
 * set `x` is the middle. */
void draw_big_digits_luigi(u32 value, u32 x, s32 y, s32 centred)
{
    if (centred != 0)
        x = number_right_edge(value, x);

    u16 *oam;

    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + BIG_DIGITS;

        x = OAM_X(x - 8);
        oam[0] = y | OAM_TALL;
        oam[1] = x;
        oam[2] = tile | OAM_PALETTE(PALETTE_LUIGI);
        oam += 4;
        value >>= 4;
    } while (value != 0);

    gSys.oamCur = oam;
}

/* The right end of a number whose middle is at x: 4 pixels, half a digit, further for each of its digits. */
s32 number_right_edge(u32 value, s32 x)
{
    s32 halfWidth = 0;

    do
    {
        value >>= 4;
        halfWidth += 4;
    } while (value != 0);

    return x + halfWidth;
}

/* The hand that points at a target or a line of a list: glides to the place. Its picture is one further in
 * Luigi's turn. */
void cursor_place(s32 x, s32 y, s32 z, s32 mode, u32 picture)
{
    struct Actor *cursor;
    struct Sprite *sprite;
    s32 action;
    s32 handle;

    action = mode;
    cursor = gWorld->cursor;
    if (gWorld->active == gWorld->slots[SLOT_LUIGI])
        action += 1;

    if (cursor == NULL)
    {
        cursor = actor_spawn(NULL, picture, x, y, z, 0, 1);
        cursor->noShadow = 1;
        sprite_set_action(cursor, action, SAME_SPRITE, 0);
        cursor->drawGroup = -128;
        gWorld->cursor = cursor;
    }
    else
    {
        if (cursor->sprite->hidden)
            sprite_show(cursor->sprite);

        sprite = cursor->sprite;
        sprite->prio3 = 2;
        sprite->prio2 = 2;
        sprite->prio1 = 2;
        sprite->prio0 = 2;

        if (cursor->sprite->anim != action)
            sprite_set_action(cursor, action, SAME_SPRITE, 0);
    }

    x = x * ONE_PIXEL;
    y = y * ONE_PIXEL;
    z = z * ONE_PIXEL;
    if (cursor->targetX != x || cursor->targetY != y || cursor->targetZ != z)
    {
        cursor->targetX = x;
        cursor->targetY = y;
        cursor->targetZ = z;

        cursor->arrived = 1;
        cursor->motionSpeed = 0x1000;
        handle = cursor->motionLeft;
        start_motion(cursor);

        if (handle == 0)
            late_task_add(cursor_glide_step, cursor);
    }
}

/* CURSOR_ON_BRO points from the right side, the others from above. */
void cursor_point_at_part(struct ActorPart *part, s32 action)
{
    s32 x;
    s32 y;
    s32 z;

    if (action >= CURSOR_ON_BRO)
    {
        x = part->body.baseX / ONE_PIXEL + 32;
        y = part->body.baseY / ONE_PIXEL;
        z = 4;
    }
    else if (part->body.side == SIDE_OUT)
    {
        x = part->body.baseX / ONE_PIXEL + part->setup->ofsX;
        y = part->body.baseY / ONE_PIXEL + part->setup->ofsY;
        z = part->body.baseZ / ONE_PIXEL + 16;
    }
    else
    {
        x = part->body.baseX / ONE_PIXEL + part->setup->ofsX;
        y = part->body.baseY / ONE_PIXEL + part->setup->ofsY;
        z = part->body.baseZ / ONE_PIXEL + part_height(part);
    }

    cursor_place(x, y, z, action, SPRITE_BATTLE_ICONS);
}

/* The lists show 5 lines at once and wrap around. */
void cursor_place_in_list(s32 index, s32 list, s32 highlighted, s32 modeBase)
{
    s16 count;
    s32 top;
    s16 mode;
    s32 x;
    s16 y;
    s32 rowOffset;

    switch (list)
    {
    case LIST_SOLO:
        count = gWorld->soloCount;
        break;
    case LIST_BROS:
        count = gWorld->brosCount;
        break;
    case LIST_ITEMS:
        count = gWorld->itemCount;
        break;
    default:
        break;
    }

    if (count > 5)
    {
        top = gWorld->listRow[list];
        index = index - gWorld->listScroll[list];
        if (index < 0)
            index += count;
        if (index - 1 > top)
            index = top - 1;
        if (index < 0 || index > 4)
            index = top;
    }

    gWorld->listRow[list] = index;

    if (highlighted != 0)
        mode = modeBase + CURSOR_LIST;
    else
        mode = CURSOR_LIST_BARRED;

    x = (gListWindowX[list] << 3) + 4 + gWorld->battleMap->camera_x();
    y = gWorld->battleMap->camera_y();
    rowOffset = index * LIST_ROW_HEIGHT + (gListWindowY[list] << 3);
    cursor_place(x, 0, y - rowOffset - 24, mode, SPRITE_BATTLE_ICONS);
}

void cursor_set_position(s32 x, s32 y, s32 z)
{
    struct Actor *cursor = gWorld->cursor;

    cursor->targetX = x * ONE_PIXEL;
    cursor->posX = x * ONE_PIXEL;
    cursor->targetY = y * ONE_PIXEL;
    cursor->posY = y * ONE_PIXEL;
    cursor->targetZ = z * ONE_PIXEL;
    cursor->posZ = z * ONE_PIXEL;
}

void cursor_point_at_active(s32 frame)
{
    struct ActorPart *active = gWorld->active;

    cursor_place(active->body.baseX / ONE_PIXEL - 4, active->body.baseY / ONE_PIXEL,
                 active->homeZ / ONE_PIXEL + 24, frame, SPRITE_BATTLE_ICONS);
}

static void cursor_glide_step(struct TaskNode *task)
{
    struct Actor *cursor = task->obj;

    cursor->taskMoves = 0;
    if (cursor->motionLeft != 0 && !motion_step(cursor))
        return;
    task->fn = NULL;
}

void cursor_release(void)
{
    struct Actor *cursor = gWorld->cursor;

    if (cursor != NULL)
    {
        cursor->motionLeft = 0;
        actor_release(cursor);
        gWorld->cursor = NULL;
    }
}

/* The icon for the level of a Bros. Attack in its list has two pictures that take turns. */
void bros_level_icon_step(u16 block)
{
    u8 countdown;

    countdown = gWorld->uploadState;
    if (countdown == 0)
    {
        dma_copy_or_queue(gWorkBuf->lines.tiles.animTiles[block * 16], ANIM_TILES_VRAM, ANIM_FRAME_BYTES, 32,
                          DMA_NEXT_VBLANK);
        gWorld->uploadState = ANIM_PERIOD;
    }
    else if (countdown == ANIM_SECOND_HALF)
    {
        dma_copy_or_queue((u8 *)gWorkBuf->lines.tiles.animTiles + (((block << 4) + 8) << 5), ANIM_TILES_VRAM,
                          ANIM_FRAME_BYTES, 32, DMA_NEXT_VBLANK);
    }

    gWorld->uploadState--;
}

void bros_level_icon_load(void)
{
    queue_tile_upload(0, gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[8]],
                      gWorkBuf->lines.tiles.animTiles, -1, NULL, 0);
    gWorld->uploadState = 0;
}

/* At once, when the level changes */
void bros_level_icon_show(u16 block)
{
    u8 countdown = gWorld->uploadState;

    if (countdown > ANIM_SECOND_HALF)
    {
        dma_copy_or_queue(gWorkBuf->lines.tiles.animTiles[block * 16], ANIM_TILES_VRAM, ANIM_FRAME_BYTES, 32,
                          DMA_NEXT_VBLANK);
    }
    else if (countdown > 0 && countdown <= 18)
    {
        dma_copy_or_queue((u8 *)gWorkBuf->lines.tiles.animTiles + (((block << 4) + 8) << 5), ANIM_TILES_VRAM,
                          ANIM_FRAME_BYTES, 32, DMA_NEXT_VBLANK);
    }
}

/* If the text is wider than the window it scrolls from 90 frames on. */
static void hint_window_show_text(struct HintWindow *task)
{
    void *tiles;
    struct TextPrinter *printer;
    u8 *text;
    s16 more;

    task->scroll = 64;
    task->holdTime = 0;
    gWorld->tileWindow->slot_set(4, 0, 15, 17, 17, 2);
    gWorld->tileWindow->slot_draw_frame(5, 4, WINDOW_FRAME_PANEL);
    gWorld->tileWindow->slot_fill(4, 0x90);

    tiles = gWorld->tileWindow->slot_tiles(4);
    printer = &gWorld->hintText;
    text_printer_setup(printer, tiles, 17, 0, 0, 0, 1, 2, 1, 3);

    text = hint_text_next();
    task->fits = measure_text(3, text, 0) < 104;

    gMemFill(0, tiles, 34 * TILE_SIZE_4BPP);
    printer->text = text;
    printer->x = 0;
    printer->y = 13;
    printer->inLine = 1;

    do
    {
        if (printer->x > 127)
            break;
        more = text_print_char(printer);
    } while (more != 0);

    gWorld->textChanged = 0;
    task->fn = hint_window_step;
    task->holdTime = 90;
}

/* Each 8 pixels the text moves one tile to the left and the next letters are drawn into the free column. 10
 * columns after its end the next text starts. */
static void hint_window_scroll_text(struct RasterNode *task)
{
    struct HintWindow *window;
    struct TextPrinter *printer;
    u32 *tiles;
    s16 more;
    u16 timerNext;

    window = gWorld->hintWindow;
    timerNext = window->scroll;

    if (window->scroll >= 8 * ONE_PIXEL)
    {
        timerNext -= 8 * ONE_PIXEL;
        window->scroll = timerNext;

        /* the text moves one tile to the left, the last column is cleared */
        tiles = gWorld->tileWindow->slot_tiles(4);
        MEM_COPY(tiles + 8, tiles, 33 * TILE_SIZE_4BPP);

        tiles[16 * 8] = 0;
        tiles[16 * 8 + 1] = 0;
        tiles[16 * 8 + 2] = 0;
        tiles[16 * 8 + 3] = 0;
        tiles[16 * 8 + 4] = 0;
        tiles[16 * 8 + 5] = 0;
        tiles[16 * 8 + 6] = 0;
        tiles[16 * 8 + 7] = 0;

        tiles[33 * 8] = 0;
        tiles[33 * 8 + 1] = 0;
        tiles[33 * 8 + 2] = 0;
        tiles[33 * 8 + 3] = 0;
        tiles[33 * 8 + 4] = 0;
        tiles[33 * 8 + 5] = 0;
        tiles[33 * 8 + 6] = 0;
        tiles[33 * 8 + 7] = 0;

        printer = &gWorld->hintText;
        if (*printer->text != 0)
        {
            printer->x -= 8;

            do
            {
                if (printer->x > 127)
                    break;
                more = text_print_char(printer);
            } while (more != 0);

            task->ticks = 0;
        }
        else if (++task->ticks > 10)
        {
            printer->text = hint_text_next();
        }
    }
}

/* Draws the list again, one line after the other as time allows. */
void list_window_show(s32 kind)
{
    struct ListWindow *list;

    list = gWorld->listWindow;
    if (list != NULL)
    {
        list->fn = list_window_fill;
    }
    else
    {
        list = (struct ListWindow *)draw_task_add(list_window_fill, NULL);
        list->kind = -1;
    }

    gWorld->listWindow = list;
    list->scroll = 0;
    list->row = 0;

    if ((list->kind & 0xF) != (kind & 0xF))
    {
        switch (kind)
        {
        case LIST_SOLO:
            list->items = gWorld->soloAttacks;
            break;
        case LIST_BROS:
            list->items = gWorld->brosAttacks;
            break;
        case LIST_ITEMS:
            list->items = gWorld->items;
            break;
        }

        list->kind = kind | LIST_NEW;
    }
}

/* Scrolls BG2 to the list and shows it only inside the frame. */
void list_window_set_registers(void)
{
    struct ListWindow *list;

    u32 kind;
    s32 scrollY;

    list = gWorld->listWindow;
    kind = list->kind & 0xF;

    if (list->scroll < 64)
        scrollY = 8;
    else
        scrollY = list->scroll / 256;

    REG_BG2HOFS = 0;
    REG_BG2VOFS = scrollY - 3;
    REG_WININ = WIN_ALL_LAYERS | WIN_OTHER(WIN_ALL_LAYERS);
    REG_WINOUT = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ | WIN_EFFECTS | WIN_OTHER(WIN_ALL_LAYERS);
    REG_WIN1H = ((gListWindowX[kind] + gListWindowWidth[kind] - 1) << 3) | ((gListWindowX[kind] + 1) << 11);
    REG_WIN1V = ((gListWindowY[kind] + gListWindowHeight[kind] - 1) << 3) | ((gListWindowY[kind] + 1) << 11);
}

/* Draws the lines of the list, grey when the entry can't be used now, until the scanline is over 0x46 and
 * goes on in the next frame. */
static void list_window_fill(struct ListWindow *list)
{
    void *tiles;
    s32 count;
    u8 *items;
    s16 scroll;
    s32 kind;
    s32 row;
    s32 entry;
    s32 item;
    u32 line;

    kind = list->kind & 0xF;
    tiles = gWorld->tileBank;
    row = list->row;
    items = list->items;

    switch (kind)
    {
    case LIST_SOLO:
        count = gWorld->soloCount;
        list->count = count;
        break;

    case LIST_BROS:
        count = gWorld->brosCount;
        list->count = count;
        break;

    case LIST_ITEMS:
        count = gWorld->itemCount;
        list->count = count;
        break;
    }

    if (row == 0)
    {
        gMemFill(0, tiles, 135 * TILE_SIZE_4BPP);
    }

    scroll = gWorld->listScroll[kind];

    while (1)
    {
        entry = scroll + row;
        if (entry >= count)
            entry -= count;
        item = items[entry];

        switch (kind)
        {
        case LIST_SOLO:
        {
            struct ActorPart *active = gWorld->active;
            u32 pal;

            if ((row == 0 && (active->status & STATUS_NO_JUMP)) ||
                (row == 1 && (active->status & STATUS_NO_HAMMER)) ||
                (row == 2 && (active->status & STATUS_NO_HAND)))
            {
                pal = TEXT_GREY;
            }
            else
            {
                pal = TEXT_NORMAL;
            }

            draw_text(tiles, 9, 0, row * LIST_ROW_HEIGHT + 1, (u8 *)gTextLangTable[gSys.lang][item], pal);
            break;
        }

        case LIST_BROS:
        {
            struct ActorPart *active = gWorld->active;
            struct BrosAttack *attack = &gWorld->brosAttackRows[item];
            u32 pal;
            u32 y;
            s32 cost;

            if ((gWorld->brosLevels >> (item << 1)) & 2)
                cost = attack->cost;
            else
                cost = attack->costEarly;

            if (cost > active->bp ||
                (((active->status & STATUS_SEALED) >> STATUS_SEALED_SHIFT) &
                 (item > 2 ? (item <= 5 ? 1 << SOLO_HAMMER : 1 << SOLO_HAND) : 1 << SOLO_JUMP)))
            {
                pal = TEXT_GREY;
            }
            else
            {
                pal = TEXT_NORMAL;
            }

            y = row * LIST_ROW_HEIGHT + 1;
            draw_text(tiles, 12, 0, y, (u8 *)attack->text[gSys.lang][0], pal);
            draw_text_number(tiles, 12, 96, y, cost, pal, 1, NULL);
            break;
        }

        case LIST_ITEMS:
        {
            u32 owned;
            u32 pal;
            u32 useful;
            s32 i;
            u32 y;

            owned = gParty->items[item];
            pal = TEXT_GREY;
            if (owned != 0)
                pal = TEXT_NORMAL;

            useful = 0;
            for (i = 0; i < 2; i++)
            {
                struct ActorPart *bro = gWorld->heroes[i];

                if (bro == NULL)
                    continue;

                switch (gItemTable[item].kind)
                {
                case ITEM_KIND_HEAL_HP:
                    if (bro->body.side == SIDE_HERO && bro->hp < bro->maxHp)
                        useful = 1;
                    break;

                case ITEM_KIND_REVIVE:
                    if (bro->body.side == SIDE_OUT)
                        useful = 1;
                    break;

                case ITEM_KIND_HEAL_BP:
                    if (bro->body.side == SIDE_HERO && bro->bp < bro->maxBp)
                        useful = 1;
                    break;

                case ITEM_KIND_HEAL_HP_BP:
                    if (bro->body.side == SIDE_HERO && (bro->hp < bro->maxHp || bro->bp < bro->maxBp))
                        useful = 1;
                    break;

                case ITEM_KIND_CURE:
                    if (bro->body.side != SIDE_HERO)
                        break;

                    switch (bro->gearEffect[WORN_PANTS])
                    {
                    case GEAR_EFFECT_LIGHT:
                        if (!(bro->status & STATUS_LIGHT))
                            useful = 1;
                        break;
                    case GEAR_EFFECT_HEAVY:
                        if (!(bro->status & STATUS_HEAVY))
                            useful = 1;
                        break;
                    default:
                        if ((bro->status & STATUS_WEIGHT) && (bro->turns.weight != 0))
                            useful = 1;
                        break;
                    }

                    if (bro->status & STATUS_CURABLE)
                        useful = 1;
                    break;

                case ITEM_KIND_BATTLE_POW:
                case ITEM_KIND_BATTLE_DEF:
                    useful = 1;
                    break;
                }
            }

            if (useful == 0)
                pal = TEXT_GREY;

            y = row * LIST_ROW_HEIGHT + 1;
            draw_text(tiles, 15, 8, y, *gItemTable[item].names[gSys.lang], pal);
            draw_text_number(tiles, 15, 120, y, owned, pal, 1, NULL);
            break;
        }
        }

        row++;
        if (count <= row || row > LIST_ROWS_SHOWN - 1)
        {
            if ((s32)list->kind < 0)
            {
                u16 height;

                list->kind &= ~LIST_NEW;
                list->row = 0;

                switch (kind)
                {
                case LIST_SOLO:
                    height = (gWorld->soloCount * LIST_ROW_HEIGHT + 8) / 8;
                    break;

                case LIST_BROS:
                    height = (gWorld->brosCount * LIST_ROW_HEIGHT + 8) / 8;
                    break;

                case LIST_ITEMS:
                    height = (gWorld->itemCount * LIST_ROW_HEIGHT + 8) / 8;
                    break;
                }

                gWorld->tileWindow->slot_set(2, 0, gListWindowX[kind] + 1, gListWindowY[kind] + 1,
                                             gListWindowWidth[kind],
                                             gListWindowHeight[kind] - 2 < height ? 9 : height + 2);
                gWorld->tileWindow->slot_draw_frame(3, 2, WINDOW_FRAME_WHOLE);
                gWorld->tileWindow->slot_fill(2, 0x90);
                list->fn = list_window_upload;
            }
            else
            {
                list_window_upload(list);
            }
            break;
        }

        if (vcount_store((u8 *)&line) > 70)
        {
            list->row = row;
            break;
        }
    }

    list_window_draw_sprites(list);
}

/* The icons, the arrows for more lines, and the scroll position that keeps the cursor in sight */
static void list_window_draw_sprites(struct ListWindow *list)
{
    s32 kind = list->kind & 0xF;
    s8 *scroll = &gWorld->listScroll[kind];
    s32 sel;

    switch (kind)
    {
    case LIST_SOLO:
        sel = gWorld->soloCursor & CURSOR_ENTRY;
        break;

    case LIST_BROS:
    {
        u16 *oam;
        s32 top;

        sel = gWorld->brosCursor & CURSOR_ENTRY;
        oam = gSys.oamCur;
        top = gListWindowY[LIST_BROS] * 8;
        *oam++ = OAM_Y(gWorld->listRow[LIST_BROS] * LIST_ROW_HEIGHT + top + 6) | OAM_WIDE;
        *oam++ = OAM_X(gListWindowX[LIST_BROS] * 8 + 104) | OAM_SIZE(2);
        *oam++ = OAM_PALETTE(13) | 157;
        oam++;
        gSys.oamCur = oam;
        break;
    }

    case LIST_ITEMS:
    {
        u16 *oam;
        s32 shown;
        s32 i;

        oam = gSys.oamCur;
        shown = gWorld->itemCount;
        if (shown > LIST_ROWS_SHOWN)
            shown = LIST_ROWS_SHOWN;
        for (i = 0; i < shown; i++)
        {
            s32 y = i * LIST_ROW_HEIGHT;
            s32 entry = *scroll + i;
            u32 icon;

            if (entry >= gWorld->itemCount)
                entry -= gWorld->itemCount;
            icon = gItemTable[gWorld->items[entry]].icon;
            *oam++ = OAM_Y(y + 33);
            *oam++ = OAM_X(110);
            *oam = (icon + 168) | OAM_PALETTE((icon == 5 || icon == 7) + 11);
            oam += 2;
        }

        gSys.oamCur = oam;
        sel = gWorld->itemCursor & CURSOR_ENTRY;
        break;
    }
    }

    if (list->count > LIST_ROWS_SHOWN)
    {
        u16 *oam;
        u16 x;
        u16 y;

        oam = gSys.oamCur;
        x = (gListWindowX[kind] + (gListWindowWidth[kind] >> 1)) * 8;
        y = gListWindowY[kind] * 8;

        *oam++ = OAM_Y(y);
        *oam++ = x = OAM_X(x + 8);
        *oam++ = OAM_PALETTE(11) | 0xA7;
        oam++;
        *oam++ = OAM_Y(y + (gListWindowHeight[kind] - 1) * 8);
        *oam++ = x | OAM_VFLIP;
        *oam++ = OAM_PALETTE(11) | 0xA7;
        oam++;
        gSys.oamCur = oam;

        if (gWorld->listRow[kind] == 0)
        {
            if (*scroll == list->count - 1 && sel == 0)
                return;

            if (sel < *scroll)
            {
                *scroll = sel;
                list_window_show(list->kind);
            }
            else if (*scroll < sel - (LIST_ROWS_SHOWN - 1))
            {
                *scroll = sel;
                list_window_show(list->kind);
            }
        }
        else if (gWorld->listRow[kind] == LIST_ROWS_SHOWN - 1)
        {
            if (sel < *scroll && sel + list->count - LIST_ROWS_SHOWN == *scroll)
            {
                (*scroll)++;
                if (*scroll >= list->count)
                    *scroll = 0;
                list_window_show(list->kind);
            }
            else if (*scroll < sel - (LIST_ROWS_SHOWN - 1))
            {
                *scroll = sel - (LIST_ROWS_SHOWN - 1);
                list_window_show(list->kind);
            }
        }
    }
}

void info_line_show(const u8 *text)
{
    info_line_release();
    gWorld->tileWindow->slot_set(0, 0, 13, 0, 18, 3);
    gWorld->tileWindow->slot_draw_frame(1, 0, WINDOW_FRAME_OPEN_RIGHT);
    gWorld->tileWindow->slot_draw_text(0, 7, 6, text, 0x91);
}

void info_line_release(void)
{
    gWorld->tileWindow->slot_release(0);
    gWorld->tileWindow->slot_release(1);
}

void info_line_show_centered(const u8 *text)
{
    s32 width;

    info_line_release();
    gWorld->tileWindow->slot_set(0, 0, 0, 0, 14, 3);
    gWorld->tileWindow->slot_draw_frame(1, 0, WINDOW_FRAME_OPEN_LEFT);
    width = measure_text(3, text, 0);
    gWorld->tileWindow->slot_draw_text(0, 96 - width, 6, text, 0x91);
}

void hint_window_open(void)
{
    struct RasterNode *windowLine;

    if (gWorld->hintWindow == NULL)
    {
        gWorld->hintWindow = (struct HintWindow *)late_task_add(hint_window_step, NULL);
        gWorld->textChanged = 1;
        windowLine = raster_line_add(hint_window_set_registers, 134, hint_window_scroll_text);
        gWorld->hintWindow->windowLine = windowLine;
        windowLine->scroll = REG_BUF_BG2VOFS;
        REG_BUF_WININ = WIN_ALL_LAYERS | WIN_OTHER(WIN_ALL_LAYERS);
        REG_BUF_WINOUT = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ | WIN_EFFECTS | WIN_OTHER(WIN_ALL_LAYERS);
    }
}

static void hint_window_step(struct HintWindow *window)
{
    if (gWorld->textChanged)
        hint_window_change_text(window);
    else if (window->holdTime > 0)
        window->holdTime--;
    else if (window->fits == 0)
        window->scroll += 64;
}

/* The window slides out, gets the new text and slides in again. */
void hint_window_change_text(struct HintWindow *window)
{
    struct RasterNode *windowLine = window->windowLine;

    windowLine->scroll -= 3;
    if (REG_BUF_BG2VOFS - 15 > windowLine->scroll)
    {
        windowLine->scroll = REG_BUF_BG2VOFS - 15;
        hint_window_show_text(window);
        window->fn = hint_window_slide_back;
    }
}

static void hint_window_slide_back(struct HintWindow *line)
{
    struct RasterNode *windowLine = line->windowLine;

    windowLine->scroll += 3;
    if (windowLine->scroll > REG_BUF_BG2VOFS)
    {
        windowLine->scroll = REG_BUF_BG2VOFS;
        line->fn = hint_window_step;
    }
}

/* At the line where the window starts: it is a part of BG2, moved there and cut out with window 0 and 1. */
static void hint_window_set_registers(struct RasterNode *line)
{
    struct HintWindow *window = gWorld->hintWindow;
    s32 scroll;

    if (window->scroll < 64)
        scroll = 8;
    else
        scroll = window->scroll / 256;

    REG_BG2OFS = (u16)(scroll - 7) | ((line->scroll - 6) * 0x10000);
    REG_WININOUT = (WIN_ALL_LAYERS | WIN_OTHER(WIN_ALL_LAYERS)) |
                   (((WIN_ALL_LAYERS & ~WIN_BG2) | WIN_OTHER(WIN_ALL_LAYERS)) << 16);
    REG_WINH = WIN_BOTH(WIN_RANGE(127, SCREEN_WIDTH));
    REG_WINV = WIN_BOTH((REG_BUF_BG2VOFS + 153) | ((REG_BUF_BG2VOFS + 142) << 8));
}

void hint_window_close(void)
{
    if (gWorld->hintWindow != NULL)
    {
        gWorld->tileWindow->slot_release(4);
        gWorld->tileWindow->slot_release(5);
        gWorld->hintWindow->fn = hint_window_end;
    }
}

/* A line of the sliding hint window on the screen. */
static s32 hint_window_line(struct RasterNode *line, s32 y)
{
    return REG_BUF_BG2VOFS - (line->slide - y);
}

/* The bottom edge in the low byte, the top edge in the high byte. */
static u32 hint_window_edges(struct RasterNode *line)
{
    return hint_window_line(line, 153) | hint_window_line(line, 142) << 8;
}

/* At the end it closes the window. */
static void hint_window_slide_out(struct RasterNode *line)
{
    line->slide += 3;

    if (line->slide > 32)
    {
        line->slide = 24;
    }
    else if (line->slide > 24)
    {
        line->slide = 32;

        hint_window_close();

        line->handler = hint_window_slid_out;
    }

    s32 y = gWorld->hintWindow->windowLine->scroll;
    REG_BG2VOFS = y - (line->slide + 6);
    REG_BG3VOFS = REG_BUF_BG3VOFS - line->slide;

    vu32 *winV = (vu32 *)REG_ADDR_WIN0V; /* window 0 for the text and window 1 for its frame */
    *winV = hint_window_edges(line) | hint_window_edges(line) << 16;
}

void info_line_open(void)
{
    struct RasterNode *slideOut;

    info_line_show(NULL);
    slideOut = raster_line_add(info_line_slide_in, 0, NULL);
    slideOut->slide = 24;
    raster_line_add(info_line_slide_in_gap, 2, NULL)->link = slideOut;
    raster_line_add(info_line_slide_in_end, 24, NULL)->link = slideOut;
}

void hint_window_open_sliding(void)
{
    if (gWorld->hintWindow == NULL)
    {
        hint_window_open();

        raster_line_add(hint_window_slide_in, 136, NULL)->slide = 24;
    }
}

static void hint_window_slide_in(struct RasterNode *line)
{
    line->slide -= 3;

    if (line->slide <= 0)
    {
        line->fn = NULL;
    }
    else
    {
        s32 y = gWorld->hintWindow->windowLine->scroll;
        REG_BG2VOFS = y - (line->slide + 6);
        REG_BG3VOFS = REG_BUF_BG3VOFS - line->slide;

        vu32 *winV = (vu32 *)REG_ADDR_WIN0V;
        *winV = hint_window_edges(line) | hint_window_edges(line) << 16;
    }
}

static void hint_window_end(struct HintWindow *window)
{
    window->windowLine->fn = NULL;
    window->fn = NULL;
    gWorld->hintWindow = NULL;
}

static void list_window_upload(struct ListWindow *list)
{
    u8 *bank = gWorld->tileBank;
    s32 rows = list->count;
    s32 height;
    struct TileWindow *window;

    if (rows > LIST_ROWS_SHOWN)
        rows = LIST_ROWS_SHOWN;

    window = gWorld->tileWindow;
    height = (rows * LIST_ROW_HEIGHT + 8) / 8;
    window->slot_queue_tiles(2, bank, 0, gListWindowWidth[list->kind & 0xF] * height);
    list->fn = list_window_draw_sprites;
}

void list_window_close(void)
{
    struct ListWindow *list = gWorld->listWindow;

    if (list != NULL)
    {
        gWorld->listWindow = NULL;
        list->fn = NULL;
        gWorld->tileWindow->slot_release(2);
        gWorld->tileWindow->slot_release(3);
    }
}

/* The panel with HP and BP of one bro, or NULL without it. It starts below the screen. */
static struct TaskNode *hp_panel_create(u32 index)
{
    struct ActorPart *bro;
    struct TaskNode *panel;

    bro = gWorld->heroes[index];
    if (bro == NULL)
        return NULL;
    if (gWorld->hpPanels[index] != NULL)
        return gWorld->hpPanels[index];

    panel = task_list_add(&gWorld->drawTasks, hp_panel_slide_in);
    panel->obj = bro;

    if (gWorld->heroes[1] == NULL)
        panel->x = 32;
    else if (bro->id == PART_ID_MARIO)
        panel->x = 60;
    else
        panel->x = 4;

    panel->y = 160;
    panel->index = 0;
    panel->step = -1;
    gWorld->hpPanels[index] = panel;

    return panel;
}

/* HP over BP; a value that changed rolls to the new one. The raised and lowered stats show in turn beside
 * it. */
static void hp_panel_draw(struct TaskNode *panel)
{
    struct ActorPart *bro = panel->obj;
    s32 pal;
    s32 x;
    s32 y;
    u16 *oam;
    u16 bits;

    if (bro->id == PART_ID_MARIO)
        pal = PALETTE_MARIO;
    else
        pal = PALETTE_LUIGI;

    x = panel->x;
    y = panel->y;
    if (bro->body.side != SIDE_HERO && gWorld->hidePanels)
        return;

    if (bro->shownHp != bro->hp)
        draw_number_rolling(to_bcd(bro->shownHp), to_bcd(bro->hp), x + 20, y - 6, panel->timer);
    else
        draw_digits_mario(to_bcd(bro->hp), x + 20, y - 6, 0);

    if (bro->shownBp != bro->bp)
    {
        u32 oldBp;
        u32 newBp;

        oldBp = to_bcd(bro->shownBp);
        newBp = to_bcd(bro->bp);
        /* Where the last digit of the BP goes: the number is centred, so with every digit it moves 8 to the right. */
        s32 rightOfTwo = x + 40;
        s32 right;
        if (bro->bp < 100)
        {
            right = rightOfTwo;
            if (bro->bp < 10)
                right = x + 32;
        }
        else
            right = x + 48;
        draw_number_rolling(oldBp, newBp, right, y + 6, panel->timer);
    }
    else
    {
        u32 bcd;

        bcd = to_bcd(bro->bp);
        /* Where the last digit of the BP goes: the number is centred, so with every digit it moves 8 to the right. */
        s32 rightOfTwo = x + 40;
        s32 right;
        if (bro->bp < 100)
        {
            right = rightOfTwo;
            if (bro->bp < 10)
                right = x + 32;
        }
        else
            right = x + 48;
        draw_digits_mario(bcd, right, y + 6, 0);
    }

    if (panel->timer > 0)
    {
        panel->timer -= 6;
        if (panel->timer <= 0)

        {
            bro->shownHp = bro->hp;
            bro->shownBp = bro->bp;
            panel->timer = 0;
        }
    }
    else if (bro->shownHp != bro->hp || bro->shownBp != bro->bp)
    {
        panel->timer = 58;
    }

    if (gWorld->hidePanels)
        return;

    oam = gSys.oamCur;
    bits = bro->status & STATUS_STATS;
    if (bits != 0)
    {
        s16 idx;
        s32 sel;

        if (gWorld->frameCount % 64 == 32)
        {
            do
            {
                panel->step++;
                if (panel->step > 5)
                    panel->step = 0;
            } while (!((bits >> 2) >> panel->step & 1));
        }

        idx = panel->step;
        sel = panel->step;
        if (sel >= 0)
        {
            u16 *p = oam;
            s32 bob = 0;
            u32 bobAttr;
            u32 tileAttr;

            oam++;
            if (gWorld->frameCount % 64 < 32)
                bob = 1;
            bobAttr = OAM_Y(y - 8 + (s8)((sel & 1) ? bob << 1 : -(bob << 1))) | OAM_TALL;

            *p = bobAttr;
            *oam++ = OAM_X(x + 39);
            *oam = ((idx & 1) * 2 + 149) | OAM_PALETTE(12);
            oam += 2;

            *oam++ = OAM_Y(y - 8);
            *oam++ = OAM_X(x + 25) | OAM_SIZE(1);
            tileAttr = ((idx / 2) * 4 + 137) | (idx <= 3 ? OAM_PALETTE(11) : OAM_PALETTE(12));
            *oam = tileAttr;
            oam += 2;
        }
    }
    else
    {
        panel->step = -1;
    }

    *oam++ = OAM_Y(y) | OAM_WIDE;
    *oam++ = OAM_X(x) | OAM_SIZE(3);
    *oam = OAM_PALETTE(pal) | 111;
    gSys.oamCur = oam + 2;
}

/* Only BP or HP, with the maximum below */
static void hp_panel_draw_with_max(struct TaskNode *panel)
{
    struct ActorPart *bro = panel->obj;
    s32 pal;
    s32 x;
    s32 y;
    s32 now;
    s32 max;
    s32 shown;
    s32 right;
    s32 rightOfTwo;
    u32 bcd;
    u16 *oam;

    if (bro->id == PART_ID_MARIO)
        pal = PALETTE_MARIO;
    else
        pal = PALETTE_LUIGI;

    x = panel->x;
    y = panel->y;
    if (bro->body.side != SIDE_HERO && gWorld->hidePanels)
        return;

    if (panel->index == HP_PANEL_BP)
    {
        now = bro->bp;
        max = bro->maxBp;
        shown = bro->shownBp;
    }
    else if (panel->index == HP_PANEL_HP)
    {
        now = bro->hp;
        max = bro->maxHp;
        shown = bro->shownHp;
    }

    if (shown != now)
        draw_number_rolling(to_bcd(shown), to_bcd(now), x + 21, y + 4, panel->timer);
    else
        draw_digits_mario(to_bcd(now), x + 21, y + 4, 0);

    if (panel->timer > 0)
    {
        panel->timer -= 6;
        if (panel->timer <= 0)
        {
            bro->shownHp = bro->hp;
            bro->shownBp = bro->bp;
            panel->timer = 0;
        }
    }
    else if (bro->shownHp != bro->hp || bro->shownBp != bro->bp)
    {
        panel->timer = 58;
    }

    bcd = to_bcd(max);
    rightOfTwo = x + 41;

    if (max < 100)
    {
        right = rightOfTwo;
        if (max < 10)
            right = x + 33;
    }
    else
    {
        right = x + 49;
    }

    draw_digits_mario(bcd, right, y + 4, 0);

    if (!gWorld->hidePanels)
    {
        oam = gSys.oamCur;
        *oam++ = OAM_Y(y) | OAM_WIDE;
        *oam++ = OAM_X(x) | OAM_SIZE(3);
        *oam++ = OAM_PALETTE(pal) | 111;
        oam++;
        gSys.oamCur = oam;
    }
}

static void hp_panel_slide_in(struct TaskNode *panel)
{
    struct ActorPart *bro;
    u16 y0;

    if (gWorld->phase <= BATTLE_PHASE_OPENING)
        return;

    hp_panel_draw(panel);
    y0 = panel->y;

    if (panel->y > 136)
    {
        panel->y = y0 - 4;
        bro = panel->obj;
        if (bro != NULL && bro->body.side != SIDE_HERO)
            bro->body.sprite->y = y0 + 20;
        if (panel->y > 136)
            return;
    }

    panel->y = 136;
    panel->fn = hp_panel_draw;
}

static void hp_panel_slide_out(struct TaskNode *panel)
{
    struct ActorPart *bro;
    u16 y0;

    hp_panel_draw(panel);
    y0 = panel->y;

    if (panel->y < SCREEN_HEIGHT)
    {
        panel->y = y0 + 4;
        bro = panel->obj;
        if (bro != NULL && bro->body.side != SIDE_HERO)
            bro->body.sprite->y = y0 + 28;
        if (panel->y < SCREEN_HEIGHT)
            return;
    }

    if (panel->obj == gWorld->hpPanels[0]->obj)
        gWorld->hpPanels[0] = NULL;
    else
        gWorld->hpPanels[1] = NULL;

    panel->fn = NULL;
}

void info_line_start_slide_out(void)
{
    struct RasterNode *line = raster_line_add(info_line_slide_out, 0, NULL);

    line->slide = 0;
    raster_line_add(info_line_slide_out_end, 24, NULL)->link = line;
}

static void info_line_slide_out(struct RasterNode *line)
{
    line->slide += 3;

    if (line->slide > 24)
    {
        line->slide = 24;
        info_line_release();
        line->handler = info_line_slid_out;
    }

    REG_BG2VOFS = REG_BUF_BG2VOFS + line->slide;
    REG_BG3VOFS = REG_BUF_BG3VOFS + line->slide;
}

static void info_line_slid_out(struct RasterNode *line)
{
    REG_BG2VOFS = REG_BUF_BG2VOFS + line->slide;
    REG_BG3VOFS = REG_BUF_BG3VOFS + line->slide;
    line->fn = NULL;
}

static void info_line_slide_out_end(struct RasterNode *line)
{
    if (line->link->fn == NULL)
        line->fn = NULL;
    REG_BG2VOFS = REG_BUF_BG2VOFS;
    REG_BG3VOFS = REG_BUF_BG3VOFS;
}

void hint_window_start_slide_out(void)
{
    struct RasterNode *line = raster_line_add(hint_window_slide_out, 134, NULL);

    line->slide = 0;
}

static void hint_window_slid_out(struct RasterNode *line)
{
    *(vs16 *)REG_ADDR_BG2VOFS = -26;
    REG_BG3VOFS = REG_BUF_BG3VOFS - 32;
    line->fn = NULL;
}

static void info_line_slide_in(struct RasterNode *line)
{
    line->slide -= 3;

    if (line->slide <= 0)
    {
        line->fn = NULL;
    }
    else
    {
        REG_BG2VOFS = REG_BUF_BG2VOFS + line->slide;
        REG_BG3VOFS = REG_BUF_BG3VOFS + line->slide;
    }
}

static void info_line_slide_in_gap(struct RasterNode *line)
{
    line->line = 25 - line->link->slide;

    if (line->line >= 24)
    {
        line->fn = NULL;
    }
    else
    {
        REG_BG2VOFS = REG_BUF_BG2VOFS - 24;
        REG_BG3VOFS = REG_BUF_BG3VOFS - 24;
    }
}

static void info_line_slide_in_end(struct RasterNode *line)
{
    if (line->link->fn == NULL)
    {
        line->fn = NULL;
    }
    else
    {
        REG_BG2VOFS = REG_BUF_BG2VOFS;
        REG_BG3VOFS = REG_BUF_BG3VOFS;
    }
}

void hp_panels_create(void)
{
    s32 i;

    for (i = 0; i < 2; i++)
        hp_panel_create(i);
}

void hp_panel_load_tiles(void)
{
    queue_tile_upload(0, gBattlePictures + ((u32 *)gBattlePictures)[gBattlePictureIds[7]],
                      gWorld->tileBank + 196 * TILE_SIZE_4BPP, 72 * TILE_SIZE_4BPP, NULL, 0);
}

void hp_panel_set_mode(u32 index, u32 mode)
{
    struct TaskNode *panel = gWorld->hpPanels[index];
    void *callback;

    if (panel != NULL && panel->index != mode)
    {
        panel->index = mode;

        dma_copy_or_queue(gWorld->tileBank + (((mode * 3) << 8) + 196 * TILE_SIZE_4BPP), OBJ_TILES(111),
                          24 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
        switch ((s32)mode)
        {
        case HP_PANEL_HP_AND_BP:
            callback = hp_panel_draw;
            break;
        case HP_PANEL_BP:
            callback = hp_panel_draw_with_max;
            break;
        case HP_PANEL_HP:
            callback = hp_panel_draw_with_max;
            break;
        default:
            return;
        }

        panel->fn = callback;
    }
}

void hp_panels_close(void)
{
    if (gWorld->hpPanels[0] != NULL)
        gWorld->hpPanels[0]->fn = hp_panel_slide_out;
    if (gWorld->hpPanels[1] != NULL)
        gWorld->hpPanels[1]->fn = hp_panel_slide_out;
}

void hp_panel_close(u32 index)
{
    struct TaskNode *panel = gWorld->hpPanels[index];

    if (panel != NULL)
        panel->fn = hp_panel_slide_out;
}

/* Sets how the attack can be dodged (enum DodgeKind) and shows it. */
void dodge_signs_show(u32 kind)
{
    gWorld->dodge = kind;
    dodge_signs_update();
}

void dodge_signs_update(void)
{
    if (gWorld->heroes[0]->body.side == SIDE_HERO)
        dodge_sign_update(0);
    else
        dodge_sign_release(0);

    if (gWorld->heroes[1] != NULL)
    {
        if (gWorld->heroes[1]->body.side == SIDE_HERO)
            dodge_sign_update(1);
        else
            dodge_sign_release(1);
    }
}

/* The same as a function; nothing calls it. */
struct TaskNode *dodge_sign_get(u32 index)
{
    struct TaskNode *sign;

    if (gWorld->hideSigns)
        return NULL;
    if (gWorld->dodgeSigns[index] != NULL)
        return gWorld->dodgeSigns[index];

    sign = task_list_add(&gWorld->drawTasks, dodge_sign_shrink);
    sign->obj = NULL;
    sign->index = 0;
    gWorld->dodgeSigns[index] = sign;

    return sign;
}

/* The sign over a bro in the enemies' turn shows the button and whether it will jump or use the hammer. A new
 * sign shrinks into place. */
static void dodge_sign_update(u32 index)
{
    struct TaskNode *sign;
    struct ActorPart *bro = gWorld->heroes[index];
    struct Sprite *sprite;
    s32 frame;
    u8 state;

    sign = dodge_sign_get(index);
    if (sign == NULL)
        return;

    if (gWorld->dodge == 0)
    {
        dodge_sign_release(index);
        return;
    }

    bro = gWorld->heroes[index];
    state = gWorld->dodge;
    if (state == DODGE_HAMMER)
        frame = (bro->status & STATUS_NO_HAMMER) ? ICON_DODGE_NO_HAMMER : ICON_DODGE_HAMMER;
    else
        frame = (bro->status & STATUS_NO_JUMP) ? ICON_DODGE_NO_JUMP : ICON_DODGE_JUMP;

    if (frame > 3)
        state |= 0x20;

    frame -= bro->id + 1;
    if (((sign->index >> 1) & 0x1F) == state)
        return;

    if (sign->obj != NULL)
    {
        sprite = sign->obj;
    }
    else
    {
        sprite = sprite_create(SPRITE_BATTLE_ICONS, 0, 2, 1);
        sign->obj = sprite;
    }

    sprite_set_anim(sprite, frame, -1, NULL, 0);
    sprite->x = bro->homeX / ONE_PIXEL - 14;
    sprite->y = (bro->homeY - bro->homeZ) / ONE_PIXEL - 52;
    sprite->prio3 = 1;
    sprite->prio2 = 1;
    sprite->prio1 = 1;
    sprite->prio0 = 1;

    if ((bro->status & STATUS_NO_TURN) != 0)
        sprite->objMode = OBJ_MODE_BLEND;

    if (((sign->index >> 1) & 0xF) == gWorld->dodge)
    {
        if (sprite->scaleX == 0x100)
        {
            sprite_show(sprite);
            sign->fn = dodge_sign_idle;
        }
        else
        {
            sprite->hold = 1;
            sign->fn = dodge_sign_shrink;
        }
    }
    else
    {
        sprite->scaleY = 0x400;
        sprite->scaleX = 0x400;
        sprite->hold = 1;
        sign->fn = dodge_sign_shrink;
    }

    sign->index = (state << 1) | index;
}

static void dodge_sign_release(s32 index)
{
    struct TaskNode *sign = gWorld->dodgeSigns[index];

    if (sign != NULL)
    {
        hidden_sprite_release(sign->obj);
        gWorld->dodgeSigns[index] = NULL;
        sign->fn = NULL;
    }
}

/* Half transparent while the bro can't dodge */
static void dodge_sign_idle(struct TaskNode *sign)
{
    struct Sprite *sprite;
    struct ActorPart *bro;
    s16 index;
    s32 translucent;

    index = sign->index & 1;

    if (gWorld->hidePanels)
    {
        dodge_sign_release(index);
    }
    else
    {
        if (gWorld->dodgeSigns[index] == NULL)
            return;

        bro = gWorld->heroes[index];
        sprite = sign->obj;

        if (!gWorld->canDodge || (bro->status & STATUS_NO_TURN) != 0)
            translucent = 1;
        else
            translucent = 0;

        sprite->objMode = translucent;
        if (bro->body.side != SIDE_HERO)
            dodge_sign_release(index);
    }
}

static void dodge_sign_shrink(struct TaskNode *sign)
{
    struct Sprite *sprite;

    if (gWorld->hidePanels)
    {
        dodge_sign_release(sign->index & 1);
    }
    else
    {
        sprite = sign->obj;
        sprite->scaleY -= 0x40;
        sprite->scaleX = sprite->scaleY;

        if (sprite->scaleY <= 0x100)
        {
            sprite->scaleY = 0x100;
            sprite->scaleX = 0x100;
            sprite->hold = 0;
            sign->fn = dodge_sign_idle;
        }

        sprite_show(sprite);
    }
}

void dodge_signs_release(void)
{
    dodge_sign_release(0);
    dodge_sign_release(1);
}

/* Moves the target to the nearest one in the direction pressed, or the farthest one the other way when there
 * is none. `mode` (World.targetMode): SIDE_HERO one of the bros or going back (NULL), SIDE_OUT the other bro,
 * with TARGET_BOTH the bro itself, else the enemies. Returns 1. */
bool target_pick_by_dpad(struct ActorPart *actor, s32 mode)
{
    struct Actor *target;
    struct Actor *self;
    struct ActorPart *cand;
    s32 targetX;
    s32 targetY;
    struct ActorPart *bestAhead;
    struct ActorPart *bestBehind;
    s32 bestBehindScore;
    s32 bestScore;
    s32 i;
    s32 k;
    s32 along;
    s32 across;
    s32 distSq;
    s32 score;

    target = actor->body.target;

    for (i = 0; i < 8; i++)
    {
        cand = gWorld->slots[i];
        if (cand->body.side == SIDE_ENEMY)
            bestAhead = cand;
    }

    if (mode == SIDE_OUT)
    {
        if (target == NULL)
        {
            if (gSys.keys[1].fired & DPAD_DOWN)
            {
                struct ActorPart *part = other_hero(actor);
                target = &part->body;
            }
        }
        else if (gSys.keys[1].fired & DPAD_UP)
        {
            target = NULL;
        }
    }
    else if (mode == SIDE_HERO)
    {
        struct ActorPart *part = actor;
        self = &part->body;

        if (target == self && (gSys.keys[1].fired & DPAD_UP))
        {
            target = NULL;
        }
        else if (target == NULL)
        {
            if (gSys.keys[1].fired & DPAD_DOWN)
                target = self;
        }
        else if (gSys.keys[1].fired & DPAD_ANY)
        {
            if (gWorld->heroes[1] != NULL && target == &gWorld->heroes[0]->body)
            {
                if (gWorld->heroes[1]->body.side == SIDE_HERO)
                {
                    part = gWorld->heroes[1];
                    target = &part->body;
                }
            }
            else if (gWorld->heroes[0]->body.side == SIDE_HERO)
            {
                part = gWorld->heroes[0];
                target = &part->body;
            }
        }
    }
    else if (mode == (SIDE_HERO | TARGET_BOTH))
    {
        if (gSys.keys[1].fired & DPAD_UP)
            target = NULL;
        else if (gSys.keys[1].fired & DPAD_DOWN)
        {
            struct ActorPart *part = actor;
            target = &part->body;
        }
    }
    else if (target == NULL)
    {
        if (gSys.keys[1].fired & DPAD_RIGHT)
            target = gWorld->target;
    }
    else
    {
        targetX = target->baseX / ONE_PIXEL + target->part->setup->ofsX;
        targetY = target->baseY / ONE_PIXEL + target->part->setup->ofsY;

        bestBehindScore = 0;
        bestScore = S32_MAX;
        bestBehind = NULL;
        bestAhead = NULL;

        if (gSys.keys[1].fired & DPAD_UP)
        {
            for (k = 0; k < 8; k++)
            {
                cand = gWorld->slots[k];
                if (cand->body.side == SIDE_OUT)
                    continue;

                along = targetY - cand->body.baseY / ONE_PIXEL - cand->setup->ofsY;
                across = cand->body.baseX / ONE_PIXEL + cand->setup->ofsX - targetX;

                if (!cand->untargetable && cand->body.side == SIDE_ENEMY)
                {
                    distSq = along * along + across * across;

                    if (along > 0)
                    {
                        score = DIV(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = DIV(along * along, gSqrt(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }
        else if (gSys.keys[1].fired & DPAD_DOWN)
        {
            for (k = 0; k < 8; k++)
            {
                cand = gWorld->slots[k];
                if (cand->body.side == SIDE_OUT)
                    continue;

                along = cand->body.baseY / ONE_PIXEL + cand->setup->ofsY - targetY;
                across = cand->body.baseX / ONE_PIXEL + cand->setup->ofsX - targetX;

                if (!cand->untargetable && cand->body.side == SIDE_ENEMY)
                {
                    distSq = along * along + across * across;

                    if (along > 0)
                    {
                        score = DIV(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = DIV(along * along, gSqrt(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }
        else if (gSys.keys[1].fired & DPAD_LEFT)
        {
            if (target == gWorld->target)
            {
                target = NULL;
            }
            else
            {
                for (k = 0; k < 8; k++)
                {
                    cand = gWorld->slots[k];
                    if (cand->body.side == SIDE_OUT)
                        continue;

                    along = targetX - cand->body.baseX / ONE_PIXEL - cand->setup->ofsX;
                    across = cand->body.baseY / ONE_PIXEL + cand->setup->ofsY - targetY;

                    if (!cand->untargetable && cand->body.side == SIDE_ENEMY)
                    {
                        distSq = along * along + across * across;

                        if (along > 0)
                        {
                            score = DIV(distSq, along);
                            if (bestScore > score)
                            {
                                bestScore = score;
                                bestAhead = cand;
                            }
                        }
                        else
                        {
                            score = DIV(along * along, gSqrt(distSq));
                            if (score > bestBehindScore)
                            {
                                bestBehindScore = score;
                                bestBehind = cand;
                            }
                        }
                    }
                }
            }
        }
        else if (gSys.keys[1].fired & DPAD_RIGHT)
        {
            for (k = 0; k < 8; k++)
            {
                cand = gWorld->slots[k];
                if (cand->body.side == SIDE_OUT)
                    continue;

                along = cand->body.baseX / ONE_PIXEL + cand->setup->ofsX - targetX;
                across = cand->body.baseY / ONE_PIXEL + cand->setup->ofsY - targetY;

                if (!cand->untargetable && cand->body.side == SIDE_ENEMY)
                {
                    distSq = along * along + across * across;

                    if (along > 0)
                    {
                        score = DIV(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = DIV(along * along, gSqrt(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }

        if (bestAhead != NULL)
        {
            struct ActorPart *part = bestAhead;
            target = &part->body;
        }

        else if (bestBehind != NULL)
        {
            struct ActorPart *part = bestBehind;
            target = &part->body;
        }
    }

    actor->body.target = target;
    return true;
}
