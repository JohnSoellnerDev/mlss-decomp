/* Small operations of the map objects, the base class (obj_*) and the bros (bro_*): what they show, their
 * tween and jump state, the sprites attached to a bro. */

#include "global.h"
#include "field/bro_sounds.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "field/obj_flags.h"
#include "gfx/sprite_parts.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "struct/map_tile.h"
#include "struct/bro_sprite.h"

static inline void obj_alloc_entry_inl(struct FieldObj *obj, u8 mode)
{
    if (obj->entrySprite != 0xFFFF)
    {
        s32 shift = 0;

        while (((((u8)(obj->sprite->palMask >> shift)) ^ 1) & 1) != 0)
            shift++;
        obj->entry =
            sprite_alloc(obj->spriteTable, mode, obj->entrySprite, (u8)(shift + 0x10), 0xFFFF, 0xFFFF);
        obj->entryAllocated = 1;
    }
}

/* Shows or hides the object's sprite. An object with a sprite entry of its own takes the entry or gives it
 * up. */
void obj_set_visible(struct FieldObj *obj, u32 linked)
{
    if (obj->spriteKindIndex == 0xFF)
        return;
    if (obj->visible == linked)
        return;
    obj->visible = linked;
    if (linked != 0)
    {
        u32 mode = obj->sprite->flags.bits.mode;

        obj_queue_update(obj->sprite);
        obj->sprite->flags.bits.mode = mode;
        if (obj->ownEntry)
        {
            if (obj->entry != 0xFF)
                menu_entry_mark_1(obj->spriteTable, obj->entry);
            else
                obj_alloc_entry_inl(obj, 0xFF);
        }
    }
    else
    {
        if (obj->entry != 0xFF)
            menu_entry_mark_2(obj->spriteTable, obj->entry);
        obj->shadow = linked;
        unlink_d54(obj->sprite);
    }
}

struct FieldBits378
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b23 : 2;
    u8 b45 : 2;
    u8 b67 : 2;
};

struct FieldBits379
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

/* Whether the object moves and takes part in contacts. */
void obj_set_active(struct FieldObj *obj, u32 on)
{
    obj->active = on;
}

/* Lets the sprite's priority follow the map cell again. */
void obj_set_auto_priority(struct FieldObj *obj)
{
    obj->autoPriority = 1;
    obj->updateLevels = 1;
}

/* Fixes the sprite's priorities: `low` below and `high` above the upper layer; the shadow takes `high`. */
void obj_set_priority(struct FieldObj *obj, u32 low, u32 high)
{
    obj->autoPriority = 0;
    obj->sprite->priority.bits.prio0 = low;
    obj->sprite->priority.bits.prio1 = high;
    obj->shadowPriority = high;
}

/* Shows sprite tableIdx of the object's table; obj_undo_override_1 undoes it. */
void obj_set_table_sprite(struct FieldObj *obj, u8 tableIdx)
{
    u16 newId = obj->spriteKinds[tableIdx];

    obj->prevSpriteKind = obj->spriteKind;
    obj->spriteKind = newId;
    if (obj->prevSpriteKind != newId)
    {
        obj_load_sprite(obj);
        obj_restart_anim(obj, 1, -1, -1);
    }
    obj->prevIdOverridden = 1;
}

/* Shows sprite idx of the object's table for a while; obj_undo_override_0 undoes it. */
void obj_override_table_sprite(struct FieldObj *obj, u8 idx)
{
    u16 newId = obj->spriteKinds[idx];

    obj->nextSpriteKind = obj->spriteKind;
    obj->spriteKind = newId;
    if (obj->nextSpriteKind != newId)
    {
        obj_load_sprite(obj);
        obj_restart_anim(obj, 1, -1, -1);
    }
    obj->idOverridden = 1;
}

/* Turns the object to direction `dir` (0-7). */
void obj_set_dir(struct FieldObj *obj, u8 stage)
{
    FIELD_OBJ_SET(obj, dir, stage);
    obj->heading = stage << 5;
    FIELD_OBJ_SET(obj, prev.dir, obj->dir);
    obj->prev.heading = obj->heading;
    OBJ_CALL(obj, syncFacing, 0);
}

/* Sets the speed of the object's animations (0x10 = 1.0). */
void obj_set_anim_speed(struct FieldObj *obj, s8 mode)
{
    obj->animSpeed = mode;
    obj->sprite->animSpeed = mode;
}

/* Starts the current animation again. */
void obj_reload_anim(struct FieldObj *obj)
{
    sprite_set_anim(obj->sprite, obj->sprite->anim, 0, NULL, 0);
}

void obj_set_move_speed(struct FieldObj *obj, s16 speed)
{
    obj->moveSpeed = speed;
}

void obj_stop_rotation_tween(struct FieldObj *obj)
{
    obj->rotationMode = 0;
}

void obj_stop_stretch_y_tween(struct FieldObj *obj)
{
    obj->stretchYMode = 0;
}

void obj_stop_stretch_x_tween(struct FieldObj *obj)
{
    obj->stretchXMode = 0;
}

void obj_stop_scale_y_tween(struct FieldObj *obj)
{
    obj->scaleYMode = 0;
}

void obj_stop_scale_x_tween(struct FieldObj *obj)
{
    obj->scaleXMode = 0;
}

/* the two bytes from moveMode to moveStopsAtTiles */
#define MOVE_BYTE(obj, n) (&(obj)->blinkTimer)[1 + (n)]

u8 obj_rotation_tween_running(struct FieldObj *obj)
{
    u32 v = MOVE_BYTE(obj, 1) & 0x30;
    u8 r = v;

    while (v != 0)
    {
        r = 1;
        break;
    }
    return r;
}

s32 obj_stretch_y_tween_running(struct FieldObj *obj)
{
    u32 modeBits = MOVE_BYTE(obj, 1) & 0xC;
    u8 result = modeBits;

    while (modeBits != 0)
    {
        result = 1;
        break;
    }
    return result;
}

s32 obj_stretch_x_tween_running(struct FieldObj *obj)
{
    u32 mode = MOVE_BYTE(obj, 1) & 0x3;
    u8 active = mode;

    while (mode != 0)
    {
        active = 1;
        break;
    }
    return active;
}

u8 obj_scale_y_tween_running(struct FieldObj *obj)
{
    u32 bits = MOVE_BYTE(obj, 0) & 0xC0;
    u8 anySet = bits;

    while (bits != 0)
    {
        anySet = 1;
        break;
    }
    return anySet;
}

u8 obj_scale_x_tween_running(struct FieldObj *obj)
{
    u32 mode = MOVE_BYTE(obj, 0) & 0x30;
    u8 active = mode;
    while (mode != 0)
    {
        active = 1;
        break;
    }
    return active;
}

/* Starts to turn the sprite by angleArg (0x100 = a full turn); the sign of dir is the way round. TWEEN_STEP
 * turns by stepOrFramesArg a frame, TWEEN_TIMED takes that many frames. */
u32 obj_tween_rotation(struct FieldObj *obj, u32 mode, s32 angleArg, s32 dir, s32 stepOrFramesArg)
{
    u16 angle = angleArg;
    u16 stepOrFrames = stepOrFramesArg;

    if (mode == 2 && angle == 0)
        return 0;
    obj->rotationStart = obj->sprite->rotation;
    if (dir >= 0)
        dir = 1;
    else
        dir = -1;
    obj->rotationTarget = angle * (dir << 8);
    if (mode == 1)
        obj->rotationStep = stepOrFrames * dir;
    else
        obj->rotationFrames = stepOrFrames;
    obj->rotationOffset = 0;
    obj->rotationCount = 0;
    obj->rotationMode = mode;
    return 1;
}

/* Whether a jump started by obj_start_jump goes on. */
u8 obj_jump_running(struct FieldObj *obj)
{
    return obj->moveHeld != 0;
}

/* Starts a jump with the launch speed `value` (mode 0) or `value` pixels high. */
void obj_start_jump(struct FieldObj *obj, u32 mode, u32 value)
{
    s32 speed = obj->moveSpeed;

    if (mode == 0)
        obj_jump_at_speed(obj, value, -1, -1);
    else
        obj_jump_to_height(obj, value, -1, -1);
    obj->moveSpeed = speed;
    obj->moveHeld = 1;
}

/* Sets the gravity of the next jump; obj_end_jump puts the old one back. */
void obj_set_jump_gravity(struct FieldObj *obj, s32 limit)
{
    obj->savedGravity = obj->defaultGravity;
    obj->defaultGravity = limit;
}

u8 obj_move_running(struct FieldObj *obj)
{
    u32 bits = MOVE_BYTE(obj, 0) & 0x7;
    u8 anySet = bits;

    while (bits != 0)
    {
        anySet = 1;
        break;
    }
    return anySet;
}

extern const u8 gObjMoveTableMode1[];

/* Starts blinking slower and slower (mode 1) or faster and faster. */
void obj_start_blink(struct FieldObj *obj, u32 mode)
{
    obj->blinkEnd = obj->sprite->flags.bits.mode;
    obj->blinkMode = mode;
    obj->blinkPtr = mode == 1 ? (u8 *)(gObjMoveTableMode1 + 1) : (u8 *)(gFrameAttrTable + 0x31);
    obj->blinkTimer = *obj->blinkPtr;
    obj_set_visible(obj, 0);
}

/* Compares two objects by height for the draw order. Objects on the same map layer with a slope below one of
 * them count as equal. */
s32 obj_compare_depth(struct FieldObj *a, struct FieldObj *b)
{
    if (a->depth != b->depth &&
        ((a->slopeDir == 0 && b->slopeDir == 0) || !(a->tile->layers & b->tile->layers)))
        return a->depth - b->depth;
    return 0;
}

/* Lets the object settle on the floor and works out its height in the draw order. One that is linked to
 * another counts as standing on it until it is above that one's top. */
void obj_update_depth(struct FieldObj *obj, struct FieldObj **list, u8 idx)
{
    struct FieldObj *linked;
    s32 drawH;

    OBJ_CALL(obj, settleOnTiles, idx);
    linked = 0;
    if (obj->linkIndex != -1)
    {
        linked = list[obj->linkIndex];
        if (obj->posZ >= linked->posZ + linked->zOffset + linked->boxHeight)
        {
            obj->prev.standingOn = 0xFF;
            obj->standingOn = 0xFF;
            obj->linkIndex = -1;
            linked = 0;
        }
    }
    drawH = obj->posZ;
    if (linked != 0)
        drawH += linked->zOffset + linked->boxHeight;
    obj->depth = drawH;
}

/* Forgets what the object touches and stands on. */
void obj_clear_contacts(struct FieldObj *obj)
{
    obj->touchedIndex = 0xFF;
    obj->standingOn = 0xFF;
    obj->linkIndex = -1;
    obj->objSides = 0;
    obj->objContact = 0;
    obj->touchedBro = 0;
    obj->touchedObj = 0;
    obj->tileSides = 0;
    obj->tileContact = 0;
}

void obj_entry_activate(struct FieldObj *obj)
{
    menu_entry_mark_1(obj->spriteTable, obj->entry);
}

void obj_entry_release(struct FieldObj *obj)
{
    menu_entry_mark_2(obj->spriteTable, obj->entry);
}

/* Gives up the object's sprite entry. */
void obj_free_entry(struct FieldObj *obj, u8 restorePalette)
{
    menu_entry_refresh(obj->spriteTable, obj->entry, restorePalette);
    obj->ownEntry = 0;
    obj->entry = 0xFF;
    obj->entrySprite = 0xFFFF;
}

/* Takes a sprite entry for the object's own sprite; its palette is the first one the sprite uses. */
void obj_alloc_entry(struct FieldObj *obj, u8 mode)
{
    if (obj->entrySprite != 0xFFFF)
    {
        s32 firstSlot = 0;

        while (((((u8)(obj->sprite->palMask >> firstSlot)) ^ 1) & 1) != 0)
            firstSlot++;
        obj->entry = sprite_alloc(obj->spriteTable, mode, obj->entrySprite, firstSlot + 0x10, 0xFFFF, 0xFFFF);
        obj->entryAllocated = 1;
    }
}

/* Gives the object a sprite entry of its own for sprite spriteKey. */
void obj_request_entry(struct FieldObj *obj, u32 spriteKey)
{
    obj->entrySprite = spriteKey;
    obj->ownEntry = 1;
    obj_alloc_entry(obj, obj->entry);
}

/* The direction the object has moved in since the last frame, -1 if it has not. */
u32 obj_move_angle(struct FieldObj *obj)
{
    if (obj->posY == obj->prev.posY && obj->posX == obj->prev.posX)
        return -1;
    return arc_tan2(obj->prev.posY - obj->posY, obj->posX - obj->prev.posX);
}

/* Forgets the jump and goes back to the walking speed. */
void obj_reset_jump(struct FieldObj *obj)
{
    s32 *p24C;
    s32 *p250;
    obj->jumpFrame = -1;
    obj->rising = 0;
    p24C = &obj->jumpStartZ;
    p250 = &obj->jumpStartOffset;

    *p250 = -1;
    *p24C = -1;
    obj->moveSpeed = obj->savedMoveSpeed;
}

/* Sets the speeds for walking and in the air, and how the object jumps. */
void obj_set_speeds(struct FieldObj *obj, u16 speed, u32 airSpeed, u32 jumpSpeed, u32 gravity)
{
    obj->moveSpeed = speed;
    obj->walkSpeed = speed;
    obj->airSpeed = airSpeed;
    obj->defaultJumpSpeed = jumpSpeed;
    obj->defaultGravity = gravity;
    obj->jumpSpeed = 0;
    obj->jumpFrame = -1;
    obj->jumpStartZ = -1;
    obj->jumpStartOffset = -1;
}

/* Puts the object at (x, y, z), or moves it by that if addOffset is set. With copyPos it counts as having
 * been there before, so it does not collide on the way. */
void obj_place(struct FieldObj *obj, s32 x, s32 y, s32 z, u32 copyPos, u32 addOffset)
{
    if (addOffset == 0)
    {
        obj->posX = x;
        obj->posY = y;
        obj->zOffset = z;
    }
    else
    {
        obj->posX += x;
        obj->posY += y;
        obj->zOffset += obj->posZ + z;
    }
    obj->posZ = 0;
    if (copyPos != 0)
    {
        obj->prev.posX = obj->posX;
        obj->prev.posY = obj->posY;
        obj->prev.posZ = 0;
        obj->prev.zOffset = obj->zOffset;
        if (obj->map != 0)
        {
            OBJ_CALL(obj, settleOnTiles, 1);
        }
    }
    obj->updateLevels = 1;
}

/* Puts the sprite into the draw list, whether it is there or not (obj_set_visible does it only once). */
void obj_show_sprite(struct FieldObj *obj)
{
    u32 mode;

    if (obj->spriteKindIndex != 0xFF)
    {
        obj->visible = 1;
        mode = obj->sprite->flags.bits.mode;
        obj_queue_update(obj->sprite);
        obj->sprite->flags.bits.mode = mode;
        if (obj->ownEntry != 0)
            obj_alloc_entry(obj, 0xFF);
    }
}

/* Destructor; bit 0 of flags: frees the object, too. */
void obj_destroy(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gObjBaseClass;
    if (flags & 1)
        heap_free_b(obj);
}

/* Constructor of a bro. */
struct FieldObj *bro_init(struct FieldObj *obj, s32 def, u32 index)
{
    obj_init(obj, def, index);
    obj->klass = &gBroClass;
    obj->u.bro.counter = 0;
    obj->u.bro.contactIndex = 0x7F;
    obj->u.bro.prevContactIndex = 0x7F;
    obj->u.bro.blockIndex = 0xFF;
    obj->u.bro.zoneWidth = 0xE;
    obj->u.bro.zoneHeight = 7;
    obj->u.bro.contactKind = 0;
    obj->u.bro.busy = 0;
    obj->u.bro.joined = 0;
    obj->u.bro.queuePos = 0;
    obj->u.bro.queueing = 0;
    obj->u.bro.meetsChars = 0;
    obj->u.bro.meetsBoards = 0;
    obj->u.bro.meetsBlocks = 0;
    obj->u.bro.meetsEnemies = 0;
    obj->u.bro.unk352_4 = 0;
    obj->u.bro.unk352_5 = 0;
    obj->alwaysOnScreen = 1;
    obj->usesFinalPriority = 1;
    obj->u.bro.canTurn = 1;
    obj->u.bro.attached = NULL;
    return obj;
}

extern u8 *gSelectStateCodePtrTable[];

/* Picks the object's state code (body) for `mode`. The base code comes from its character's table
 * (gSelectStateCodePtrTable[index], 0 or 1) at its action. For actions 0-4 and 0xD, modes 0-4 override it for
 * one character or the other (rising picks between pairs); in mode 2 character 0 also turns 7 into 0xC and 9
 * into 0xE. Last, codes 7 and 0xC become their variants 8 and 0xD when last frame's code was that variant,
 * prevContactTool is set, or the previous action is 6 or 7. */
void bro_select_pose(struct FieldObj *obj, u32 mode)
{
    s32 code = *(s8 *)(gSelectStateCodePtrTable[obj->index] + obj->action);

    if ((obj->action >= ACTION_STAND && obj->action <= BRO_SWIM) || obj->action == BRO_APPROACH)
    {
        switch (mode)
        {
        case 0:
            if (code == 1 && !obj->rising)
                code = 0;
            break;
        case 1:
            if (obj->index == 0)
                code = 0x17;
            break;
        case 2:
            if (obj->index == 0)
            {
                if (code == 1 && obj->rising)
                    code = 0xF;
                else
                    code = 0xB;
            }
            break;
        case 3:
            if (obj->index == 1)
                code = 0x10;
            break;
        case 4:
            if (obj->index == 1)
                code = 0x12;
            break;
        case 5:
        case 6:
        default:
            break;
        }
    }
    if (obj->index == 0 && mode == 2)
    {
        if (code == 7)
            code = 0xC;
        else if (code == 9)
            code = 0xE;
    }
    if (code == 7)
    {
        if (obj->u.bro.prevPose == 8 || obj->u.bro.prevContactTool != -1 ||
            obj->prev.action == BRO_HAMMER_STOP_HIGH || obj->prev.action == BRO_HAMMER_STOP_LOW)
            code = 8;
    }
    else if (code == 0xC)
    {
        if (obj->u.bro.prevPose == 0xD || obj->u.bro.prevContactTool != -1 ||
            obj->prev.action == BRO_HAMMER_STOP_HIGH || obj->prev.action == BRO_HAMMER_STOP_LOW)
            code = 0xD;
    }
    obj->u.bro.pose = code;
}

/* Keeps what this frame found out about the bro for the next one. */
void bro_end_frame(struct FieldObj *obj)
{
    obj_store_previous(obj);
    FIELD_OBJ_SET(obj, u.bro.prevContactIndex, obj->u.bro.contactIndex);
    FIELD_OBJ_SET(obj, u.bro.prevContactByShot, obj->u.bro.contactByShot);
    obj->u.bro.prevContactChild = obj->u.bro.contactChild;
    obj->u.bro.prevBlockIndex = obj->u.bro.blockIndex;
    obj->u.bro.prevContactKind = obj->u.bro.contactKind;
    obj->u.bro.prevContactTool = obj->u.bro.contactTool;
    FIELD_OBJ_SET(obj, u.bro.prevSides, obj->u.bro.sides);
    FIELD_OBJ_SET(obj, u.bro.prevKind, obj->u.bro.kind);
    obj->u.bro.prevPose = obj->u.bro.pose;
    obj->u.bro.prevLinkIndex = obj->linkIndex;
    obj->u.bro.prevSpeedX = obj->speedX;
    obj->u.bro.prevSpeedY = obj->speedY;
    obj->u.bro.wasInZone = obj->u.bro.inZone;
    obj->u.bro.button->prevBlockReasons = obj->u.bro.button->blockReasons;
    obj->u.bro.button->prevBlocked = obj->u.bro.button->blocked;
    obj->u.bro.button->blockReasons = 0;
}

/* Places the bro's sprite and the second one attached to him for a camera at (camX, camY). */
void bro_place_sprite(struct FieldObj *obj, u16 camX, u16 camY, void *objs)
{
    s32 sx;
    s32 sy;

    if (obj->u.bro.drawnBelowAll)
    {
        if (obj->visible && !obj->disabled)
        {
            obj->screenX = sx = obj->posX / 0x100 - (s16)camX;
            sy = (obj->posY - obj->posZ) / 0x100 - (s16)camY - 3;
            obj->screenY = sy;
            obj->sprite->x = obj->screenX + obj->spriteOfsX;
            obj->sprite->y = (u16)(obj->screenY - obj->zOffset / 0x100 + (obj->spriteOfsY + 4));
            obj->sprite->depth = 0xFFFF;
            obj->screenZ = 0;
        }
    }
    else
    {
        obj_place_sprite(obj, camX, camY, objs);
    }

    if (!obj->u.bro.attached->flags.bits.hidden && obj->u.bro.attachedFollows)
    {
        obj->u.bro.attached->x = obj->sprite->x + obj->u.bro.attachedX;
        obj->u.bro.attached->y = obj->sprite->y + obj->u.bro.attachedY;
        obj->u.bro.attached->depth = obj->sprite->depth + obj->u.bro.attachedDepth;
        obj->u.bro.attached->priority.bits.prio0 = obj->sprite->priority.bits.prio0;
    }
}

/* Creates the bro's two sprites, from what bro_save_sprites has saved if there is something. */
void bro_create_sprites(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table)
{
    obj_build_sprite(obj, ids, extras, table);
    if (obj->u.bro.attachedSave.valid)
    {
        obj->u.bro.attached = create_obj_de4(0, obj->u.bro.attachedKind, 1, -1, -1, -1, -1);
        sprite_set_anim(obj->u.bro.attached, obj->u.bro.attachedSave.anim, -1, NULL, 0);
        sprite_set_anim(obj->u.bro.attached, obj->u.bro.attachedSave.anim, obj->u.bro.attachedSave.frame,
                        NULL, 0);
        obj_queue_update(obj->u.bro.attached);
        obj->u.bro.attached->oam.bits.flipX = obj->u.bro.attachedSave.flipX;
        obj->u.bro.attached->priority.bits.prio0 = obj->u.bro.attachedSave.prio0;
        obj->u.bro.attached->priority.bits.prio1 = obj->u.bro.attachedSave.prio1;
        obj->u.bro.attached->flags.bits.mode = obj->u.bro.attachedSave.mode;
        obj->u.bro.attached->flags.bits.animDone = obj->u.bro.attachedSave.animDone;
        obj->u.bro.attached->flags.bits.hold = obj->u.bro.attachedSave.hold;
        obj->u.bro.attached->frameTime = obj->u.bro.attachedSave.frameTime;
        obj->u.bro.attached->animTime = obj->u.bro.attachedSave.animTime;
        obj->u.bro.attached->scaleX = obj->u.bro.attachedSave.scaleX;
        obj->u.bro.attached->scaleY = obj->u.bro.attachedSave.scaleY;
        obj->u.bro.attachedSave.valid = 0;
    }
    else
    {
        obj->u.bro.attached = create_obj_de4(0, -1, 1, -1, -1, -1, -1);
    }
}

static inline void set_flags378_b1(u8 *p, u32 v)
{
    ((struct FieldBits378 *)p)->b1 = v;
}

static inline void set_flags379_b0(u8 *p, u32 v)
{
    ((struct FieldBits379 *)p)->b0 = v;
}

/* Saves the bro's two sprites, so that bro_create_sprites can build them again. */
void bro_save_sprites(struct FieldObj *obj)
{
    obj_save_sprite(obj);
    if (!obj->u.bro.attached->flags.bits.hidden)
    {
        SAVE_SPRITE(obj->u.bro.attachedSave, obj->u.bro.attached)
    }
}

/* Animates the bro and places the sprites that belong to him. */
void bro_update_anim(struct FieldObj *obj, u8 force)
{
    u8 frameIndex;
    u32 dirBit;
    s32 extraFlag;

    if (obj->action >= ACTION_STAND && obj->action <= ACTION_FALL)
    {
        extraFlag = 0;
        if (!obj->dirMode)
        {
            frameIndex = obj->sprite->anim;
            dirBit = 0;
        }
        else
        {
            u8 attr = gFrameAttrTable[(obj->dirMode << 4) + (obj->allDirsDrawn << 3) + obj->dir];
            frameIndex = attr & 0x7F;
            dirBit = attr >> 7;
            if (obj->defaultSprite && (obj->state == 2 || obj->state == 3) &&
                (obj->action == ACTION_RISE || obj->action == ACTION_FALL))
                frameIndex += (obj->action - 1) * 5;
        }
        if (obj->action == ACTION_WALK && obj->prev.action == ACTION_STAND &&
            (obj->state == 2 || obj->state == 3))
            extraFlag = 1;
        if (obj->sprite->anim != frameIndex || obj->sprite->oam.bits.flipX != dirBit || force != 0)
        {
            sprite_set_anim(obj->sprite, frameIndex, extraFlag, NULL, 0);
            obj->sprite->oam.bits.flipX = dirBit;
        }
    }
    else
    {
        u8 attr = gFrameAttrTable[(obj->dirMode << 4) + (obj->allDirsDrawn << 3) + obj->dir];
        frameIndex = attr & 0x7F;
        dirBit = attr >> 7;
        if (obj->u.bro.leads)
        {
            switch (obj->action)
            {
            case BRO_HAMMER_STOP_HIGH:
            case BRO_HAMMER_HIT_HIGH:
                frameIndex += 10;
                break;
            case BRO_HAMMER_STOP_LOW:
            case BRO_HAMMER_HIT_LOW:
                frameIndex += 5;
                break;
            case BRO_HAND_THROW:
            case BRO_HAND_FLAME:
                frameIndex += 5;
                break;
            case BRO_HIGH_JUMP_SPRING:
                frameIndex += 20;
                break;
            case BRO_HIGH_JUMP_FLY_UP:
            case BRO_HIGH_JUMP_FLY_DOWN:
                frameIndex += 15;
                break;
            case BRO_SPIN_READY:
            case BRO_SPIN_LIFT:
            case BRO_SPIN_FLY:
            case BRO_SPIN_FALL:
            case BRO_SPIN_TO_PEG:
            case BRO_SPIN_ON_PEG:
            case BRO_SPIN_FROM_PEG:
            case BRO_SPIN_TO_WHIRL:
            case BRO_SPIN_WHIRL_UP:
            case BRO_SPIN_WHIRL_GLIDE:
                frameIndex += 15;
                break;
            case BRO_DIG_OUT_JUMP:
            case BRO_SQUASH_LUIGI_TURN:
            case BRO_SQUASH_MARIO_TURN:
            case BRO_BURN_LUIGI_TURN:
            case BRO_ZAP_MARIO_TURN:
                frameIndex += 5;
                break;
            case BRO_DASH_FALL:
            case BRO_SYNC_FALL:
                frameIndex += 10;
                break;
            case BRO_BARREL_BREAK:
            case BRO_BARREL_BATTLE:
            case BRO_MINI_JUMP:
                if (obj->defaultSprite && obj->jumpFrame >= 0)
                {
                    if (obj->speedZ > 0)
                        frameIndex += 5;
                    else if (obj->speedZ < 0)
                        frameIndex += 10;
                }
                break;
            case BRO_DASH_CRASH_PAUSE:
                frameIndex += 5;
                break;
            case BRO_SURF_SET_OUT:
                frameIndex += 2;
                break;
            case BRO_SURF_OFF_UP:
            case BRO_SURF_OFF_DOWN:
                frameIndex += 5;
                break;
            case BRO_SURF_RISE:
            case BRO_SURF_FALL:
                frameIndex += 10;
                break;
            case BRO_SURF_SPLASH:
                frameIndex += 15;
                break;
            case BRO_SURF_WHIRL:
                frameIndex += 30;
                break;
            case BRO_SURF_ASHORE:
                frameIndex += 30;
                break;
            case BRO_SURF_LIFT_HEAD:
                frameIndex += 20;
                break;
            case BRO_SURF_SHAKE_OFF:
                frameIndex += 25;
                break;
            }
        }
        else
        {
            switch (obj->action)
            {
            case BRO_HAND_THROW:
            case BRO_HAND_FLAME:
            case BRO_BARREL_HAND_THROW:
            case BRO_MINI_HAND_THROW:
            case BRO_DASH_THROW:
            case BRO_DASH_FLAME:
            case BRO_SYNC_THROW:
            case BRO_SYNC_FLAME:
            case BRO_BURN_LUIGI_THROW:
            case BRO_BURN_LUIGI_FLAME:
            case BRO_ZAP_MARIO_THROW:
            case BRO_ZAP_MARIO_FLAME:
                frameIndex += 5;
                break;
            case BRO_HIGH_JUMP_ON_UP:
            case BRO_HIGH_JUMP_BLOCKED_UP:
            case BRO_HIGH_JUMP_HOP_UP:
            case BRO_HIGH_JUMP_OFF_UP:
            case BRO_SPIN_ON_UP:
            case BRO_SPIN_BLOCKED_UP:
            case BRO_SPIN_OFF_UP:
            case BRO_SPRAY_ON_UP:
            case BRO_SPRAY_BLOCKED_UP:
            case BRO_SPRAY_OFF_UP:
            case BRO_DIG_OUT_JUMP:
            case BRO_BURIED_JUMP_ON_UP:
            case BRO_BURIED_JUMP_BLOCKED_UP:
            case BRO_BURIED_JUMP_OFF_UP:
            case BRO_BARREL_MOUNT_UP:
            case BRO_BARREL_BLOCKED_UP:
            case BRO_BARREL_DISMOUNT_UP:
            case BRO_MINI_JUMP_BLOCKED_UP:
            case BRO_MINI_JUMP_OFF_UP:
            case BRO_SURF_OFF_UP:
                frameIndex += 5;
                break;
            case BRO_HIGH_JUMP_ON_DOWN:
            case BRO_HIGH_JUMP_BLOCKED_DOWN:
            case BRO_HIGH_JUMP_HOP_DOWN:
            case BRO_HIGH_JUMP_OFF_DOWN:
            case BRO_SPIN_ON_DOWN:
            case BRO_SPIN_BLOCKED_DOWN:
            case BRO_SPIN_OFF_DOWN:
            case BRO_SPRAY_ON_DOWN:
            case BRO_SPRAY_BLOCKED_DOWN:
            case BRO_SPRAY_OFF_DOWN:
            case BRO_BURIED_JUMP_ON_DOWN:
            case BRO_BURIED_JUMP_BLOCKED_DOWN:
            case BRO_BURIED_JUMP_OFF_DOWN:
            case BRO_BARREL_MOUNT_DOWN:
            case BRO_BARREL_BLOCKED_DOWN:
            case BRO_BARREL_DISMOUNT_DOWN:
            case BRO_MINI_JUMP_BLOCKED_DOWN:
            case BRO_MINI_JUMP_OFF_DOWN:
            case BRO_DASH_FALL:
            case BRO_SYNC_FALL:
            case BRO_SURF_OFF_DOWN:
                frameIndex += 10;
                break;
            case BRO_MINI_JUMP:
            case BRO_SURF_READY:
                if (obj->defaultSprite && obj->jumpFrame >= 0)
                {
                    if (obj->speedZ > 0)
                        frameIndex += 5;
                    else if (obj->speedZ < 0)
                        frameIndex += 10;
                }
                break;
            case BRO_HIGH_JUMP_SPRING:
            case BRO_HIGH_JUMP_FLY_UP:
            case BRO_HIGH_JUMP_FLY_DOWN:
                frameIndex += 20;
                break;
            case BRO_SURF_SET_OUT:
                frameIndex += 1;
                break;
            case BRO_SURF_LIE_DOWN:
                frameIndex += 2;
                break;
            case BRO_SURF_PUSH_OFF:
                frameIndex += 3;
                break;
            case BRO_SURF_RISE:
            case BRO_SURF_FALL:
                frameIndex += 10;
                break;
            case BRO_SURF_SPLASH:
                frameIndex += 15;
                break;
            case BRO_SURF_PULL_UP:
                frameIndex += 20;
                break;
            case BRO_SPIN_READY:
            case BRO_SPIN_LIFT:
            case BRO_SPIN_FLY:
            case BRO_SPIN_FALL:
            case BRO_SPIN_TO_PEG:
            case BRO_SPIN_ON_PEG:
            case BRO_SPIN_FROM_PEG:
            case BRO_SPIN_TO_WHIRL:
            case BRO_SPIN_WHIRL_UP:
            case BRO_SPIN_WHIRL_GLIDE:
            case BRO_SURF_SHAKE_OFF:
                frameIndex += 25;
                break;
            }
        }
        if (obj->sprite->anim != frameIndex || obj->sprite->oam.bits.flipX != dirBit || force != 0)
        {
            sprite_set_anim(obj->sprite, frameIndex, 0, NULL, 0);
            obj->sprite->oam.bits.flipX = dirBit;
        }
    }
}

extern u8 gAuxOffsetTable[];

/* Shows sprite `spriteId` as the bro's body, on the palettes it asks for itself. */
void bro_set_sprite(struct FieldObj *obj, u16 spriteId)
{
    u32 isDefault;

    if (obj->spriteKind != spriteId)
    {
        obj->spriteKind = spriteId;
        if (obj->entry != 0xFF)
        {
            menu_entry_refresh(obj->spriteTable, obj->entry, 0);
            obj->entrySprite = 0xFFFF;
            obj->entry = 0xFF;
        }
        isDefault =
            (u16)(obj->spriteKind - BRO_SPRITE_MARIO) <= 1 || obj->spriteKind == BRO_SPRITE_MINI_MARIO;
        obj->defaultSprite = isDefault;
        setup_obj_10bc(obj->sprite, 0, obj->spriteKind, 1, -1, -1, -1, -1);
        obj->spriteExtra = ((obj->sprite->banks.byte >> 4) + 1) << 12 | obj->sprite->paletteId;
        obj_restart_anim(obj, 1, -1, -1);
    }
}

/* Standing, walking, rising or coming down, by how the bro moves. Under water, being in the air is swimming:
 * he takes the swimming sprite and gives it back on the ground. */
void bro_update_action(struct FieldObj *obj, u8 switchStage)
{
    u32 spriteId;

    if (!obj->active)
        return;
    if (obj->disabled)
        return;
    if (obj->jumpFrame >= 0)
    {
        if (switchStage != 0 && (!obj->moveMode && !obj->moveHeld))
        {
            obj->action = BRO_SWIM;
            if (obj->index == 0)
                spriteId = obj->u.bro.mini ? BRO_SPRITE_MINI_MARIO_SWIM : BRO_SPRITE_MARIO_SWIM;
            else
                spriteId = BRO_SPRITE_LUIGI_SWIM;
            bro_set_sprite(obj, spriteId);
            if (obj->state != 4)
                obj->state = 5;
        }
        else if (obj->posZ + obj->zOffset >= obj->prev.posZ + obj->prev.zOffset)
            obj->action = ACTION_RISE;
        else
            obj->action = ACTION_FALL;
    }
    else if (obj->speedX != 0)
        obj->action = ACTION_WALK;
    else if (obj->speedY != 0)
        obj->action = ACTION_WALK;
    else
        obj->action = ACTION_STAND;
    if (switchStage == 0)
        return;
    if (obj->moveMode || obj->moveHeld)
        return;
    if (obj->prev.action != BRO_SWIM)
        return;
    if (obj->action == BRO_SWIM)
        return;
    if (obj->index == 0)
        spriteId = obj->u.bro.mini ? BRO_SPRITE_MINI_MARIO : BRO_SPRITE_MARIO;
    else
        spriteId = BRO_SPRITE_LUIGI;
    bro_set_sprite(obj, spriteId);
    obj->state = 3;
}

/* A stroke that takes the bro up in the water. */
void bro_swim_up(struct FieldObj *obj)
{
    u32 spriteId;

    obj->state = 4;
    if (obj->action != BRO_SWIM)
    {
        if (obj->index == 0)
            spriteId = obj->u.bro.mini ? BRO_SPRITE_MINI_MARIO_SWIM : BRO_SPRITE_MARIO_SWIM;
        else
            spriteId = BRO_SPRITE_LUIGI_SWIM;
        bro_set_sprite(obj, spriteId);
    }
    else if (obj->sprite->flags.bits.hold)
        obj_restart_anim(obj, 1, -1, -1);
    obj_jump_at_speed(obj, obj->defaultJumpSpeed, obj->defaultGravity, -1);
    obj->u.bro.counter = 1;
    obj->action = BRO_SWIM;
    play_sound(SOUND_SWIM, -1);
}

/* The bro has his breath back: ends the exhausted pose if he shows it. */
void bro_end_exhausted(struct FieldObj *obj)
{
    u32 spriteId;

    if ((obj->index == 0 && obj->spriteKind == BRO_SPRITE_MARIO_EXHAUSTED) ||
        (obj->index == 1 && obj->spriteKind == BRO_SPRITE_LUIGI_EXHAUSTED))
    {
        obj->state = 3;
        if (obj->index == 0)
            spriteId = obj->u.bro.mini ? BRO_SPRITE_MINI_MARIO : BRO_SPRITE_MARIO;
        else
            spriteId = BRO_SPRITE_LUIGI;
        bro_set_sprite(obj, spriteId);
    }
    obj->u.bro.exhausted = 0;
}

/* Starts a hammer swing. The sound is the same under water. */
void bro_swing_hammer(struct FieldObj *obj, u8 flag)
{
    u32 spriteId;

    obj->state = 4;
    if (obj->index == 0)
        spriteId = obj->u.bro.mini ? BRO_SPRITE_MINI_MARIO_HAMMER : BRO_SPRITE_MARIO_HAMMER;
    else
        spriteId = BRO_SPRITE_LUIGI_HAMMER;
    bro_set_sprite(obj, spriteId);
    obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    if (flag == 0)
        play_sound(SOUND_HAMMER_SWING, -1);
    else
        play_sound(SOUND_HAMMER_SWING, -1);
    obj->action = BRO_HAMMER_SWING;
    obj->shadowOnGround = 1;
    obj->u.bro.queueing = 0;
    obj->u.bro.hasStruck = 0;
}

/* Mario begins to charge Firebrand or Luigi Thunderhand, with the glow at his hand. */
void bro_charge_hand(struct FieldObj *obj)
{
    u32 spriteId;
    u32 offsetSet;
    u32 song;
    u32 isLuigi;

    obj->state = 4;
    if (obj->index == 0)
        spriteId = obj->u.bro.mini ? BRO_SPRITE_MINI_MARIO_HAND : BRO_SPRITE_MARIO_HAND;
    else
        spriteId = BRO_SPRITE_LUIGI_HAND;
    bro_set_sprite(obj, spriteId);
    offsetSet = 0;
    if (obj->u.bro.button->actionSet == ACTIONS_MINI)
        offsetSet = 1;
    bro_attach_glow(obj, offsetSet);
    isLuigi = obj->index;
    song = 0x87;
    if (isLuigi == 0)
        song += 0xD0;
    play_sound(song, -1);
    obj->action = BRO_HAND_CHARGE;
    obj->u.bro.counter = 0;
    obj->u.bro.queueing = 0;
}

/* Ends Firebrand or Thunderhand: glow and sounds go, the bro stands. */
void bro_end_hand(struct FieldObj *obj)
{
    u32 spriteId;
    u32 songFirst;
    u32 songSecond;
    u32 v;

    obj->state = 3;
    unlink_d54(obj->u.bro.attached);
    if (obj->index == 0)
        spriteId = obj->u.bro.mini ? BRO_SPRITE_MINI_MARIO : BRO_SPRITE_MARIO;
    else
        spriteId = BRO_SPRITE_LUIGI;
    bro_set_sprite(obj, spriteId);
    v = obj->index;
    songFirst = 0x87;
    if (v == 0)
        songFirst += 0xD0;
    sound_stop_song(songFirst);
    if (obj->index == 0)
        songSecond = 0x158;
    else
        songSecond = 0x156;
    sound_stop_song(songSecond);
    obj->action = ACTION_STAND;
}

/* Shows the glow of Firebrand or Thunderhand at the bro's hand. The place depends on his direction;
 * gAuxOffsetTable has a set of places for him alone (0), in a room action set 0xB (1) and behind the other
 * bro (2). */
void bro_attach_glow(struct FieldObj *obj, u32 offsetSet)
{
    u8 *offsets;

    obj->u.bro.attachedKind = obj->index == 0 ? 0x1059 : 0x105A;
    setup_obj_10bc(obj->u.bro.attached, 0, obj->u.bro.attachedKind, 1, -1, -1, -1, -1);
    sprite_set_anim(obj->u.bro.attached, 0, -1, NULL, 0);
    obj_queue_update(obj->u.bro.attached);
    offsets = gAuxOffsetTable + offsetSet * 24;
    obj->u.bro.attachedFollows = 1;
    obj->u.bro.attachedX = offsets[obj->dir * 3];
    obj->u.bro.attachedY = offsets[obj->dir * 3 + 1];
    obj->u.bro.attachedDepth = offsets[obj->dir * 3 + 2];
    obj->u.bro.attached->oam.bits.flipX = 0;
    obj->u.bro.attached->priority.bits.prio0 = obj->sprite->priority.bits.prio0;
    obj->u.bro.attached->priority.bits.prio1 = (obj->sprite->priority.byte & 0xC) >> 2;
    obj->u.bro.attached->x = obj->u.bro.attachedX + obj->sprite->x;
    obj->u.bro.attached->y = obj->u.bro.attachedY + obj->sprite->y;
    obj->u.bro.attached->depth = obj->u.bro.attachedDepth + obj->sprite->depth;
    obj->u.bro.attached->flags.bits.mode = ANIM_LOOP;
}

/* Shows the barrel falling apart in front of the bro. */
void bro_attach_barrel_debris(struct FieldObj *obj)
{
    struct Sprite *aux;
    u32 bits01;

    obj->u.bro.attachedKind = BRO_SPRITE_BARREL;
    setup_obj_10bc(obj->u.bro.attached, 0, BRO_SPRITE_BARREL, 1, -1, -1, -1, -1);
    sprite_set_anim(obj->u.bro.attached, 1, -1, NULL, 0);
    obj_queue_update(obj->u.bro.attached);
    obj->u.bro.attachedFollows = 1;
    obj->u.bro.attachedX = 0;
    obj->u.bro.attachedY = 0;
    obj->u.bro.attachedDepth = -4;
    obj->u.bro.attached->oam.bits.flipX = 0;
    aux = obj->u.bro.attached;
    bits01 = obj->sprite->priority.bits.prio0;
    aux->priority.byte = (aux->priority.byte & ~3) | bits01;
    obj->u.bro.attached->priority.bits.prio1 = (obj->sprite->priority.byte & 0xC) >> 2;
    /* the offsets aren't added here: the sprite starts right on the unit's sprite */
    obj->u.bro.attached->x = obj->sprite->x;
    obj->u.bro.attached->y = obj->sprite->y;
    obj->u.bro.attached->depth = obj->sprite->depth;
    obj->u.bro.attached->flags.bits.mode = ANIM_VANISH;
}

/* Shows the sign over the bro that something is buried here. */
void bro_attach_bean_sign(struct FieldObj *obj)
{
    struct Sprite *aux;
    u32 bits01;
    u32 bits23;
    u32 flags;

    obj->u.bro.attachedKind = 0x1054;
    setup_obj_10bc(obj->u.bro.attached, 0, 0x1054, 1, -1, -1, -1, -1);
    sprite_set_anim(obj->u.bro.attached, 0, -1, NULL, 0);
    obj_queue_update(obj->u.bro.attached);
    obj->u.bro.attachedFollows = 1;
    obj->u.bro.attachedX = 0;
    obj->u.bro.attachedY = -16;
    obj->u.bro.attachedDepth = -4;
    obj->u.bro.attached->oam.bits.flipX = 0;
    aux = obj->u.bro.attached;
    bits01 = obj->sprite->priority.bits.prio0;
    aux->priority.byte = (aux->priority.byte & ~3) | bits01;
    aux = obj->u.bro.attached;
    bits23 = obj->sprite->priority.byte & 0xC;
    flags = aux->priority.byte;
    flags = (flags & ~0xC) | bits23;
    aux->priority.byte = flags;
    obj->u.bro.attached->x = obj->u.bro.attachedX + obj->sprite->x;
    obj->u.bro.attached->y = obj->u.bro.attachedY + obj->sprite->y;
    obj->u.bro.attached->depth = obj->u.bro.attachedDepth + obj->sprite->depth;
    obj->u.bro.attached->flags.bits.mode = ANIM_LOOP;
}

/* Shows sprite 0x8004 above the bro. */
void bro_attach_sign_unused(struct FieldObj *obj)
{
    struct Sprite *aux;
    u32 bits01;
    u32 bits23;
    u32 flags;

    obj->u.bro.attachedKind = 0x8004;
    setup_obj_10bc(obj->u.bro.attached, 0, 0x8004, 1, -1, -1, -1, -1);
    sprite_set_anim(obj->u.bro.attached, 0, -1, NULL, 0);
    obj_queue_update(obj->u.bro.attached);
    obj->u.bro.attachedFollows = 1;
    obj->u.bro.attachedX = 0;
    obj->u.bro.attachedY = -32;
    obj->u.bro.attachedDepth = -4;
    obj->u.bro.attached->oam.bits.flipX = 0;
    aux = obj->u.bro.attached;
    bits01 = obj->sprite->priority.bits.prio0;
    aux->priority.byte = (aux->priority.byte & ~3) | bits01;
    aux = obj->u.bro.attached;
    bits23 = obj->sprite->priority.byte & 0xC;
    flags = aux->priority.byte;
    flags = (flags & ~0xC) | bits23;
    aux->priority.byte = flags;
    obj->u.bro.attached->x = obj->u.bro.attachedX + obj->sprite->x;
    obj->u.bro.attached->y = obj->u.bro.attachedY + obj->sprite->y;
    obj->u.bro.attached->depth = obj->u.bro.attachedDepth + obj->sprite->depth;
    obj->u.bro.attached->flags.bits.mode = ANIM_LOOP;
}

/* Shows the star of a hit where the bro is; it stays there. */
void bro_attach_hit_star(struct FieldObj *obj)
{
    obj->u.bro.attachedKind = 0x800B;
    setup_obj_10bc(obj->u.bro.attached, 2, 0x800B, 1, -1, -1, -1, -1);
    sprite_set_anim(obj->u.bro.attached, 2, -1, NULL, 0);
    obj_queue_update(obj->u.bro.attached);
    obj->u.bro.attachedFollows = 0;
    obj->u.bro.attachedX = 0;
    obj->u.bro.attachedY = 0;
    obj->u.bro.attachedDepth = 0;
    obj->u.bro.attached->oam.bits.flipX = 0;
    obj->u.bro.attached->priority.bits.prio0 = obj->sprite->priority.bits.prio0;
    obj->u.bro.attached->priority.bits.prio1 = (obj->sprite->priority.byte & 0xC) >> 2;
    obj->u.bro.attached->x = obj->sprite->x;
    obj->u.bro.attached->y = obj->sprite->y;
    obj->u.bro.attached->depth = obj->sprite->depth;
    obj->u.bro.attached->flags.bits.mode = ANIM_VANISH;
}

/* At the start of a battle: with mode 0 the attached sprite is the star of a hit (animation anim), with mode
 * 1 the bro himself gets hurt. */
void bro_show_battle_hit(struct FieldObj *obj, u32 mode, u32 anim)
{
    u32 spriteId;

    switch (mode)
    {
    case 0:
        obj->u.bro.attachedKind = 0x800B;
        setup_obj_10bc(obj->u.bro.attached, 2, 0x800B, 1, -1, -1, -1, -1);
        sprite_set_anim(obj->u.bro.attached, anim, -1, NULL, mode);
        obj_queue_update(obj->u.bro.attached);
        obj->u.bro.attachedFollows = 0;
        obj->u.bro.attached->oam.bits.flipX = 0;
        obj->u.bro.attached->priority.bits.prio0 = obj->sprite->priority.bits.prio0;
        obj->u.bro.attached->priority.bits.prio1 = (obj->sprite->priority.byte & 0xC) >> 2;
        obj->u.bro.attached->depth = obj->sprite->depth;
        break;
    case 1:
        obj_save_sprite(obj);
        obj->u.bro.savedSpriteKind = obj->spriteKind;
        obj->u.bro.savedDir = obj->dir;
        if (obj->index == 0)
            spriteId = obj->u.bro.mini ? 0x103D : 0x1032;
        else
            spriteId = 0x104B;
        bro_set_sprite(obj, spriteId);
        break;
    }
}

/* Changes to list `value` of actions. The first change remembers the old list and the place in it, for
 * bro_restore_action_set. */
void bro_set_action_set(struct FieldObj *unit, u32 value)
{
    u8 old = unit->u.bro.button->actionSet;
    if (old != value)
    {
        if (unit->u.bro.button->savedPos[1] == -1)
        {
            unit->u.bro.button->nextActionSet = old;
            unit->u.bro.button->savedPos[1] = unit->u.bro.button->listPos[!unit->u.bro.leads];
        }
        unit->u.bro.button->actionSet = value;
        unit->u.bro.button->listPos[!unit->u.bro.leads] = 0;
    }
}
