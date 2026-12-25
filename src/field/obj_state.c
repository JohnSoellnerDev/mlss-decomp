/* Small operations of the map objects (obj_*) and the bros (bro_*): direction, animation and state, what they
 * show, their tween and jump state, the sprites attached to a bro. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bro_sounds.h"
#include "field/obj.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/bro_action.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/field_obj_class.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "system/heap.h"
#include "system/sound.h"

/* ==========================================================================
 * Objects
 * ========================================================================== */

/* obj_palette_anim_start, inlined */
static inline void obj_palette_anim_start_inl(struct FieldObj *obj, u8 useSlot)
{
    if (obj->paletteAnim != NO_PALETTE_ANIM)
    {
        s32 firstSlot = 0;

        while (BIT_IS_CLEAR(obj->sprite->palMask, firstSlot))
            firstSlot++;

        obj->paletteSlot = palette_anim_start(obj->paletteFader, useSlot, obj->paletteAnim, firstSlot + 16,
                                              ALL_PALETTES, ALL_PALETTES);
        obj->paletteAnimStarted = 1;
    }
}

/* Shows animation `index` of an object that is drawn in several directions: index = group * directions +
 * direction (0-3 or 0-7, FieldObj.dirMode). The object turns to that direction; directions that are not
 * drawn are mirrored (gFrameAttrTable). With one direction index is the animation itself. */
void obj_set_dir_anim(struct FieldObj *obj, s32 index, u32 loadFlags)
{
    u32 groupStart = 0;
    u32 flipped = 0;
    u8 attr;

    if (obj->dirMode != 0)
    {
        if (!obj->allDirsDrawn)
        {
            if (obj->dirMode == 1)
            {
                /* 3 frames a group */
                s32 group = index / 4;

                groupStart = group * 3;
                index -= group << 2;
                index <<= 1;
            }
            else
            {
                /* 5 frames a group */
                s32 group = index / 8;

                groupStart = group * 5;
                index -= group << 3;
            }
        }
        else if (obj->dirMode == 1)
        {
            groupStart = index / 4 * 4;
            index -= groupStart;
            index <<= 1;
        }
        else
        {
            groupStart = index / 8 * 8;
            index -= groupStart;
        }

        obj->dir = index;
        obj->prev.dir = index;

        /* [dirMode][allDirsDrawn][direction] */
        attr = gFrameAttrTable[(obj->dirMode << 4) + (obj->allDirsDrawn << 3) + index];
        index = FRAME_ANIM(attr);
        flipped = FRAME_FLIPPED(attr);
    }

    sprite_set_anim(obj->sprite, groupStart + index, loadFlags, NULL, 0);
    obj->sprite->oam.flipX = flipped;
}

/* Keeps the sprite's animation and its flip in slot 0 or 1, for obj_undo_override_0 and _1. */
void obj_save_anim(struct FieldObj *obj, s32 slot)
{
    if (slot == 0)
    {
        obj->slotAnim[0] = obj->sprite->anim;
        obj->flipAnim0 = obj->sprite->oam.flipX;
        obj->hasAnim0 = 1;
    }
    else
    {
        obj->slotAnim[1] = obj->sprite->anim;
        obj->flipAnim1 = obj->sprite->oam.flipX;
        obj->hasAnim1 = 1;
    }
}

/* FieldObj.depthLayer as a field of a whole word */
struct FieldObjDepthWord
{
    u8 filler0[0x214];
    u32 state : 13;
    u32 layer : 4;
    u32 rest  : 15;
};

/* Puts the object one step in front of `src` in the draw order, or one behind it. Without `src` it goes to
 * the very front or back. */
void obj_set_depth_layer(struct FieldObj *obj, struct FieldObj *src, u32 advance)
{
    struct FieldObjDepthWord *depth = (struct FieldObjDepthWord *)obj;

    if (src != NULL)
    {
        depth->layer = src->depthLayer;

        if (advance)
        {
            if ((u32)depth->layer < DEPTH_LAYER_FRONT)
                depth->layer++;
        }
        else if (obj->depthLayer != 0)
        {
            depth->layer--;
        }
    }
    else if (advance)
    {
        depth->layer = DEPTH_LAYER_FRONT;
    }
    else
    {
        depth->layer = 0;
    }
}

/* Changes what the sprite shows; the old state is kept for obj_undo_override_0 and _1. */
void obj_set_state(struct FieldObj *obj, u8 state)
{
    obj->prevState = obj->state;
    obj->state = state;
    if (obj->state >= OBJ_STATE_TURN_WALK)
    {
        obj->heading = DIR8_HEADING(obj->dir);
        if (obj->state == OBJ_STATE_TURN_WALK)
            sprite_set_anim(obj->sprite, obj->sprite->anim, 0, NULL, 0);
    }

    obj->stateChanged = 1;
}

static inline void obj_back_to_prev_state(struct FieldObj *obj)
{
    if (obj->stateChanged)
    {
        obj->state = obj->prevState;
        if (obj->state >= OBJ_STATE_TURN_WALK)
            obj->heading = DIR8_HEADING(obj->dir);
        obj->stateChanged = 0;
    }
}

/* Puts back what was there before a temporary change: the state, the sprite of obj_override_table_sprite and
 * the animation in slot 0. */
void obj_undo_override_0(struct FieldObj *obj)
{
    obj_back_to_prev_state(obj);
    if (obj->kindSaved0 && obj->savedKind0 != obj->spriteKind)
    {
        obj->spriteKind = obj->savedKind0;
        obj_load_sprite(obj);
    }

    obj_restart_anim(obj, obj->kindSaved0, obj->hasAnim0 ? obj->slotAnim[0] : -1,
                     obj->hasAnim0 ? obj->flipAnim0 : -1);
    obj->kindSaved0 = 0;
    obj->hasAnim0 = 0;
    OBJ_CALL(obj, syncFacing, 1);
}

/* The same for the sprite of obj_set_table_sprite and slot 1. */
void obj_undo_override_1(struct FieldObj *obj)
{
    obj_back_to_prev_state(obj);
    if (obj->kindSaved1 && obj->savedKind1 != obj->spriteKind)
    {
        obj->spriteKind = obj->savedKind1;
        obj_load_sprite(obj);
    }

    obj_restart_anim(obj, obj->kindSaved1 != 0, obj->hasAnim1 ? obj->slotAnim[1] : -1,
                     obj->hasAnim1 ? obj->flipAnim1 : -1);
    obj->kindSaved1 = 0;
    obj->hasAnim1 = 0;
}

/* Gives the sprite the palette of table entry `slot` (ObjListHead.palSlots) and marks the palettes it
 * takes up from there on. */
void obj_set_palette_slot(struct FieldObj *obj, u32 slot)
{
    u16 key = *(gObjLists.palSlots + slot);
    u32 kind = PAL_SLOT_BANK(key);
    u16 id = PAL_SLOT_ID(key);
    u32 i;

    obj->spriteExtra = ((kind + 1) << 12) | id;
    obj->sprite->banks.paletteBank = kind;
    obj->sprite->paletteId = id;
    obj->sprite->palMask = 0;

    for (i = 0; i < obj->sprite->loadFlags.paletteCount; i++, slot++)
        obj->sprite->palMask |= 1 << slot;
}

/* Shows or hides the object's sprite. The animation of its palette goes on or stops with it. */
void obj_set_visible(struct FieldObj *obj, u32 visible)
{
    if (obj->spriteKindIndex == NO_SPRITE_KIND)
        return;
    if (obj->visible == visible)
        return;

    obj->visible = visible;
    if (visible)
    {
        u32 mode = obj->sprite->flags.mode;

        sprite_enlist(obj->sprite);
        obj->sprite->flags.mode = mode;

        if (obj->ownPaletteAnim)
        {
            if (obj->paletteSlot != NO_PALETTE_SLOT)
                palette_anim_resume(obj->paletteFader, obj->paletteSlot);
            else
                obj_palette_anim_start_inl(obj, NO_PALETTE_SLOT);
        }
    }
    else
    {
        if (obj->paletteSlot != NO_PALETTE_SLOT)
            palette_anim_pause(obj->paletteFader, obj->paletteSlot);

        obj->shadow = visible;
        sprite_delist(obj->sprite);
    }
}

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
    obj->sprite->priority.prio0 = low;
    obj->sprite->priority.prio1 = high;
    obj->shadowPriority = high;
}

/* Shows sprite tableIdx of the object's table; obj_undo_override_1 undoes it. */
void obj_set_table_sprite(struct FieldObj *obj, u8 tableIdx)
{
    u16 newId = obj->spriteKinds[tableIdx];

    obj->savedKind1 = obj->spriteKind;
    obj->spriteKind = newId;

    if (obj->savedKind1 != newId)
    {
        obj_load_sprite(obj);
        obj_restart_anim(obj, 1, -1, -1);
    }

    obj->kindSaved1 = 1;
}

/* Shows sprite idx of the object's table for a while; obj_undo_override_0 undoes it. */
void obj_override_table_sprite(struct FieldObj *obj, u8 kindIndex)
{
    u16 newId = obj->spriteKinds[kindIndex];

    obj->savedKind0 = obj->spriteKind;
    obj->spriteKind = newId;

    if (obj->savedKind0 != newId)
    {
        obj_load_sprite(obj);
        obj_restart_anim(obj, 1, -1, -1);
    }

    obj->kindSaved0 = 1;
}

/* Turns the object to direction `dir` (0-7). */
void obj_set_dir(struct FieldObj *obj, u8 dir)
{
    FIELD_OBJ_SET(obj, dir, dir);
    obj->heading = DIR8_HEADING(dir);
    FIELD_OBJ_SET(obj, prev.dir, obj->dir);
    obj->prev.heading = obj->heading;
    OBJ_CALL(obj, syncFacing, 0);
}

/* Sets the speed of the object's animations (0x10 = 1.0). */
void obj_set_anim_speed(struct FieldObj *obj, s8 speed)
{
    obj->animSpeed = speed;
    obj->sprite->animSpeed = speed;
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

bool obj_rotation_tween_running(struct FieldObj *obj)
{
    return obj->rotationMode != 0;
}

bool obj_stretch_y_tween_running(struct FieldObj *obj)
{
    return obj->stretchYMode != 0;
}

bool obj_stretch_x_tween_running(struct FieldObj *obj)
{
    return obj->stretchXMode != 0;
}

bool obj_scale_y_tween_running(struct FieldObj *obj)
{
    return obj->scaleYMode != 0;
}

bool obj_scale_x_tween_running(struct FieldObj *obj)
{
    return obj->scaleXMode != 0;
}

/* Starts to turn the sprite by angleArg (0x100 = a full turn); the sign of turn is the way round. TWEEN_STEP
 * turns by stepOrFramesArg a frame, TWEEN_TIMED takes that many frames. */
bool obj_tween_rotation(struct FieldObj *obj, u32 mode, u16 angle, s32 turn, u16 stepOrFrames)
{
    if (mode == TWEEN_TIMED && angle == 0)
        return false;

    obj->rotationStart = obj->sprite->rotation;

    if (turn >= 0)
        turn = 1;
    else
        turn = -1;

    obj->rotationTarget = angle * (turn << 8);

    if (mode == TWEEN_STEP)
        obj->rotationStep = stepOrFrames * turn;
    else
        obj->rotationFrames = stepOrFrames;

    obj->rotationOffset = 0;
    obj->rotationCount = 0;
    obj->rotationMode = mode;

    return true;
}

/* Whether a jump started by obj_start_jump goes on. */
bool obj_jump_running(struct FieldObj *obj)
{
    return obj->jumpRuns != 0;
}

/* Starts a jump with the launch speed `value` (mode 0) or `value` pixels high. */
void obj_start_jump(struct FieldObj *obj, u32 mode, u32 speedOrHeight)
{
    s32 speed = obj->moveSpeed;

    if (mode == 0)
        obj_jump_at_speed(obj, speedOrHeight, -1, -1);
    else
        obj_jump_to_height(obj, speedOrHeight, -1, -1);

    obj->moveSpeed = speed;
    obj->jumpRuns = 1;
}

/* Sets the gravity of the next jump; obj_end_jump puts the old one back. */
void obj_set_jump_gravity(struct FieldObj *obj, s32 gravity)
{
    obj->savedGravity = obj->defaultGravity;
    obj->defaultGravity = gravity;
}

bool obj_move_running(struct FieldObj *obj)
{
    return obj->moveMode != 0;
}

extern const u8 gObjMoveTableMode1[];

/* Starts blinking slower and slower or faster and faster. */
void obj_start_blink(struct FieldObj *obj, u32 blinkMode)
{
    obj->blinkEnd = obj->sprite->flags.mode;
    obj->blinkMode = blinkMode;
    obj->blinkPtr = blinkMode == BLINK_SLOWER ? (u8 *)(gObjMoveTableMode1 + 1) : (u8 *)&gFrameAttrTable[49];
    obj->blinkTimer = *obj->blinkPtr;
    obj_set_visible(obj, 0);
}

/* Compares two objects by height for the draw order. Objects on the same map layer with a slope below one of
 * them count as equal. */
s32 obj_compare_depth(struct FieldObj *a, struct FieldObj *b)
{
    if (a->depth != b->depth &&
        ((a->slopeDir == 0 && b->slopeDir == 0) || !(a->tile->layers & b->tile->layers)))
    {
        return a->depth - b->depth;
    }

    return 0;
}

/* Lets the object settle on the floor and works out its height in the draw order. One that is linked to
 * another counts as standing on it until it is above that one's top. */
void obj_update_depth(struct FieldObj *obj, struct FieldObj **list, u8 index)
{
    struct FieldObj *carrier;
    s32 depth;

    OBJ_CALL(obj, settleOnTiles, index);
    carrier = NULL;

    if (obj->linkIndex != -1)
    {
        carrier = list[obj->linkIndex];
        if (obj->posZ >= OBJ_Z(carrier) + carrier->boxHeight)
        {
            obj->prev.standingOn = -1;
            obj->standingOn = -1;
            obj->linkIndex = -1;
            carrier = NULL;
        }
    }

    depth = obj->posZ;
    if (carrier != NULL)
        depth += carrier->zOffset + carrier->boxHeight;
    obj->depth = depth;
}

/* Forgets what the object touches and stands on. */
void obj_clear_contacts(struct FieldObj *obj)
{
    obj->touchedIndex = -1;
    obj->standingOn = -1;
    obj->linkIndex = -1;
    obj->objSides = 0;
    obj->objContact = 0;
    obj->touchedBro = 0;
    obj->touchedObj = 0;
    obj->tileSides = 0;
    obj->tileContact = 0;
}

void obj_palette_anim_resume(struct FieldObj *obj)
{
    palette_anim_resume(obj->paletteFader, obj->paletteSlot);
}

void obj_palette_anim_pause(struct FieldObj *obj)
{
    palette_anim_pause(obj->paletteFader, obj->paletteSlot);
}

/* Ends the animation of the palette; restorePalette: it gets its old colours back. */
void obj_palette_anim_stop(struct FieldObj *obj, u8 restorePalette)
{
    palette_anim_stop(obj->paletteFader, obj->paletteSlot, restorePalette);
    obj->ownPaletteAnim = 0;
    obj->paletteSlot = NO_PALETTE_SLOT;
    obj->paletteAnim = NO_PALETTE_ANIM;
}

/* Starts the animation of the first palette the sprite uses, in slot useSlot of the fader or a free one. */
void obj_palette_anim_start(struct FieldObj *obj, u8 useSlot)
{
    if (obj->paletteAnim != NO_PALETTE_ANIM)
    {
        s32 firstSlot = 0;

        while (BIT_IS_CLEAR(obj->sprite->palMask, firstSlot))
            firstSlot++;

        obj->paletteSlot = palette_anim_start(obj->paletteFader, useSlot, obj->paletteAnim, firstSlot + 16,
                                              ALL_PALETTES, ALL_PALETTES);
        obj->paletteAnimStarted = 1;
    }
}

/* Gives the palette of the object's sprite another animation. */
void obj_palette_anim_set(struct FieldObj *obj, u32 anim)
{
    obj->paletteAnim = anim;
    obj->ownPaletteAnim = 1;
    obj_palette_anim_start(obj, obj->paletteSlot);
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
    obj->jumpFrame = -1;
    obj->rising = 0;
    obj->jumpStartZ = obj->jumpStartOffset = -1;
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

/* Puts the object at (x, y, z), or moves it by that if relative is set. With forgetPrev it counts as having
 * been there before, so it does not collide on the way. */
void obj_place(struct FieldObj *obj, s32 x, s32 y, s32 z, u32 forgetPrev, u32 relative)
{
    if (!relative)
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

    if (forgetPrev)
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
    if (obj->spriteKindIndex != NO_SPRITE_KIND)
    {
        u32 mode;

        obj->visible = 1;
        mode = obj->sprite->flags.mode;
        sprite_enlist(obj->sprite);
        obj->sprite->flags.mode = mode;

        if (obj->ownPaletteAnim != 0)
            obj_palette_anim_start(obj, NO_PALETTE_SLOT);
    }
}

/* Destructor; bit 0 of flags: frees the object, too. */
void obj_destroy(struct FieldObj *obj, u32 flags)
{
    obj->klass = &gObjBaseClass;
    if (flags & 1)
        heap_delete(obj);
}

/* ==========================================================================
 * Mario and Luigi
 * ========================================================================== */

/* Constructor of a bro. */
struct FieldObj *bro_init(struct FieldObj *bro, s32 def, u32 index)
{
    obj_init(bro, def, index);

    bro->klass = &gBroClass;
    bro->u.bro.counter = 0;
    bro->u.bro.contactIndex = -1;
    bro->u.bro.prevContactIndex = -1;
    bro->u.bro.blockIndex = -1;
    bro->u.bro.zoneWidth = 14;
    bro->u.bro.zoneHeight = 7;

    bro->u.bro.contactTrigger = 0;
    bro->u.bro.busy = 0;
    bro->u.bro.joined = 0;
    bro->u.bro.queuePos = 0;
    bro->u.bro.queueing = 0;

    bro->u.bro.meetsChars = 0;
    bro->u.bro.meetsBoards = 0;
    bro->u.bro.meetsBlocks = 0;
    bro->u.bro.meetsEnemies = 0;
    bro->u.bro.meetsUnused1 = 0;
    bro->u.bro.meetsUnused2 = 0;
    bro->alwaysOnScreen = 1;
    bro->usesFinalPriority = 1;
    bro->u.bro.canTurn = 1;
    bro->u.bro.attached = NULL;

    return bro;
}

extern s8 *gBroDoingByAction[];

/* Works out what the scripts are told that the bro is doing (enum BroDoing): by his action and by the pair
 * move he is in (`move`). A hammer that has hit something, or was already down, counts as used. */
void bro_update_doing(struct FieldObj *bro, u32 move)
{
    s32 doing = gBroDoingByAction[bro->index][bro->action];

    if ((bro->action >= ACTION_STAND && bro->action <= BRO_SWIM) || bro->action == BRO_APPROACH)
    {
        switch (move)
        {
        case PAIR_MOVE_NONE:
            if (doing == DOING_JUMP && !bro->rising)
                doing = DOING_NOTHING;
            break;

        case PAIR_MOVE_WATER:
            if (bro->index == 0)
                doing = DOING_FULL_OF_WATER;
            break;

        case PAIR_MOVE_MINI:
            if (bro->index == 0)
            {
                if (doing == DOING_JUMP && bro->rising)
                    doing = DOING_MINI_JUMP;
                else
                    doing = DOING_MINI;
            }
            break;

        case PAIR_MOVE_UNDERGROUND:
            if (bro->index == 1)
                doing = DOING_BURIED;
            break;

        case PAIR_MOVE_BARREL:
            if (bro->index == 1)
                doing = DOING_BARREL;
            break;

        case PAIR_MOVE_DASH:
        case PAIR_MOVE_SYNC:
        default:
            break;
        }
    }

    if (bro->index == 0 && move == PAIR_MOVE_MINI)
    {
        if (doing == DOING_HAMMER)
            doing = DOING_MINI_HAMMER;
        else if (doing == DOING_FIREBRAND)
            doing = DOING_MINI_FIREBRAND;
    }

    if (doing == DOING_HAMMER)
    {
        if (bro->u.bro.prevDoing == DOING_HAMMER_USED || bro->u.bro.prevContactTool != -1 ||
            bro->prev.action == BRO_HAMMER_STOP_HIGH || bro->prev.action == BRO_HAMMER_STOP_LOW)
        {
            doing = DOING_HAMMER_USED;
        }
    }
    else if (doing == DOING_MINI_HAMMER)
    {
        if (bro->u.bro.prevDoing == DOING_MINI_HAMMER_USED || bro->u.bro.prevContactTool != -1 ||
            bro->prev.action == BRO_HAMMER_STOP_HIGH || bro->prev.action == BRO_HAMMER_STOP_LOW)
        {
            doing = DOING_MINI_HAMMER_USED;
        }
    }

    bro->u.bro.doing = doing;
}

/* Keeps what this frame found out about the bro for the next one. */
void bro_end_frame(struct FieldObj *bro)
{
    obj_store_previous(bro);
    FIELD_OBJ_SET(bro, u.bro.prevContactIndex, bro->u.bro.contactIndex);
    FIELD_OBJ_SET(bro, u.bro.prevContactByShot, bro->u.bro.contactByShot);

    bro->u.bro.prevContactChild = bro->u.bro.contactChild;
    bro->u.bro.prevBlockIndex = bro->u.bro.blockIndex;
    bro->u.bro.prevContactTrigger = bro->u.bro.contactTrigger;
    bro->u.bro.prevContactTool = bro->u.bro.contactTool;
    FIELD_OBJ_SET(bro, u.bro.prevSides, bro->u.bro.sides);
    FIELD_OBJ_SET(bro, u.bro.prevContact, bro->u.bro.contact);
    bro->u.bro.prevDoing = bro->u.bro.doing;
    bro->u.bro.prevLinkIndex = bro->linkIndex;
    bro->u.bro.prevSpeedX = bro->speedX;
    bro->u.bro.prevSpeedY = bro->speedY;

    bro->u.bro.wasInZone = bro->u.bro.inZone;
    bro->u.bro.button->prevBlockReasons = bro->u.bro.button->blockReasons;
    bro->u.bro.button->prevBlocked = bro->u.bro.button->blocked;
    bro->u.bro.button->blockReasons = 0;
}

/* Places the bro's sprite and the second one attached to him for a camera at (camX, camY). */
void bro_place_sprite(struct FieldObj *bro, s16 camX, s16 camY, void *objs)
{
    if (bro->u.bro.drawnBelowAll)
    {
        if (bro->visible && !bro->disabled)
        {
            s32 screenX;
            s32 screenY;

            screenX = TO_PIXELS(bro->posX) - camX;
            bro->screenX = screenX;
            screenY = TO_PIXELS(bro->posY - bro->posZ) - camY - 3;
            bro->screenY = screenY;

            bro->sprite->x = bro->screenX + bro->spriteOfsX;
            bro->sprite->y = (u16)(bro->screenY - TO_PIXELS(bro->zOffset) + (bro->spriteOfsY + 4));
            bro->sprite->depth = DEPTH_LAST;
            bro->screenZ = 0;
        }
    }
    else
    {
        obj_place_sprite(bro, camX, camY, objs);
    }

    if (!bro->u.bro.attached->flags.hidden && bro->u.bro.attachedFollows)
    {
        bro->u.bro.attached->x = bro->sprite->x + bro->u.bro.attachedX;
        bro->u.bro.attached->y = bro->sprite->y + bro->u.bro.attachedY;
        bro->u.bro.attached->depth = bro->sprite->depth + bro->u.bro.attachedDepth;
        bro->u.bro.attached->priority.prio0 = bro->sprite->priority.prio0;
    }
}

/* Creates the bro's two sprites, from what bro_save_sprites has saved if there is something. */
void bro_create_sprites(struct FieldObj *bro, const u16 *ids, const u16 *extras, void *table)
{
    obj_build_sprite(bro, ids, extras, table);
    if (bro->u.bro.attachedSave.valid)
    {
        bro->u.bro.attached = sprite_new(0, bro->u.bro.attachedKind, 1, -1, -1, -1, -1);
        sprite_set_anim(bro->u.bro.attached, bro->u.bro.attachedSave.anim, -1, NULL, 0);
        sprite_set_anim(bro->u.bro.attached, bro->u.bro.attachedSave.anim, bro->u.bro.attachedSave.frame,
                        NULL, 0);

        sprite_enlist(bro->u.bro.attached);
        bro->u.bro.attached->oam.flipX = bro->u.bro.attachedSave.flipX;
        bro->u.bro.attached->priority.prio0 = bro->u.bro.attachedSave.prio0;
        bro->u.bro.attached->priority.prio1 = bro->u.bro.attachedSave.prio1;

        bro->u.bro.attached->flags.mode = bro->u.bro.attachedSave.mode;
        bro->u.bro.attached->flags.animDone = bro->u.bro.attachedSave.animDone;
        bro->u.bro.attached->flags.hold = bro->u.bro.attachedSave.hold;
        bro->u.bro.attached->frameTime = bro->u.bro.attachedSave.frameTime;
        bro->u.bro.attached->animTime = bro->u.bro.attachedSave.animTime;
        bro->u.bro.attached->scaleX = bro->u.bro.attachedSave.scaleX;
        bro->u.bro.attached->scaleY = bro->u.bro.attachedSave.scaleY;
        bro->u.bro.attachedSave.valid = 0;
    }
    else
    {
        bro->u.bro.attached = sprite_new(0, -1, 1, -1, -1, -1, -1);
    }
}

/* Saves the bro's two sprites, so that bro_create_sprites can build them again. */
void bro_save_sprites(struct FieldObj *bro)
{
    obj_save_sprite(bro);
    if (!bro->u.bro.attached->flags.hidden)
    {
        SAVE_SPRITE(bro->u.bro.attachedSave, bro->u.bro.attached)
    }
}

/* Animates the bro and places the sprites that belong to him. */
void bro_update_anim(struct FieldObj *bro, u8 force)
{
    u8 frameIndex;
    u32 flipX;

    if (bro->action >= ACTION_STAND && bro->action <= ACTION_FALL)
    {
        s32 restart = 0;

        if (!bro->dirMode)
        {
            frameIndex = bro->sprite->anim;
            flipX = 0;
        }
        else
        {
            u8 dirFrame = gFrameAttrTable[(bro->dirMode << 4) + (bro->allDirsDrawn << 3) + bro->dir];

            frameIndex = FRAME_ANIM(dirFrame);
            flipX = FRAME_FLIPPED(dirFrame);

            if (bro->defaultSprite && (bro->state == OBJ_STATE_WALK || bro->state == OBJ_STATE_TURN_WALK) &&
                (bro->action == ACTION_RISE || bro->action == ACTION_FALL))
            {
                frameIndex += (bro->action - 1) * 5;
            }
        }

        if (bro->action == ACTION_WALK && bro->prev.action == ACTION_STAND &&
            (bro->state == OBJ_STATE_WALK || bro->state == OBJ_STATE_TURN_WALK))
        {
            restart = 1;
        }

        if (bro->sprite->anim != frameIndex || bro->sprite->oam.flipX != flipX || force)
        {
            sprite_set_anim(bro->sprite, frameIndex, restart, NULL, 0);
            bro->sprite->oam.flipX = flipX;
        }
    }
    else
    {
        u8 dirFrame = gFrameAttrTable[(bro->dirMode << 4) + (bro->allDirsDrawn << 3) + bro->dir];

        frameIndex = FRAME_ANIM(dirFrame);
        flipX = FRAME_FLIPPED(dirFrame);

        /* each phase of a technique has five frames of its own, one for each direction */
        if (bro->u.bro.leads)
        {
            switch (bro->action)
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
                if (bro->defaultSprite && bro->jumpFrame >= 0)
                {
                    if (bro->speedZ > 0)
                        frameIndex += 5;
                    else if (bro->speedZ < 0)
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
            switch (bro->action)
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
                if (bro->defaultSprite && bro->jumpFrame >= 0)
                {
                    if (bro->speedZ > 0)
                        frameIndex += 5;
                    else if (bro->speedZ < 0)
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

        if (bro->sprite->anim != frameIndex || bro->sprite->oam.flipX != flipX || force)
        {
            sprite_set_anim(bro->sprite, frameIndex, 0, NULL, 0);
            bro->sprite->oam.flipX = flipX;
        }
    }
}

/* [enum GlowPlace][direction]: x, y and depth of the glow at a bro's hand */
extern u8 gAuxOffsetTable[];

/* Shows sprite `spriteId` as the bro's body, on the palettes it asks for itself. */
void bro_set_sprite(struct FieldObj *bro, u16 spriteId)
{
    if (bro->spriteKind != spriteId)
    {
        bro->spriteKind = spriteId;

        if (bro->paletteSlot != NO_PALETTE_SLOT)
        {
            palette_anim_stop(bro->paletteFader, bro->paletteSlot, 0);
            bro->paletteAnim = NO_PALETTE_ANIM;
            bro->paletteSlot = NO_PALETTE_SLOT;
        }

        bro->defaultSprite = bro->spriteKind == BRO_SPRITE_MARIO || bro->spriteKind == BRO_SPRITE_LUIGI ||
                             bro->spriteKind == BRO_SPRITE_MINI_MARIO;
        sprite_change(bro->sprite, 0, bro->spriteKind, 1, -1, -1, -1, -1);
        bro->spriteExtra = (bro->sprite->banks.paletteBank + 1) << 12 | bro->sprite->paletteId;
        obj_restart_anim(bro, 1, -1, -1);
    }
}

/* The sprite a bro has for what he does */
#define BRO_SET_SPRITE(bro, mario, miniMario, luigi)              \
    {                                                             \
        u32 spriteId;                                             \
                                                                  \
        if ((bro)->index == 0)                                    \
            spriteId = (bro)->u.bro.mini ? (miniMario) : (mario); \
        else                                                      \
            spriteId = (luigi);                                   \
                                                                  \
        bro_set_sprite(bro, spriteId);                            \
    }

/* Standing, walking, rising or coming down, by how the bro moves. Under water, being in the air is swimming:
 * he takes the swimming sprite and gives it back on the ground. */
void bro_update_action(struct FieldObj *bro, u8 underwater)
{
    if (!bro->active)
        return;
    if (bro->disabled)
        return;

    if (bro->jumpFrame >= 0)
    {
        if (underwater && !bro->moveMode && !bro->jumpRuns)
        {
            bro->action = BRO_SWIM;
            BRO_SET_SPRITE(bro, BRO_SPRITE_MARIO_SWIM, BRO_SPRITE_MINI_MARIO_SWIM, BRO_SPRITE_LUIGI_SWIM);
            if (bro->state != OBJ_STATE_TURN_PLAY)
                bro->state = OBJ_STATE_TURN_STILL;
        }
        else if (OBJ_Z(bro) >= bro->prev.posZ + bro->prev.zOffset)
        {
            bro->action = ACTION_RISE;
        }
        else
        {
            bro->action = ACTION_FALL;
        }
    }
    else if (bro->speedX != 0)
    {
        bro->action = ACTION_WALK;
    }
    else if (bro->speedY != 0)
    {
        bro->action = ACTION_WALK;
    }
    else
    {
        bro->action = ACTION_STAND;
    }

    if (!underwater)
        return;
    if (bro->moveMode || bro->jumpRuns)
        return;
    if (bro->prev.action != BRO_SWIM)
        return;
    if (bro->action == BRO_SWIM)
        return;

    BRO_SET_SPRITE(bro, BRO_SPRITE_MARIO, BRO_SPRITE_MINI_MARIO, BRO_SPRITE_LUIGI);
    bro->state = OBJ_STATE_TURN_WALK;
}

/* A stroke that takes the bro up in the water. */
void bro_swim_up(struct FieldObj *bro)
{
    bro->state = OBJ_STATE_TURN_PLAY;

    if (bro->action != BRO_SWIM)
    {
        BRO_SET_SPRITE(bro, BRO_SPRITE_MARIO_SWIM, BRO_SPRITE_MINI_MARIO_SWIM, BRO_SPRITE_LUIGI_SWIM);
    }
    else if (bro->sprite->flags.hold)
    {
        obj_restart_anim(bro, 1, -1, -1);
    }

    obj_jump_at_speed(bro, bro->defaultJumpSpeed, bro->defaultGravity, -1);
    bro->u.bro.counter = 1;
    bro->action = BRO_SWIM;
    play_sound(SOUND_SWIM, -1);
}

/* The bro has his breath back: ends the exhausted pose if he shows it. */
void bro_end_exhausted(struct FieldObj *bro)
{
    if ((bro->index == 0 && bro->spriteKind == BRO_SPRITE_MARIO_EXHAUSTED) ||
        (bro->index == 1 && bro->spriteKind == BRO_SPRITE_LUIGI_EXHAUSTED))
    {
        bro->state = OBJ_STATE_TURN_WALK;
        BRO_SET_SPRITE(bro, BRO_SPRITE_MARIO, BRO_SPRITE_MINI_MARIO, BRO_SPRITE_LUIGI);
    }

    bro->u.bro.exhausted = 0;
}

/* Starts a hammer swing. The sound is the same under water. */
void bro_swing_hammer(struct FieldObj *bro, u8 underwater)
{
    bro->state = OBJ_STATE_TURN_PLAY;
    BRO_SET_SPRITE(bro, BRO_SPRITE_MARIO_HAMMER, BRO_SPRITE_MINI_MARIO_HAMMER, BRO_SPRITE_LUIGI_HAMMER);
    bro->sprite->flags.mode = ANIM_HOLD_LAST;

    if (!underwater)
        play_sound(SOUND_HAMMER_SWING, -1);
    else
        play_sound(SOUND_HAMMER_SWING, -1);

    bro->action = BRO_HAMMER_SWING;
    bro->shadowOnGround = 1;
    bro->u.bro.queueing = 0;
    bro->u.bro.hasStruck = 0;
}

/* Mario begins to charge Firebrand or Luigi Thunderhand, with the glow at his hand. */
void bro_charge_hand(struct FieldObj *bro)
{
    bro->state = OBJ_STATE_TURN_PLAY;
    BRO_SET_SPRITE(bro, BRO_SPRITE_MARIO_HAND, BRO_SPRITE_MINI_MARIO_HAND, BRO_SPRITE_LUIGI_HAND);
    bro_attach_glow(bro, bro->u.bro.button->actionSet == ACTIONS_MINI ? GLOW_IN_FRONT_MINI : GLOW_IN_FRONT);
    play_sound(HAND_SOUND_CHARGE(bro), -1);
    bro->action = BRO_HAND_CHARGE;
    bro->u.bro.counter = 0;
    bro->u.bro.queueing = 0;
}

/* Ends Firebrand or Thunderhand: glow and sounds go, the bro stands. */
void bro_end_hand(struct FieldObj *bro)
{
    bro->state = OBJ_STATE_TURN_WALK;
    sprite_delist(bro->u.bro.attached);
    BRO_SET_SPRITE(bro, BRO_SPRITE_MARIO, BRO_SPRITE_MINI_MARIO, BRO_SPRITE_LUIGI);
    sound_stop_song(HAND_SOUND_CHARGE(bro));
    sound_stop_song(HAND_SOUND_READY(bro));
    bro->action = ACTION_STAND;
}

/* Shows a sprite that belongs to the bro */
#define ATTACH_SPRITE(bro, source, kind, anim)                             \
    (bro)->u.bro.attachedKind = kind;                                      \
    sprite_change((bro)->u.bro.attached, source, kind, 1, -1, -1, -1, -1); \
    sprite_set_anim((bro)->u.bro.attached, anim, -1, NULL, 0);             \
    sprite_enlist((bro)->u.bro.attached)

/* Where it is, as seen from the bro. If it follows him, bro_place_sprite keeps it there. */
#define ATTACHED_OFFSET(bro, follows, x, y, depth) \
    (bro)->u.bro.attachedFollows = follows;        \
    (bro)->u.bro.attachedX = x;                    \
    (bro)->u.bro.attachedY = y;                    \
    (bro)->u.bro.attachedDepth = depth

/* It lies on the same map layers as the bro */
#define ATTACHED_PRIORITY(bro)                                             \
    (bro)->u.bro.attached->oam.flipX = 0;                                  \
    (bro)->u.bro.attached->priority.prio0 = (bro)->sprite->priority.prio0; \
    (bro)->u.bro.attached->priority.prio1 = (bro)->sprite->priority.prio1

#define PLACE_ATTACHED(bro)                                               \
    (bro)->u.bro.attached->x = (bro)->u.bro.attachedX + (bro)->sprite->x; \
    (bro)->u.bro.attached->y = (bro)->u.bro.attachedY + (bro)->sprite->y; \
    (bro)->u.bro.attached->depth = (bro)->u.bro.attachedDepth + (bro)->sprite->depth

/* The same without the offset */
#define PLACE_ATTACHED_ON_BRO(bro)               \
    (bro)->u.bro.attached->x = (bro)->sprite->x; \
    (bro)->u.bro.attached->y = (bro)->sprite->y; \
    (bro)->u.bro.attached->depth = (bro)->sprite->depth

/* Shows the glow of Firebrand or Thunderhand at the bro's hand. The place depends on his direction. */
void bro_attach_glow(struct FieldObj *bro, u32 place)
{
    u8 *offsets;

    bro->u.bro.attachedKind = bro->index == 0 ? BRO_SPRITE_FIRE_GLOW : BRO_SPRITE_THUNDER_GLOW;
    sprite_change(bro->u.bro.attached, 0, bro->u.bro.attachedKind, 1, -1, -1, -1, -1);
    sprite_set_anim(bro->u.bro.attached, 0, -1, NULL, 0);
    sprite_enlist(bro->u.bro.attached);
    offsets = &gAuxOffsetTable[place * 8 * 3];
    ATTACHED_OFFSET(bro, 1, offsets[bro->dir * 3], offsets[bro->dir * 3 + 1], offsets[bro->dir * 3 + 2]);
    ATTACHED_PRIORITY(bro);
    PLACE_ATTACHED(bro);

    bro->u.bro.attached->flags.mode = ANIM_LOOP;
}

/* Shows the barrel falling apart in front of the bro. */
void bro_attach_barrel_debris(struct FieldObj *bro)
{
    ATTACH_SPRITE(bro, 0, BRO_SPRITE_BARREL, 1);
    ATTACHED_OFFSET(bro, 1, 0, 0, -4);
    ATTACHED_PRIORITY(bro);
    PLACE_ATTACHED_ON_BRO(bro);

    bro->u.bro.attached->flags.mode = ANIM_VANISH;
}

/* Shows the sign over the bro that something is buried here. */
void bro_attach_bean_sign(struct FieldObj *bro)
{
    ATTACH_SPRITE(bro, 0, BRO_SPRITE_BEAN_SIGN, 0);
    ATTACHED_OFFSET(bro, 1, 0, -16, -4);
    ATTACHED_PRIORITY(bro);
    PLACE_ATTACHED(bro);

    bro->u.bro.attached->flags.mode = ANIM_LOOP;
}

/* Shows an emote above the bro. */
void bro_attach_sign_unused(struct FieldObj *bro)
{
    ATTACH_SPRITE(bro, 0, BRO_SPRITE_EMOTE, 0);
    ATTACHED_OFFSET(bro, 1, 0, -32, -4);
    ATTACHED_PRIORITY(bro);
    PLACE_ATTACHED(bro);

    bro->u.bro.attached->flags.mode = ANIM_LOOP;
}

/* Shows the star of a hit where the bro is; it stays there. */
void bro_attach_hit_star(struct FieldObj *bro)
{
    ATTACH_SPRITE(bro, 2, BRO_SPRITE_HIT_STAR, 2);
    ATTACHED_OFFSET(bro, 0, 0, 0, 0);
    ATTACHED_PRIORITY(bro);
    PLACE_ATTACHED_ON_BRO(bro);

    bro->u.bro.attached->flags.mode = ANIM_VANISH;
}

/* At the start of a battle: the attached sprite is the star of a hit (animation anim), or the bro himself
 * gets hurt. */
void bro_show_battle_hit(struct FieldObj *bro, u32 what, u32 anim)
{
    switch (what)
    {
    case BATTLE_HIT_STAR:
        ATTACH_SPRITE(bro, 2, BRO_SPRITE_HIT_STAR, anim);
        bro->u.bro.attachedFollows = 0;
        ATTACHED_PRIORITY(bro);
        bro->u.bro.attached->depth = bro->sprite->depth;
        break;

    case BATTLE_HIT_HURTS:
        obj_save_sprite(bro);
        bro->u.bro.savedSpriteKind = bro->spriteKind;
        bro->u.bro.savedDir = bro->dir;
        BRO_SET_SPRITE(bro, BRO_SPRITE_MARIO_HURT, BRO_SPRITE_MINI_MARIO_HURT, BRO_SPRITE_LUIGI_HURT);
        break;
    }
}

/* Changes to another list of actions. The first change remembers the old list and the place in it, for
 * bro_restore_action_set. */
void bro_set_action_set(struct FieldObj *bro, u32 actionSet)
{
    u8 old = bro->u.bro.button->actionSet;

    if (old != actionSet)
    {
        if (bro->u.bro.button->savedPos[1] == -1)
        {
            bro->u.bro.button->nextActionSet = old;
            bro->u.bro.button->savedPos[1] = bro->u.bro.button->listPos[!bro->u.bro.leads];
        }

        bro->u.bro.button->actionSet = actionSet;
        bro->u.bro.button->listPos[!bro->u.bro.leads] = 0;
    }
}
