/* Hit blocks: their state-class constructor, drops, hittable sprite swaps and per-frame animation. */

#include "global.h"
#include "structs.h"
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

/* Constructs an object of class gObjStateClass: the base object (obj_init, loading definition def
 * unless it is -1), then clears its state flags, sets the mask bits 1-8, timer340 to 1 and leaves
 * it without a hit block (unk344 -1) or pending sprite. Returns obj. */
struct FieldObj *obj_init_state(struct FieldObj *obj, u32 def, u32 index)
{
    obj_init(obj, def, index);
    obj->klass = &gObjStateClass;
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

/* Sets up a hit block from its 6-byte map entry: places it at the entry's tile position, sets its
   object flags and, unless its BLOCK_HIT_FLAG is already set, makes it hittable with the animation
   set its kind (entry[0]: 0x20, 0x40 or other) picks. Remembers `blockId` and the entry. */
struct FieldObj *obj_init_from_entry(struct FieldObj *obj, u8 *entry, u16 blockId, u32 def, u32 index)
{
    s32 x;
    s32 y;
    s32 z;
    s32 fine;
    u32 look;

    obj_init(obj, def, index);
    obj->klass = &gObjStateClass;

    /* tile position * 16 (z: * 8) plus a signed 5-bit offset packed into bytes 3-5 */
    fine = (entry[3] >> 7) | ((entry[4] << 1) & 0x1E);
    x = ((entry[1] << 4) + ((entry[4] & 8) ? fine | -0x20 : fine)) << 8;
    fine = (entry[4] >> 4) | ((entry[5] << 4) & 0x10);
    y = ((entry[2] << 4) + ((entry[5] & 1) ? fine | -0x20 : fine)) << 8;
    fine = entry[5] >> 1;
    z = (((entry[3] & 0x7F) << 3) + ((entry[5] & 0x20) ? fine | -0x20 : fine)) << 8;
    obj_set_or_add_pos(obj, x, y, z, 0, 0);

    obj->visible = 1;
    obj->fixedPriority = 1;
    obj->contactKind = 0;
    obj->unk20C_4 = 0;
    obj->solidToBros = 1;
    obj->stoppedByBros = 1;
    obj->touchable = 1;
    obj->stoppedByObjs = 0;
    obj->solidToObjs = 0;
    obj->stoppedByTiles = 0;
    obj->autoPriority = 1;
    obj->airborne = 0;
    obj->unk20D_6 = 0;
    obj->priority = 3;
    obj->unk20E_2 = 1;
    obj->type = FIELD_OBJ_BLOCK;
    obj->unk20E_7 = 0;
    obj->spriteKindIndex = 0;
    obj->spriteExtraIndex = 0;
    obj->unk216_1 = 0;
    obj->defaultRecord = 0;
    obj->defWord0 = 0;
    obj->defWord1.word = 0;
    obj->active = 1;
    obj->unk20F_0 = 0;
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

/*
 * Gives the object a new sprite. Normally (flag bit 2 clear) obj_create_sub builds it from
 * the given tables; unless the object is hidden (flag bit 0) a blank pending sprite then
 * takes over the old sprite's attributes and the two are swapped, so the old one stays
 * pending. With flag bit 2 set the sprite is replaced at once by the one its kind (flag
 * bits 3-5, gSpriteSelectAnimTable) selects, with the shadow attributes if there are any.
 */
void obj_replace_sprite(struct FieldObj *obj, const u16 *sprite_ids, const u16 *anim_ids, void *codes)
{
    u8 bits;
    u8 fromMap;
    struct Sprite *swap;
    struct Sprite *spr;
    u32 sel;
    u32 anim;
    u32 width;
    u8 *gfx;

    fromMap = (bits = FIELD_OBJ_BYTE(obj, 0x33C)) & 4;
    if (fromMap == 0)
    {
        obj_create_sub(obj, sprite_ids, anim_ids, codes);
        if (obj->spriteKind == 0x8000)
            return;
        obj->u.block.pendingSprite = create_obj_de4(0, 0x8000, 0, -1, -1, -1, -1);
        obj_load_record(obj->u.block.pendingSprite, 3, -1, NULL, fromMap);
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
    obj_load_record(spr, anim, -1, NULL, 0);
    /* widen the sprite to its graphics' size */
    gfx = *(u8 **)((u8 *)spr + 0x48);
    if (gfx != NULL)
    {
        width = read_varlen_plus1(*(void **)(gfx + 4)) >> 5;
        if ((s32)width > spr->gfx.bits.tileCount)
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
    obj_load_part_shape(obj);
}

/* Saves a sprite's attributes into the object's shadow (ObjShadow298): those of the pending
 * sprite when there is one (the object neither hidden nor replacing at once), otherwise
 * obj_copy_sub_fields saves the current sprite's. */
void obj_apply_pending_sprite(struct FieldObj *obj)
{
    struct Sprite **pending;

    if (!obj->u.block.hittable && !obj->u.block.fromMap)
    {
        pending = &obj->u.block.pendingSprite;
        if (*pending != NULL)
        {
            SAVE_SPRITE(obj->spriteSave, *pending)
            return;
        }
    }
    obj_copy_sub_fields(obj);
}

/* A hit block was hit: rolls its drop (drop_roll on its map entry) and keeps what the drop looks
 * like. Drops 1 and 2 given more than once make it a multi-hit block: the first hit allows
 * count - 1 more within count * 17 frames, each further hit uses one up. Any other drop keeps its
 * count. Then marks the block as hit (BLOCK_HIT_FLAG) and returns 1; 0 if nothing was rolled. */
u32 obj_apply_anim_code(struct FieldObj *obj, u32 broIndex)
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

/* Makes a hit block hittable again (bit 0 of its flags at 0x33C), unless it already is. With a pending
   sprite, that one is swapped in with the current sprite's attributes (and the old one unlinked unless
   bit 1 of 0x20F keeps it); otherwise its kind's animation (flag bits 3-5, gSpriteSelectAnimTable)
   is loaded, the block's hit flag cleared and its animation state reset. */
void obj_activate_sprite(struct FieldObj *obj)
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
        obj_load_record(obj->sprite, gSpriteSelectAnimTable[obj->u.block.look * 2 + 1], 1, NULL, 0);
        set_flag(GAME_FLAGS, NULL, BLOCK_HIT_FLAG(obj->u.block.blockId), 0);
        obj->u.block.drop = 0;
        block_reset_hits(obj);
    }
}

/* A hit block is spent (the reverse of obj_activate_sprite): clears its hittable bit (bit 0 of its
   flags at 0x33C) and its animation offset 0x23B. With a pending sprite, the current one is
   unlinked and the pending one swapped in with the current sprite's attributes; otherwise the
   current sprite loads animation 3. Does nothing when the block isn't hittable. */
void obj_commit_sprite(struct FieldObj *obj)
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
        obj_load_record(obj->sprite, 3, 0, NULL, 0);
    }
}

extern const u8 gObjAnimOffsetTable[];
extern u8 gObjAnimWaveTable[]; /* not const: its frames are tested as plain bytes */

/*
 * Per-frame animation of a hit block. While it's hittable (bit 0 of its flags at 0x33C), 0x23B
 * cycles through gObjAnimOffsetTable (every 8 frames of `frame`) when idle (step bits 1-8 of 0x33E
 * all set), or follows gObjAnimWaveTable one step a frame after a hit; when the wave reaches 0 the
 * block goes idle again, and a block with bit 2 set whose timer at 0x342 has run out is spent
 * (obj_commit_sprite). The timer counts down every frame. A block that isn't hittable but has
 * bit 2 set reloads its kind's animation (flag bits 3-5, gSpriteSelectAnimTable) until its hit
 * flag is set.
 */
void obj_step_anim(struct FieldObj *obj, u32 frame)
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
                    obj_commit_sprite(obj);
            }
        }
        if (obj->u.block.hitTimer > 0)
            obj->u.block.hitTimer--;
    }
    else if (obj->u.block.fromMap)
    {
        if (test_flag(GAME_FLAGS, NULL, BLOCK_HIT_FLAG(obj->u.block.blockId)) == 0)
            obj_load_record(obj->sprite, gSpriteSelectAnimTable[obj->u.block.look * 2 + 1], 0, NULL, 0);
    }
}

/* While the object's timer (timer340) is running, clears its flag byte unk23B and the mid field of
 * unk33E. Once the timer has run out, nothing changes. */
void obj_clear_mask_if_timer(struct FieldObj *obj)
{
    if (obj->u.block.hitsLeft != 0)
    {
        obj->spriteOfsY = 0;
        obj->u.block.bumpStep = 0;
    }
}

/* Script init for an object: sets flags20F bit 1 (the sprite follows x and y), queues the object's
 * sprite for a refresh (obj_queue_update) and sets unk23D to 7. */
void script_init_obj_refresh_sprite(struct FieldObj *obj)
{
    obj->visible = 1;
    obj_queue_update(obj->sprite);
    obj->icon = 7;
}
