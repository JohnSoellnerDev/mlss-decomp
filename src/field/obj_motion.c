/* The base class of the objects on the map (struct FieldObj): set-up, jumps, animation, boxes, shadow and
 * contacts. */

#include "global.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/obj_list_head.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "gfx/sprite_parts.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "system/agb_main.h"
#include "field/map_loader.h"
#include "field/obj_move.h"
#include "field/obj_settle_on_tiles.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "struct/map_tile.h"
#include "struct/bro_sprite.h"

/* The word of the bit fields active, shadowKind and visible */
#define OBJ_FLAGS(obj) (*(u32 *)&FIELD_OBJ_BYTE(obj, 0x20C))
#define OBJ_FLAG_ACTIVE (1 << 0)
#define OBJ_SHADOW_KIND (7 << 15)
#define OBJ_FLAG_VISIBLE (1 << 25)

/* SpriteEntry.dirMode is not 0. */
#define SPRITE_HAS_DIRS(entry) (((u8 *)entry)[3] & 0x60)

/* FieldObj.shadow. The first two are three pictures each, for heights up to 10, up to 20 and above 20 pixels. */
enum ShadowPicture
{
    SHADOW_PIC_NONE,
    SHADOW_PIC_SMALL,
    SHADOW_PIC_LARGE = SHADOW_PIC_SMALL + 3,
    SHADOW_PIC_SMALL_FIXED = SHADOW_PIC_LARGE + 3,
    SHADOW_PIC_LARGE_FIXED,
};

/* FieldObj.dir as obj_resolve_contacts reads it: from a halfword */
struct DirHalf
{
    u8 filler0[0x24];
    u16 dir : 3;
};

extern const u8 gSpriteFacingTable[];

/* Constructor of the base class, with record `index` of set `def`; def -1: with the defaults. */
struct FieldObj *obj_init(struct FieldObj *obj, s32 def, u32 index)
{
    obj->klass = &gObjBaseClass;
    obj->standingOn = 0xFF;
    obj->prev.standingOn = -1;
    obj->active = 1;
    obj->type = 1;
    obj->visible = 1;
    obj->climbsInAir = 0;
    obj->passesHardFloor = 1;
    obj->passesLedges = 1;
    obj->blockedByOpenTop = 1;
    obj->usesUpperFloor = 1;
    obj->moveMode = 0;
    obj->pivotEntry = -1;
    obj->state = OBJ_STATE_TURN_WALK;
    obj->depthLayer = 0xE;
    obj->hasTileMap = 1;
    obj->dirMode = 0;
    obj->cellX = -1;
    obj->cellY = -1;
    obj->linkIndex = -1;
    obj->animSpeed = 0x10;
    obj->shadow = 0;
    obj->entrySprite = NO_ENTRY_SPRITE;
    obj->entry = NO_ENTRY;
    obj->savedGravity = -1;
    obj_set_speeds(obj, PIXELS(2), PIXELS(2), DEFAULT_JUMP_SPEED, DEFAULT_GRAVITY);
    if (def != -1)
    {
        obj_load_def(def, index, obj);
    }
    return obj;
}

/* Keeps this frame's position for the next one and notes which coordinates have changed. */
void obj_store_previous(struct FieldObj *obj)
{
    s32 moved;

    if (!obj->disabled)
    {
        CpuCopy32(obj, &obj->prev, sizeof(struct FieldObjPose));
        moved = obj->prev.posX != obj->posX;
        if (obj->prev.posY != obj->posY)
            moved |= OBJ_MOVED_Y;
        if (obj->prev.posZ != obj->posZ)
            moved |= OBJ_MOVED_Z;
        if (obj->prev.zOffset != obj->zOffset)
            moved |= OBJ_MOVED_OFFSET;
        obj->moved = moved;
        obj->prevSpriteX = obj->sprite->x;
        obj->prevSpriteY = obj->sprite->y;
    }
}

/* Starts a jump `height` pixels high (-1: the object's own jump, 0: a fall). gravity and airSpeed -1 take
 * the object's own. */
void obj_jump_to_height(struct FieldObj *obj, s32 height, s32 gravity, s32 airSpeed)
{
    s32 speed;
    s32 fallen;

    obj->gravity = gravity == -1 ? obj->defaultGravity : gravity;
    if (height == -1)
        obj->jumpSpeed = obj->speedZ = obj->defaultJumpSpeed;
    else if (height == 0)
        obj->jumpSpeed = obj->speedZ = 0;
    else if (height == 30)
        obj->jumpSpeed = obj->speedZ = DEFAULT_JUMP_SPEED;
    else
    {
        /* Add up the speeds of a fall from rest until it covers the height, then take off the
           part of the last frame that overshoots it. */
        height *= 0x100;
        speed = 0;
        fallen = 0;
        do
        {
            speed += obj->gravity;
            fallen += speed;
        } while (fallen < height);
        fallen -= height;
        if (fallen > 0)
        {
            fallen *= 0x100;
            fallen /= speed;
            speed -= obj->gravity * fallen / 0x100;
        }
        obj->jumpSpeed = speed;
        obj->speedZ = speed;
    }
    obj->rising = obj->speedZ > 0;
    obj->jumpFrame = 0;
    obj->jumpStartZ = obj->posZ + obj->zOffset;
    obj->jumpStartOffset = obj->zOffset;
    obj->savedMoveSpeed = obj->moveSpeed;
    if (airSpeed == -1)
        obj->moveSpeed = obj->airSpeed;
    else
    {
        obj->moveSpeed = airSpeed;
    }
}

/* The same with the launch speed instead of the height. */
void obj_jump_at_speed(struct FieldObj *obj, u32 velocity, u32 gravity, s32 airSpeed)
{
    obj->gravity = gravity == -1 ? obj->defaultGravity : gravity;
    obj->jumpSpeed = velocity == -1 ? obj->defaultJumpSpeed : velocity;
    obj->speedZ = obj->jumpSpeed;
    obj->jumpFrame = 0;
    obj->jumpStartZ = obj->posZ + obj->zOffset;
    obj->jumpStartOffset = obj->zOffset;
    obj->savedMoveSpeed = obj->moveSpeed;
    if (airSpeed == -1)
        obj->moveSpeed = obj->airSpeed;
    else
        obj->moveSpeed = airSpeed;
    obj->rising = obj->speedZ > 0;
}

/* One frame of a jump. It ends on the floor, or for an object that floats (airborne) at the height it began
 * at. */
void obj_step_jump(struct FieldObj *obj)
{
    s32 *jumpFrame = &obj->jumpFrame;

    if (*jumpFrame >= 0)
    {
        obj->zOffset += obj->speedZ;
        obj->speedZ -= obj->gravity;
        if (!obj->airborne)
        {
            if (obj->zOffset <= 0)
            {
                obj_reset_jump(obj);
                obj->zOffset = 0;
                return;
            }
        }
        else if (obj->posZ + obj->zOffset <= obj->jumpStartZ)
        {
            obj_reset_jump(obj);
            if (obj->posZ + obj->zOffset < 0)
            {
                obj->zOffset = -obj->posZ;
            }
            return;
        }
        ++*jumpFrame;
    }
}

/* Standing, walking, rising or falling, by how the object has moved. */
void obj_update_action(struct FieldObj *obj)
{
    if (obj->active && !obj->disabled)
    {
        if (obj->jumpFrame >= 0)
        {
            if (obj->posZ + obj->zOffset >= obj->prev.posZ + obj->prev.zOffset)
                obj->action = ACTION_RISE;
            else
                obj->action = ACTION_FALL;
        }
        else if (obj->speedX || obj->speedY)
            obj->action = ACTION_WALK;
        else
            obj->action = ACTION_STAND;
    }
}

/* Mario, Luigi or mini Mario as they stand, walk and jump */
static inline u32 is_bro_sprite(struct FieldObj *obj)
{
    u32 isBro = FALSE;

    if ((u16)(obj->spriteKind - BRO_SPRITE_MARIO) <= BRO_SPRITE_LUIGI - BRO_SPRITE_MARIO ||
        obj->spriteKind == BRO_SPRITE_MINI_MARIO)
        isBro = TRUE;
    return isBro;
}

/* Creates the object's sprite from what obj_save_sprite has saved, else from its definition; 0x8006 is the
 * sprite of an object without one. */
void obj_build_sprite(struct FieldObj *obj, const u16 *kinds, const u16 *extras, void *table)
{
    struct Sprite *sprite;

    const struct SpriteEntry *entry;
    u8 anim;
    s32 frame;
    u32 flip;
    u8 attr;

    obj->spriteKinds = kinds;
    obj->spriteExtras = extras;
    obj->spriteTable = table;
    if (obj->spriteSave.valid)
    {
        sprite = sprite_new(0, obj->spriteKind, obj->hasTileMap != 0, -1, -1, -1, obj->spriteExtra);
        obj->entrySprite = palette_anim_find((u32)table, obj->spriteKind);
    }
    else if (obj->spriteKindIndex != NO_SPRITE_KIND)
    {
        obj->spriteKind = kinds[obj->spriteKindIndex];
        obj->spriteExtra = extras[obj->spriteExtraIndex];
        sprite = sprite_new(0, obj->spriteKind, obj->hasTileMap != 0, -1, -1, -1, obj->spriteExtra);
        obj->entrySprite = palette_anim_find((u32)table, obj->spriteKind);
    }
    else
    {
        sprite = sprite_new(0, SPRITE_PLACEHOLDER, obj->hasTileMap != 0, -1, -1, -1, -1);
        obj->spriteKind = SPRITE_PLACEHOLDER;
        obj->spriteExtra = (((sprite->banks.byte >> 4) + 1) << 12) | sprite->paletteId;
    }
    obj->defaultSprite = is_bro_sprite(obj);
    obj->entryAllocated = 0;
    entry = SPRITE_ENTRY(sprite->banks.bits.bank, sprite->spriteId);
    obj->dirMode = entry->dirMode;
    obj->allDirsDrawn = entry->allDirsDrawn;
    frame = -1;
    if (obj->spriteSave.valid)
    {
        anim = obj->spriteSave.anim;
        frame = obj->spriteSave.frame;
        flip = obj->spriteSave.flipX;
    }
    else if ((SPRITE_HAS_DIRS(entry)) && obj->defaultRecord <= 7)
    {
        u32 dir = obj->defaultRecord; /* without a direction: the animation */

        obj->dir = dir;
        obj->heading = DIR8_HEADING(obj->dir);
        attr = gFrameAttrTable[(obj->dirMode << 4) + (obj->allDirsDrawn << 3) + obj->dir];
        anim = attr & 0x7F;
        flip = attr >> 7;
    }
    else
    {
        anim = obj->defaultRecord;
        flip = 0;
    }
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    if (frame != -1)
        sprite_set_anim(sprite, anim, frame, NULL, 0);
    if (sprite->tileJob != NULL)
    {
        s32 width = read_packed_length(sprite->tileJob->src) >> 5;

        if (width > sprite->gfx.bits.tileCount)
            sprite->gfx.bits.tileCount = width;
    }
    sprite->oam.bits.flipX = flip;
    if (obj->spriteSave.valid)
    {
        sprite->priority.bits.prio0 = obj->spriteSave.prio0;
        sprite->priority.bits.prio1 = obj->spriteSave.prio1;
        sprite->flags.bits.mode = obj->spriteSave.mode;
        sprite->flags.bits.animDone = obj->spriteSave.animDone;
        sprite->flags.bits.hold = obj->spriteSave.hold;
        sprite->frameTime = obj->spriteSave.frameTime;
        sprite->animTime = obj->spriteSave.animTime;
        sprite->scaleX = obj->spriteSave.scaleX;
        sprite->scaleY = obj->spriteSave.scaleY;
    }
    else
    {
        sprite->priority.bits.prio1 = 1;
        sprite->priority.bits.prio0 = 1;
    }
    sprite->animSpeed = obj->animSpeed;
    obj->spriteSave.valid = 0;
    if (obj->state == OBJ_STATE_STILL || obj->state == OBJ_STATE_WALK || obj->state == OBJ_STATE_TURN_WALK ||
        obj->state == OBJ_STATE_TURN_STILL)
        sprite->flags.bits.hold = 1;
    obj->sprite = sprite;
    if (!obj->shapeLoaded)
    {
        obj_load_boxes(obj);
        obj->shapeLoaded = 1;
    }
}

/* Gives the object's sprite the graphics of spriteKind. */
void obj_load_sprite(struct FieldObj *obj)
{
    obj->defaultSprite = is_bro_sprite(obj);
    sprite_change(obj->sprite, 0, obj->spriteKind, obj->hasTileMap != 0, -1, -1, -1, obj->spriteExtra);
}

/* Starts animation `record` of the sprite, or the one for the object's direction if it is -1. mode 0: the
 * sprite is new. */
void obj_restart_anim(struct FieldObj *obj, u8 mode, s32 anim, s32 flip)
{
    u8 attr;
    const struct SpriteEntry *entry;

    if (mode == 0)
    {
        obj->entrySprite = palette_anim_find((u32)obj->spriteTable, SPRITE_ID(obj->sprite));
        obj->entryAllocated = 0;
    }
    entry = SPRITE_ENTRY(obj->sprite->banks.bits.bank, obj->sprite->spriteId);

    obj->dirMode = entry->dirMode;
    obj->allDirsDrawn = entry->allDirsDrawn;
    attr = gFrameAttrTable[(obj->dirMode << 4) + (obj->allDirsDrawn << 3) + obj->dir];
    if (anim == -1)
        anim = attr & 0x7F;
    if (flip == -1)
        flip = attr >> 7;
    sprite_set_anim(obj->sprite, anim, mode == 1 ? -1 : 0, NULL, 0);
    if (mode == 1 && obj->sprite->tileJob != NULL)
    {
        s32 width = read_packed_length(obj->sprite->tileJob->src) / 32;

        if (width > obj->sprite->gfx.bits.tileCount)
            obj->sprite->gfx.bits.tileCount = width;
    }
    obj->sprite->oam.bits.flipX = flip;
    if (obj->state == OBJ_STATE_STILL || obj->state == OBJ_STATE_WALK || obj->state == OBJ_STATE_TURN_WALK ||
        obj->state == OBJ_STATE_TURN_STILL)
        obj->sprite->flags.bits.hold = 1;
    obj->sprite->animSpeed = obj->animSpeed;
    if (obj->visible)
    {
        u32 animMode = obj->sprite->flags.bits.mode;

        sprite_enlist(obj->sprite);
        obj->sprite->flags.bits.mode = animMode;
        if (mode != 0 && obj->ownEntry)
            obj_alloc_entry(obj, NO_ENTRY);
    }
    obj_load_boxes(obj);
}

/* Keeps how the sprite looks, for obj_build_sprite after a battle or a menu. */
void obj_save_sprite(struct FieldObj *obj)
{
    SAVE_SPRITE(obj->spriteSave, obj->sprite)
}

/* Turns the object the way it moves and starts its animation again when the direction or the action has
 * changed. */
void obj_refresh_motion(struct FieldObj *obj, u32 force)
{
    s32 reload;
    s32 still;

    if (obj->active && obj->visible && !obj->disabled)
    {
        if (obj->state >= OBJ_STATE_TURN_WALK)
        {
            /* the closest of the drawn directions for each of 16 headings: four of them (dirMode 1), then eight */
            const u8 *closestDirs = gSpriteFacingTable;
            u32 heading = obj->heading >> 4;

            if (obj->dirMode != 1)
                heading += 16;
            FIELD_OBJ_SET(obj, dir, closestDirs[heading]);
        }
        reload = force;
        still = 0;
        switch (obj->state)
        {
        case OBJ_STATE_STILL:
        case OBJ_STATE_PLAY:
        case OBJ_STATE_TURN_PLAY:
            if (obj->dir != obj->prev.dir)
                reload = 1;
            if (obj->state == OBJ_STATE_STILL)
                still = 1;
            break;
        case OBJ_STATE_WALK:
        case OBJ_STATE_TURN_WALK:
        case OBJ_STATE_TURN_STILL:

            if (obj->action != obj->prev.action)
                reload = 1;
            else if (obj->dir != obj->prev.dir)
                reload = 1;
            if (obj->speedX == 0 && obj->speedY == 0)
                still = 1;
            else if (obj->state == OBJ_STATE_TURN_STILL)
                still = 1;
            break;
        }
        if (reload != 0)
        {
            u32 animMode = obj->sprite->flags.bits.mode;

            OBJ_CALL(obj, syncFacing, 1);
            obj->sprite->flags.bits.mode = animMode;
        }
        obj->sprite->flags.bits.hold = still;
    }
}

/* Shows the animation for the object's direction (gFrameAttrTable, as in obj_set_dir_anim). */
void obj_sync_facing(struct FieldObj *obj, u8 force)
{
    u8 anim;
    u32 flip;
    u8 attr;

    if (!obj->dirMode)
    {
        anim = obj->sprite->anim;
        flip = 0;
    }
    else
    {
        /* [dirMode][allDirsDrawn][facing] */
        attr = gFrameAttrTable[(obj->dirMode << 4) + (obj->allDirsDrawn << 3) + obj->dir];
        anim = attr & 0x7F;
        flip = attr >> 7;
    }
    if (obj->sprite->anim != anim || obj->sprite->oam.bits.flipX != flip || force != 0)
    {
        sprite_set_anim(obj->sprite, anim, 0, NULL, 0);
        obj->sprite->oam.bits.flipX = flip;
    }
}

extern const s8 gMovementModeYOffsetTable[];

/* Places the sprite for a camera at (camX, camY). Outside the screen it is taken off the draw list, and most
 * objects stand still (disabled). */
void obj_place_sprite(struct FieldObj *obj, s16 camX, s16 camY, struct FieldObj **objs)
{
    s16 spriteX;
    s16 spriteY;
    u32 mode;

    if (obj->spriteKindIndex == NO_SPRITE_KIND)
        return;
    obj->screenX = TO_PIXELS(obj->posX) - camX;
    obj->screenY = TO_PIXELS(obj->posY - obj->posZ) - camY - gMovementModeYOffsetTable[obj->shadowKind];
    spriteX = obj->screenX + obj->spriteOfsX;
    spriteY = obj->screenY - TO_PIXELS(obj->zOffset) + gMovementModeYOffsetTable[obj->shadowKind] +
              (s16)(obj->spriteOfsY + 1);
    obj->sprite->x = spriteX;
    obj->sprite->y = spriteY;
    obj->sprite->depth = (obj->depthLayer << 12) | (0x800 - TO_PIXELS(obj->posY));
    if ((u32)obj->shadowKind <= 2)
    {
        struct FieldObj *linked = obj->linkIndex >= 0 ? objs[obj->linkIndex] : NULL;

        if (linked != NULL)
            obj->screenZ = TO_PIXELS(linked->zOffset - (obj->posZ - linked->posZ) + linked->boxHeight);
        else
            obj->screenZ = 0;
    }
    else
    {
        obj->screenZ = 0;
    }

    if (obj->type == FIELD_OBJ_BLOCK && obj->u.block.fromMap)
        return;
    if (obj->alwaysOnScreen ||
        (spriteX >= -16 - obj->spriteWidth && spriteX <= obj->spriteWidth + SCREEN_WIDTH + 16 &&
         spriteY <= obj->spriteHeight + SCREEN_HEIGHT + 48 &&
         (obj->screenY <= spriteY || obj->screenY >= -16 - obj->spriteHeight)))
    {
        obj->disabled = 0;
        if (obj->visible && obj->sprite->flags.bits.hidden)
        {
            obj->updateLevels = 1;
            mode = obj->sprite->flags.bits.mode;
            sprite_enlist(obj->sprite);
            obj->sprite->flags.bits.mode = mode;
            if (obj->entry != NO_ENTRY)
                palette_anim_resume(obj->spriteTable, obj->entry);
        }
        return;
    }
    obj->disabled = (u8)obj->activeOffscreen ^ 1;
    if (obj->visible && !obj->sprite->flags.bits.hidden)
    {
        if (obj->entry != NO_ENTRY)
            palette_anim_pause(obj->spriteTable, obj->entry);
        obj->shadow = 0;
        sprite_delist(obj->sprite);
    }
}

/* An object's shadow: offset from the object's place on the floor and its OAM attributes. */
struct OamTemplate
{
    s8 dx;
    u8 dy; /* signed, read as (s8) */
    u16 attr0;
    u16 attr1;
    u16 attr2;
};

extern const struct OamTemplate gOamEntryTemplateTable[];

extern const u8 *const gTablePartRows[];

/* The bottom of the object's box: posZ, moved by zOffset while that is above 0 (or below 0 in two frames
 * running). */
static inline s32 obj_contact_bottom(struct FieldObj *obj)
{
    s32 z = obj->posZ;

    if (obj->zOffset > 0 || (obj->zOffset < 0 && obj->prev.zOffset < 0))
        z += obj->zOffset;
    return z;
}

/* Takes the sprite's priorities from the map: the lower half from the cells the object stands on, the upper
 * half from those behind it. */
void obj_update_priority(struct FieldObj *obj)
{
    u16 width;
    s32 depth;
    s32 x;
    s32 y;
    s32 i;
    s32 last;
    s32 lastY;
    s32 upper;
    s32 lower;

    struct MapTile *tile;

    if (!obj->autoPriority || !obj->visible)
        return;
    if (obj->disabled)
        return;
    if (!obj->updateLevels && obj->posX == obj->prev.posX && obj->posY == obj->prev.posY &&
        obj->posZ == obj->prev.posZ && obj->zOffset == obj->prev.zOffset)
        return;

    width = TO_PIXELS(obj->tileBoxWidth);
    depth = TO_PIXELS(obj->tileBoxDepth);
    if (obj->usesFinalPriority)
    {
        s32 centreX = TO_PIXELS(obj->posX);
        s32 frontY = TO_PIXELS(obj->posY);

        last = (centreX + ((width >> 1) - 1)) / 16;
        lastY = (frontY - depth) / 16;
        for (y = frontY / 16; y >= lastY; y--)
        {
            for (x = (centreX - (width >> 1)) / 16; x <= last; x++)
            {
                tile = field_map_tile_at(obj->map, x, y);
                if (tile->prioFinal)
                {
                    obj->sprite->priority.bits.prio0 = obj->sprite->priority.bits.prio1 =
                        obj->shadowPriority = obj->onUpperFloor ? tile->prioTop : tile->prio;
                    return;
                }
            }
        }
    }

    if (obj->cellX >= 0)
    {
        x = obj->cellX;
        y = obj->cellY;
    }
    else
    {
        x = obj->posX;
        y = obj->posY;
    }
    x = TO_CELL(x);
    y = TO_CELL(y);
    tile = field_map_tile_at(obj->map, x, y);
    if (obj->onUpperFloor)
    {
        obj->shadowPriority = lower = upper = tile->prioTop;
    }
    else
    {
        lower = upper = tile->prio;
        i = TO_CELL(obj->posX - PIXELS(width >> 1));
        last = TO_CELL(obj->posX + PIXELS((width >> 1) - 1));
        for (; i <= last; i++)
        {
            tile = field_map_tile_at(obj->map, i, y);
            if (tile->top == 0 && (u32)tile->prio > lower)
            {
                lower = upper = tile->prio;
                x = i;
                if (tile->prioFinal)
                    break;
            }
        }
        obj->shadowPriority = upper;
        y = TO_CELL(obj->posY);
        last = TO_CELL(obj->posY - obj->zOffset) - 1;
        for (;;)
        {
            y--;
            tile = field_map_tile_at(obj->map, x, y);
            if (lower > tile->prio)
                lower = tile->prio;
            if (y <= last)
                break;
            if (upper > tile->prio)
                upper = tile->prio;
        }
    }
    obj->sprite->priority.bits.prio0 = lower > 0 ? lower : 2;
    obj->sprite->priority.bits.prio1 = upper > 0 ? upper : 2;
    if (obj->shadowPriority < obj->sprite->priority.bits.prio1)
        obj->shadowPriority = obj->sprite->priority.bits.prio1;
    obj->updateLevels = 0;
}

/* Draws the object's shadow on the floor below it, smaller the higher it is, and right behind the object it
 * stands on. Returns the next free OAM node. */
struct OamNode *obj_emit_shadow(struct FieldObj *obj, struct OamNode *node, struct FieldObj **list)
{
    u32 flags = OBJ_FLAGS(obj);
    s16 height;
    struct Sprite *below;
    s32 prio;

    if ((flags & (OBJ_FLAG_ACTIVE | OBJ_FLAG_VISIBLE)) != (OBJ_FLAG_ACTIVE | OBJ_FLAG_VISIBLE) ||
        obj->disabled)
        return node;

    if ((flags & OBJ_SHADOW_KIND) && obj->hasShadow &&
        ((obj->shadowOnGround && obj->zOffset >= 0) ||
         (obj->zOffset > 0 && (((flags << 14) >> 29) > SHADOW_LARGE || obj->standingOn == -1))))
    {
        switch ((u32)obj->shadowKind)
        {
        case SHADOW_SMALL:
        case SHADOW_LARGE:
            height = TO_PIXELS(obj->zOffset) - obj->screenZ;
            if (height <= 10)
                obj->shadow = SHADOW_PIC_SMALL;
            else if (height <= 20)
                obj->shadow = SHADOW_PIC_SMALL + 1;
            else
                obj->shadow = SHADOW_PIC_SMALL + 2;
            if ((OBJ_FLAGS(obj) & OBJ_SHADOW_KIND) == SHADOW_LARGE << 15)
                obj->shadow += SHADOW_PIC_LARGE - SHADOW_PIC_SMALL;
            break;
        case SHADOW_SMALL_FIXED:
            obj->shadow = SHADOW_PIC_SMALL_FIXED;
            break;
        case SHADOW_LARGE_FIXED:
            obj->shadow = SHADOW_PIC_LARGE_FIXED;
            break;
        }
    }
    else
    {
        obj->shadow = 0;
    }

    if (obj->shadow != 0)
    {
        s16 x = gOamEntryTemplateTable[obj->shadow - 1].dx + obj->screenX;
        s16 y = obj->screenY - obj->screenZ + (s8)gOamEntryTemplateTable[obj->shadow - 1].dy;

        if (x >= -16 && x <= SCREEN_WIDTH + 16 && y >= -16 && y <= SCREEN_HEIGHT + 16)
        {
            if (obj->linkIndex >= 0)
                below = list[obj->linkIndex]->sprite;
            else
                below = NULL;
            prio = obj->shadowPriority;
            if (below != NULL)
            {
                if (prio > below->priority.bits.prio0)
                    prio = below->priority.bits.prio0;
                if (prio > below->priority.bits.prio1)
                    prio = below->priority.bits.prio1;
                node->key = below->oamNodes->key - 1;
            }
            else
            {
                node->key = (prio << 30) | 0x3FFFC000;
            }
            node->attr0 = gOamEntryTemplateTable[obj->shadow - 1].attr0 | (y & 0xFF);
            node->attr1 = gOamEntryTemplateTable[obj->shadow - 1].attr1 | (x & 0x1FF);
            node->attr2 = (prio << 10) | 0xF000 | gOamEntryTemplateTable[obj->shadow - 1].attr2;
            node->attr3 = 0;
            node = node->next;
        }
    }
    return node;
}

/* Loads the sizes of the object from gTablePartRows (7 bytes of packed fields for each sprite): its box for
 * other objects, the one for tiles and the sprite's own. Without a table they are 16 x 32 x 8 pixels. The
 * sign extension of boxOfsY tests the value after scaling it, so it never happens. */
void obj_load_boxes(struct FieldObj *obj)
{
    const u8 *row = gTablePartRows[obj->sprite->banks.bits.bank];

    if (row != NULL)
    {
        row += obj->sprite->spriteId * SIZE_ROW_LENGTH;
        obj->boxWidth = PIXELS(ROW_BOX_WIDTH(row));
        obj->boxHeight = PIXELS(ROW_BOX_HEIGHT(row));
        obj->boxDepth = PIXELS(ROW_BOX_DEPTH(row));
        obj->tileBoxWidth = PIXELS(ROW_TILE_BOX_WIDTH(row));
        obj->tileBoxHeight = PIXELS(ROW_TILE_BOX_HEIGHT(row));
        obj->tileBoxDepth = PIXELS(ROW_TILE_BOX_DEPTH(row));
        obj->boxOfsY = PIXELS(ROW_BOX_OFS_Y(row));
        obj->spriteWidth = ROW_SPRITE_WIDTH(row);
        obj->spriteHeight = ROW_SPRITE_HEIGHT(row);
        if (obj->boxOfsY & 0x20)
            obj->boxOfsY |= 0xC0;
    }
    else
    {
        obj->boxWidth = PIXELS(16);
        obj->boxHeight = PIXELS(32);
        obj->boxDepth = PIXELS(8);
        obj->tileBoxWidth = PIXELS(16);
        obj->tileBoxHeight = PIXELS(32);
        obj->tileBoxDepth = PIXELS(8);
        obj->boxOfsY = 0;
        obj->spriteWidth = 16;
        obj->spriteHeight = 32;
    }
    obj->floorBoxWidth = obj->tileBoxWidth;
    obj->floorBoxDepth = obj->tileBoxDepth;
    if (!obj->type)
    {
        obj->floorBoxWidth = obj->tileBoxWidth - PIXELS(8);
        obj->floorBoxDepth = obj->tileBoxDepth - PIXELS(2);
    }
}

/* Sets the size of the object's box for other objects or for tiles, in pixels; 0 takes the one
 * from the table. */
void obj_set_box_size(struct FieldObj *obj, u32 box, u8 width, u8 depth, u8 height)
{
    const u8 *row = gTablePartRows[obj->sprite->banks.bits.bank];

    if (row != NULL)
    {
        row += obj->sprite->spriteId * SIZE_ROW_LENGTH;
        if (box == BOX_FOR_OBJS)
        {
            obj->boxWidth = width ? PIXELS(width) : PIXELS(ROW_BOX_WIDTH(row));
            obj->boxHeight = height ? PIXELS(height) : PIXELS(ROW_BOX_HEIGHT(row));
            obj->boxDepth = depth ? PIXELS(depth) : PIXELS(ROW_BOX_DEPTH(row));
        }
        else
        {
            obj->tileBoxWidth = width ? PIXELS(width) : PIXELS(ROW_TILE_BOX_WIDTH(row));
            obj->tileBoxHeight = height ? PIXELS(height) : PIXELS(ROW_TILE_BOX_HEIGHT(row));
            obj->tileBoxDepth = depth ? PIXELS(depth) : PIXELS(ROW_TILE_BOX_DEPTH(row));
        }
    }
    else if (box == BOX_FOR_OBJS)
    {
        obj->boxWidth = width ? PIXELS(width) : PIXELS(16);
        obj->boxHeight = height ? PIXELS(height) : PIXELS(32);
        obj->boxDepth = depth ? PIXELS(depth) : PIXELS(8);
    }
    else
    {
        obj->tileBoxWidth = width ? PIXELS(width) : PIXELS(16);
        obj->tileBoxHeight = height ? PIXELS(height) : PIXELS(32);
        obj->tileBoxDepth = depth ? PIXELS(depth) : PIXELS(8);
    }
}

/* Carries the object along with the one it stood on in the last frame. */
void obj_ride_platform(struct FieldObj *obj, struct FieldObj **list)
{
    struct FieldObj *platform;
    s32 objLeft;
    s32 platformLeft;
    s32 overlap;
    s32 objY;
    s32 platformY;
    u16 objWidth;
    u16 platformWidth;
    u16 objDepth;
    u16 platformDepth;

    if (!obj->active || obj->disabled || obj->prev.standingOn == -1 || !obj->followsFloor ||
        obj->jumpFrame > 0)
        return;
    if (obj->posZ + obj->zOffset > obj->prev.posZ + obj->prev.zOffset)
        return;
    if (obj->speedZ > 0)
        return;

    platform = list[obj->prev.standingOn];
    if (!platform->active)
        return;

    obj->posX += platform->posX - platform->prev.posX;
    obj->posY += platform->posY - platform->prev.posY;
    obj->posZ = platform->posZ;
    obj->zOffset = platform->zOffset + platform->boxHeight;

    objWidth = obj->boxWidth;
    platformWidth = platform->boxWidth;
    objLeft = obj->posX - (objWidth >> 1);
    platformLeft = platform->posX - (platformWidth >> 1);
    if (platformLeft < objLeft)
        overlap = platformLeft + platformWidth - objLeft;
    else
        overlap = objLeft + objWidth - platformLeft;
    if (overlap <= 0)
        return;

    objDepth = obj->boxDepth;
    platformDepth = platform->boxDepth;
    objY = obj->posY + obj->boxOfsY;
    platformY = platform->posY + platform->boxOfsY;
    if (platformY > objY)
        overlap = objY - (platformY - platformDepth);
    else
        overlap = platformY - (objY - objDepth);
    if (overlap <= 0)
        return;

    if (obj->standingOn == -1)
    {
        obj->standingOn = obj->prev.standingOn;
        obj->jumpFrame = -1;
    }
}

/* Stops the object at those of the list: from the side it is put back, from above it stands on the other,
 * from below it bounces off. The loop ends at the first object that is not touched, although others may
 * follow: the callers with long lists only test the first ones. */
void obj_resolve_contacts(struct FieldObj *obj, struct FieldObj **list, u32 count, u8 buried)
{
    s32 objLeft;
    s32 objPosY;
    s32 objBottom;
    s32 remaining;
    u32 byBros;
    if (!obj->active || obj->disabled)
        return;
    byBros = obj->stoppedByBros;

    if (!(byBros | obj->stoppedByObjs))
        return;
    objLeft = obj->posX - (obj->boxWidth >> 1);
    objPosY = obj->posY;
    objBottom = obj->posZ;
    if ((obj->zOffset > 0) || ((obj->zOffset < 0) && (obj->prev.zOffset < 0)))
        objBottom += obj->zOffset;
    if (obj->stoppedByObjs)
        remaining = count;
    else
        remaining = 2;
    for (; remaining != 0; remaining--, list++)
    {
        struct FieldObj *other = *list;

        if (((((obj->index != other->index) && ((buried == 0) || other->stopsBuried)) && other->active) &&
             ((!other->disabled) || (other->index == obj->prev.standingOn))) &&
            (other->prev.standingOn != obj->index))
        {
            u8 stopsOther;
            u16 otherWidth;
            u16 otherDepth;
            u16 objWidth;
            u16 objDepth;
            u32 otherSide;
            u32 contact;
            u32 otherContact;
            u8 stopsObj;
            u32 side;
            u32 dir;
            s32 otherLeft;
            s32 otherBottom;
            s32 prevFront;
            s32 otherY;
            s32 objCoord; /* first the Y of the box (posY + boxOfsY), later its height in the last frame */
            s32 overlap;
            s32 overlapZ; /* later the prevY of the last frame */
            s32 prevX;
            s32 otherPrevX;
            s32 otherPrevY;
            s32 objOfsY;
            s32 otherOfsY;
            s32 stop;
            if (!other->type)
            {
                stopsObj = obj->stoppedByBros & other->solidToObjs;
                stopsOther = other->stoppedByObjs & obj->solidToBros;
            }
            else
            {
                stopsObj = obj->stoppedByObjs & other->solidToObjs;
                stopsOther = other->stoppedByObjs & obj->solidToObjs;
            }
            if (!stopsObj)
                continue;
            /* do the boxes overlap? */
            otherWidth = other->boxWidth;
            otherLeft = other->posX - (otherWidth >> 1);
            objWidth = obj->boxWidth;
            if (otherLeft < objLeft)
                overlap = (otherLeft + otherWidth) - objLeft;
            else
                overlap = (objLeft + objWidth) - otherLeft;
            if (overlap <= 0)
                break;
            otherOfsY = other->boxOfsY;
            otherDepth = other->boxDepth;
            otherY = other->posY + otherOfsY;
            objOfsY = obj->boxOfsY;
            objDepth = obj->boxDepth;
            objCoord = objPosY + objOfsY;
            if (otherY > objCoord)
                overlap = objCoord - (otherY - otherDepth);
            else
                overlap = otherY - (objCoord - objDepth);
            if (overlap <= 0)
                break;
            overlapZ = objBottom;
            otherBottom = obj_contact_bottom(other);
            if (otherBottom <= overlapZ)
                overlapZ = (otherBottom + other->boxHeight) - overlapZ;
            else
                overlapZ = (overlapZ + obj->boxHeight) - otherBottom;
            if (overlapZ < 0)
                break;
            /* above or below: as it was in the last frame */
            side = 0;
            otherSide = 0;
            contact = 0;
            otherContact = 0;
            if (obj->prev.standingOn == other->index)
            {
                contact = OBJ_BELOW;
                otherContact = OBJ_ABOVE;
            }
            else
            {
                objCoord = obj->prev.posZ + obj->prev.zOffset;
                if ((objCoord + obj->boxHeight) <= otherBottom)
                {
                    contact = OBJ_ABOVE;
                    otherContact = OBJ_BELOW;
                }
                else if (objCoord >= (otherBottom + other->boxHeight))
                {
                    contact = OBJ_BELOW;
                    otherContact = OBJ_ABOVE;
                }
            }
            if (contact == OBJ_BELOW)
            {
                if (obj->prev.standingOn != other->index)
                    obj->zOffset = (obj->zOffset + overlapZ) & ~0xFF;
                obj->linkIndex = other->index;
                obj->standingOn = other->index;
                if (obj->moveHeld)
                    obj_end_jump(obj);
                else if (obj->jumpFrame >= 0)
                {
                    obj->jumpFrame = -1;
                    obj->rising = 0;
                    obj->jumpStartZ = (obj->jumpStartOffset = -1);
                    obj->moveSpeed = obj->savedMoveSpeed;
                }
            }
            else if (contact == OBJ_ABOVE)
            {
                if ((obj->prev.objContact != OBJ_ABOVE) && (other->prev.standingOn != obj->index))
                {
                    obj->zOffset -= overlapZ;
                    if ((obj->jumpFrame >= 0) && (obj->speedZ > 0))
                        obj->speedZ = -obj->speedZ;
                }
            }
            else
            {
                s32 prevY = obj->prev.posY;
                s32 otherPrevFront = other->prev.posY;
                prevX = obj->prev.posX;
                otherPrevX = other->prev.posX;
                overlapZ = prevY;
                otherPrevY = otherPrevFront;
                /* The side: from the direction if both were at the same place. For left and right it is the wrong
                   one. */
                if ((prevX == otherPrevX) && (overlapZ == otherPrevY))
                {
                    dir = (u8)((struct DirHalf *)obj)->dir & 7;
                    if (dir <= DIR8_UP_RIGHT)
                    {
                        side = OBJ_SIDE_UP;
                        otherSide = OBJ_SIDE_DOWN;
                    }
                    else if (dir <= DIR8_RIGHT)
                    {
                        side = OBJ_SIDE_LEFT;
                        otherSide = OBJ_SIDE_RIGHT;
                    }
                    else if (dir <= DIR8_DOWN_LEFT)
                    {
                        side = OBJ_SIDE_DOWN;
                        otherSide = OBJ_SIDE_UP;
                    }
                    else if (dir <= DIR8_LEFT)
                    {
                        side = OBJ_SIDE_RIGHT;
                        otherSide = OBJ_SIDE_LEFT;
                    }
                    else
                    {
                        side = OBJ_SIDE_UP;
                        otherSide = OBJ_SIDE_DOWN;
                    }
                }
                else
                {
                    prevFront = prevY + objOfsY;
                    if (((prevFront - objDepth) < (otherPrevFront += otherOfsY)) &&
                        (prevFront > (otherPrevFront - otherDepth)))
                    {
                        if (prevX < otherPrevX)
                        {
                            side = OBJ_SIDE_RIGHT;
                            otherSide = OBJ_SIDE_LEFT;
                        }
                        else
                        {
                            side = OBJ_SIDE_LEFT;
                            otherSide = OBJ_SIDE_RIGHT;
                        }
                    }
                    else if (overlapZ > otherPrevY)
                    {
                        side = OBJ_SIDE_UP;
                        otherSide = OBJ_SIDE_DOWN;
                    }
                    else
                    {
                        side = OBJ_SIDE_DOWN;
                        otherSide = OBJ_SIDE_UP;
                    }
                }
                /* back to the other's edge, but no further than it came from */
                if (side == OBJ_SIDE_LEFT)
                {
                    if (obj->posX < prevX)
                    {
                        stop = other->posX + ((otherWidth + objWidth) >> 1);
                        if (stop > prevX)
                            stop = prevX;
                        if (stop > obj->posX)
                            obj->posX = stop;
                    }
                }
                else if (side == OBJ_SIDE_RIGHT)
                {
                    if (obj->posX > prevX)
                    {
                        stop = other->posX - ((otherWidth + objWidth) >> 1);
                        if (stop < prevX)
                            stop = prevX;
                        if (stop < obj->posX)
                            obj->posX = stop;
                    }
                }
                else if (side == OBJ_SIDE_UP)
                {
                    if (obj->posY < overlapZ)
                    {
                        stop = other->posY + ((objDepth + otherOfsY) - objOfsY);
                        if (stop > overlapZ)
                            stop = overlapZ;
                        if (stop > obj->posY)
                            obj->posY = stop;
                    }
                }
                else if (obj->posY > overlapZ)
                {
                    stop = other->posY + ((otherOfsY - otherDepth) - objOfsY);
                    if (stop < overlapZ)
                        stop = overlapZ;
                    if (stop < obj->posY)
                        obj->posY = stop;
                }
            }
            if (stopsObj)
            {
                obj->objSides |= side;
                obj->objContact |= contact;
                if (obj->touchedIndex == -1)
                    obj->touchedIndex = other->index;
                if (!other->type)
                    obj->touchedBro = 1;
                else
                    obj->touchedObj = 1;
            }
            if (stopsOther)
            {
                other->objSides |= otherSide;
                other->objContact |= otherContact;
                if (obj->touchedIndex == -1)
                    obj->touchedIndex = other->index;
                other->touchedObj = 1;
            }
        }
    }

    if (obj->objSides && obj->moveMode && obj->moveStopsAtObjs)
    {
        obj_end_move(obj);
        obj_end_jump(obj);
    }
}

/* What obj_stop_at_tiles looks at next: the cells along one edge of the object's box or the one at a corner */
enum TileStep
{
    STEPS_END = -1,
    STEP_BACK,
    STEP_FRONT,
    STEP_LEFT,
    STEP_RIGHT,
    STEP_BACK_LEFT,
    STEP_BACK_RIGHT,
    STEP_FRONT_LEFT,
    STEP_FRONT_RIGHT,
};

/* The steps for each of the eight directions of the move */
extern const s8 gDirStepLists[][4];

/* The axes on which a tile has stopped the object */
#define STOPPED_X (1 << 0)
#define STOPPED_Y (1 << 1)

/* Adds what a slope (`slopes`: the tile has one) rises up to where the object is, to `height`, that of its lower end.
 * `margin` is how far above the object it may be without stopping it. An object that floats sees a step of four
 * pixels. The first one is for cells beside each other (cell i in x), the second one for cells behind each other (cell
 * i in y; `towards`: the slope that rises to the object), the third for one at a corner. */
#define ADD_SLOPE_X(slopes, shape, height, margin)                  \
    if (slopes)                                                     \
    {                                                               \
        if (obj->airborne && !obj->climbsInAir)                     \
            height += PIXELS(4);                                    \
        else if (tile->layers & obj->layers)                        \
            margin = ONE_CELL;                                      \
        else if (CELLS(i) <= obj->posX && CELLS(i + 1) > obj->posX) \
        {                                                           \
            if (shape == TILE_RISES_RIGHT)                          \
                height += IN_CELL(obj->posX);                       \
            else if (shape == TILE_RISES_LEFT)                      \
                height += ONE_CELL - IN_CELL(obj->posX);            \
        }                                                           \
        else                                                        \
            margin = obj->tileBoxWidth >> 1;                        \
    }                                                               \
    else if (tile->layers & obj->layers)                            \
    margin = ONE_CELL

#define ADD_SLOPE_Y(slopes, shape, towards, height, margin)                    \
    if (slopes)                                                                \
    {                                                                          \
        if (obj->airborne && !obj->climbsInAir)                                \
            height += PIXELS(4);                                               \
        else if (tile->layers & obj->layers)                                   \
            margin = ONE_CELL;                                                 \
        else if (CELLS(i) <= obj->posY && CELLS(i + 1) >= (obj->posY & ~0xFF)) \
        {                                                                      \
            if (shape == TILE_RISES_BACK)                                      \
                height += ONE_CELL - IN_CELL(obj->posY);                       \
            else if (shape == towards)                                         \
                height += ONE_CELL;                                            \
        }                                                                      \
        else                                                                   \
            margin = obj->tileBoxDepth;                                        \
    }                                                                          \
    else if (tile->layers & obj->layers)                                       \
    margin = ONE_CELL

#define ADD_SLOPE_CORNER(slopes, height, margin) \
    if (slopes)                                  \
    {                                            \
        if (obj->airborne && !obj->climbsInAir)  \
            height += PIXELS(4);                 \
        else if (tile->layers & obj->layers)     \
            margin = ONE_CELL;                   \
    }                                            \
    else if (tile->layers & obj->layers)         \
    margin = ONE_CELL

/* The floor of the tile is higher than the object was and is, or it is a hard one. */
#define FLOOR_STOPS(margin)                                                                \
    ((floor - margin > obj->prev.posZ && floor - margin > bottom) ||                       \
     (!obj->passesHardFloor && floor == obj->prev.posZ && tile->floorSlope == TILE_HARD && \
      tile->kind == TILE_KIND_HARD))

/* The block above the floor is as high as the object. */
#define BLOCK_STOPS(margin)                                                                          \
    ((blockBottom >= 0 && blockBottom < top && blockTop - margin > bottom && blockBottom < oldTop && \
      blockTop - margin > obj->prev.posZ) ||                                                         \
     (!obj->passesHardFloor && blockTop == obj->prev.posZ && tile->kind == TILE_KIND_HARD &&         \
      tile->blockShape == TILE_HARD))

/* Ledges stop everything but the objects that may pass them. */
#define LEDGE_STOPS(tile) (obj->passesLedges || (tile->kind != 5 && tile->kind != 7))

/* An object that floats does not leave the floor it is above. */
#define FLOATS_OVER_EDGE \
    (obj->airborne && floor < obj->prev.posZ && !(obj->climbsInAir && tile->layers & obj->layers))

/* The object was or is between two x or y. */
#define CROSSES_X(x0, x1) ((x0 < oldRight && x1 > left) || (x1 > oldLeft && x0 < right))
#define CROSSES_Y(y0, y1) ((y0 < oldFront && y1 > back) || (y1 > oldBack && y0 < front))

/* Where the object has to be so that an edge of its box is at x or y */
#define X_FOR_LEFT(x) ((x) + (obj->tileBoxWidth >> 1))
#define X_FOR_RIGHT(x) ((x) - (obj->tileBoxWidth >> 1))
#define Y_FOR_BACK(y) ((y) + (obj->tileBoxDepth - ONE_PIXEL))
#define Y_FOR_FRONT(y) ((y) - ONE_PIXEL)

#define STOP_AT(axis, side) \
    stopped |= axis;        \
    obj->hitTile = tile;    \
    obj->tileSides |= side

#define STOP_BACK_AT(y)                  \
    {                                    \
        stopY = Y_FOR_BACK(y);           \
        STOP_AT(STOPPED_Y, OBJ_SIDE_UP); \
    }
#define STOP_FRONT_AT(y)                   \
    {                                      \
        stopY = Y_FOR_FRONT(y);            \
        STOP_AT(STOPPED_Y, OBJ_SIDE_DOWN); \
    }
#define STOP_LEFT_AT(x)                    \
    {                                      \
        stopX = X_FOR_LEFT(x);             \
        STOP_AT(STOPPED_X, OBJ_SIDE_LEFT); \
    }
#define STOP_RIGHT_AT(x)                    \
    {                                       \
        stopX = X_FOR_RIGHT(x);             \
        STOP_AT(STOPPED_X, OBJ_SIDE_RIGHT); \
    }

/* A corner of the object's box is in the solid half of a cell that is cut slantwise: it goes to the slant, half of the
 * way in x and half in y. SLIDE_BACK_AT_LEFT: the object moves to the back, its left corner is in the block. */
#define SLIDE(x, y, side)            \
    stopX = x;                       \
    stopY = y;                       \
    stopped = STOPPED_X | STOPPED_Y; \
    obj->hitTile = tile;             \
    obj->tileSides |= side

#define SLIDE_BACK_AT_LEFT()                                                                         \
    if (y1 - back - (left - x0) > 0)                                                                 \
    {                                                                                                \
        s32 inX = left - x0;                                                                         \
        s32 y0 = y1 - ONE_CELL;                                                                      \
        s32 inY = back - y0;                                                                         \
                                                                                                     \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + x0 + (obj->tileBoxWidth >> 1),                      \
              inY + (ONE_CELL - inY - inX) / 2 + y0 + (obj->tileBoxDepth - ONE_PIXEL), OBJ_SIDE_UP); \
    }
#define SLIDE_BACK_AT_RIGHT()                                                             \
    if (y1 - back - (x1 - right) > 0)                                                     \
    {                                                                                     \
        s32 y0 = y1 - ONE_CELL;                                                           \
        s32 inX = right - x0;                                                             \
        s32 inY = back - y0;                                                              \
                                                                                          \
        SLIDE(inY + (inX - inY) / 2 + x0 - (obj->tileBoxWidth >> 1),                      \
              inX + (inY - inX) / 2 + y0 + (obj->tileBoxDepth - ONE_PIXEL), OBJ_SIDE_UP); \
    }
#define SLIDE_FRONT_AT_LEFT()                                                                                \
    if ((front - y0) - (left - x0) > 0)                                                                      \
    {                                                                                                        \
        s32 inY = front - y0;                                                                                \
        s32 inX = left - x0;                                                                                 \
                                                                                                             \
        SLIDE(inY + (inX - inY) / 2 + x0 + (obj->tileBoxWidth >> 1), inX + (inY - inX) / 2 + y0 - ONE_PIXEL, \
              OBJ_SIDE_DOWN);                                                                                \
    }
#define SLIDE_FRONT_AT_RIGHT()                                                   \
    if ((front - y0) - (x1 - right) > 0)                                         \
    {                                                                            \
        s32 inY = front - y0;                                                    \
        s32 inX = right - x0;                                                    \
                                                                                 \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + x0 - (obj->tileBoxWidth >> 1),  \
              inY + (ONE_CELL - inY - inX) / 2 + y0 - ONE_PIXEL, OBJ_SIDE_DOWN); \
    }
#define SLIDE_LEFT_AT_BACK()                                                                           \
    if ((x1 - left) - (back - y0) > 0)                                                                 \
    {                                                                                                  \
        s32 inY = back - y0;                                                                           \
        s32 x0 = x1 - ONE_CELL;                                                                        \
        s32 inX = left - x0;                                                                           \
                                                                                                       \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + (obj->tileBoxWidth >> 1) + x0,                        \
              inY + (ONE_CELL - inY - inX) / 2 + (obj->tileBoxDepth - ONE_PIXEL) + y0, OBJ_SIDE_LEFT); \
    }
#define SLIDE_LEFT_AT_FRONT()                                                                                \
    if ((x1 - left) - (y1 - front) > 0)                                                                      \
    {                                                                                                        \
        s32 x0 = x1 - ONE_CELL;                                                                              \
        s32 inX = left - x0;                                                                                 \
        s32 inY = front - y0;                                                                                \
                                                                                                             \
        SLIDE(inY + (inX - inY) / 2 + x0 + (obj->tileBoxWidth >> 1), inX + (inY - inX) / 2 + y0 - ONE_PIXEL, \
              OBJ_SIDE_LEFT);                                                                                \
    }
#define SLIDE_RIGHT_AT_BACK()                                                                \
    if ((right - x0) - (back - y0) > 0)                                                      \
    {                                                                                        \
        s32 inX = right - x0;                                                                \
        s32 inY = back - y0;                                                                 \
                                                                                             \
        SLIDE(inY + (inX - inY) / 2 + x0 - (obj->tileBoxWidth >> 1),                         \
              inX + (inY - inX) / 2 + y0 + (obj->tileBoxDepth - ONE_PIXEL), OBJ_SIDE_RIGHT); \
    }
#define SLIDE_RIGHT_AT_FRONT()                                                    \
    if ((right - x0) - (y1 - front) > 0)                                          \
    {                                                                             \
        s32 inX = right - x0;                                                     \
        s32 inY = front - y0;                                                     \
                                                                                  \
        SLIDE(inX + (ONE_CELL - inX - inY) / 2 + x0 - (obj->tileBoxWidth >> 1),   \
              inY + (ONE_CELL - inY - inX) / 2 + y0 - ONE_PIXEL, OBJ_SIDE_RIGHT); \
    }

/* The cell (col, row) at a corner of the box; only its y stops the object. */
#define STOP_AT_CORNER_CELL(touches, stop)                                                    \
    tile = obj_tile_heights(obj, col, row, &floor, &blockBottom, &blockTop);                  \
    margin = 0;                                                                               \
    ADD_SLOPE_CORNER(tile->floorSlope > 3u, floor, margin);                                   \
    if (floor - margin > obj->prev.posZ && floor - margin > bottom && touches)                \
    {                                                                                         \
        stop;                                                                                 \
    }                                                                                         \
    else if (obj->usesUpperFloor)                                                             \
    {                                                                                         \
        margin = 0;                                                                           \
        ADD_SLOPE_CORNER(BLOCK_SLOPES(tile), blockTop, margin);                               \
        if (blockBottom >= 0 && blockBottom < oldTop && blockTop - margin > obj->prev.posZ && \
            blockBottom < top && blockTop - margin > bottom && touches)                       \
        {                                                                                     \
            stop;                                                                             \
        }                                                                                     \
    }

/* The angle of the object's last step, -1 without one */
static inline s32 move_angle(struct FieldObj *obj)
{
    if (obj->posY == obj->prev.posY && obj->posX == obj->prev.posX)
        return -1;
    return arc_tan2(obj->prev.posY - obj->posY, obj->posX - obj->prev.posX);
}

/* One of the eight directions for an angle: the odd ones for everything that is not along an axis */
static inline s32 to_dir8(s32 angle)
{
    s32 dir = angle >> 13;

    if (angle & 0x3FFF)
        dir |= 1;
    return dir;
}

/* Stops the object at the tiles it has run into since the last frame, or lets it slide along slanted corners, and
 * notes the sides in tileSides, which it returns. The first pass takes the cells the box was in (parts of a cell can be
 * solid), the second one those beyond. old*: the edges of the box in the last frame. */
u32 obj_stop_at_tiles(struct FieldObj *obj)
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 dir;
    s32 oldLeft;
    s32 oldRight;
    s32 oldBack;
    s32 oldFront;
    s32 oldTop;
    s32 left;
    s32 right;
    s32 back;
    s32 front;
    s32 bottom;
    s32 top;
    u32 height;
    s32 z;

    u32 floats;
    s32 i;

    if (obj->active && !obj->disabled && obj->stoppedByTiles)
    {
        if (obj->posX != obj->prev.posX || obj->posY != obj->prev.posY)
        {
            dir = move_angle(obj);
            if (dir != -1)
            {
                s32 pass;
                const s8 *steps;
                s32 stopX;
                s32 stopY;
                u32 stopped;
                s32 step;
                u32 boxWidth = obj->tileBoxWidth;
                u32 halfWidth = boxWidth >> 1;

                oldLeft = obj->prev.posX - halfWidth;
                oldRight = oldLeft + boxWidth;
                oldBack = obj->prev.posY - (obj->tileBoxDepth - ONE_PIXEL);
                oldFront = obj->prev.posY + ONE_PIXEL;
                z = obj->prev.posZ;
                floats = obj->airborne << 5; /* only 0 or not */
                height = obj->tileBoxHeight;
                oldTop = z + obj->prev.zOffset + height;
                left = obj->posX - halfWidth;
                right = left + boxWidth;
                back = obj->posY - (obj->tileBoxDepth - ONE_PIXEL);
                front = back + obj->tileBoxDepth;
                bottom = obj->posZ;
                if (!floats)
                    bottom += obj->zOffset;
                top = bottom + height;
                obj->hitTile = NULL;
                dir = to_dir8(dir);

                for (pass = 0; pass < 2; pass++)
                {
                    steps = gDirStepLists[dir];
                    for (;;)
                    {
                        stopX = obj->posX;
                        stopY = obj->posY;
                        stopped = 0;
                        step = *steps++;
                        if (step > STEP_RIGHT && (pass == 0 || HIT_TILE(obj)))
                            break;
                        switch (step)
                        {
                        case STEP_BACK:
                        {
                            s32 row;
                            s32 end;
                            struct MapTile *tile;
                            s32 margin;
                            s32 x0;
                            s32 x1;
                            s32 y1;
                            s32 ok;

                            i = TO_CELL(oldLeft);
                            row = TO_CELL(oldBack) - pass;
                            end = TO_CELL(oldRight - 1);
                            for (; i <= end; i++)
                            {
                                tile = obj_tile_heights(obj, i, row, &floor, &blockBottom, &blockTop);
                                if (pass != 0)
                                {
                                    margin = 0;
                                    ADD_SLOPE_X(tile->floorSlope > 3u, tile->floorSlope, floor, margin);
                                    if (FLOOR_STOPS(margin))
                                    {
                                        s32 edge = CELLS(row + 1);

                                        if (edge > back)
                                        {
                                            STOP_BACK_AT(edge);
                                            break;
                                        }
                                    }
                                }
                                if (obj->usesUpperFloor)
                                {
                                    margin = 0;
                                    if (pass != 0)
                                    {
                                        ADD_SLOPE_X(BLOCK_SLOPES(tile), tile->blockShape, blockTop, margin);
                                    }
                                    if ((pass != 0 || tile->blockShape >= BLOCK_BACK_HALF) &&
                                        BLOCK_STOPS(margin))
                                    {
                                        x0 = CELLS(i);
                                        x1 = CELLS(i + 1);
                                        y1 = CELLS(row + 1);
                                        if (tile->blockShape == BLOCK_BACK_LEFT && i == TO_CELL(oldLeft))
                                        {
                                            SLIDE_BACK_AT_LEFT();
                                        }
                                        else if (tile->blockShape == BLOCK_BACK_RIGHT && i == end)
                                        {
                                            SLIDE_BACK_AT_RIGHT();
                                        }
                                        else if (LEDGE_STOPS(tile))
                                        {
                                            ok = pass;
                                            switch ((u32)tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                y1 -= ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            case BLOCK_FRONT_HALF:
                                                break;
                                            case BLOCK_RIGHT_HALF:
                                                x0 += ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            case BLOCK_LEFT_HALF:
                                                x1 -= ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            }
                                            if (ok && CROSSES_X(x0, x1) && y1 <= oldBack && y1 > back)
                                            {
                                                STOP_BACK_AT(y1);
                                            }
                                        }
                                    }
                                }
                                if (FLOATS_OVER_EDGE)
                                {
                                    if (blockBottom == NO_HEIGHT || blockTop != obj->prev.posZ)
                                    {
                                        s32 edge = CELLS(row + 1);

                                        if (edge > back)
                                        {
                                            STOP_BACK_AT(edge);
                                            break;
                                        }
                                    }
                                    else if (obj->usesUpperFloor)
                                    {
                                        x0 = CELLS(i);
                                        x1 = CELLS(i + 1);
                                        y1 = CELLS(row + 1);
                                        if (tile->blockShape == BLOCK_FRONT_RIGHT && i == TO_CELL(oldLeft))
                                        {
                                            SLIDE_BACK_AT_LEFT();
                                        }
                                        else if (tile->blockShape == BLOCK_FRONT_LEFT && i == end)
                                        {
                                            SLIDE_BACK_AT_RIGHT();
                                        }
                                        else
                                        {
                                            switch ((u32)tile->blockShape)
                                            {
                                            case BLOCK_FRONT_HALF:
                                                y1 -= ONE_CELL / 2;
                                                break;
                                            case BLOCK_RIGHT_HALF:
                                                x1 -= ONE_CELL / 2;
                                                break;
                                            case BLOCK_LEFT_HALF:
                                                x0 += ONE_CELL / 2;
                                                break;
                                            default:
                                                continue;
                                            }
                                            if (CROSSES_X(x0, x1) && y1 <= oldBack && y1 > back)
                                            {
                                                STOP_BACK_AT(y1);
                                            }
                                        }
                                    }
                                }
                            }
                            break;
                        }
                        case STEP_FRONT:
                        {
                            s32 row;
                            s32 end;
                            struct MapTile *tile;
                            s32 margin;
                            s32 x0;
                            s32 x1;
                            s32 y0;
                            s32 ok;

                            i = TO_CELL(oldLeft);
                            row = TO_CELL(oldFront - 1) + pass;
                            end = TO_CELL(oldRight - 1);
                            for (; i <= end; i++)
                            {
                                tile = obj_tile_heights(obj, i, row, &floor, &blockBottom, &blockTop);
                                if (pass != 0)
                                {
                                    margin = 0;
                                    ADD_SLOPE_X(tile->floorSlope > 3u, tile->floorSlope, floor, margin);
                                    if (FLOOR_STOPS(margin))
                                    {
                                        s32 edge = CELLS(row);
                                        if (edge < front)
                                        {
                                            STOP_FRONT_AT(edge);
                                            break;
                                        }
                                    }
                                }
                                if (obj->usesUpperFloor)
                                {
                                    margin = 0;
                                    if (pass != 0)
                                    {
                                        ADD_SLOPE_X(BLOCK_SLOPES(tile), tile->blockShape, blockTop, margin);
                                    }
                                    if ((pass != 0 || tile->blockShape >= BLOCK_BACK_HALF) &&
                                        BLOCK_STOPS(margin))
                                    {
                                        x0 = CELLS(i);
                                        x1 = CELLS(i + 1);
                                        y0 = CELLS(row);
                                        if (tile->blockShape == BLOCK_FRONT_LEFT && i == TO_CELL(oldLeft))
                                        {
                                            SLIDE_FRONT_AT_LEFT();
                                        }
                                        else if (tile->blockShape == BLOCK_FRONT_RIGHT && i == end)
                                        {
                                            SLIDE_FRONT_AT_RIGHT();
                                        }
                                        else if (LEDGE_STOPS(tile))
                                        {
                                            ok = pass;
                                            switch ((u32)tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                break;
                                            case BLOCK_FRONT_HALF:
                                                y0 += ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            case BLOCK_RIGHT_HALF:
                                                x0 += ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            case BLOCK_LEFT_HALF:
                                                x1 -= ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            }
                                            if (ok && CROSSES_X(x0, x1) && y0 >= oldFront && y0 < front)
                                            {
                                                STOP_FRONT_AT(y0);
                                            }
                                        }
                                    }
                                }
                                if (FLOATS_OVER_EDGE)
                                {
                                    if (blockBottom == NO_HEIGHT || blockTop != obj->prev.posZ)
                                    {
                                        s32 edge = CELLS(row);
                                        if (edge < front)
                                        {
                                            STOP_FRONT_AT(edge);
                                            break;
                                        }
                                    }
                                    else if (obj->usesUpperFloor)
                                    {
                                        x0 = CELLS(i);
                                        x1 = CELLS(i + 1);
                                        y0 = CELLS(row);
                                        if (tile->blockShape == BLOCK_BACK_RIGHT && i == TO_CELL(oldLeft))
                                        {
                                            SLIDE_FRONT_AT_LEFT();
                                        }
                                        else if (tile->blockShape == BLOCK_BACK_LEFT && i == end)
                                        {
                                            SLIDE_FRONT_AT_RIGHT();
                                        }
                                        else
                                        {
                                            switch ((u32)tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                y0 += ONE_CELL / 2;
                                                break;
                                            case BLOCK_RIGHT_HALF:
                                                x1 -= ONE_CELL / 2;
                                                break;
                                            case BLOCK_LEFT_HALF:
                                                x0 += ONE_CELL / 2;
                                                break;
                                            default:
                                                continue;
                                            }
                                            if (CROSSES_X(x0, x1) && y0 >= oldFront && y0 < front)
                                            {
                                                STOP_FRONT_AT(y0);
                                            }
                                        }
                                    }
                                }
                            }
                            break;
                        }
                        case STEP_LEFT:
                        {
                            s32 col = TO_CELL(oldLeft) - pass;
                            s32 end;
                            struct MapTile *tile;
                            s32 margin;
                            s32 x1;
                            s32 y0;
                            s32 y1;
                            s32 ok;

                            i = TO_CELL(oldBack);
                            end = TO_CELL(oldFront - 1);
                            for (; i <= end; i++)
                            {
                                tile = obj_tile_heights(obj, col, i, &floor, &blockBottom, &blockTop);
                                if (pass != 0)
                                {
                                    margin = 0;
                                    ADD_SLOPE_Y(tile->floorSlope > 3u, tile->floorSlope, TILE_RISES_RIGHT,
                                                floor, margin);
                                    if (FLOOR_STOPS(margin))
                                    {
                                        s32 edge = CELLS(col + 1);
                                        if (edge > left)
                                        {
                                            STOP_LEFT_AT(edge);
                                            break;
                                        }
                                    }
                                }
                                if (obj->usesUpperFloor)
                                {
                                    margin = 0;
                                    if (pass != 0)
                                    {
                                        ADD_SLOPE_Y(BLOCK_SLOPES(tile), tile->blockShape, TILE_RISES_RIGHT,
                                                    blockTop, margin);
                                    }
                                    if ((pass != 0 || tile->blockShape >= BLOCK_BACK_HALF) &&
                                        BLOCK_STOPS(margin))
                                    {
                                        y0 = CELLS(i);
                                        y1 = CELLS(i + 1);
                                        x1 = CELLS(col + 1);
                                        if (tile->blockShape == BLOCK_BACK_LEFT && i == TO_CELL(oldBack))
                                        {
                                            SLIDE_LEFT_AT_BACK();
                                        }
                                        else if (tile->blockShape == BLOCK_FRONT_LEFT && i == end)
                                        {
                                            SLIDE_LEFT_AT_FRONT();
                                        }
                                        else if (LEDGE_STOPS(tile))
                                        {
                                            ok = pass;
                                            switch ((u32)tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                y1 -= ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            case BLOCK_FRONT_HALF:
                                                y0 += ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            case BLOCK_RIGHT_HALF:
                                                break;
                                            case BLOCK_LEFT_HALF:
                                                x1 -= ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            }
                                            if (ok && CROSSES_Y(y0, y1) && x1 <= oldLeft && x1 > left)
                                            {
                                                STOP_LEFT_AT(x1);
                                            }
                                        }
                                    }
                                }
                                if (FLOATS_OVER_EDGE)
                                {
                                    if (blockBottom == NO_HEIGHT || blockTop != obj->prev.posZ)
                                    {
                                        s32 edge = CELLS(col + 1);
                                        if (edge > left)
                                        {
                                            STOP_LEFT_AT(edge);
                                            break;
                                        }
                                    }
                                    else if (obj->usesUpperFloor)
                                    {
                                        y0 = CELLS(i);
                                        y1 = CELLS(i + 1);
                                        x1 = CELLS(col + 1);
                                        if (tile->blockShape == BLOCK_FRONT_RIGHT && i == TO_CELL(oldBack))
                                        {
                                            SLIDE_LEFT_AT_BACK();
                                        }
                                        else if (tile->blockShape == BLOCK_BACK_RIGHT && i == end)
                                        {
                                            SLIDE_LEFT_AT_FRONT();
                                        }
                                        else
                                        {
                                            switch ((u32)tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                y0 += ONE_CELL / 2;
                                                break;
                                            case BLOCK_FRONT_HALF:
                                                y1 -= ONE_CELL / 2;
                                                break;
                                            case BLOCK_RIGHT_HALF:
                                                x1 -= ONE_CELL / 2;
                                                break;
                                            default:
                                                continue;
                                            }
                                            if (CROSSES_Y(y0, y1) && x1 <= oldLeft && x1 > left)
                                            {
                                                STOP_LEFT_AT(x1);
                                            }
                                        }
                                    }
                                }
                            }
                            break;
                        }
                        case STEP_RIGHT:
                        {
                            s32 col = TO_CELL(oldRight - 1) + pass;
                            s32 end;
                            struct MapTile *tile;
                            s32 margin;
                            s32 x0;
                            s32 y0;
                            s32 y1;
                            s32 ok;

                            i = TO_CELL(oldBack);
                            end = TO_CELL(oldFront - 1);
                            for (; i <= end; i++)
                            {
                                tile = obj_tile_heights(obj, col, i, &floor, &blockBottom, &blockTop);
                                if (pass != 0)
                                {
                                    margin = 0;
                                    ADD_SLOPE_Y(tile->floorSlope > 3u, tile->floorSlope, TILE_RISES_LEFT,
                                                floor, margin);
                                    if (FLOOR_STOPS(margin))
                                    {
                                        s32 edge = CELLS(col);
                                        if (edge < right)
                                        {
                                            STOP_RIGHT_AT(edge);
                                            break;
                                        }
                                    }
                                }
                                if (obj->usesUpperFloor)
                                {
                                    margin = 0;
                                    if (pass != 0)
                                    {
                                        ADD_SLOPE_Y(BLOCK_SLOPES(tile), tile->blockShape, TILE_RISES_LEFT,
                                                    blockTop, margin);
                                    }
                                    if ((pass != 0 || tile->blockShape >= BLOCK_BACK_HALF) &&
                                        BLOCK_STOPS(margin))
                                    {
                                        y0 = CELLS(i);
                                        y1 = CELLS(i + 1);
                                        x0 = CELLS(col);
                                        if (tile->blockShape == BLOCK_BACK_RIGHT && i == TO_CELL(oldBack))
                                        {
                                            SLIDE_RIGHT_AT_BACK();
                                        }
                                        else if (tile->blockShape == BLOCK_FRONT_RIGHT && i == end)
                                        {
                                            SLIDE_RIGHT_AT_FRONT();
                                        }
                                        else if (LEDGE_STOPS(tile))
                                        {
                                            ok = pass;
                                            switch ((u32)tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                y1 -= ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            case BLOCK_FRONT_HALF:
                                                y0 += ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            case BLOCK_RIGHT_HALF:
                                                x0 += ONE_CELL / 2;
                                                ok = 1;
                                                break;
                                            case BLOCK_LEFT_HALF:
                                                break;
                                            }
                                            if (ok && CROSSES_Y(y0, y1) && x0 >= oldRight && x0 < right)
                                            {
                                                STOP_RIGHT_AT(x0);
                                            }
                                        }
                                    }
                                }
                                if (FLOATS_OVER_EDGE)
                                {
                                    if (blockBottom == NO_HEIGHT || blockTop != obj->prev.posZ)
                                    {
                                        s32 edge = CELLS(col);
                                        if (edge < right)
                                        {
                                            STOP_RIGHT_AT(edge);
                                            break;
                                        }
                                    }
                                    else if (obj->usesUpperFloor)
                                    {
                                        y0 = CELLS(i);
                                        y1 = CELLS(i + 1);
                                        x0 = CELLS(col);
                                        if (tile->blockShape == BLOCK_FRONT_LEFT && i == TO_CELL(oldBack))
                                        {
                                            SLIDE_RIGHT_AT_BACK();
                                        }
                                        else if (tile->blockShape == BLOCK_BACK_LEFT && i == end)
                                        {
                                            SLIDE_RIGHT_AT_FRONT();
                                        }
                                        else
                                        {
                                            switch ((u32)tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                y0 += ONE_CELL / 2;
                                                break;
                                            case BLOCK_FRONT_HALF:
                                                y1 -= ONE_CELL / 2;
                                                break;
                                            case BLOCK_LEFT_HALF:
                                                x0 += ONE_CELL / 2;
                                                break;
                                            default:
                                                continue;
                                            }
                                            if (CROSSES_Y(y0, y1) && x0 >= oldRight && x0 < right)
                                            {
                                                STOP_RIGHT_AT(x0);
                                            }
                                        }
                                    }
                                }
                            }
                            break;
                        }
                        case STEP_BACK_LEFT:
                        {
                            s32 col = TO_CELL(oldLeft) - 1;
                            s32 row = TO_CELL(oldBack) - 1;
                            struct MapTile *tile;
                            s32 margin;

                            if (CELLS(col + 1) > left && CELLS(row + 1) > back)
                            {
                                STOP_AT_CORNER_CELL(CELLS(row + 1) > back, STOP_BACK_AT(CELLS(row + 1)));
                            }
                            break;
                        }
                        case STEP_BACK_RIGHT:
                        {
                            s32 col = TO_CELL(oldRight - ONE_PIXEL) + 1;
                            struct MapTile *tile;
                            s32 margin;
                            s32 row = TO_CELL(oldBack) - 1;

                            if (CELLS(col) < right && CELLS(row + 1) > back)
                            {
                                STOP_AT_CORNER_CELL(CELLS(row + 1) > back, STOP_BACK_AT(CELLS(row + 1)));
                            }
                            break;
                        }
                        case STEP_FRONT_LEFT:
                        {
                            s32 col = TO_CELL(oldLeft) - 1;
                            s32 row = TO_CELL(oldFront - ONE_PIXEL) + 1;
                            struct MapTile *tile;
                            s32 margin;

                            if (CELLS(col + 1) > left && CELLS(row) < front)
                            {
                                STOP_AT_CORNER_CELL(CELLS(row) < front, STOP_FRONT_AT(CELLS(row)));
                            }
                            break;
                        }
                        case STEP_FRONT_RIGHT:
                        {
                            s32 col = TO_CELL(oldRight - ONE_PIXEL) + 1;
                            struct MapTile *tile;
                            s32 margin;
                            s32 row = TO_CELL(oldFront - ONE_PIXEL) + 1;

                            if (CELLS(col) < right && CELLS(row) < front)
                            {
                                STOP_AT_CORNER_CELL(CELLS(row) < front, STOP_FRONT_AT(CELLS(row)));
                            }
                            break;
                        }
                        }
                        if (stopped & STOPPED_X)
                        {
                            u32 width;

                            obj->posX = stopX;
                            width = obj->tileBoxWidth;
                            left = stopX - (width >> 1);
                            right = left + width;
                        }
                        if (stopped & STOPPED_Y)
                        {
                            obj->posY = stopY;
                            back = stopY - (obj->tileBoxDepth - ONE_PIXEL);
                            front = back + obj->tileBoxDepth;
                        }
                        if (*steps == STEPS_END)
                            break;
                    }
                }
                if (HIT_TILE(obj) && obj->moveMode && obj->moveStopsAtTiles)
                    obj_end_move(obj);
            }
        }
    }
    return obj->tileSides;
}
