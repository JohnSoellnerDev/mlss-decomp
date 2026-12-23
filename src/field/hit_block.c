/* The blocks the bros hit from below: what they give, their look once they are used up, and the bump. */

#include "global.h"
#include "field/hit_block.h"
#include "field/obj_motion.h"
#include "gfx/sprite_parts.h"
#include "menu/item_use.h"
#include "scene/obj_blocks.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "field/obj_flags.h"
#include "struct/sprite.h"
#include "globals.h"
#include "struct/field_obj.h"

/* the game's flags (test_flag, set_flag) */
#define GAME_FLAGS (gGameVars->roomFlags)
/* game flag set once the map's hit block `id` has been hit */
#define BLOCK_HIT_FLAG(id) ((u16)((id) + 0x1360))
/* pairs of sprite and animation, by FieldObjBlock.look */
extern const u16 gSpriteSelectAnimTable[];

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

/* Constructor of block blockId of the map, from its 8-byte entry. It is empty if it has been hit before. */
struct FieldObj *block_init_from_map(struct FieldObj *block, u8 *entry, u16 blockId, u32 def, u32 index)
{
    s32 x;
    s32 y;
    s32 fine;
    u32 look;

    obj_init(block, def, index);
    block->klass = &gBlockClass;

    /* tile position * 16 (z: * 8) plus a signed 5-bit offset packed into bytes 3-5 */
    fine = (entry[3] >> 7) | ((entry[4] << 1) & 0x1E);
    x = ((entry[1] << 4) + ((entry[4] & 8) ? fine | -0x20 : fine)) << 8;
    fine = (entry[4] >> 4) | ((entry[5] << 4) & 0x10);
    y = ((entry[2] << 4) + ((entry[5] & 1) ? fine | -0x20 : fine)) << 8;
    fine = entry[5] >> 1;
    obj_place(block, x, y, (((entry[3] & 0x7F) << 3) + ((entry[5] & 0x20) ? fine | -0x20 : fine)) << 8, 0, 0);

    block->visible = 1;
    block->hasShadow = 1;
    block->trigger = TRIGGER_TOUCH;
    block->unk20C_4 = 0;
    block->solidToBros = 1;
    block->stoppedByBros = 1;
    block->touchable = 1;
    block->stoppedByObjs = 0;
    block->solidToObjs = 0;
    block->stoppedByTiles = 0;
    block->autoPriority = 1;
    block->airborne = 0;
    block->followsFloor = 0;
    block->shadowKind = 3;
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
        look = entry[0] == 0x20 ? 2 : entry[0] == 0x40;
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
void block_create_sprites(struct FieldObj *block, const u16 *sprite_ids, const u16 *anim_ids, void *codes)
{
    u8 bits;
    u8 fromMap;
    struct Sprite *swap;
    struct Sprite *spr;
    u32 sel;
    u32 anim;

    fromMap = (bits = FIELD_OBJ_BYTE(block, 0x33C)) & 4;
    if (fromMap == 0)
    {
        obj_build_sprite(block, sprite_ids, anim_ids, codes);
        if (block->spriteKind == 0x8000)
            return;
        block->u.block.pendingSprite = sprite_new(0, 0x8000, 0, -1, -1, -1, -1);
        sprite_set_anim(block->u.block.pendingSprite, 3, -1, NULL, 0);
        if (block->u.block.hittable)
            return;
        block->u.block.pendingSprite->depth = block->sprite->depth;
        block->u.block.pendingSprite->priority.bits.prio0 = block->sprite->priority.bits.prio0;
        block->u.block.pendingSprite->priority.bits.prio1 = block->sprite->priority.bits.prio1;
        block->u.block.pendingSprite->priority.bits.prio2 = block->sprite->priority.bits.prio2;
        block->u.block.pendingSprite->priority.bits.prio3 = block->sprite->priority.bits.prio3;
        swap = block->u.block.pendingSprite;
        block->u.block.pendingSprite = block->sprite;
        block->sprite = swap;
        return;
    }
    if (block->u.block.hittable)
    {
        sel = gSpriteSelectAnimTable[(((u32)bits << 26) >> 29) * 2];
        anim = gSpriteSelectAnimTable[(((u32)bits << 26) >> 29) * 2 + 1];
    }
    else
    {
        sel = 0x8000;
        anim = 3;
    }
    spr = sprite_new(2, sel, 0, -1, -1, -1, -1);
    block->dirMode = 0;
    block->allDirsDrawn = 0;
    sprite_set_anim(spr, anim, -1, NULL, 0);
    /* widen the sprite to its graphics' size */
    if (spr->tileJob != NULL)
    {
        s32 width = read_packed_length(spr->tileJob->src) >> 5;

        if (width > spr->gfx.bits.tileCount)
        {
            spr->gfx.bits.tileCount = width;
        }
    }
    if (block->spriteSave.valid)
    {
        spr->priority.bits.prio0 = block->spriteSave.prio0;
        spr->priority.bits.prio1 = block->spriteSave.prio1;
    }
    else
    {
        spr->priority.bits.prio1 = 1;
        spr->priority.bits.prio0 = 1;
    }
    block->sprite = spr;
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
    u32 kind;

    /* the rolled drop: its look in bits 0-3, bit 4 = rolled, its count in bits 5-11 */
    drop = drop_roll((mapEntry[7] << 8) | mapEntry[6], mapEntry[0], broIndex);
    count = (drop >> 5) & 0x7F;
    kind = drop & 0xF;
    block->u.block.drop = kind;
    if (drop & 0x10)
    {
        if (block->u.block.drop != 0 && block->u.block.drop <= 2)
        {
            if (count > 1)
            {
                if (block->u.block.hitTimer == -1)
                {
                    block->u.block.hitTimer = count * 17;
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
    struct Sprite *swap;

    if (block->u.block.hittable)
        return;
    block->u.block.hittable = 1;
    pending = &block->u.block.pendingSprite;
    if (*pending != NULL)
    {
        block->u.block.look = 0;
        sprite_delist(block->sprite);
        sprite_enlist(*pending);
        (*pending)->depth = block->sprite->depth;
        (*pending)->priority.bits.prio0 = block->sprite->priority.bits.prio0;
        (*pending)->priority.bits.prio1 = block->sprite->priority.bits.prio1;
        (*pending)->priority.bits.prio2 = block->sprite->priority.bits.prio2;
        (*pending)->priority.bits.prio3 = block->sprite->priority.bits.prio3;
        swap = *pending;
        *pending = block->sprite;
        block->sprite = swap;
        if (block->visible)
            return;
        sprite_delist(swap);
    }
    else
    {
        sprite_set_anim(block->sprite, gSpriteSelectAnimTable[block->u.block.look * 2 + 1], 1, NULL, 0);
        set_flag(GAME_FLAGS, NULL, BLOCK_HIT_FLAG(block->u.block.blockId), 0);
        block->u.block.drop = 0;
        block_reset_hits(block);
    }
}

/* The block is empty. */
void block_use_up(struct FieldObj *block)
{
    struct Sprite **pending;
    struct Sprite *swap;

    if (!block->u.block.hittable)
        return;
    block->u.block.hittable = 0;
    block->spriteOfsY = 0;
    pending = &block->u.block.pendingSprite;
    if (*pending != NULL)
    {
        sprite_delist(block->sprite);
        sprite_enlist(*pending);
        (*pending)->depth = block->sprite->depth;
        (*pending)->priority.bits.prio0 = block->sprite->priority.bits.prio0;
        (*pending)->priority.bits.prio1 = block->sprite->priority.bits.prio1;
        (*pending)->priority.bits.prio2 = block->sprite->priority.bits.prio2;
        (*pending)->priority.bits.prio3 = block->sprite->priority.bits.prio3;
        swap = *pending;
        *pending = block->sprite;
        block->sprite = swap;
    }
    else
    {
        sprite_set_anim(block->sprite, 3, 0, NULL, 0);
    }
}

extern const u8 gObjAnimOffsetTable[];
extern u8 gObjAnimWaveTable[]; /* not const: its frames are tested as plain bytes */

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
            block->spriteOfsY = gObjAnimWaveTable[block->u.block.bumpStep];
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
            sprite_set_anim(block->sprite, gSpriteSelectAnimTable[block->u.block.look * 2 + 1], 0, NULL, 0);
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
    block->shadow = 7;
}
