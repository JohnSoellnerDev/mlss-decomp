/* Field object class: constructor, jumps and motion, sprite refresh, screen placement, contacts
 * and the step toward a goal. */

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

/* The bit fields obj_resolve_contacts uses, laid over a FieldObj. */
struct ContactBits
{
    u8 b0 : 1;
    u8 stage : 1;
    u8 running : 1;
    u8 : 4;
    u8 linked : 1;
    u8 filler1[0x24 - 0x1];
    u16 dir : 3; /* dir24: facing, 0-7 */
    u16 sides : 4; /* sides blocked this frame: 1, 2, 4, 8 */
    u16 kind : 2; /* 1 stands under, 2 stands on another object */
    u16 rest24 : 7;
    u8 filler26[0x20C - 0x26];
    u32 active : 1; /* flags20C bit 0 */
    u32 unk20C_1 : 4;
    u32 pushesLow : 1; /* bit 5: pushes objects whose flags20E & 0x38 is clear */
    u32 blockedLow : 1; /* bit 6 */
    u32 unk20C_7 : 1;
    u32 blocked : 1; /* flags20D bit 0 */
    u32 pushes : 1; /* flags20D bit 1 */
    u32 unk20D_2 : 22;
    u32 unk210 : 29;
    u32 change213_5 : 1; /* change213 bit 5, cleared when it lands on another object */
    u32 unk213_6 : 2;
};

struct Flags213Dirty
{
    u8 bit0 : 1;
    u8 dirty : 4;
    u8 hi3 : 3;
};

extern const u8 gSpriteFacingTable[];

/* Constructor of a field object (0x33C bytes): installs the base class's vtable, sets the
 * default flags, ids and motion parameters, then loads entry `index` of object def `def`
 * into it unless `def` is -1. */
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
    obj->state = 3;
    obj->depthLayer = 0xE;
    obj->unk216_1 = 1;
    obj->dirMode = 0;
    obj->cellX = -1;
    obj->cellY = -1;
    obj->linkIndex = -1;
    obj->animSpeed = 0x10;
    obj->shadow = 0;
    obj->entrySprite = 0xFFFF;
    obj->entry = 0xFF;
    obj->savedGravity = -1;
    obj_set_motion_params(obj, 0x200, 0x200, 0x52C, 0x75);
    if (def != -1)
    {
        load_object_def(def, index, obj);
    }
    return obj;
}

/* Unless disabled is set, copies the field object's sprite block with cpu_set, works out which
 * of its four tracked values changed (bit 0: tgtX/posX, bit 1: tgtY/posY, bit 2: unk3C/posZ,
 * bit 3: unk40/zOffset) into flags213's dirty field, and copies the sub-object's position to
 * prevSpriteX/prevSpriteY. */
void obj_refresh_dirty(struct FieldObj *obj)
{
    s32 dirty;

    if (!obj->disabled)
    {
        CpuCopy32(obj, &obj->prev, 0x28);
        dirty = obj->prev.posX != obj->posX;
        if (obj->prev.posY != obj->posY)
        {
            dirty |= 2;
        }
        if (obj->prev.posZ != obj->posZ)
        {
            dirty |= 4;
        }
        if (obj->prev.zOffset != obj->zOffset)
        {
            dirty |= 8;
        }
        ((struct Flags213Dirty *)&FIELD_OBJ_BYTE(obj, 0x213))->dirty = dirty & 0xF;
        obj->prevSpriteX = obj->sprite->x;
        obj->prevSpriteY = obj->sprite->y;
    }
}

/* Starts a jump: height is in pixels (-1: the default jump velocity, 0: none, 30: velocity 0x52C,
   otherwise the starting speed that just reaches that height at this gravity), gravity -1 takes the
   default gravity and airSpeed -1 the default air speed; the walking speed is saved for the landing. */
void motion_obj_set_move_target(struct FieldObj *obj, s32 height, s32 gravity, s32 airSpeed)
{
    s32 *pGravity;
    s32 vel;
    s32 dist;
    s32 rising;

    pGravity = &obj->gravity;
    if (gravity == -1)
        *pGravity = obj->defaultGravity;
    else
        *pGravity = gravity;
    if (height == -1)
        obj->jumpSpeed = obj->speedZ = obj->defaultJumpSpeed;
    else if (height == 0)
        obj->jumpSpeed = obj->speedZ = 0;
    else if (height == 30)
        obj->jumpSpeed = obj->speedZ = 0x52C;
    else
    {
        /* Add up the speeds of a fall from rest until it covers the height, then take off the
           part of the last frame that overshoots it. */
        height <<= 8;
        vel = 0;
        dist = 0;
        do
        {
            vel += obj->gravity;
            dist += vel;
        } while (dist < height);
        dist -= height;
        if (dist > 0)
        {
            dist <<= 8;
            dist /= vel;
            vel -= obj->gravity * dist / 0x100;
        }
        obj->jumpSpeed = vel;
        obj->speedZ = vel;
    }
    rising = 0;
    if (obj->speedZ > 0)
        rising = 1;
    obj->rising = rising;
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

/* Starts a jump with a given launch speed: sets gravity and jumpVelocity (-1 takes the object's
   defaults), starts velocityZ at jumpVelocity, records where the jump started, saves moveSpeed and
   switches it to airSpeed (-1: jumpMoveSpeed), and sets rising while rising. */
void obj_init_motion(struct FieldObj *obj, u32 velocity, u32 gravity, s32 airSpeed)
{
    s32 *pGravity;
    s32 *pVelocity;
    s32 rising;

    pGravity = &obj->gravity;
    if (gravity == -1)
        *pGravity = obj->defaultGravity;
    else
        *pGravity = gravity;
    pVelocity = &obj->jumpSpeed;
    if (velocity == -1)
        *pVelocity = obj->defaultJumpSpeed;
    else
        *pVelocity = velocity;
    obj->speedZ = obj->jumpSpeed;
    obj->jumpFrame = 0;
    obj->jumpStartZ = obj->posZ + obj->zOffset;
    obj->jumpStartOffset = obj->zOffset;
    obj->savedMoveSpeed = obj->moveSpeed;
    if (airSpeed == -1)
        obj->moveSpeed = obj->airSpeed;
    else
        obj->moveSpeed = airSpeed;
    rising = 0;
    if (obj->speedZ > 0)
        rising = 1;
    obj->rising = rising;
}

/* One frame of a jump (jumpFrame >= 0; -1 means not jumping): the height (zOffset) rises by
   velocityZ and velocityZ drops by gravity. The jump ends when the height reaches the ground,
   or, with flag 0x20 set, when it is back at the height the jump started from (clamped so the
   object does not go below the ground); the move state is then reset. */
void motion_obj_step_motion(struct FieldObj *obj)
{
    s32 *frame;

    frame = &obj->jumpFrame;
    if (*frame >= 0)
    {
        obj->zOffset += obj->speedZ;
        obj->speedZ -= obj->gravity;
        if (!obj->airborne)
        {
            if (obj->zOffset <= 0)
            {
                obj_reset_move_state(obj);
                obj->zOffset = 0;
                return;
            }
        }
        else if (obj->posZ + obj->zOffset <= obj->jumpStartZ)
        {
            obj_reset_move_state(obj);
            if (obj->posZ + obj->zOffset < 0)
            {
                obj->zOffset = -obj->posZ;
            }
            return;
        }
        *frame += 1;
    }
}

/* Picks the object's animation state (action) from its jump and movement:
 * 2 or 3 while jumping (rising or falling, by height against the landing level),
 * 1 while walking, and the stored value (0) when standing still. */
void obj_update_state(struct FieldObj *obj)
{
    s32 state;

    if (obj->active && !obj->disabled)
    {
        if (obj->jumpFrame >= 0)
        {
            if (obj->posZ + obj->zOffset >= obj->prev.posZ + obj->prev.zOffset)
                obj->action = 2;
            else
                obj->action = 3;
        }
        else if (obj->speedX || (state = obj->speedY))
        {
            obj->action = 1;
        }
        else
        {
            obj->action = state;
        }
    }
}

void obj_create_sub(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table)
{
    struct Sprite *sub;
    u32 special;
    u32 *entry;
    u8 record;
    s32 frame;
    u32 flip;
    u8 attr;
    u16 bits;
    u32 flags;

    obj->spriteKinds = ids;
    obj->spriteExtras = extras;
    obj->spriteTable = table;
    if (obj->spriteSave.valid)
    {
        sub = create_obj_de4(0, obj->spriteKind, ((flags = FIELD_OBJ_BYTE(obj, 0x216)) >> 1) & 1, -1, -1, -1,
                             obj->spriteExtra);
        obj->entrySprite = find_entry_code((u32)table, obj->spriteKind);
    }
    else if (obj->spriteKindIndex != 0xFF)
    {
        obj->spriteKind = ids[obj->spriteKindIndex];
        obj->spriteExtra = extras[obj->spriteExtraIndex];
        sub = create_obj_de4(0, obj->spriteKind, ((flags = FIELD_OBJ_BYTE(obj, 0x216)) >> 1) & 1, -1, -1, -1,
                             obj->spriteExtra);
        obj->entrySprite = find_entry_code((u32)table, obj->spriteKind);
    }
    else
    {
        sub = create_obj_de4(0, 0x8006, ((flags = FIELD_OBJ_BYTE(obj, 0x216)) >> 1) & 1, -1, -1, -1, -1);
        obj->spriteKind = 0x8006;
        obj->spriteExtra = (((sub->banks.byte >> 4) + 1) << 12) | sub->paletteId;
    }
    special = 0;
    if ((u16)(obj->spriteKind - 0x1001) <= 1 || obj->spriteKind == 0x1028)
        special = 1;
    obj->defaultSprite = special;
    obj->entryAllocated = 0;
    entry = (u32 *)(gTableEntryRows[sub->banks.bits.bank] + (sub->spriteId << 2));
    obj->dirMode = (*entry << 1) >> 30;
    obj->allDirsDrawn = (*entry << 3) >> 31;
    frame = -1;
    if (obj->spriteSave.valid)
    {
        record = obj->spriteSave.anim;
        frame = obj->spriteSave.frame;
        flip = obj->spriteSave.flipX;
    }
    else if ((((u8 *)entry)[3] & 0x60) && obj->defaultRecord <= 7)
    {
        u32 dir = obj->defaultRecord;

        obj->dir = dir;
        obj->heading = obj->dir << 5;
        attr = gFrameAttrTable[(obj->dirMode << 4) + (obj->allDirsDrawn << 3) + obj->dir];
        record = attr & 0x7F;
        flip = attr >> 7;
    }
    else
    {
        record = obj->defaultRecord;
        flip = 0;
    }
    obj_load_record(sub, record, -1, NULL, 0);
    if (frame != -1)
        obj_load_record(sub, record, frame, NULL, 0);
    if (sub->tileJob != NULL)
    {
        s32 width = read_varlen_plus1(sub->tileJob->src) >> 5;

        if (width > sub->gfx.bits.tileCount)
            sub->gfx.bits.tileCount = width;
    }
    sub->oam.bits.flipX = flip;
    if (obj->spriteSave.valid)
    {
        bits = obj->spriteSave.prio0;
        sub->priority.bits.prio0 = bits;
        bits = obj->spriteSave.prio1;
        sub->priority.bits.prio1 = bits;
        bits = obj->spriteSave.mode;
        sub->flags.bits.mode = bits;
        bits = obj->spriteSave.animDone;
        sub->flags.bits.animDone = bits;
        bits = obj->spriteSave.hold;
        sub->flags.bits.hold = bits;
        sub->frameTime = obj->spriteSave.frameTime;
        sub->animTime = obj->spriteSave.animTime;
        sub->scaleX = obj->spriteSave.scaleX;
        sub->scaleY = obj->spriteSave.scaleY;
    }
    else
    {
        sub->priority.bits.prio1 = 1;
        sub->priority.bits.prio0 = 1;
    }
    sub->animSpeed = obj->animSpeed;
    obj->spriteSave.valid = 0;
    if (!obj->state || obj->state == 2 || obj->state == 3 || obj->state == 5)
        sub->flags.bits.hold = 1;
    obj->sprite = sub;
    if (!obj->shapeLoaded)
    {
        obj_load_part_shape(obj);
        obj->shapeLoaded = 1;
    }
}

/* Sets defaultSprite when the object's sprite id is one of the default sprites (0x1001, 0x1002,
 * 0x1028), then reloads the object's sub-sprite with that id, unk216_1 and its extra value. */
void obj_update_special_flag(struct FieldObj *obj)
{
    u32 isDefault;
    u32 flags;
    u8 *pf;

    isDefault = 0;
    if ((u16)(obj->spriteKind - 0x1001) <= 1 || obj->spriteKind == 0x1028)
    {
        isDefault = 1;
    }
    pf = &FIELD_OBJ_BYTE(obj, 0x216);
    isDefault <<= 7;
    flags = (*pf & 0x7F) | isDefault;
    *pf = flags;
    setup_obj_10bc(obj->sprite, 0, obj->spriteKind, (flags >> 1) & 1, -1, -1, -1, obj->spriteExtra);
}

/* Reloads obj's sub-sprite animation: refreshes the sprite id (mode 0), the direction bits from the
   entry table, picks record and flip from gFrameAttrTable when they are -1, loads the record, widens
   the sub's width field to the graphics size (mode 1), then sets flip, the still bit (kinds 0, 2, 3,
   5) and unk20, requeues the sprite when visible is set and reloads the part shape. */
void obj_refresh_anim_state(struct FieldObj *obj, u8 mode, s32 record, s32 flip)
{
    u8 attr;

    if (mode == 0)
    {
        obj->entrySprite = find_entry_code((u32)obj->spriteTable, SPRITE_ID(obj->sprite));
        obj->entryAllocated = 0;
    }
    {
        u32 *entry = (u32 *)(gTableEntryRows[obj->sprite->banks.bits.bank] + (obj->sprite->spriteId << 2));

        obj->dirMode = (*entry << 1) >> 30;
        obj->allDirsDrawn = (*entry << 3) >> 31;
    }
    attr = gFrameAttrTable[(obj->dirMode << 4) + (obj->allDirsDrawn << 3) + obj->dir];
    if (record == -1)
        record = attr & 0x7F;
    if (flip == -1)
        flip = attr >> 7;
    obj_load_record(obj->sprite, record, mode == 1 ? -1 : 0, NULL, 0);
    if (mode == 1 && obj->sprite->tileJob != NULL)
    {
        s32 width = read_varlen_plus1(obj->sprite->tileJob->src) / 32;

        if (width > obj->sprite->gfx.bits.tileCount)
            obj->sprite->gfx.bits.tileCount = width;
    }
    obj->sprite->oam.bits.flipX = flip;
    if (!obj->state || obj->state == 2 || obj->state == 3 || obj->state == 5)
        obj->sprite->flags.bits.hold = 1;
    obj->sprite->animSpeed = obj->animSpeed;
    if (obj->visible)
    {
        u32 pair = obj->sprite->flags.bits.mode;

        obj_queue_update(obj->sprite);
        obj->sprite->flags.bits.mode = pair;
        if (mode != 0 && obj->ownEntry)
            obj_alloc_entry(obj, 0xFF);
    }
    obj_load_part_shape(obj);
}

/* Saves the sub sprite's state (mirror and flag bits, animation, frame and fields) into the
 * object's spriteSave and marks the save valid, so the sprite can be rebuilt later. */
void obj_copy_sub_fields(struct FieldObj *obj){ SAVE_SPRITE(obj -> spriteSave, obj->sprite) }

#define FIELD_FLAG216_NO_UPDATE 0x20 /* obj_update_state and obj_refresh_motion_state skip it */
#define FIELD_FLAG216_FACING_MODE 0xC

/*
 * Keeps a field object's animation in step with how it moves: picks its facing from its angle,
 * reloads the animation (through the vtable, keeping the sub's pair12 bits) when the facing or
 * the move state changed or `force` is set, and tells the sprite whether the object stands still.
 * Only for objects whose active and visible are both set (mask 0x02000001).
 */
void obj_refresh_motion_state(struct FieldObj *obj, u32 force)
{
    s32 reload;
    s32 still;
    u32 savedPair;
    u32 dir;
    u32 facing;
    u32 flags216;
    u32 facingMode;
    u8 *facingTable;

    if (obj->active && obj->visible)
    {
        flags216 = FIELD_OBJ_BYTE(obj, 0x216);
        if (!(flags216 & FIELD_FLAG216_NO_UPDATE))
        {
            if (obj->state > 2)
            {
                /* 16 directions from the angle's high nibble; the second half of the table is
                   for every facing mode but 4 */
                facingTable = (u8 *)gSpriteFacingTable;
                dir = obj->heading >> 4;
                facingMode = FIELD_FLAG216_FACING_MODE;
                facingMode &= flags216;
                if (facingMode != 4)
                {
                    dir += 0x10;
                }
                facing = facingTable[dir];
                obj->dir = facing;
            }
            reload = force;
            still = 0;
            switch (obj->state)
            {
            case 0:
            case 1:
            case 4:
                if (obj->dir != obj->prev.dir)
                {
                    reload = 1;
                }
                if (obj->state == 0)
                {
                    still = 1;
                }
                break;
            case 2:
            case 3:
            case 5:
                /* action is the move state obj_update_state picks; unk2C the one last shown */
                if (((s16)obj->action) != obj->prev.action)
                {
                    reload = 1;
                }
                else if (obj->dir != obj->prev.dir)
                {
                    reload = 1;
                }
                if (obj->speedX == 0 && obj->speedY == 0)
                {
                    still = 1;
                }
                else if (obj->state == 5)
                {
                    still = 1;
                }
                break;
            }
            if (reload != 0)
            {
                savedPair = obj->sprite->flags.bits.mode;
                OBJ_CALL(obj, syncFacing, 1);
                obj->sprite->flags.bits.mode = savedPair;
            }
            obj->sprite->flags.bits.hold = still;
        }
    }
}

/* Points the field object's sub sprite at the record for its facing: with a facing mode in
 * flags216 (bits 2-3: directions, bit 4: every direction drawn, as in decode_coord_mode) the
 * record and flip come from gFrameAttrTable for the facing in dir, else the sub keeps
 * its record, unflipped. Reloads the record when it or the flip changed, or when `force` is set. */
void obj_sync_sub_state(struct FieldObj *obj, u8 force)
{
    u32 flags;
    u8 record;
    u32 flip;
    u8 attr;

    flags = FIELD_OBJ_BYTE(obj, 0x216);
    if (!(flags & FIELD_FLAG216_FACING_MODE))
    {
        record = obj->sprite->anim;
        flip = 0;
    }
    else
    {
        /* [dirMode][allDirsDrawn][facing] */
        attr = gFrameAttrTable[(((flags << 28) >> 30) << 4) + (((flags << 27) >> 31) << 3) + obj->dir];
        record = attr & 0x7F;
        flip = attr >> 7;
    }
    if (obj->sprite->anim != record || obj->sprite->oam.bits.flipX != flip || force != 0)
    {
        obj_load_record(obj->sprite, record, 0, NULL, 0);
        obj->sprite->oam.bits.flipX = flip;
    }
}

extern const s8 gMovementModeYOffsetTable[];

/* Places an object on screen from its world position minus the camera (camX, camY), with a y offset
   for its movement mode, and puts that position and depth on its sub. An object linked to another
   (linkIndex) takes its height from that object. An object still in view is queued for the sub update
   while its sub is linked; one out of view is unlinked from its sub (and its slot marked). */
void obj_update_screen_pos(struct FieldObj *obj, s16 camX, s16 camY, struct FieldObj **objs)
{
    s16 subX;
    s16 subY;
    struct FieldObj *linked;
    u32 pair;
    u8 unlinked;

    if (obj->spriteKindIndex == 0xFF)
        return;
    obj->screenX = obj->posX / 256 - camX;
    obj->screenY = (obj->posY - obj->posZ) / 256 - camY - gMovementModeYOffsetTable[obj->shadowKind];
    subX = obj->screenX + obj->spriteOfsX;
    subY = obj->screenY - obj->zOffset / 256 + gMovementModeYOffsetTable[obj->shadowKind] +
           (s16)(obj->spriteOfsY + 1);
    obj->sprite->x = subX;
    obj->sprite->y = subY;
    obj->sprite->depth = (obj->depthLayer << 12) | (0x800 - obj->posY / 256);
    if ((u32)obj->shadowKind <= 2)
    {
        linked = obj->linkIndex >= 0 ? objs[obj->linkIndex] : NULL;
        if (linked != NULL)
            obj->screenZ = (linked->zOffset - (obj->posZ - linked->posZ) + linked->boxHeight) / 256;
        else
            obj->screenZ = 0;
    }
    else
    {
        obj->screenZ = 0;
    }

    if (obj->type == FIELD_OBJ_BLOCK && obj->u.block.fromMap)
        return;
    if (!obj->alwaysOnScreen &&
        (subX < -16 - obj->spriteWidth || subX > obj->spriteWidth + 0x100 ||
         subY > obj->spriteHeight + 0xD0 || (obj->screenY > subY && obj->screenY < -16 - obj->spriteHeight)))
        goto offscreen;
    obj->disabled = 0;
    if (obj->visible && obj->sprite->flags.bits.refresh)
    {
        obj->updateLevels = 1;
        pair = obj->sprite->flags.bits.mode;
        obj_queue_update(obj->sprite);
        obj->sprite->flags.bits.mode = pair;
        if (obj->entry != 0xFF)
            menu_entry_mark_1(obj->spriteTable, obj->entry);
    }
    return;

offscreen:
    obj->disabled = (u8)obj->activeOffscreen ^ 1;
    if (obj->visible)
    {
        if ((unlinked = obj->sprite->flags.byte & 0x20) == 0)
        {
            if (obj->entry != 0xFF)
                menu_entry_mark_2(obj->spriteTable, obj->entry);
            obj->shadow = unlinked;
            unlink_d54(obj->sprite);
        }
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

/* The height of the object's base: posZ, plus posZB when it is raised or sinking below a target that is
 * too */
static inline s32 contact_base_z(struct FieldObj *obj)
{
    s32 z = obj->posZ;

    if (obj->zOffset > 0 || (obj->zOffset < 0 && obj->prev.zOffset < 0))
        z += obj->zOffset;
    return z;
}

extern u8 gFieldObjFlagMask[];

void obj_update_cell_levels(struct FieldObj *obj)
{
    u16 w;
    s32 d;
    s32 px;
    s32 py;
    s32 x;
    s32 y;
    s32 i;
    s32 end;
    s32 yEnd;
    s32 hi;
    s32 lo;
    s32 v;
    struct MapTile *tile;

    if (!obj->autoPriority || !obj->visible)
        return;
    if (obj->disabled)
        return;
    if (!obj->updateLevels && obj->posX == obj->prev.posX && obj->posY == obj->prev.posY &&
        obj->posZ == obj->prev.posZ && obj->zOffset == obj->prev.zOffset)
        return;

    w = obj->tileBoxWidth >> 8;
    d = obj->tileBoxDepth >> 8;
    if (obj->unk210_7)
    {
        px = obj->posX / 0x100;
        py = obj->posY / 0x100;
        end = (px + ((w >> 1) - 1)) / 16;
        yEnd = (py - d) / 16;
        for (y = py / 16; y >= yEnd; y--)
        {
            for (x = (px - (w >> 1)) / 16; x <= end; x++)
            {
                tile = tile_ptr_at(obj->map, x, y);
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
    x /= 0x1000;
    y /= 0x1000;
    tile = tile_ptr_at(obj->map, x, y);
    if (obj->onUpperFloor)
    {
        hi = tile->prioTop;
        lo = hi;
        obj->shadowPriority = hi;
    }
    else
    {
        hi = tile->prio;
        lo = hi;
        i = (obj->posX - ((w >> 1) << 8)) / 0x1000;
        end = (obj->posX + (((w >> 1) - 1) << 8)) / 0x1000;
        for (; i <= end; i++)
        {
            tile = tile_ptr_at(obj->map, i, y);
            if (tile->top == 0 && (u32)tile->prio > lo)
            {
                hi = tile->prio;
                lo = hi;
                x = i;
                if (tile->prioFinal)
                    break;
            }
        }
        obj->shadowPriority = hi;
        y = obj->posY / 0x1000;
        end = (obj->posY - obj->zOffset) / 0x1000 - 1;
        for (;;)
        {
            y--;
            tile = tile_ptr_at(obj->map, x, y);
            v = tile->prio;
            if (lo > v)
                lo = v;
            if (y <= end)
                break;
            if (hi > v)
                hi = v;
        }
    }
    obj->sprite->priority.bits.prio0 = lo > 0 ? lo : 2;
    obj->sprite->priority.bits.prio1 = hi > 0 ? hi : 2;
    if (obj->shadowPriority < obj->sprite->priority.bits.prio1)
        obj->shadowPriority = obj->sprite->priority.bits.prio1;
    obj->updateLevels = 0;
}

/*
 * Picks the shadow of an object (1-3 for kind 1 and 4-6 for kind 2, by how high it is above the floor; 7 and
 * 8 for kinds 3 and 4) and writes its OAM entry at the object's place on the floor, if that is on the screen.
 * Returns the next free OAM entry. The shadow is drawn right behind the object this one stands on, if any.
 */
struct OamNode *obj_emit_entry(struct FieldObj *obj, struct OamNode *oam, struct FieldObj **list)
{
    u32 flags;
    s16 rise;
    s16 x;
    s16 y;
    struct Sprite *shape;
    s32 prio;

    flags = *(u32 *)&FIELD_OBJ_BYTE(obj, 0x20C);
    if ((flags & (u32)gDispCntHiShadow) != (u32)gDispCntHiShadow || obj->disabled)
        return oam;

    if ((flags & 0x38000) && obj->hasShadow &&
        ((obj->shadowOnGround && obj->zOffset >= 0) ||
         (obj->zOffset > 0 && (((flags << 14) >> 29) > 2 || obj->standingOn == -1))))
    {
        switch ((u32)obj->shadowKind)
        {
        case 1:
        case 2:
            rise = obj->zOffset / 0x100 - obj->screenZ;
            if (rise <= 10)
                obj->shadow = 1;
            else if (rise <= 20)
                obj->shadow = 2;
            else
                obj->shadow = 3;
            if ((*(u32 *)&FIELD_OBJ_BYTE(obj, 0x20C) & 0x38000) == 0x10000)
                obj->shadow += 3;
            break;
        case 3:
            obj->shadow = 7;
            break;
        case 4:
            obj->shadow = 8;
            break;
        }
    }
    else
    {
        obj->shadow = 0;
    }

    if (obj->shadow != 0)
    {
        x = gOamEntryTemplateTable[obj->shadow - 1].dx + obj->screenX;
        y = obj->screenY - obj->screenZ + (s8)gOamEntryTemplateTable[obj->shadow - 1].dy;
        if (x >= -16 && x <= 256 && y >= -16 && y <= 0xB0)
        {
            if (obj->linkIndex >= 0)
                shape = list[obj->linkIndex]->sprite;
            else
                shape = NULL;
            prio = obj->shadowPriority;
            if (shape != NULL)
            {
                if (prio > shape->priority.bits.prio0)
                    prio = shape->priority.bits.prio0;
                if (prio > shape->priority.bits.prio1)
                    prio = shape->priority.bits.prio1;
                oam->key = shape->oamNodes->key - 1;
            }
            else
            {
                oam->key = (prio << 30) | 0x3FFFC000;
            }
            oam->attr0 = gOamEntryTemplateTable[obj->shadow - 1].attr0 | (y & 0xFF);
            oam->attr1 = gOamEntryTemplateTable[obj->shadow - 1].attr1 | (x & 0x1FF);
            oam->attr2 = (prio << 10) | 0xF000 | gOamEntryTemplateTable[obj->shadow - 1].attr2;
            oam->attr3 = 0;
            oam = oam->next;
        }
    }
    return oam;
}

/*
 * Loads the object's two collision boxes from its row in gTablePartRows: 7 bytes
 * of packed 5- and 6-bit fields giving sizes in pixels, stored here as 8.8 fixed
 * point. Without a table, both boxes default to 16 x 32 x 8 px. The inner box is
 * the second box shrunk by 8 px in X and 2 px in Y unless flags20E & 0x38 is set.
 * (The sign extension of partOff270 tests the already scaled value, so it never
 * fires.)
 */
void obj_load_part_shape(struct FieldObj *obj)
{
    const u8 *row = gTablePartRows[obj->sprite->banks.bits.bank];

    if (row != NULL)
    {
        row += obj->sprite->spriteId * 7;
        obj->boxWidth = ((((row[0] >> 3) << 1) & 0x3F) + 2) * 0x100;
        obj->boxHeight = ((((row[0] << 3) | (row[1] >> 5)) & 0x3F) + 1) * 0x100;
        obj->boxDepth = ((((row[1] << 1) | (row[2] >> 7)) & 0x3F) + 1) * 0x100;
        obj->tileBoxWidth = ((((row[2] >> 2) << 1) & 0x3F) + 2) * 0x100;
        obj->tileBoxHeight = ((((row[2] << 4) | (row[3] >> 4)) & 0x3F) + 1) * 0x100;
        obj->tileBoxDepth = ((((row[3] << 2) | (row[4] >> 6)) & 0x3F) + 1) * 0x100;
        obj->boxOfsY = (row[4] & 0x3F) * 0x100;
        obj->spriteWidth = (((row[5] >> 3) << 1) & 0x3F) + 2;
        obj->spriteHeight = (((row[5] << 3) | (row[6] >> 5)) & 0x3F) + 1;
        if (obj->boxOfsY & 0x20)
            obj->boxOfsY |= 0xC0;
    }
    else
    {
        obj->boxWidth = 16 << 8;
        obj->boxHeight = 32 << 8;
        obj->boxDepth = 8 << 8;
        obj->tileBoxWidth = 16 << 8;
        obj->tileBoxHeight = 32 << 8;
        obj->tileBoxDepth = 8 << 8;
        obj->boxOfsY = 0;
        obj->spriteWidth = 16;
        obj->spriteHeight = 32;
    }
    obj->floorBoxWidth = obj->tileBoxWidth;
    obj->floorBoxDepth = obj->tileBoxDepth;
    if (!obj->type)
    {
        obj->floorBoxWidth = obj->tileBoxWidth - (8 << 8);
        obj->floorBoxDepth = obj->tileBoxDepth - (2 << 8);
    }
}

/* Sets the size (8.8 fixed point) of the contact object's first box (boxNo 0) or its second. A nonzero width,
 * depth or height is in pixels; zero takes the size from the object's part shape row, or from the 16 x 32 x 8
 * px default when the object has no table. */
void obj_set_part_sizes(struct FieldObj *obj, u32 boxNo, u8 width, u8 depth, u8 height)
{
    const u8 *sizeRow = gTablePartRows[obj->sprite->banks.bits.bank];

    if (sizeRow != NULL)
    {
        sizeRow += obj->sprite->spriteId * 7;
        if (boxNo == 0)
        {
            obj->boxWidth = width ? width << 8 : ((((sizeRow[0] >> 3) << 1) & 0x3F) + 2) * 0x100;
            obj->boxHeight =
                height ? height << 8 : ((((sizeRow[0] << 3) | (sizeRow[1] >> 5)) & 0x3F) + 1) * 0x100;
            obj->boxDepth =
                depth ? depth << 8 : ((((sizeRow[1] << 1) | (sizeRow[2] >> 7)) & 0x3F) + 1) * 0x100;
        }
        else
        {
            obj->tileBoxWidth = width ? width << 8 : ((((sizeRow[2] >> 2) << 1) & 0x3F) + 2) * 0x100;
            obj->tileBoxHeight =
                height ? height << 8 : ((((sizeRow[2] << 4) | (sizeRow[3] >> 4)) & 0x3F) + 1) * 0x100;
            obj->tileBoxDepth =
                depth ? depth << 8 : ((((sizeRow[3] << 2) | (sizeRow[4] >> 6)) & 0x3F) + 1) * 0x100;
        }
    }
    else if (boxNo == 0)
    {
        obj->boxWidth = width ? width << 8 : 16 << 8;
        obj->boxHeight = height ? height << 8 : 32 << 8;
        obj->boxDepth = depth ? depth << 8 : 8 << 8;
    }
    else
    {
        obj->tileBoxWidth = width ? width << 8 : 16 << 8;
        obj->tileBoxHeight = height ? height << 8 : 32 << 8;
        obj->tileBoxDepth = depth ? depth << 8 : 8 << 8;
    }
}

/*
 * Carries an object along with the platform it stands on (list[obj->listIndex29]): when the
 * object is enabled, may ride (flags20D & 0x40), is not rising and is no higher than its target
 * height, it moves by the platform's offset from its target position and is set on the
 * platform's top. If their collision boxes then overlap in X and Y and the object has no link
 * yet, the platform becomes its link (link1) and counter25C is set to -1.
 */
void obj_try_ride_platform(struct FieldObj *obj, struct FieldObj **list)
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

    if (!obj->active)
        return;
    if (obj->disabled)
        return;
    if (obj->prev.standingOn == -1)
        return;
    if (!obj->followsFloor)
        return;
    if (obj->jumpFrame > 0)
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

void obj_resolve_contacts(struct FieldObj *obj, struct FieldObj **list, u32 count, u8 flag)
{
    struct FieldObj *other;
    s32 objLeft;
    s32 objPosY;
    s32 objTopZ;
    s32 remain;
    if (!obj->active)
    {
        return;
    }
    if (obj->disabled)
    {
        return;
    }
    {
        u32 byBros = obj->stoppedByBros;

        if (!(byBros | obj->stoppedByObjs))
            return;
    }
    objLeft = obj->posX - (obj->boxWidth >> 1);
    objPosY = obj->posY;
    objTopZ = obj->posZ;
    if ((obj->zOffset > 0) || ((obj->zOffset < 0) && (obj->prev.zOffset < 0)))
    {
        objTopZ += obj->zOffset;
    }
    if (obj->stoppedByObjs)
    {
        remain = count;
    }
    else
    {
        remain = 2;
    }
    for (; remain != 0; remain--, list++)
    {
        other = *list;
        if (((((obj->index != other->index) && ((flag == 0) || other->unk210_5)) && other->active) &&
             ((!other->disabled) || (other->index == obj->prev.standingOn))) &&
            (other->prev.standingOn != obj->index))
        {
            u8 touch;
            u16 otherW;
            u16 otherH;
            u16 objW;
            u16 objH;
            u32 sideOther;
            u32 kind;
            u32 kindOther;
            u8 ctact;
            u32 side;
            u32 dir;
            s32 otherLeft;
            s32 otherTopZ;
            s32 objY;
            s32 otherY;
            s32 objCoord; /* first the Y of the box (posY + partOff270), later tgtZ + tgtZB */
            s32 ov;
            s32 ovZ;
            s32 tgtX;
            s32 otherTgtX;
            s32 otherTgtY;
            s32 objPart;
            s32 otherPart;
            s32 v;
            if (!other->type)
            {
                ctact = obj->stoppedByBros & other->solidToObjs;
                touch = other->stoppedByObjs & obj->solidToBros;
            }
            else
            {
                ctact = obj->stoppedByObjs & other->solidToObjs;
                touch = other->stoppedByObjs & obj->solidToObjs;
            }
            if (!ctact)
            {
                continue;
            }
            otherW = other->boxWidth;
            otherLeft = other->posX - (otherW >> 1);
            objW = obj->boxWidth;
            if (otherLeft < objLeft)
            {
                ov = (otherLeft + otherW) - objLeft;
            }
            else
            {
                ov = (objLeft + objW) - otherLeft;
            }
            if (ov <= 0)
            {
                break;
            }
            otherPart = other->boxOfsY;
            otherH = other->boxDepth;
            otherY = other->posY + otherPart;
            objPart = obj->boxOfsY;
            objH = obj->boxDepth;
            objCoord = objPosY + objPart;
            if (otherY > objCoord)
            {
                ov = objCoord - (otherY - otherH);
            }
            else
            {
                ov = otherY - (objCoord - objH);
            }
            if (ov <= 0)
            {
                break;
            }
            ovZ = objTopZ;
            otherTopZ = contact_base_z(other);
            if (otherTopZ <= ovZ)
            {
                ovZ = (otherTopZ + other->boxHeight) - ovZ;
            }
            else
            {
                ovZ = (ovZ + obj->boxHeight) - otherTopZ;
            }
            if (ovZ < 0)
            {
                break;
            }
            side = 0;
            sideOther = 0;
            kind = 0;
            kindOther = 0;
            if (obj->prev.standingOn == other->index)
            {
                kind = 2;
                kindOther = 1;
            }
            else
            {
                objCoord = obj->prev.posZ + obj->prev.zOffset;
                if ((objCoord + obj->boxHeight) <= otherTopZ)
                {
                    kind = 1;
                    kindOther = 2;
                }
                else if (objCoord >= (otherTopZ + other->boxHeight))
                {
                    kind = 2;
                    kindOther = 1;
                }
            }
            if (kind == 2)
            {
                if (obj->prev.standingOn != other->index)
                {
                    obj->zOffset = (obj->zOffset + ovZ) & 0xFFFFFF00;
                }
                obj->linkIndex = other->index;
                obj->standingOn = other->index;
                if (obj->moveHeld)
                {
                    obj_stop_motion(obj);
                }
                else if (obj->jumpFrame >= 0)
                {
                    obj->jumpFrame = -1;
                    obj->rising = 0;
                    obj->jumpStartZ = (obj->jumpStartOffset = -1);
                    obj->moveSpeed = obj->savedMoveSpeed;
                }
            }
            else if (kind == 1)
            {
                if ((obj->prev.objContact != 1) && (other->prev.standingOn != obj->index))
                {
                    obj->zOffset -= ovZ;
                    if ((obj->jumpFrame >= 0) && (obj->speedZ > 0))
                    {
                        obj->speedZ = -obj->speedZ;
                    }
                }
            }
            else
            {
                s32 y = obj->prev.posY;
                s32 oy = other->prev.posY;
                tgtX = obj->prev.posX;
                otherTgtX = other->prev.posX;
                ovZ = y;
                otherTgtY = oy;
                if ((tgtX == otherTgtX) && (ovZ == otherTgtY))
                {
                    dir = (u8)((struct ContactBits *)obj)->dir & 7;
                    if (dir <= 1)
                    {
                        side = 1;
                        sideOther = 4;
                    }
                    else if (dir <= 2)
                    {
                        side = 8;
                        sideOther = 2;
                    }
                    else if (dir <= 5)
                    {
                        side = 4;
                        sideOther = 1;
                    }
                    else if (dir <= 6)
                    {
                        side = 2;
                        sideOther = 8;
                    }
                    else
                    {
                        side = 1;
                        sideOther = 4;
                    }
                }
                else
                {
                    objY = y + objPart;
                    if (((objY - objH) < (oy += otherPart)) && (objY > (oy - otherH)))
                    {
                        if (tgtX < otherTgtX)
                        {
                            side = 2;
                            sideOther = 8;
                        }
                        else
                        {
                            side = 8;
                            sideOther = 2;
                        }
                    }
                    else if (ovZ > otherTgtY)
                    {
                        side = 1;
                        sideOther = 4;
                    }
                    else
                    {
                        side = 4;
                        sideOther = 1;
                    }
                }
                if (side == 8)
                {
                    if (obj->posX < tgtX)
                    {
                        v = other->posX + ((otherW + objW) >> 1);
                        if (v > tgtX)
                        {
                            v = tgtX;
                        }
                        if (v > obj->posX)
                        {
                            obj->posX = v;
                        }
                    }
                }
                else if (side == 2)
                {
                    if (obj->posX > tgtX)
                    {
                        v = other->posX - ((otherW + objW) >> 1);
                        if (v < tgtX)
                        {
                            v = tgtX;
                        }
                        if (v < obj->posX)
                        {
                            obj->posX = v;
                        }
                    }
                }
                else if (side == 1)
                {
                    if (obj->posY < ovZ)
                    {
                        v = other->posY + ((objH + otherPart) - objPart);
                        if (v > ovZ)
                        {
                            v = ovZ;
                        }
                        if (v > obj->posY)
                        {
                            obj->posY = v;
                        }
                    }
                }
                else if (obj->posY > ovZ)
                {
                    v = other->posY + ((otherPart - otherH) - objPart);
                    if (v < ovZ)
                    {
                        v = ovZ;
                    }
                    if (v < obj->posY)
                    {
                        obj->posY = v;
                    }
                }
            }
            if (ctact)
            {
                obj->objSides |= side;
                obj->objContact |= kind;
                if (obj->touchedIndex == (-1))
                {
                    obj->touchedIndex = other->index;
                }
                if (!other->type)
                {
                    obj->touchedBro = 1;
                }
                else
                {
                    obj->touchedObj = 1;
                }
            }
            if (touch)
            {
                other->objSides |= sideOther;
                other->objContact |= kindOther;
                if (obj->touchedIndex == (-1))
                {
                    obj->touchedIndex = other->index;
                }
                other->touchedObj = 1;
            }
        }
    }

    if (obj->objSides && obj->moveMode && obj->moveStopsAtObjs)
    {
        obj_finish_move_step(obj);
        obj_stop_motion(obj);
    }
}

extern const s8 gDirStepLists[][4];

/*
 * Moves obj from posX/posY toward tgtX/tgtY and stops it at blocking map cells: for each step of
 * the direction's list it probes the cells along the edge it crosses, keeps the nearest blocking
 * edge in newX/newY, slides along the slanted corner cells (kindC 12..15) and records the blocked
 * sides in unk25.
 */
u32 obj_step_toward_goal(struct FieldObj *obj)
{
    s32 hBase;
    s32 hLow;
    s32 hHigh;
    s32 dir;
    s32 tgtLeft;
    s32 tgtRight;
    s32 tgtFront;
    s32 tgtBack;
    s32 tgtTop;
    s32 curLeft;
    s32 curRight;
    s32 curFront;
    s32 curBack;
    s32 curBase;
    s32 curTop;
    u32 w;
    u32 halfW;
    u32 h;
    s32 x;
    s32 y;
    s32 z;
    s32 tx;
    s32 ty;
    s32 idx;
    u32 climb;
    s32 i;

    if (obj->active && !obj->disabled && obj->stoppedByTiles)
    {
        x = obj->posX;
        tx = obj->prev.posX;
        y = obj->posY;
        ty = obj->prev.posY;
        if (x != tx || y != ty)
        {
            if (y == ty && x == tx)
                dir = -1;
            else
                dir = (u16)arc_tan2((s16)(ty - y), (s16)(x - tx));
            if (dir != -1)
            {
                w = obj->tileBoxWidth;
                halfW = w >> 1;
                tgtLeft = obj->prev.posX - halfW;
                tgtRight = tgtLeft + w;
                tgtFront = obj->prev.posY - (obj->tileBoxDepth - 0x100);
                tgtBack = obj->prev.posY + 0x100;
                z = obj->prev.posZ;
                climb = FIELD_OBJ_BYTE(obj, 0x20D) & 0x20;
                h = obj->tileBoxHeight;
                tgtTop = z + obj->prev.zOffset + h;
                curLeft = obj->posX - halfW;
                curRight = curLeft + w;
                curFront = obj->posY - (obj->tileBoxDepth - 0x100);
                curBack = curFront + obj->tileBoxDepth;
                curBase = obj->posZ;
                if (!climb)
                    curBase += obj->zOffset;
                curTop = curBase + h;
                obj->hitTile = NULL;
                idx = dir >> 13;
                if (dir & 0x3FFF)
                    idx |= 1;
                dir = idx;

                {
                    s32 pass;
                    const s8 *list;
                    s32 newX;
                    s32 newY;
                    u32 flags;
                    s32 step;

                    for (pass = 0; pass < 2; pass++)
                    {
                        list = gDirStepLists[dir];
                        for (;;)
                        {
                            newX = obj->posX;
                            newY = obj->posY;
                            flags = 0;
                            step = *list++;
                            if (step > 3 && (pass == 0 || HIT_TILE(obj)))
                                break;
                            switch (step)
                            {
                            case 0:
                            {
                                s32 row;
                                s32 end;
                                struct MapTile *tile;
                                s32 sub;
                                s32 x0;
                                s32 x1;
                                s32 y1;
                                s32 ok;

                                i = tgtLeft / 0x1000;
                                row = tgtFront / 0x1000 - pass;
                                end = (tgtRight - 1) / 0x1000;
                                for (; i <= end; i++)
                                {
                                    tile = obj_probe_tile_heights(obj, i, row, &hBase, &hLow, &hHigh);
                                    if (pass != 0)
                                    {
                                        sub = 0;
                                        if (tile->floorSlope > 3u)
                                        {
                                            if (obj->airborne && !obj->climbsInAir)
                                                hBase += 0x400;
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                            else if ((i << 12) <= obj->posX && ((i + 1) << 12) > obj->posX)
                                            {
                                                if (tile->floorSlope == 4)
                                                    hBase += obj->posX & 0xF00;
                                                else if (tile->floorSlope == 5)
                                                    hBase += 0x1000 - (obj->posX & 0xF00);
                                            }
                                            else
                                                sub = obj->tileBoxWidth >> 1;
                                        }
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                        if ((hBase - sub > obj->prev.posZ && hBase - sub > curBase) ||
                                            (!obj->passesHardFloor && hBase == obj->prev.posZ &&
                                             tile->floorSlope == 1 && tile->kind == 1))
                                        {
                                            s32 edge;

                                            edge = (row + 1) << 12;
                                            if (edge > curFront)
                                            {
                                                newY = edge + (obj->tileBoxDepth - 0x100);
                                                flags |= 2;
                                                obj->hitTile = tile;
                                                obj->tileSides |= OBJ_SIDE_UP;
                                                break;
                                            }
                                        }
                                    }
                                    if (obj->usesUpperFloor)
                                    {
                                        sub = 0;
                                        if (pass != 0)
                                        {
                                            if ((u32)tile->blockShape - 4 <= 2)
                                            {
                                                if (obj->airborne && !obj->climbsInAir)
                                                    hHigh += 0x400;
                                                else if (tile->layers & obj->layers)
                                                    sub = 0x1000;
                                                else if ((i << 12) <= obj->posX &&
                                                         ((i + 1) << 12) > obj->posX)
                                                {
                                                    if (tile->blockShape == 4)
                                                        hHigh += obj->posX & 0xF00;
                                                    else if (tile->blockShape == 5)
                                                        hHigh += 0x1000 - (obj->posX & 0xF00);
                                                }
                                                else
                                                    sub = obj->tileBoxWidth >> 1;
                                            }
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                        }
                                        if ((pass != 0 || tile->blockShape > 7) &&
                                            ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase &&
                                              hLow < tgtTop && hHigh - sub > obj->prev.posZ) ||
                                             (!obj->passesHardFloor && hHigh == obj->prev.posZ &&
                                              tile->kind == 1 && tile->blockShape == 1)))
                                        {
                                            x0 = i << 12;
                                            x1 = (i + 1) << 12;
                                            y1 = (row + 1) << 12;
                                            if (tile->blockShape == 14 && i == tgtLeft / 0x1000)
                                            {
                                                if (y1 - curFront - (curLeft - x0) > 0)
                                                {
                                                    s32 y0;
                                                    s32 a;
                                                    s32 b;

                                                    a = curLeft - x0;
                                                    y0 = y1 - 0x1000;
                                                    b = curFront - y0;
                                                    newX = a + (0x1000 - a - b) / 2 + x0 +
                                                           (obj->tileBoxWidth >> 1);
                                                    newY = b + (0x1000 - b - a) / 2 + y0 +
                                                           (obj->tileBoxDepth - 0x100);
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_UP;
                                                }
                                            }
                                            else if (tile->blockShape == 12 && i == end)
                                            {
                                                if (y1 - curFront - (x1 - curRight) > 0)
                                                {
                                                    s32 y0;
                                                    s32 a;
                                                    s32 b;

                                                    y0 = y1 - 0x1000;
                                                    a = curRight - x0;
                                                    b = curFront - y0;
                                                    newX = b + (a - b) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                                    newY = a + (b - a) / 2 + y0 + (obj->tileBoxDepth - 0x100);
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_UP;
                                                }
                                            }
                                            else if (obj->passesLedges ||
                                                     (tile->kind != 5 && tile->kind != 7))
                                            {
                                                ok = pass;
                                                switch ((u32)tile->blockShape)
                                                {
                                                case 8:
                                                    y1 -= 0x800;
                                                    ok = 1;
                                                    break;
                                                case 9:
                                                    break;
                                                case 10:
                                                    x0 += 0x800;
                                                    ok = 1;
                                                    break;
                                                case 11:
                                                    x1 -= 0x800;
                                                    ok = 1;
                                                    break;
                                                }
                                                if (ok &&
                                                    ((x0 < tgtRight && x1 > curLeft) ||
                                                     (x1 > tgtLeft && x0 < curRight)) &&
                                                    y1 <= tgtFront && y1 > curFront)
                                                {
                                                    newY = y1 + (obj->tileBoxDepth - 0x100);
                                                    flags |= 2;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_UP;
                                                }
                                            }
                                        }
                                    }
                                    if (obj->airborne && hBase < obj->prev.posZ &&
                                        !(obj->climbsInAir && tile->layers & obj->layers))
                                    {
                                        if (hLow == -1 || hHigh != obj->prev.posZ)
                                        {
                                            s32 edge;

                                            edge = (row + 1) << 12;
                                            if (edge > curFront)
                                            {
                                                newY = edge + (obj->tileBoxDepth - 0x100);
                                                flags |= 2;
                                                obj->hitTile = tile;
                                                obj->tileSides |= OBJ_SIDE_UP;
                                                break;
                                            }
                                        }
                                        else if (obj->usesUpperFloor)
                                        {
                                            x0 = i << 12;
                                            x1 = (i + 1) << 12;
                                            y1 = (row + 1) << 12;
                                            if (tile->blockShape == 13 && i == tgtLeft / 0x1000)
                                            {
                                                if (y1 - curFront - (curLeft - x0) > 0)
                                                {
                                                    s32 y0;
                                                    s32 a;
                                                    s32 b;

                                                    a = curLeft - x0;
                                                    y0 = y1 - 0x1000;
                                                    b = curFront - y0;
                                                    newX = a + (0x1000 - a - b) / 2 + x0 +
                                                           (obj->tileBoxWidth >> 1);
                                                    newY = b + (0x1000 - b - a) / 2 + y0 +
                                                           (obj->tileBoxDepth - 0x100);
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_UP;
                                                }
                                            }
                                            else if (tile->blockShape == 15 && i == end)
                                            {
                                                if (y1 - curFront - (x1 - curRight) > 0)
                                                {
                                                    s32 y0;
                                                    s32 a;
                                                    s32 b;

                                                    y0 = y1 - 0x1000;
                                                    a = curRight - x0;
                                                    b = curFront - y0;
                                                    newX = b + (a - b) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                                    newY = a + (b - a) / 2 + y0 + (obj->tileBoxDepth - 0x100);
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_UP;
                                                }
                                            }
                                            else
                                            {
                                                switch ((u32)tile->blockShape)
                                                {
                                                case 9:
                                                    y1 -= 0x800;
                                                    break;
                                                case 10:
                                                    x1 -= 0x800;
                                                    break;
                                                case 11:
                                                    x0 += 0x800;
                                                    break;
                                                default:
                                                    continue;
                                                }
                                                if (((x0 < tgtRight && x1 > curLeft) ||
                                                     (x1 > tgtLeft && x0 < curRight)) &&
                                                    y1 <= tgtFront && y1 > curFront)
                                                {
                                                    newY = y1 + (obj->tileBoxDepth - 0x100);
                                                    flags |= 2;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_UP;
                                                }
                                            }
                                        }
                                    }
                                }
                                break;
                            }
                            case 1:
                            {
                                s32 row;
                                s32 end;
                                struct MapTile *tile;
                                s32 sub;
                                s32 x0;
                                s32 x1;
                                s32 y0;
                                s32 ok;

                                i = tgtLeft / 0x1000;
                                row = (tgtBack - 1) / 0x1000 + pass;
                                end = (tgtRight - 1) / 0x1000;
                                for (; i <= end; i++)
                                {
                                    tile = obj_probe_tile_heights(obj, i, row, &hBase, &hLow, &hHigh);
                                    if (pass != 0)
                                    {
                                        sub = 0;
                                        if (tile->floorSlope > 3u)
                                        {
                                            if (obj->airborne && !obj->climbsInAir)
                                                hBase += 0x400;
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                            else if ((i << 12) <= obj->posX && ((i + 1) << 12) > obj->posX)
                                            {
                                                if (tile->floorSlope == 4)
                                                    hBase += obj->posX & 0xF00;
                                                else if (tile->floorSlope == 5)
                                                    hBase += 0x1000 - (obj->posX & 0xF00);
                                            }
                                            else
                                                sub = obj->tileBoxWidth >> 1;
                                        }
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                        if ((hBase - sub > obj->prev.posZ && hBase - sub > curBase) ||
                                            (!obj->passesHardFloor && hBase == obj->prev.posZ &&
                                             tile->floorSlope == 1 && tile->kind == 1))
                                        {
                                            s32 edge;

                                            edge = row << 12;
                                            if (edge < curBack)
                                            {
                                                newY = edge - 0x100;
                                                flags |= 2;
                                                obj->hitTile = tile;
                                                obj->tileSides |= OBJ_SIDE_DOWN;
                                                break;
                                            }
                                        }
                                    }
                                    if (obj->usesUpperFloor)
                                    {
                                        sub = 0;
                                        if (pass != 0)
                                        {
                                            if ((u32)tile->blockShape - 4 <= 2)
                                            {
                                                if (obj->airborne && !obj->climbsInAir)
                                                    hHigh += 0x400;
                                                else if (tile->layers & obj->layers)
                                                    sub = 0x1000;
                                                else if ((i << 12) <= obj->posX &&
                                                         ((i + 1) << 12) > obj->posX)
                                                {
                                                    if (tile->blockShape == 4)
                                                        hHigh += obj->posX & 0xF00;
                                                    else if (tile->blockShape == 5)
                                                        hHigh += 0x1000 - (obj->posX & 0xF00);
                                                }
                                                else
                                                    sub = obj->tileBoxWidth >> 1;
                                            }
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                        }
                                        if ((pass != 0 || tile->blockShape > 7) &&
                                            ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase &&
                                              hLow < tgtTop && hHigh - sub > obj->prev.posZ) ||
                                             (!obj->passesHardFloor && hHigh == obj->prev.posZ &&
                                              tile->kind == 1 && tile->blockShape == 1)))
                                        {
                                            x0 = i << 12;
                                            x1 = (i + 1) << 12;
                                            y0 = row << 12;
                                            if (tile->blockShape == 15 && i == tgtLeft / 0x1000)
                                            {
                                                if ((curBack - y0) - (curLeft - x0) > 0)
                                                {
                                                    s32 a;
                                                    s32 b;

                                                    a = curBack - y0;
                                                    b = curLeft - x0;
                                                    newX = a + (b - a) / 2 + x0 + (obj->tileBoxWidth >> 1);
                                                    newY = b + (a - b) / 2 + y0 - 0x100;
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_DOWN;
                                                }
                                            }
                                            else if (tile->blockShape == 13 && i == end)
                                            {
                                                if ((curBack - y0) - (x1 - curRight) > 0)
                                                {
                                                    s32 a;
                                                    s32 b;

                                                    a = curBack - y0;
                                                    b = curRight - x0;
                                                    newX = b + (0x1000 - b - a) / 2 + x0 -
                                                           (obj->tileBoxWidth >> 1);
                                                    newY = a + (0x1000 - a - b) / 2 + y0 - 0x100;
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_DOWN;
                                                }
                                            }
                                            else if (obj->passesLedges ||
                                                     (tile->kind != 5 && tile->kind != 7))
                                            {
                                                ok = pass;
                                                switch ((u32)tile->blockShape)
                                                {
                                                case 8:
                                                    break;
                                                case 9:
                                                    y0 += 0x800;
                                                    ok = 1;
                                                    break;
                                                case 10:
                                                    x0 += 0x800;
                                                    ok = 1;
                                                    break;
                                                case 11:
                                                    x1 -= 0x800;
                                                    ok = 1;
                                                    break;
                                                }
                                                if (ok &&
                                                    ((x0 < tgtRight && x1 > curLeft) ||
                                                     (x1 > tgtLeft && x0 < curRight)) &&
                                                    y0 >= tgtBack && y0 < curBack)
                                                {
                                                    newY = y0 - 0x100;
                                                    flags |= 2;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_DOWN;
                                                }
                                            }
                                        }
                                    }
                                    if (obj->airborne && hBase < obj->prev.posZ &&
                                        !(obj->climbsInAir && tile->layers & obj->layers))
                                    {
                                        if (hLow == -1 || hHigh != obj->prev.posZ)
                                        {
                                            s32 edge;

                                            edge = row << 12;
                                            if (edge < curBack)
                                            {
                                                newY = edge - 0x100;
                                                flags |= 2;
                                                obj->hitTile = tile;
                                                obj->tileSides |= OBJ_SIDE_DOWN;
                                                break;
                                            }
                                        }
                                        else if (obj->usesUpperFloor)
                                        {
                                            x0 = i << 12;
                                            x1 = (i + 1) << 12;
                                            y0 = row << 12;
                                            if (tile->blockShape == 12 && i == tgtLeft / 0x1000)
                                            {
                                                if ((curBack - y0) - (curLeft - x0) > 0)
                                                {
                                                    s32 a;
                                                    s32 b;

                                                    a = curBack - y0;
                                                    b = curLeft - x0;
                                                    newX = a + (b - a) / 2 + x0 + (obj->tileBoxWidth >> 1);
                                                    newY = b + (a - b) / 2 + y0 - 0x100;
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_DOWN;
                                                }
                                            }
                                            else if (tile->blockShape == 14 && i == end)
                                            {
                                                if ((curBack - y0) - (x1 - curRight) > 0)
                                                {
                                                    s32 a;
                                                    s32 b;

                                                    a = curBack - y0;
                                                    b = curRight - x0;
                                                    newX = b + (0x1000 - b - a) / 2 + x0 -
                                                           (obj->tileBoxWidth >> 1);
                                                    newY = a + (0x1000 - a - b) / 2 + y0 - 0x100;
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_DOWN;
                                                }
                                            }
                                            else
                                            {
                                                switch ((u32)tile->blockShape)
                                                {
                                                case 8:
                                                    y0 += 0x800;
                                                    break;
                                                case 10:
                                                    x1 -= 0x800;
                                                    break;
                                                case 11:
                                                    x0 += 0x800;
                                                    break;
                                                default:
                                                    continue;
                                                }
                                                if (((x0 < tgtRight && x1 > curLeft) ||
                                                     (x1 > tgtLeft && x0 < curRight)) &&
                                                    y0 >= tgtBack && y0 < curBack)
                                                {
                                                    newY = y0 - 0x100;
                                                    flags |= 2;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_DOWN;
                                                }
                                            }
                                        }
                                    }
                                }
                                break;
                            }
                            case 2:
                            {
                                s32 col;
                                s32 end;
                                struct MapTile *tile;
                                s32 sub;
                                s32 x1;
                                s32 y0;
                                s32 y1;
                                s32 ok;

                                col = tgtLeft / 0x1000 - pass;
                                i = tgtFront / 0x1000;
                                end = (tgtBack - 1) / 0x1000;
                                for (; i <= end; i++)
                                {
                                    tile = obj_probe_tile_heights(obj, col, i, &hBase, &hLow, &hHigh);
                                    if (pass != 0)
                                    {
                                        sub = 0;
                                        if (tile->floorSlope > 3u)
                                        {
                                            if (obj->airborne && !obj->climbsInAir)
                                                hBase += 0x400;
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                            else if ((i << 12) <= obj->posY &&
                                                     ((i + 1) << 12) >= (obj->posY & ~0xFF))
                                            {
                                                if (tile->floorSlope == 6)
                                                    hBase += 0x1000 - (obj->posY & 0xF00);
                                                else if (tile->floorSlope == 4)
                                                    hBase += 0x1000;
                                            }
                                            else
                                                sub = obj->tileBoxDepth;
                                        }
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                        if ((hBase - sub > obj->prev.posZ && hBase - sub > curBase) ||
                                            (!obj->passesHardFloor && hBase == obj->prev.posZ &&
                                             tile->floorSlope == 1 && tile->kind == 1))
                                        {
                                            s32 edge;

                                            edge = (col + 1) << 12;
                                            if (edge > curLeft)
                                            {
                                                newX = edge + (obj->tileBoxWidth >> 1);
                                                flags |= 1;
                                                obj->hitTile = tile;
                                                obj->tileSides |= OBJ_SIDE_LEFT;
                                                break;
                                            }
                                        }
                                    }
                                    if (obj->usesUpperFloor)
                                    {
                                        sub = 0;
                                        if (pass != 0)
                                        {
                                            if ((u32)tile->blockShape - 4 <= 2)
                                            {
                                                if (obj->airborne && !obj->climbsInAir)
                                                    hHigh += 0x400;
                                                else if (tile->layers & obj->layers)
                                                    sub = 0x1000;
                                                else if ((i << 12) <= obj->posY &&
                                                         ((i + 1) << 12) >= (obj->posY & ~0xFF))
                                                {
                                                    if (tile->blockShape == 6)
                                                        hHigh += 0x1000 - (obj->posY & 0xF00);
                                                    else if (tile->blockShape == 4)
                                                        hHigh += 0x1000;
                                                }
                                                else
                                                    sub = obj->tileBoxDepth;
                                            }
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                        }
                                        if ((pass != 0 || tile->blockShape > 7) &&
                                            ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase &&
                                              hLow < tgtTop && hHigh - sub > obj->prev.posZ) ||
                                             (!obj->passesHardFloor && hHigh == obj->prev.posZ &&
                                              tile->kind == 1 && tile->blockShape == 1)))
                                        {
                                            y0 = i << 12;
                                            y1 = (i + 1) << 12;
                                            x1 = (col + 1) << 12;
                                            if (tile->blockShape == 14 && i == tgtFront / 0x1000)
                                            {
                                                if ((x1 - curLeft) - (curFront - y0) > 0)
                                                {
                                                    s32 x0;
                                                    s32 a;
                                                    s32 b;

                                                    a = curFront - y0;
                                                    x0 = x1 - 0x1000;
                                                    b = curLeft - x0;
                                                    newX = b + (0x1000 - b - a) / 2 +
                                                           (obj->tileBoxWidth >> 1) + x0;
                                                    newY = a + (0x1000 - a - b) / 2 +
                                                           (obj->tileBoxDepth - 0x100) + y0;
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_LEFT;
                                                }
                                            }
                                            else if (tile->blockShape == 15 && i == end)
                                            {
                                                if ((x1 - curLeft) - (y1 - curBack) > 0)
                                                {
                                                    s32 x0;
                                                    s32 a;
                                                    s32 b;

                                                    x0 = x1 - 0x1000;
                                                    b = curLeft - x0;
                                                    a = curBack - y0;
                                                    newX = a + (b - a) / 2 + x0 + (obj->tileBoxWidth >> 1);
                                                    newY = b + (a - b) / 2 + y0 - 0x100;
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_LEFT;
                                                }
                                            }
                                            else if (obj->passesLedges ||
                                                     (tile->kind != 5 && tile->kind != 7))
                                            {
                                                ok = pass;
                                                switch ((u32)tile->blockShape)
                                                {
                                                case 8:
                                                    y1 -= 0x800;
                                                    ok = 1;
                                                    break;
                                                case 9:
                                                    y0 += 0x800;
                                                    ok = 1;
                                                    break;
                                                case 10:
                                                    break;
                                                case 11:
                                                    x1 -= 0x800;
                                                    ok = 1;
                                                    break;
                                                }
                                                if (ok &&
                                                    ((y0 < tgtBack && y1 > curFront) ||
                                                     (y1 > tgtFront && y0 < curBack)) &&
                                                    x1 <= tgtLeft && x1 > curLeft)
                                                {
                                                    newX = x1 + (obj->tileBoxWidth >> 1);
                                                    flags |= 1;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_LEFT;
                                                }
                                            }
                                        }
                                    }
                                    if (obj->airborne && hBase < obj->prev.posZ &&
                                        !(obj->climbsInAir && tile->layers & obj->layers))
                                    {
                                        if (hLow == -1 || hHigh != obj->prev.posZ)
                                        {
                                            s32 edge;

                                            edge = (col + 1) << 12;
                                            if (edge > curLeft)
                                            {
                                                newX = edge + (obj->tileBoxWidth >> 1);
                                                flags |= 1;
                                                obj->hitTile = tile;
                                                obj->tileSides |= OBJ_SIDE_LEFT;
                                                break;
                                            }
                                        }
                                        else if (obj->usesUpperFloor)
                                        {
                                            y0 = i << 12;
                                            y1 = (i + 1) << 12;
                                            x1 = (col + 1) << 12;
                                            if (tile->blockShape == 13 && i == tgtFront / 0x1000)
                                            {
                                                if ((x1 - curLeft) - (curFront - y0) > 0)
                                                {
                                                    s32 x0;
                                                    s32 a;
                                                    s32 b;

                                                    a = curFront - y0;
                                                    x0 = x1 - 0x1000;
                                                    b = curLeft - x0;
                                                    newX = b + (0x1000 - b - a) / 2 +
                                                           (obj->tileBoxWidth >> 1) + x0;
                                                    newY = a + (0x1000 - a - b) / 2 +
                                                           (obj->tileBoxDepth - 0x100) + y0;
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_LEFT;
                                                }
                                            }
                                            else if (tile->blockShape == 12 && i == end)
                                            {
                                                if ((x1 - curLeft) - (y1 - curBack) > 0)
                                                {
                                                    s32 x0;
                                                    s32 a;
                                                    s32 b;

                                                    x0 = x1 - 0x1000;
                                                    b = curLeft - x0;
                                                    a = curBack - y0;
                                                    newX = a + (b - a) / 2 + x0 + (obj->tileBoxWidth >> 1);
                                                    newY = b + (a - b) / 2 + y0 - 0x100;
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_LEFT;
                                                }
                                            }
                                            else
                                            {
                                                switch ((u32)tile->blockShape)
                                                {
                                                case 8:
                                                    y0 += 0x800;
                                                    break;
                                                case 9:
                                                    y1 -= 0x800;
                                                    break;
                                                case 10:
                                                    x1 -= 0x800;
                                                    break;
                                                default:
                                                    continue;
                                                }
                                                if (((y0 < tgtBack && y1 > curFront) ||
                                                     (y1 > tgtFront && y0 < curBack)) &&
                                                    x1 <= tgtLeft && x1 > curLeft)
                                                {
                                                    newX = x1 + (obj->tileBoxWidth >> 1);
                                                    flags |= 1;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_LEFT;
                                                }
                                            }
                                        }
                                    }
                                }
                                break;
                            }
                            case 3:
                            {
                                s32 col;
                                s32 end;
                                struct MapTile *tile;
                                s32 sub;
                                s32 x0;
                                s32 y0;
                                s32 y1;
                                s32 ok;

                                col = (tgtRight - 1) / 0x1000 + pass;
                                i = tgtFront / 0x1000;
                                end = (tgtBack - 1) / 0x1000;
                                for (; i <= end; i++)
                                {
                                    tile = obj_probe_tile_heights(obj, col, i, &hBase, &hLow, &hHigh);
                                    if (pass != 0)
                                    {
                                        sub = 0;
                                        if (tile->floorSlope > 3u)
                                        {
                                            if (obj->airborne && !obj->climbsInAir)
                                                hBase += 0x400;
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                            else if ((i << 12) <= obj->posY &&
                                                     ((i + 1) << 12) >= (obj->posY & ~0xFF))
                                            {
                                                if (tile->floorSlope == 6)
                                                    hBase += 0x1000 - (obj->posY & 0xF00);
                                                else if (tile->floorSlope == 5)
                                                    hBase += 0x1000;
                                            }
                                            else
                                                sub = obj->tileBoxDepth;
                                        }
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                        if ((hBase - sub > obj->prev.posZ && hBase - sub > curBase) ||
                                            (!obj->passesHardFloor && hBase == obj->prev.posZ &&
                                             tile->floorSlope == 1 && tile->kind == 1))
                                        {
                                            s32 edge;

                                            edge = col << 12;
                                            if (edge < curRight)
                                            {
                                                newX = edge - (obj->tileBoxWidth >> 1);
                                                flags |= 1;
                                                obj->hitTile = tile;
                                                obj->tileSides |= OBJ_SIDE_RIGHT;
                                                break;
                                            }
                                        }
                                    }
                                    if (obj->usesUpperFloor)
                                    {
                                        sub = 0;
                                        if (pass != 0)
                                        {
                                            if ((u32)tile->blockShape - 4 <= 2)
                                            {
                                                if (obj->airborne && !obj->climbsInAir)
                                                    hHigh += 0x400;
                                                else if (tile->layers & obj->layers)
                                                    sub = 0x1000;
                                                else if ((i << 12) <= obj->posY &&
                                                         ((i + 1) << 12) >= (obj->posY & ~0xFF))
                                                {
                                                    if (tile->blockShape == 6)
                                                        hHigh += 0x1000 - (obj->posY & 0xF00);
                                                    else if (tile->blockShape == 5)
                                                        hHigh += 0x1000;
                                                }
                                                else
                                                    sub = obj->tileBoxDepth;
                                            }
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                        }
                                        if ((pass != 0 || tile->blockShape > 7) &&
                                            ((hLow >= 0 && hLow < curTop && hHigh - sub > curBase &&
                                              hLow < tgtTop && hHigh - sub > obj->prev.posZ) ||
                                             (!obj->passesHardFloor && hHigh == obj->prev.posZ &&
                                              tile->kind == 1 && tile->blockShape == 1)))
                                        {
                                            y0 = i << 12;
                                            y1 = (i + 1) << 12;
                                            x0 = col << 12;
                                            if (tile->blockShape == 12 && i == tgtFront / 0x1000)
                                            {
                                                if ((curRight - x0) - (curFront - y0) > 0)
                                                {
                                                    s32 a;
                                                    s32 b;

                                                    a = curRight - x0;
                                                    b = curFront - y0;
                                                    newX = b + (a - b) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                                    newY = a + (b - a) / 2 + y0 + (obj->tileBoxDepth - 0x100);
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_RIGHT;
                                                }
                                            }
                                            else if (tile->blockShape == 13 && i == end)
                                            {
                                                if ((curRight - x0) - (y1 - curBack) > 0)
                                                {
                                                    s32 a;
                                                    s32 b;

                                                    a = curRight - x0;
                                                    b = curBack - y0;
                                                    newX = a + (0x1000 - a - b) / 2 + x0 -
                                                           (obj->tileBoxWidth >> 1);
                                                    newY = b + (0x1000 - b - a) / 2 + y0 - 0x100;
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_RIGHT;
                                                }
                                            }
                                            else if (obj->passesLedges ||
                                                     (tile->kind != 5 && tile->kind != 7))
                                            {
                                                ok = pass;
                                                switch ((u32)tile->blockShape)
                                                {
                                                case 8:
                                                    y1 -= 0x800;
                                                    ok = 1;
                                                    break;
                                                case 9:
                                                    y0 += 0x800;
                                                    ok = 1;
                                                    break;
                                                case 10:
                                                    x0 += 0x800;
                                                    ok = 1;
                                                    break;
                                                case 11:
                                                    break;
                                                }
                                                if (ok &&
                                                    ((y0 < tgtBack && y1 > curFront) ||
                                                     (y1 > tgtFront && y0 < curBack)) &&
                                                    x0 >= tgtRight && x0 < curRight)
                                                {
                                                    newX = x0 - (obj->tileBoxWidth >> 1);
                                                    flags |= 1;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_RIGHT;
                                                }
                                            }
                                        }
                                    }
                                    if (obj->airborne && hBase < obj->prev.posZ &&
                                        !(obj->climbsInAir && tile->layers & obj->layers))
                                    {
                                        if (hLow == -1 || hHigh != obj->prev.posZ)
                                        {
                                            s32 edge;

                                            edge = col << 12;
                                            if (edge < curRight)
                                            {
                                                newX = edge - (obj->tileBoxWidth >> 1);
                                                flags |= 1;
                                                obj->hitTile = tile;
                                                obj->tileSides |= OBJ_SIDE_RIGHT;
                                                break;
                                            }
                                        }
                                        else if (obj->usesUpperFloor)
                                        {
                                            y0 = i << 12;
                                            y1 = (i + 1) << 12;
                                            x0 = col << 12;
                                            if (tile->blockShape == 15 && i == tgtFront / 0x1000)
                                            {
                                                if ((curRight - x0) - (curFront - y0) > 0)
                                                {
                                                    s32 a;
                                                    s32 b;

                                                    a = curRight - x0;
                                                    b = curFront - y0;
                                                    newX = b + (a - b) / 2 + x0 - (obj->tileBoxWidth >> 1);
                                                    newY = a + (b - a) / 2 + y0 + (obj->tileBoxDepth - 0x100);
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_RIGHT;
                                                }
                                            }
                                            else if (tile->blockShape == 14 && i == end)
                                            {
                                                if ((curRight - x0) - (y1 - curBack) > 0)
                                                {
                                                    s32 a;
                                                    s32 b;

                                                    a = curRight - x0;
                                                    b = curBack - y0;
                                                    newX = a + (0x1000 - a - b) / 2 + x0 -
                                                           (obj->tileBoxWidth >> 1);
                                                    newY = b + (0x1000 - b - a) / 2 + y0 - 0x100;
                                                    flags = 3;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_RIGHT;
                                                }
                                            }
                                            else
                                            {
                                                switch ((u32)tile->blockShape)
                                                {
                                                case 8:
                                                    y0 += 0x800;
                                                    break;
                                                case 9:
                                                    y1 -= 0x800;
                                                    break;
                                                case 11:
                                                    x0 += 0x800;
                                                    break;
                                                default:
                                                    continue;
                                                }
                                                if (((y0 < tgtBack && y1 > curFront) ||
                                                     (y1 > tgtFront && y0 < curBack)) &&
                                                    x0 >= tgtRight && x0 < curRight)
                                                {
                                                    newX = x0 - (obj->tileBoxWidth >> 1);
                                                    flags |= 1;
                                                    obj->hitTile = tile;
                                                    obj->tileSides |= OBJ_SIDE_RIGHT;
                                                }
                                            }
                                        }
                                    }
                                }
                                break;
                            }
                            case 4:
                            {
                                s32 cx;
                                s32 cy;
                                struct MapTile *tile;
                                s32 sub;

                                cx = tgtLeft / 0x1000 - 1;
                                cy = tgtFront / 0x1000 - 1;
                                if (((cx + 1) << 12) > curLeft && ((cy + 1) << 12) > curFront)
                                {
                                    tile = obj_probe_tile_heights(obj, cx, cy, &hBase, &hLow, &hHigh);
                                    sub = 0;
                                    if (tile->floorSlope > 3u)
                                    {
                                        if (obj->airborne && !obj->climbsInAir)
                                            hBase += 0x400;
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                    }
                                    else if (tile->layers & obj->layers)
                                        sub = 0x1000;
                                    if (hBase - sub > obj->prev.posZ && hBase - sub > curBase &&
                                        ((cy + 1) << 12) > curFront)
                                    {
                                        newY = ((cy + 1) << 12) + (obj->tileBoxDepth - 0x100);
                                        flags |= 2;
                                        obj->hitTile = tile;
                                        obj->tileSides |= OBJ_SIDE_UP;
                                        break;
                                    }
                                    if (obj->usesUpperFloor)
                                    {
                                        sub = 0;
                                        if ((u32)tile->blockShape - 4 <= 2)
                                        {
                                            if (obj->airborne && !obj->climbsInAir)
                                                hHigh += 0x400;
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                        }
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                        if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->prev.posZ &&
                                            hLow < curTop && hHigh - sub > curBase &&
                                            ((cy + 1) << 12) > curFront)
                                        {
                                            newY = ((cy + 1) << 12) + (obj->tileBoxDepth - 0x100);
                                            flags |= 2;
                                            obj->hitTile = tile;
                                            obj->tileSides |= OBJ_SIDE_UP;
                                        }
                                    }
                                }
                                break;
                            }
                            case 5:
                            {
                                s32 cx;
                                s32 cy;
                                struct MapTile *tile;
                                s32 sub;

                                cx = (tgtRight - 0x100) / 0x1000 + 1;
                                cy = tgtFront / 0x1000 - 1;
                                if ((cx << 12) < curRight && ((cy + 1) << 12) > curFront)
                                {
                                    tile = obj_probe_tile_heights(obj, cx, cy, &hBase, &hLow, &hHigh);
                                    sub = 0;
                                    if (tile->floorSlope > 3u)
                                    {
                                        if (obj->airborne && !obj->climbsInAir)
                                            hBase += 0x400;
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                    }
                                    else if (tile->layers & obj->layers)
                                        sub = 0x1000;
                                    if (hBase - sub > obj->prev.posZ && hBase - sub > curBase &&
                                        ((cy + 1) << 12) > curFront)
                                    {
                                        newY = ((cy + 1) << 12) + (obj->tileBoxDepth - 0x100);
                                        flags |= 2;
                                        obj->hitTile = tile;
                                        obj->tileSides |= OBJ_SIDE_UP;
                                        break;
                                    }
                                    if (obj->usesUpperFloor)
                                    {
                                        sub = 0;
                                        if ((u32)tile->blockShape - 4 <= 2)
                                        {
                                            if (obj->airborne && !obj->climbsInAir)
                                                hHigh += 0x400;
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                        }
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                        if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->prev.posZ &&
                                            hLow < curTop && hHigh - sub > curBase &&
                                            ((cy + 1) << 12) > curFront)
                                        {
                                            newY = ((cy + 1) << 12) + (obj->tileBoxDepth - 0x100);
                                            flags |= 2;
                                            obj->hitTile = tile;
                                            obj->tileSides |= OBJ_SIDE_UP;
                                        }
                                    }
                                }
                                break;
                            }
                            case 6:
                            {
                                s32 cx;
                                s32 cy;
                                struct MapTile *tile;
                                s32 sub;

                                cx = tgtLeft / 0x1000 - 1;
                                cy = (tgtBack - 0x100) / 0x1000 + 1;
                                if (((cx + 1) << 12) > curLeft && (cy << 12) < curBack)
                                {
                                    tile = obj_probe_tile_heights(obj, cx, cy, &hBase, &hLow, &hHigh);
                                    sub = 0;
                                    if (tile->floorSlope > 3u)
                                    {
                                        if (obj->airborne && !obj->climbsInAir)
                                            hBase += 0x400;
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                    }
                                    else if (tile->layers & obj->layers)
                                        sub = 0x1000;
                                    if (hBase - sub > obj->prev.posZ && hBase - sub > curBase &&
                                        (cy << 12) < curBack)
                                    {
                                        newY = (cy << 12) - 0x100;
                                        flags |= 2;
                                        obj->hitTile = tile;
                                        obj->tileSides |= OBJ_SIDE_DOWN;
                                        break;
                                    }
                                    if (obj->usesUpperFloor)
                                    {
                                        sub = 0;
                                        if ((u32)tile->blockShape - 4 <= 2)
                                        {
                                            if (obj->airborne && !obj->climbsInAir)
                                                hHigh += 0x400;
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                        }
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                        if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->prev.posZ &&
                                            hLow < curTop && hHigh - sub > curBase && (cy << 12) < curBack)
                                        {
                                            newY = (cy << 12) - 0x100;
                                            flags |= 2;
                                            obj->hitTile = tile;
                                            obj->tileSides |= OBJ_SIDE_DOWN;
                                        }
                                    }
                                }
                                break;
                            }
                            case 7:
                            {
                                s32 cx;
                                s32 cy;
                                struct MapTile *tile;
                                s32 sub;

                                cx = (tgtRight - 0x100) / 0x1000 + 1;
                                cy = (tgtBack - 0x100) / 0x1000 + 1;
                                if ((cx << 12) < curRight && (cy << 12) < curBack)
                                {
                                    tile = obj_probe_tile_heights(obj, cx, cy, &hBase, &hLow, &hHigh);
                                    sub = 0;
                                    if (tile->floorSlope > 3u)
                                    {
                                        if (obj->airborne && !obj->climbsInAir)
                                            hBase += 0x400;
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                    }
                                    else if (tile->layers & obj->layers)
                                        sub = 0x1000;
                                    if (hBase - sub > obj->prev.posZ && hBase - sub > curBase &&
                                        (cy << 12) < curBack)
                                    {
                                        newY = (cy << 12) - 0x100;
                                        flags |= 2;
                                        obj->hitTile = tile;
                                        obj->tileSides |= OBJ_SIDE_DOWN;
                                        break;
                                    }
                                    if (obj->usesUpperFloor)
                                    {
                                        sub = 0;
                                        if ((u32)tile->blockShape - 4 <= 2)
                                        {
                                            if (obj->airborne && !obj->climbsInAir)
                                                hHigh += 0x400;
                                            else if (tile->layers & obj->layers)
                                                sub = 0x1000;
                                        }
                                        else if (tile->layers & obj->layers)
                                            sub = 0x1000;
                                        if (hLow >= 0 && hLow < tgtTop && hHigh - sub > obj->prev.posZ &&
                                            hLow < curTop && hHigh - sub > curBase && (cy << 12) < curBack)
                                        {
                                            newY = (cy << 12) - 0x100;
                                            flags |= 2;
                                            obj->hitTile = tile;
                                            obj->tileSides |= OBJ_SIDE_DOWN;
                                        }
                                    }
                                }
                                break;
                            }
                            }
                            if (flags & 1)
                            {
                                u32 width;

                                obj->posX = newX;
                                width = obj->tileBoxWidth;
                                curLeft = newX - (width >> 1);
                                curRight = curLeft + width;
                            }
                            if (flags & 2)
                            {
                                obj->posY = newY;
                                curFront = newY - (obj->tileBoxDepth - 0x100);
                                curBack = curFront + obj->tileBoxDepth;
                            }
                            if (*list == -1)
                                break;
                        }
                    }
                }
                if (HIT_TILE(obj) && obj->moveMode && obj->moveStopsAtTiles)
                    obj_finish_move_step(obj);
            }
        }
    }
    return obj->tileSides;
}
