/* The blocks the bros hit from below: what they give, their look once they are used up, and the bump. */

#include "global.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_state.h"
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
#define GAME_FLAGS (gGameVars->roomFlags)

#define BLOCK_HIT_FLAG(id) ((u16)FLAG_BLOCK_HIT(id))

/* pairs of sprite and animation, by FieldObjBlock.look */
extern const u16 gSpriteSelectAnimTable[];

#define LOOK_SPRITE(look) gSpriteSelectAnimTable[(look) * 2]
#define LOOK_ANIM(look) gSpriteSelectAnimTable[(look) * 2 + 1]

/* The sprite all blocks share, and its animation of a used up block */
#define SPRITE_BLOCKS 0x8000
#define ANIM_USED_UP 3

/* How long there is for each of the hits a block takes, in frames */
#define FRAMES_PER_HIT 17

/* FieldObjBlock.fromMap and .look, taken from their byte */
#define BLOCK_BITS(block) FIELD_OBJ_BYTE(block, 0x33C)
#define BLOCK_FROM_MAP(bits) ((bits) & 4)
#define BLOCK_LOOK(bits) (((u32)(bits) << 26) >> 29)

/* A sprite takes the place of another one in the drawing order. */
#define COPY_SPRITE_ORDER(to, from)                          \
    (to)->depth = (from)->depth;                             \
    (to)->priority.bits.prio0 = (from)->priority.bits.prio0; \
    (to)->priority.bits.prio1 = (from)->priority.bits.prio1; \
    (to)->priority.bits.prio2 = (from)->priority.bits.prio2; \
    (to)->priority.bits.prio3 = (from)->priority.bits.prio3;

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
    block->u.block.unk33C_1 = 0;
    block->u.block.fromMap = 0;
    block->u.block.drop = 0;
    block_reset_hits(block);
    block->u.block.blockId = -1;
    block->u.block.mapEntry = NULL;
    block->u.block.pendingSprite = NULL;
    return block;
}

#define SIGNED_OFFSET(bits) ((bits) | -0x20) /* a negative number of 5 bits */

/* Constructor of block blockId of the map, from its 8-byte entry. It is empty if it has been hit before. */
struct FieldObj *block_init_from_map(struct FieldObj *block, u8 *entry, u16 blockId, u32 def, u32 index)
{
    s32 x;
    s32 y;
    s32 offset;
    u32 look;

    obj_init(block, def, index);
    block->klass = &gBlockClass;

    /* the cell (its height in 8 pixels) and an offset in pixels from it: 5 bits with a sign for each
     * axis, packed into the bytes 3-5 */
    offset = (entry[3] >> 7) | ((entry[4] << 1) & 0x1E);
    x = PIXELS(CELL_PIXELS(entry[1]) + ((entry[4] & 8) ? SIGNED_OFFSET(offset) : offset));
    offset = (entry[4] >> 4) | ((entry[5] << 4) & 0x10);
    y = PIXELS(CELL_PIXELS(entry[2]) + ((entry[5] & 1) ? SIGNED_OFFSET(offset) : offset));
    offset = entry[5] >> 1;
    obj_place(block, x, y,
              PIXELS((entry[3] & 0x7F) * 8 + ((entry[5] & 0x20) ? SIGNED_OFFSET(offset) : offset)), 0, 0);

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

    if (test_flag(GAME_FLAGS, NULL, BLOCK_HIT_FLAG(blockId)) == 0)
    {
        /* not hit yet */
        look = entry[0] == BLOCK_PER_BRO ? 2 : entry[0] == BLOCK_SECOND_LOOK;
        block->u.block.look = look;
        block->u.block.hittable = 1;
    }
    else
    {
        block->u.block.hittable = 0;
    }
    block->u.block.unk33C_1 = 0;
    block->u.block.fromMap = 1;
    block->u.block.drop = 0;
    block_reset_hits(block);
    block->u.block.blockId = blockId;
    block->u.block.mapEntry = entry;
    block->u.block.pendingSprite = NULL;
    return block;
}

/* A script's block has two sprites, for before and after it is used up; the one not shown waits in
 * pendingSprite. The others show an animation of the common block sprite. */
void block_create_sprites(struct FieldObj *block, const u16 *spriteIds, const u16 *animIds, void *codes)
{
    u8 bits;
    u8 fromMap;
    struct Sprite *usedUp;
    struct Sprite *sprite;
    u32 spriteId;
    u32 anim;

    fromMap = BLOCK_FROM_MAP(bits = BLOCK_BITS(block));
    if (fromMap == 0)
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
        spriteId = LOOK_SPRITE(BLOCK_LOOK(bits));
        anim = LOOK_ANIM(BLOCK_LOOK(bits));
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

        if (tileCount > sprite->gfx.bits.tileCount)
            sprite->gfx.bits.tileCount = tileCount;
    }
    if (block->spriteSave.valid)
    {
        sprite->priority.bits.prio0 = block->spriteSave.prio0;
        sprite->priority.bits.prio1 = block->spriteSave.prio1;
    }
    else
    {
        sprite->priority.bits.prio1 = 1;
        sprite->priority.bits.prio0 = 1;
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

/* The block has been hit: rolls what comes out. 1 or 2 with a count above 1 is a block that can be hit that
 * many times within 17 frames each. Returns 0 if nothing comes out. */
u32 block_roll_drop(struct FieldObj *block, u32 broIndex)
{
    u8 *mapEntry = block->u.block.mapEntry;
    u16 drop;
    u32 count;
    u32 look;

    /* what it looks like in bits 0-3, bit 4: something comes out, how many in bits 5-11 */
    drop = drop_roll((mapEntry[7] << 8) | mapEntry[6], mapEntry[0], broIndex);
    count = (drop >> 5) & 0x7F;
    look = drop & 0xF;
    block->u.block.drop = look;
    if (drop & 0x10)
    {
        if (block->u.block.drop != 0 && block->u.block.drop <= 2)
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
        set_flag(GAME_FLAGS, NULL, BLOCK_HIT_FLAG(block->u.block.blockId), 1);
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
        set_flag(GAME_FLAGS, NULL, BLOCK_HIT_FLAG(block->u.block.blockId), 0);
        block->u.block.drop = 0;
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
        if (test_flag(GAME_FLAGS, NULL, BLOCK_HIT_FLAG(block->u.block.blockId)) == 0)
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
