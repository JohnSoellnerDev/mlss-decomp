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
#define GAME_FLAGS (gSaveData->roomFlags)
/* game flag set once the map's hit block `id` has been hit */
#define BLOCK_HIT_FLAG(id) ((u16)((id) + 0x1360))
/* pairs of sprite and animation, by FieldObjBlock.look */
extern const u16 gSpriteSelectAnimTable[];

/* Puts a block back to its state before the first hit. */
static inline void block_reset_hits(struct FieldObj *obj)
{
    obj->spriteOfsY = 0;
    obj->u.block.bumpStep = -1;
    obj->u.block.hitsLeft = 1;
    obj->u.block.hitTimer = -1;
}

/* Constructor of a block that a script puts into the room. */
struct FieldObj *block_init(struct FieldObj *obj, u32 def, u32 index)
{
    obj_init(obj, def, index);
    obj->klass = &gBlockClass;
    obj->u.block.hittable = 1;
    obj->u.block.look = 0;
    obj->u.block.unk33C_1 = 0;
    obj->u.block.fromMap = 0;
    obj->u.block.drop = 0;
    block_reset_hits(obj);
    obj->u.block.blockId = -1;
    obj->u.block.mapEntry = NULL;
    obj->u.block.pendingSprite = NULL;
    return obj;
}

/* Constructor of block blockId of the map, from its 8-byte entry. It is empty if it has been hit before. */
struct FieldObj *block_init_from_map(struct FieldObj *obj, u8 *entry, u16 blockId, u32 def, u32 index)
{
    s32 x;
    s32 y;
    s32 fine;
    u32 look;

    obj_init(obj, def, index);
    obj->klass = &gBlockClass;

    /* tile position * 16 (z: * 8) plus a signed 5-bit offset packed into bytes 3-5 */
    fine = (entry[3] >> 7) | ((entry[4] << 1) & 0x1E);
    x = ((entry[1] << 4) + ((entry[4] & 8) ? fine | -0x20 : fine)) << 8;
    fine = (entry[4] >> 4) | ((entry[5] << 4) & 0x10);
    y = ((entry[2] << 4) + ((entry[5] & 1) ? fine | -0x20 : fine)) << 8;
    fine = entry[5] >> 1;
    obj_place(obj, x, y, (((entry[3] & 0x7F) << 3) + ((entry[5] & 0x20) ? fine | -0x20 : fine)) << 8, 0, 0);

    obj->visible = 1;
    obj->hasShadow = 1;
    obj->trigger = TRIGGER_TOUCH;
    obj->unk20C_4 = 0;
    obj->solidToBros = 1;
    obj->stoppedByBros = 1;
    obj->touchable = 1;
    obj->stoppedByObjs = 0;
    obj->solidToObjs = 0;
    obj->stoppedByTiles = 0;
    obj->autoPriority = 1;
    obj->airborne = 0;
    obj->followsFloor = 0;
    obj->shadowKind = 3;
    obj->activeOffscreen = 1;
    obj->type = FIELD_OBJ_BLOCK;
    obj->standable = 0;
    obj->spriteKindIndex = 0;
    obj->spriteExtraIndex = 0;
    obj->hasTileMap = 0;
    obj->defaultRecord = 0;
    obj->defWord0 = 0;
    obj->defWord1.word = 0;
    obj->active = 1;
    obj->interacts = 0;
    obj->state = 1;

    if (test_flag(GAME_FLAGS, NULL, BLOCK_HIT_FLAG(blockId)) == 0)
    {
        /* not hit yet */
        look = entry[0] == 0x20 ? 2 : entry[0] == 0x40;
        obj->u.block.look = look;
        obj->u.block.hittable = 1;
    }
    else
    {
        obj->u.block.hittable = 0;
    }
    obj->u.block.unk33C_1 = 0;
    obj->u.block.fromMap = 1;
    obj->u.block.drop = 0;
    block_reset_hits(obj);
    obj->u.block.blockId = blockId;
    obj->u.block.mapEntry = entry;
    obj->u.block.pendingSprite = NULL;
    return obj;
}

/* A script's block has two sprites, for before and after it is used up; the one not shown waits in
 * pendingSprite. The others show an animation of the common block sprite. */
void block_create_sprites(struct FieldObj *obj, const u16 *sprite_ids, const u16 *anim_ids, void *codes)
{
    u8 bits;
    u8 fromMap;
    struct Sprite *swap;
    struct Sprite *spr;
    u32 sel;
    u32 anim;
    s32 width;

    fromMap = (bits = FIELD_OBJ_BYTE(obj, 0x33C)) & 4;
    if (fromMap == 0)
    {
        obj_build_sprite(obj, sprite_ids, anim_ids, codes);
        if (obj->spriteKind == 0x8000)
            return;
        obj->u.block.pendingSprite = create_obj_de4(0, 0x8000, 0, -1, -1, -1, -1);
        sprite_set_anim(obj->u.block.pendingSprite, 3, -1, NULL, 0);
        if (obj->u.block.hittable)
            return;
        obj->u.block.pendingSprite->depth = obj->sprite->depth;
        obj->u.block.pendingSprite->priority.bits.prio0 = obj->sprite->priority.bits.prio0;
        obj->u.block.pendingSprite->priority.bits.prio1 = obj->sprite->priority.bits.prio1;
        obj->u.block.pendingSprite->priority.bits.prio2 = obj->sprite->priority.bits.prio2;
        obj->u.block.pendingSprite->priority.bits.prio3 = obj->sprite->priority.bits.prio3;
        swap = obj->u.block.pendingSprite;
        obj->u.block.pendingSprite = obj->sprite;
        obj->sprite = swap;
        return;
    }
    if (obj->u.block.hittable)
    {
        sel = gSpriteSelectAnimTable[(((u32)bits << 26) >> 29) * 2];
        anim = gSpriteSelectAnimTable[(((u32)bits << 26) >> 29) * 2 + 1];
    }
    else
    {
        sel = 0x8000;
        anim = 3;
    }
    spr = create_obj_de4(2, sel, 0, -1, -1, -1, -1);
    obj->dirMode = 0;
    obj->allDirsDrawn = 0;
    sprite_set_anim(spr, anim, -1, NULL, 0);
    /* widen the sprite to its graphics' size */
    if (spr->tileJob != NULL)
    {
        width = read_varlen_plus1(spr->tileJob->src) >> 5;
        if (width > spr->gfx.bits.tileCount)
        {
            spr->gfx.bits.tileCount = width;
        }
    }
    if (obj->spriteSave.valid)
    {
        spr->priority.bits.prio0 = obj->spriteSave.prio0;
        spr->priority.bits.prio1 = obj->spriteSave.prio1;
    }
    else
    {
        spr->priority.bits.prio1 = 1;
        spr->priority.bits.prio0 = 1;
    }
    obj->sprite = spr;
    obj->spriteSave.valid = 0;
    obj_load_boxes(obj);
}

/* Keeps how the block looks, for block_create_sprites after a battle or a menu. */
void block_save_sprite(struct FieldObj *obj)
{
    if (!obj->u.block.hittable && !obj->u.block.fromMap && obj->u.block.pendingSprite != NULL)
    {
        SAVE_SPRITE(obj->spriteSave, obj->u.block.pendingSprite)
        return;
    }
    obj_save_sprite(obj);
}

/* The block has been hit: rolls what comes out. 1 or 2 with a count above 1 is a block that can be hit that
 * many times within 17 frames each. Returns 0 if nothing comes out. */
u32 block_roll_drop(struct FieldObj *obj, u32 broIndex)
{
    u8 *mapEntry;
    u16 drop;
    u32 count;
    u32 kind;

    mapEntry = obj->u.block.mapEntry;
    /* the rolled drop: its look in bits 0-3, bit 4 = rolled, its count in bits 5-11 */
    drop = drop_roll((mapEntry[7] << 8) | mapEntry[6], mapEntry[0], broIndex);
    count = (drop >> 5) & 0x7F;
    kind = drop & 0xF;
    obj->u.block.drop = kind;
    if (drop & 0x10)
    {
        if (obj->u.block.drop != 0 && obj->u.block.drop <= 2)
        {
            if (count > 1)
            {
                if (obj->u.block.hitTimer == -1)
                {
                    obj->u.block.hitTimer = count * 17;
                    obj->u.block.hitsLeft = count - 1;
                }
                else if (--obj->u.block.hitsLeft == 0)
                {
                    obj->u.block.hitTimer = 0;
                }
            }
            else
            {
                obj->u.block.hitsLeft = 0;
                obj->u.block.hitTimer = 0;
            }
            obj->u.block.dropCount = 0;
        }
        else
        {
            obj->u.block.dropCount = count;
            obj->u.block.hitsLeft = 0;
            obj->u.block.hitTimer = 0;
        }
        set_flag(GAME_FLAGS, NULL, BLOCK_HIT_FLAG(obj->u.block.blockId), 1);
        return 1;
    }
    return 0;
}

/* Lets a used up block be hit again. */
void block_refill(struct FieldObj *obj)
{
    struct Sprite **pending;
    struct Sprite *swap;

    if (obj->u.block.hittable)
        return;
    obj->u.block.hittable = 1;
    pending = &obj->u.block.pendingSprite;
    if (*pending != NULL)
    {
        obj->u.block.look = 0;
        unlink_d54(obj->sprite);
        obj_queue_update(*pending);
        (*pending)->depth = obj->sprite->depth;
        (*pending)->priority.bits.prio0 = obj->sprite->priority.bits.prio0;
        (*pending)->priority.bits.prio1 = obj->sprite->priority.bits.prio1;
        (*pending)->priority.bits.prio2 = obj->sprite->priority.bits.prio2;
        (*pending)->priority.bits.prio3 = obj->sprite->priority.bits.prio3;
        swap = *pending;
        *pending = obj->sprite;
        obj->sprite = swap;
        if (obj->visible)
            return;
        unlink_d54(swap);
    }
    else
    {
        sprite_set_anim(obj->sprite, gSpriteSelectAnimTable[obj->u.block.look * 2 + 1], 1, NULL, 0);
        set_flag(GAME_FLAGS, NULL, BLOCK_HIT_FLAG(obj->u.block.blockId), 0);
        obj->u.block.drop = 0;
        block_reset_hits(obj);
    }
}

/* The block is empty. */
void block_use_up(struct FieldObj *obj)
{
    struct Sprite **pending;
    struct Sprite *swap;

    if (!obj->u.block.hittable)
        return;
    obj->u.block.hittable = 0;
    obj->spriteOfsY = 0;
    pending = &obj->u.block.pendingSprite;
    if (*pending != NULL)
    {
        unlink_d54(obj->sprite);
        obj_queue_update(*pending);
        (*pending)->depth = obj->sprite->depth;
        (*pending)->priority.bits.prio0 = obj->sprite->priority.bits.prio0;
        (*pending)->priority.bits.prio1 = obj->sprite->priority.bits.prio1;
        (*pending)->priority.bits.prio2 = obj->sprite->priority.bits.prio2;
        (*pending)->priority.bits.prio3 = obj->sprite->priority.bits.prio3;
        swap = *pending;
        *pending = obj->sprite;
        obj->sprite = swap;
    }
    else
    {
        sprite_set_anim(obj->sprite, 3, 0, NULL, 0);
    }
}

extern const u8 gObjAnimOffsetTable[];
extern u8 gObjAnimWaveTable[]; /* not const: its frames are tested as plain bytes */

/* One frame of the block: it bobs, or jumps when it has been hit. When the time for more hits is over it is
 * used up. */
void block_step_anim(struct FieldObj *obj, u32 frame)
{
    if (obj->u.block.hittable)
    {
        if (obj->u.block.bumpStep == -1)
        {
            obj->spriteOfsY = gObjAnimOffsetTable[(frame >> 3) & 3];
        }
        else if (obj->u.block.bumpStep >= 0)
        {
            obj->u.block.bumpStep++;
            obj->spriteOfsY = gObjAnimWaveTable[obj->u.block.bumpStep];
            if (obj->spriteOfsY == 0)
            {
                obj->u.block.bumpStep = -1;
                if (obj->u.block.fromMap && obj->u.block.hitTimer == 0)
                    block_use_up(obj);
            }
        }
        if (obj->u.block.hitTimer > 0)
            obj->u.block.hitTimer--;
    }
    else if (obj->u.block.fromMap)
    {
        if (test_flag(GAME_FLAGS, NULL, BLOCK_HIT_FLAG(obj->u.block.blockId)) == 0)
            sprite_set_anim(obj->sprite, gSpriteSelectAnimTable[obj->u.block.look * 2 + 1], 0, NULL, 0);
    }
}

/* The block starts to jump, unless it is used up. */
void block_start_bump(struct FieldObj *obj)
{
    if (obj->u.block.hitsLeft != 0)
    {
        obj->spriteOfsY = 0;
        obj->u.block.bumpStep = 0;
    }
}

/* obj_show_sprite for a block. */
void block_show_sprite(struct FieldObj *obj)
{
    obj->visible = 1;
    obj_queue_update(obj->sprite);
    obj->shadow = 7;
}
