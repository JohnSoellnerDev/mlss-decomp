/* The blocks the bros hit from below: what they give, their look once they are used up, and the bump. */

#include "global.h"
#include "field/hit_block.h"
#include "field/obj_defs.h"
#include "field/obj.h"
#include "field/obj_state.h"
#include "field/room_build.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "menu/items.h"
#include "script/script_vars.h"
#include "struct/field_obj.h"
#include "struct/field_obj_class.h"
#include "struct/game_vars.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/unpack.h"

/* the game's flags (test_flag, set_flag) */

/* pairs of sprite and animation, by FieldObjBlock.look */
extern const u16 gSpriteSelectAnimTable[];

#define LOOK_SPRITE(look) gSpriteSelectAnimTable[(look) * 2]
#define LOOK_ANIM(look) gSpriteSelectAnimTable[(look) * 2 + 1]

/* The sprite all blocks share, and its animation of a used up block */
#define SPRITE_BLOCKS 0x8000
#define ANIM_USED_UP 3

/* How long there is for each of the hits a block takes, in frames */
#define FRAMES_PER_HIT 17

/* A sprite takes the place of another one in the drawing order. */
#define COPY_SPRITE_ORDER(to, from)                \
    (to)->depth = (from)->depth;                   \
    (to)->priority.prio0 = (from)->priority.prio0; \
    (to)->priority.prio1 = (from)->priority.prio1; \
    (to)->priority.prio2 = (from)->priority.prio2; \
    (to)->priority.prio3 = (from)->priority.prio3;

/* Puts a block back to its state before the first hit. */
static inline void block_reset_hits(struct FieldObj *block)
{
    block->spriteOfsY = 0;
    block->u.block.bumpStep = -1;
    block->u.block.hitsLeft = 1;
    block->u.block.hitTimer = -1;
}

/* Constructor of a block that a script puts into the room. */
struct FieldObj *block_init(struct FieldObj *block, u32 def, u32 index)
{
    obj_init(block, def, index);
    block->klass = &gBlockClass;
    block->u.block.hittable = 1;
    block->u.block.look = 0;
    block->u.block.unusedFlag = 0;
    block->u.block.fromMap = 0;
    block->u.block.drop = DROP_NOTHING;
    block_reset_hits(block);
    block->u.block.blockId = -1;
    block->u.block.mapDef = NULL;
    block->u.block.pendingSprite = NULL;
    return block;
}

/* Constructor of block blockId of the map, from its 8-byte entry. It is empty if it has been hit before. */
struct FieldObj *block_init_from_map(struct FieldObj *block, struct BlockDef *def, u16 blockId, u32 unused,
                                     u32 index)
{
    s32 x;
    s32 y;
    s32 offset;
    u32 look;

    obj_init(block, unused, index);
    block->klass = &gBlockClass;

    /* the cell (its height in 8 pixels) and an offset in pixels from it: 5 bits with a sign for each
     * axis, one after the other from the highest bit of cellZ on */
    offset = (def->cellZ >> 7) | ((def->offsets[0] << 1) & 0x1E);
    x = PIXELS(CELL_PIXELS(def->cellX) + ((def->offsets[0] & 8) ? NEGATIVE_OFFSET(offset) : offset));
    offset = (def->offsets[0] >> 4) | ((def->offsets[1] << 4) & 0x10);
    y = PIXELS(CELL_PIXELS(def->cellY) + ((def->offsets[1] & 1) ? NEGATIVE_OFFSET(offset) : offset));
    offset = def->offsets[1] >> 1;
    obj_place(block, x, y,
              PIXELS((def->cellZ & 0x7F) * 8 + ((def->offsets[1] & 0x20) ? NEGATIVE_OFFSET(offset) : offset)),
              0, 0);

    block->visible = 1;
    block->hasShadow = 1;
    block->trigger = TRIGGER_TOUCH;
    block->turnsToBro = 0;
    block->solidToBros = 1;
    block->stoppedByBros = 1;
    block->touchable = 1;
    block->stoppedByObjs = 0;
    block->solidToObjs = 0;
    block->stoppedByTiles = 0;
    block->autoPriority = 1;
    block->airborne = 0;
    block->followsFloor = 0;
    block->shadowKind = SHADOW_SMALL_FIXED;
    block->activeOffscreen = 1;
    block->type = FIELD_OBJ_BLOCK;
    block->standable = 0;
    block->spriteKindIndex = 0;
    block->spriteExtraIndex = 0;
    block->hasTileMap = 0;
    block->defaultRecord = 0;
    block->defWord0 = 0;
    block->defWord1.word = 0;
    block->active = 1;
    block->interacts = 0;
    block->state = OBJ_STATE_PLAY;

    if (!GAME_FLAG(FLAG_BLOCK_HIT(blockId)))
    {
        /* not hit yet */
        look = def->kind == BLOCK_PER_BRO ? 2 : def->kind == BLOCK_SECOND_LOOK;
        block->u.block.look = look;
        block->u.block.hittable = 1;
    }
    else
    {
        block->u.block.hittable = 0;
    }
    block->u.block.unusedFlag = 0;
    block->u.block.fromMap = 1;
    block->u.block.drop = DROP_NOTHING;
    block_reset_hits(block);
    block->u.block.blockId = blockId;
    block->u.block.mapDef = def;
    block->u.block.pendingSprite = NULL;
    return block;
}

/* A script's block has two sprites, for before and after it is used up; the one not shown waits in
 * pendingSprite. The others show an animation of the common block sprite. */
void block_create_sprites(struct FieldObj *block, const u16 *spriteIds, const u16 *animIds, void *codes)
{
    struct Sprite *usedUp;
    struct Sprite *sprite;
    u32 spriteId;
    u32 anim;

    if (!block->u.block.fromMap)
    {
        obj_build_sprite(block, spriteIds, animIds, codes);
        if (block->spriteKind == SPRITE_BLOCKS)
            return;
        block->u.block.pendingSprite = sprite_new(0, SPRITE_BLOCKS, 0, -1, -1, -1, -1);
        sprite_set_anim(block->u.block.pendingSprite, ANIM_USED_UP, -1, NULL, 0);
        if (block->u.block.hittable)
            return;
        COPY_SPRITE_ORDER(block->u.block.pendingSprite, block->sprite);
        usedUp = block->u.block.pendingSprite;
        block->u.block.pendingSprite = block->sprite;
        block->sprite = usedUp;
        return;
    }
    if (block->u.block.hittable)
    {
        spriteId = LOOK_SPRITE(block->u.block.look);
        anim = LOOK_ANIM(block->u.block.look);
    }
    else
    {
        spriteId = SPRITE_BLOCKS;
        anim = ANIM_USED_UP;
    }
    sprite = sprite_new(2, spriteId, 0, -1, -1, -1, -1);
    block->dirMode = 0;
    block->allDirsDrawn = 0;
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    /* as many tiles as its largest picture has */
    if (sprite->tileJob != NULL)
    {
        s32 tileCount = read_packed_length(sprite->tileJob->src) >> 5;

        if (tileCount > sprite->gfx.tileCount)
            sprite->gfx.tileCount = tileCount;
    }
    if (block->spriteSave.valid)
    {
        sprite->priority.prio0 = block->spriteSave.prio0;
        sprite->priority.prio1 = block->spriteSave.prio1;
    }
    else
    {
        sprite->priority.prio1 = 1;
        sprite->priority.prio0 = 1;
    }
    block->sprite = sprite;
    block->spriteSave.valid = 0;
    obj_load_boxes(block);
}

/* Keeps how the block looks, for block_create_sprites after a battle or a menu. */
void block_save_sprite(struct FieldObj *block)
{
    if (!block->u.block.hittable && !block->u.block.fromMap && block->u.block.pendingSprite != NULL)
    {
        SAVE_SPRITE(block->spriteSave, block->u.block.pendingSprite)
        return;
    }
    obj_save_sprite(block);
}

/* The block has been hit: rolls what comes out. Coins with a count above 1 are a block that can be hit that
 * many times within 17 frames each. Returns 0 if nothing comes out. */
bool block_roll_drop(struct FieldObj *block, u32 broIndex)
{
    struct BlockDef *def = block->u.block.mapDef;
    u16 drop;
    u32 count;
    u32 kind;

    /* what it is (enum DropKind) in bits 0-3, bit 4: something comes out, how many in bits 5-11 */
    drop = drop_roll((def->drops[1] << 8) | def->drops[0], def->kind, broIndex);
    count = (drop >> 5) & 0x7F;
    kind = drop & 0xF;
    block->u.block.drop = kind;
    if (drop & 0x10)
    {
        if (block->u.block.drop != DROP_NOTHING && block->u.block.drop <= DROP_COINS)
        {
            if (count > 1)
            {
                if (block->u.block.hitTimer == -1)
                {
                    block->u.block.hitTimer = count * FRAMES_PER_HIT;
                    block->u.block.hitsLeft = count - 1;
                }
                else if (--block->u.block.hitsLeft == 0)
                {
                    block->u.block.hitTimer = 0;
                }
            }
            else
            {
                block->u.block.hitsLeft = 0;
                block->u.block.hitTimer = 0;
            }
            block->u.block.dropCount = 0;
        }
        else
        {
            block->u.block.dropCount = count;
            block->u.block.hitsLeft = 0;
            block->u.block.hitTimer = 0;
        }
        SET_GAME_FLAG(FLAG_BLOCK_HIT(block->u.block.blockId), true);
        return 1;
    }
    return 0;
}

/* Lets a used up block be hit again. */
void block_refill(struct FieldObj *block)
{
    struct Sprite **pending;
    struct Sprite *shown;

    if (block->u.block.hittable)
        return;
    block->u.block.hittable = 1;
    pending = &block->u.block.pendingSprite;
    if (*pending != NULL)
    {
        block->u.block.look = 0;
        sprite_delist(block->sprite);
        sprite_enlist(*pending);
        COPY_SPRITE_ORDER(*pending, block->sprite);
        shown = *pending;
        *pending = block->sprite;
        block->sprite = shown;
        if (block->visible)
            return;
        sprite_delist(shown);
    }
    else
    {
        sprite_set_anim(block->sprite, LOOK_ANIM(block->u.block.look), 1, NULL, 0);
        SET_GAME_FLAG(FLAG_BLOCK_HIT(block->u.block.blockId), false);
        block->u.block.drop = DROP_NOTHING;
        block_reset_hits(block);
    }
}

/* The block is empty. */
void block_use_up(struct FieldObj *block)
{
    struct Sprite **pending;
    struct Sprite *shown;

    if (!block->u.block.hittable)
        return;
    block->u.block.hittable = 0;
    block->spriteOfsY = 0;
    pending = &block->u.block.pendingSprite;
    if (*pending != NULL)
    {
        sprite_delist(block->sprite);
        sprite_enlist(*pending);
        COPY_SPRITE_ORDER(*pending, block->sprite);
        shown = *pending;
        *pending = block->sprite;
        block->sprite = shown;
    }
    else
    {
        sprite_set_anim(block->sprite, ANIM_USED_UP, 0, NULL, 0);
    }
}

extern const u8 gObjAnimOffsetTable[];
extern u8 gBlockBumpOffsets[]; /* not const: its frames are tested as plain bytes */

/* One frame of the block: it bobs, or jumps when it has been hit. When the time for more hits is over it is
 * used up. */
void block_step_anim(struct FieldObj *block, u32 frame)
{
    if (block->u.block.hittable)
    {
        if (block->u.block.bumpStep == -1)
        {
            block->spriteOfsY = gObjAnimOffsetTable[(frame >> 3) & 3];
        }
        else if (block->u.block.bumpStep >= 0)
        {
            block->u.block.bumpStep++;
            block->spriteOfsY = gBlockBumpOffsets[block->u.block.bumpStep];
            if (block->spriteOfsY == 0)
            {
                block->u.block.bumpStep = -1;
                if (block->u.block.fromMap && block->u.block.hitTimer == 0)
                    block_use_up(block);
            }
        }
        if (block->u.block.hitTimer > 0)
            block->u.block.hitTimer--;
    }
    else if (block->u.block.fromMap)
    {
        if (!GAME_FLAG(FLAG_BLOCK_HIT(block->u.block.blockId)))
            sprite_set_anim(block->sprite, LOOK_ANIM(block->u.block.look), 0, NULL, 0);
    }
}

/* The block starts to jump, unless it is used up. */
void block_start_bump(struct FieldObj *block)
{
    if (block->u.block.hitsLeft != 0)
    {
        block->spriteOfsY = 0;
        block->u.block.bumpStep = 0;
    }
}

/* obj_show_sprite for a block. */
void block_show_sprite(struct FieldObj *block)
{
    block->visible = 1;
    sprite_enlist(block->sprite);
    block->shadow = SHADOW_PIC_SMALL_FIXED;
}
