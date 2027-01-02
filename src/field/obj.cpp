/* The base class of the objects on the map (class FieldObj): set-up, jumps, animation, boxes, shadow and
 * contacts, the floor below it, scripted moves, tweens of its scale and rotation. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/field_map_load.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "field/room_sprites.h"
#include "field/tile_settle.h"
#include "field/tile_stop.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/spline_path.h"
#include "struct/anim_set.h"
#include "struct/bro_action.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/unpack.h"

/* An object's shadow: offset from the object's place on the floor and its OAM attributes. */
struct OamTemplate
{
    s8 dx;
    s8 dy; /* signed, read as (s8) */
    u16 attr0, attr1, attr2;
};

#define BLINK_END (-1) /* the time that ends the sequence */

/* FieldObj.moveMode as an unsigned field */
struct FieldObjMoveMode
{
    u8 filler0[0x2B5]; /* the fields of FieldObj in front of it */
    u32 moveMode : 3;
};

#define SINE_ONE 0x4000 /* 1.0 in gSineTable and gCosineTable */
#define PI       0x3243 /* 4.12 */

/* From an angle of arc_tan2 (0x10000 for a full turn) to a heading (0x100) */
#define HEADING_UNIT 0x100

#define AXIS_ONE 0x100

/* FieldObj.depthLayer as a field of a whole word */
struct FieldObjDepthWord
{
    u8 filler0[0x214]; /* the fields of FieldObj in front of it */
    u32 state : 13;
    u32 layer : 4;
    u32 rest  : 15;
};

u8 gFrameAttrTable[] = {
#include "data/field/obj/gFrameAttrTable.inc"
};

/* 0xFF at both ends */
u8 gBlinkTimes[] = {
#include "data/field/obj/gBlinkTimes.inc"
};

u8 gSpriteFacingTable[] = {
#include "data/field/obj/gSpriteFacingTable.inc"
};

s8 gMovementModeYOffsetTable[] = {
#include "data/field/obj/gMovementModeYOffsetTable.inc"
};

OamTemplate gOamEntryTemplateTable[] = {
#include "data/field/obj/gOamEntryTemplateTable.inc"
};

/* The sizes of the boxes of the sprites of each bank (FieldObj::load_boxes), SIZE_ROW_LENGTH bytes per sprite */
#include "data/field/obj/gSpriteSizeTables_refs.inc"

const u8 *gSpriteSizeTables[] = {
#include "data/field/obj/gSpriteSizeTables.inc"
};

/* The steps for each of the eight directions of the move */
s8 gDirStepLists[][4] = {
#include "data/field/obj/gDirStepLists.inc"
};

s16 gTableLedge[] = {
#include "data/field/obj/gTableLedge.inc"
};

/* Constructor of the base class, with record `index` of set `def`; def -1: with the defaults. */
FieldObj::FieldObj(s32 def, u32 index)
{
    standingOn = -1;
    prev.standingOn = -1;
    active = 1;
    type = FIELD_OBJ_CHAR;
    visible = 1;

    climbsInAir = 0;
    passesHardFloor = 1;
    stoppedByLedges = 1;
    blockedByOpenTop = 1;
    usesUpperFloor = 1;

    moveMode = 0;
    pivotEntry = -1;
    state = OBJ_STATE_TURN_WALK;
    depthLayer = DEPTH_LAYER_USUAL;
    hasTileMap = 1;

    dirMode = 0;
    cellX = -1;
    cellY = -1;
    linkIndex = -1;

    animSpeed = 16;
    shadow = 0;
    paletteAnim = NO_PALETTE_ANIM;
    paletteSlot = NO_PALETTE_SLOT;
    savedGravity = -1;

    set_speeds(2 * ONE_PIXEL, 2 * ONE_PIXEL, DEFAULT_JUMP_SPEED, DEFAULT_GRAVITY);
    if (def != -1)
        obj_load_def(def, index, this);
}

/* ==========================================================================
 * The last frame and the jumps
 * ========================================================================== */

/* Keeps this frame's position for the next one and notes which coordinates have changed. */
void FieldObj::store_previous()
{
    if (!disabled)
    {
        CpuCopy32(this, &prev, sizeof(FieldObjPose));
        s32 moved = prev.posX != posX;

        if (prev.posY != posY)
            moved |= OBJ_MOVED_Y;
        if (prev.posZ != posZ)
            moved |= OBJ_MOVED_Z;
        if (prev.zOffset != zOffset)
            moved |= OBJ_MOVED_OFFSET;

        this->moved = moved;
        prevSpriteX = sprite->x;
        prevSpriteY = sprite->y;
    }
}

/* Starts a jump `height` pixels high (-1: the object's own jump, 0: a fall). gravity and airSpeed -1 take
 * the object's own. */
void FieldObj::jump_to_height(s32 height, s32 gravity, s32 airSpeed)
{
    this->gravity = gravity == -1 ? defaultGravity : gravity;

    /* the object's own jump: its default speed */
    if (height == -1)
    {
        jumpSpeed = speedZ = defaultJumpSpeed;
    }
    else if (height == 0)
    {
        jumpSpeed = speedZ = 0;
    }
    else if (height == 30)
    {
        jumpSpeed = speedZ = DEFAULT_JUMP_SPEED;
    }
    else
    {
        /* Add up the speeds of a fall from rest until it covers the height, then take off the
           part of the last frame that overshoots it. */
        height *= ONE_PIXEL;

        s32 speed = 0;
        s32 fallen = 0;
        do
        {
            speed += this->gravity;
            fallen += speed;
        } while (fallen < height);

        fallen -= height;
        if (fallen > 0)
        {
            fallen *= ONE_PIXEL;
            fallen /= speed;
            speed -= this->gravity * fallen / 256;
        }

        jumpSpeed = speed;
        speedZ = speed;
    }

    /* it is rising if its speed is up */
    rising = speedZ > 0;
    jumpFrame = 0;
    jumpStartZ = posZ + zOffset;
    jumpStartOffset = zOffset;
    savedMoveSpeed = moveSpeed;

    /* the speed in the air: the object's own, unless one is given */
    if (airSpeed == -1)
        moveSpeed = this->airSpeed;
    else
        moveSpeed = airSpeed;
}

/* The same with the launch speed instead of the height. */
void FieldObj::jump_at_speed(u32 velocity, u32 gravity, s32 airSpeed)
{
    this->gravity = gravity == -1 ? defaultGravity : gravity;
    jumpSpeed = velocity == -1 ? defaultJumpSpeed : velocity;
    speedZ = jumpSpeed;
    jumpFrame = 0;
    jumpStartZ = posZ + zOffset;
    jumpStartOffset = zOffset;
    savedMoveSpeed = moveSpeed;

    if (airSpeed == -1)
        moveSpeed = this->airSpeed;
    else
        moveSpeed = airSpeed;

    rising = speedZ > 0;
}

/* One frame of a jump. It ends on the floor, or for an object that floats (airborne) at the height it began
 * at. */
void FieldObj::step_jump()
{
    s32 *jumpFrame = &this->jumpFrame;
    bool jumps = *jumpFrame >= 0;

    if (jumps)
    {
        zOffset += speedZ;
        speedZ -= gravity;

        if (!airborne)
        {
            if (zOffset <= 0)
            {
                reset_jump();
                zOffset = 0;
                return;
            }
        }
        else if (posZ + zOffset <= jumpStartZ)
        {
            reset_jump();
            if (posZ + zOffset < 0)
                zOffset = -posZ;

            return;
        }

        ++*jumpFrame;
    }
}

/* Standing, walking, rising or falling, by how the object has moved. */
void FieldObj::update_action()
{
    if (active && !disabled)
    {
        if (jumpFrame >= 0)
        {
            if (posZ + zOffset >= prev.posZ + prev.zOffset)
                action = ACTION_RISE;
            else
                action = ACTION_FALL;
        }
        else if (speedX || speedY)
        {
            action = ACTION_WALK;
        }
        else
        {
            action = ACTION_STAND;
        }
    }
}

/* ==========================================================================
 * The sprite of an object: making and animating it
 * ========================================================================== */

/* Creates the object's sprite from what FieldObj::save_sprite has saved, else from its definition; 0x8006 is
 * the sprite of an object without one. */
void FieldObj::create_sprite(const u16 *kinds, const u16 *extras, PaletteFader *fader)
{
    Sprite *sprite;
    u8 anim;
    u32 flip;

    spriteKinds = kinds;
    spriteExtras = extras;
    paletteFader = fader;

    /* after a battle or a menu, the sprite as it was is made again */
    if (spriteSave.valid)
    {
        sprite = sprite_new(0, spriteKind, hasTileMap != 0, -1, -1, -1, spriteExtra);
        paletteAnim = fader->anim_find(spriteKind);
    }
    else if (spriteKindIndex != NO_SPRITE_KIND)
    {
        spriteKind = kinds[spriteKindIndex];
        spriteExtra = extras[spriteExtraIndex];
        sprite = sprite_new(0, spriteKind, hasTileMap != 0, -1, -1, -1, spriteExtra);
        paletteAnim = fader->anim_find(spriteKind);
    }
    else
    {
        sprite = sprite_new(0, SPRITE_PLACEHOLDER, hasTileMap != 0, -1, -1, -1, -1);
        spriteKind = SPRITE_PLACEHOLDER;
        spriteExtra = ((sprite->paletteBank + 1) << 12) | sprite->paletteId;
    }

    /* Mario, Luigi or mini Mario as they stand, walk and jump */
    bool isBro = false;
    if (spriteKind == BRO_SPRITE_MARIO || spriteKind == BRO_SPRITE_LUIGI ||
        spriteKind == BRO_SPRITE_MINI_MARIO)
        isBro = true;

    defaultSprite = isBro;
    paletteAnimStarted = 0;
    const SpriteEntry *entry = &gSpriteTables[sprite->bank][sprite->spriteId];
    dirMode = entry->dirMode;
    allDirsDrawn = entry->allDirsDrawn;
    s32 frame = -1;

    /* the saved animation, frame and flip come back */
    if (spriteSave.valid)
    {
        anim = spriteSave.anim;
        frame = spriteSave.frame;
        flip = spriteSave.flipX;
    }
    else if (entry->dirMode != 0 && defaultRecord <= 7)
    {
        u32 dir = defaultRecord; /* without a direction: the animation */

        this->dir = dir;
        heading = this->dir << 5;
        u8 attr = gFrameAttrTable[dirMode * 16 + allDirsDrawn * 8 + this->dir];
        anim = attr & 0x7F;
        flip = attr >> 7;
    }
    else
    {
        anim = defaultRecord;
        flip = 0;
    }

    /* the animation, from the saved or the default one */
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    if (frame != -1)
        sprite_set_anim(sprite, anim, frame, NULL, 0);

    /* enough tiles for its largest picture */
    if (sprite->tileJob != NULL)
    {
        s32 width = read_packed_length(sprite->tileJob->src) >> 5;

        if (width > sprite->tileCount)
            sprite->tileCount = width;
    }

    /* the sprite is flipped as the animation says */
    sprite->flipX = flip;

    /* the saved priorities, timing and scale come back */
    if (spriteSave.valid)
    {
        sprite->prio0 = spriteSave.prio0;
        sprite->prio1 = spriteSave.prio1;
        sprite->endMode = spriteSave.mode;
        sprite->animDone = spriteSave.animDone;
        sprite->hold = spriteSave.hold;
        sprite->frameTime = spriteSave.frameTime;
        sprite->animTime = spriteSave.animTime;
        sprite->scaleX = spriteSave.scaleX;
        sprite->scaleY = spriteSave.scaleY;
    }
    else
    {
        sprite->prio1 = 1;
        sprite->prio0 = 1;
    }

    /* the speed of the animation */
    sprite->animSpeed = animSpeed;
    spriteSave.valid = 0;

    /* a standing or walking object: its sprite is held */
    if (state == OBJ_STATE_STILL || state == OBJ_STATE_WALK || state == OBJ_STATE_TURN_WALK ||
        state == OBJ_STATE_TURN_STILL)
    {
        sprite->hold = 1;
    }

    this->sprite = sprite;

    /* the boxes are loaded once */
    if (!shapeLoaded)
    {
        load_boxes();
        shapeLoaded = 1;
    }
}

/* Gives the object's sprite the graphics of spriteKind. */
void FieldObj::load_sprite()
{
    /* Mario, Luigi or mini Mario as they stand, walk and jump */
    bool isBro = false;

    if (spriteKind == BRO_SPRITE_MARIO || spriteKind == BRO_SPRITE_LUIGI ||
        spriteKind == BRO_SPRITE_MINI_MARIO)
        isBro = true;
    defaultSprite = isBro;
    sprite_change(sprite, 0, spriteKind, hasTileMap != 0, -1, -1, -1, spriteExtra);
}

/* Starts animation `record` of the sprite, or the one for the object's direction if it is -1. mode 0: the
 * sprite is new. */
void FieldObj::restart_anim(u8 mode, s32 anim, s32 flip)
{
    /* a new sprite gets its own palette animation */
    if (mode == 0)
    {
        paletteAnim = paletteFader->anim_find(sprite->spriteId | ((sprite->bank + 1) << 12));
        paletteAnimStarted = 0;
    }

    /* the direction mode comes from the sprite table */
    const SpriteEntry *entry = &gSpriteTables[sprite->bank][sprite->spriteId];
    dirMode = entry->dirMode;
    allDirsDrawn = entry->allDirsDrawn;
    u8 attr = gFrameAttrTable[dirMode * 16 + allDirsDrawn * 8 + dir];

    /* -1: the animation of the object's direction */
    if (anim == -1)
        anim = attr & 0x7F;
    if (flip == -1)
        flip = attr >> 7;

    sprite_set_anim(sprite, anim, mode == 1 ? -1 : 0, NULL, 0);

    /* a reload needs enough tiles for the largest picture */
    if (mode == 1 && sprite->tileJob != NULL)
    {
        s32 width = read_packed_length(sprite->tileJob->src) / 32;

        if (width > sprite->tileCount)
            sprite->tileCount = width;
    }

    /* the sprite is flipped as asked */
    sprite->flipX = flip;

    /* standing or walking: the sprite is held */
    if (state == OBJ_STATE_STILL || state == OBJ_STATE_WALK || state == OBJ_STATE_TURN_WALK ||
        state == OBJ_STATE_TURN_STILL)
    {
        sprite->hold = 1;
    }

    sprite->animSpeed = animSpeed;

    /* a visible object goes back on the draw list */
    if (visible)
    {
        u32 animMode = sprite->endMode;

        sprite_enlist(sprite);
        sprite->endMode = animMode;

        /* its own palette animation starts again after a reload */
        if (mode != 0 && ownPaletteAnim)
            start_palette_anim(NO_PALETTE_SLOT);
    }

    /* the boxes are loaded again */
    load_boxes();
}

/* Keeps how the sprite looks, for FieldObj::create_sprite after a battle or a menu. */
void FieldObj::save_sprite()
{
    spriteSave.flipX = sprite->flipX;
    spriteSave.prio0 = sprite->prio0;
    spriteSave.prio1 = sprite->prio1;
    spriteSave.mode = sprite->endMode;
    spriteSave.animDone = sprite->animDone;
    spriteSave.hold = sprite->hold;

    spriteSave.anim = sprite->anim;
    spriteSave.frame = sprite->frame;
    spriteSave.frameTime = sprite->frameTime;
    spriteSave.animTime = sprite->animTime;
    spriteSave.scaleX = sprite->scaleX;
    spriteSave.scaleY = sprite->scaleY;
    spriteSave.valid = 1;
}

/* Turns the object the way it moves and starts its animation again when the direction or the action has
 * changed. */
void FieldObj::refresh_motion(u32 force)
{
    if (active && visible && !disabled)
    {
        if (state >= OBJ_STATE_TURN_WALK)
        {
            /* the closest of the drawn directions for each of 16 headings: four of them (dirMode 1), then
             * eight */
            const u8 *closestDirs = gSpriteFacingTable;
            u32 heading = this->heading >> 4;

            if (dirMode != 1)
                heading += 16;
            dir = closestDirs[heading];
        }

        s32 reload = force;
        s32 still = 0;

        /* standing and playing: a new direction means a reload; walking: a new action or direction */
        switch (state)
        {
        case OBJ_STATE_STILL:
        case OBJ_STATE_PLAY:
        case OBJ_STATE_TURN_PLAY:
            if (dir != prev.dir)
                reload = 1;
            if (state == OBJ_STATE_STILL)
                still = 1;

            break;

        case OBJ_STATE_WALK:
        case OBJ_STATE_TURN_WALK:
        case OBJ_STATE_TURN_STILL:
            if (action != prev.action)
                reload = 1;
            else if (dir != prev.dir)
                reload = 1;

            if (speedX == 0 && speedY == 0)
                still = 1;
            else if (state == OBJ_STATE_TURN_STILL)
                still = 1;

            break;
        }

        /* the animation is reloaded; its end mode is kept */
        if (reload != 0)
        {
            u32 animMode = sprite->endMode;

            sync_facing(1);
            sprite->endMode = animMode;
        }

        /* the sprite is held only when the object stands still */
        sprite->hold = still;
    }
}

/* Shows the animation for the object's direction (gFrameAttrTable, as in FieldObj::set_dir_anim). */
void FieldObj::sync_facing(u8 force)
{
    u8 anim;
    u32 flip;

    if (!dirMode)
    {
        anim = sprite->anim;
        flip = 0;
    }
    else
    {
        /* [dirMode][allDirsDrawn][facing] */
        u8 attr = gFrameAttrTable[(dirMode << 4) + (allDirsDrawn << 3) + dir];

        anim = attr & 0x7F;
        flip = attr >> 7;
    }

    if (sprite->anim != anim || sprite->flipX != flip || force != 0)
    {
        sprite_set_anim(sprite, anim, 0, NULL, 0);
        sprite->flipX = flip;
    }
}

/* ==========================================================================
 * Placing the sprite and its drawing order
 * ========================================================================== */

/* Places the sprite for a camera at (camX, camY). Outside the screen it is taken off the draw list, and most
 * objects stand still (disabled). */
void FieldObj::place_sprite(s16 camX, s16 camY, FieldObj **objs)
{
    if (spriteKindIndex == NO_SPRITE_KIND)
        return;

    /* the position on the screen, from the camera */
    screenX = posX / ONE_PIXEL - camX;
    screenY = (posY - posZ) / ONE_PIXEL - camY - gMovementModeYOffsetTable[shadowKind];
    s16 spriteX = screenX + spriteOfsX;
    s16 spriteY = screenY - zOffset / ONE_PIXEL + gMovementModeYOffsetTable[shadowKind] + 1 + spriteOfsY;

    /* the sprite is moved to its place on the screen */
    sprite->x = spriteX;
    sprite->y = spriteY;
    sprite->depth = (depthLayer << 12) | (0x800 - posY / ONE_PIXEL);

    /* its height on the screen comes from the object it is linked to */
    if (shadowKind <= SHADOW_LARGE)
    {
        FieldObj *linked = linkIndex >= 0 ? objs[linkIndex] : NULL;

        if (linked != NULL)
            screenZ = (linked->zOffset - (posZ - linked->posZ) + linked->boxHeight) / ONE_PIXEL;
        else
            screenZ = 0;
    }
    else
    {
        screenZ = 0;
    }

    /* a block from the map is not placed here */
    if (type == FIELD_OBJ_BLOCK && ((Block *)this)->fromMap)
        return;

    /* on or near the screen: the object is active and drawn */
    if (alwaysOnScreen || (spriteX >= -16 - spriteWidth && spriteX <= spriteWidth + SCREEN_WIDTH + 16 &&
                           spriteY <= spriteHeight + SCREEN_HEIGHT + 48 &&
                           (screenY <= spriteY || screenY >= -16 - spriteHeight)))
    {
        disabled = 0;

        /* it was hidden: it goes back on the draw list */
        if (visible && sprite->hidden)
        {
            updateLevels = 1;
            u32 mode = sprite->endMode;
            sprite_enlist(sprite);
            sprite->endMode = mode;

            /* its palette animation goes on again */
            if (paletteSlot != NO_PALETTE_SLOT)
                paletteFader->anim_resume(paletteSlot);
        }

        return;
    }

    /* off the screen it is disabled, unless it stays active there */
    disabled = activeOffscreen ^ 1;

    /* off the screen it leaves the draw list */
    if (visible && !sprite->hidden)
    {
        if (paletteSlot != NO_PALETTE_SLOT)
            paletteFader->anim_pause(paletteSlot);

        shadow = 0;
        sprite_delist(sprite);
    }
}

/* Takes the sprite's priorities from the map: the lower half from the cells the object stands on, the upper
 * half from those behind it. */
void FieldObj::update_priority()
{
    s32 x, y;
    s32 last;
    s32 upper;
    s32 lower;
    MapTile *tile;

    /* no automatic priority: nothing to do */
    if (!autoPriority || !visible)
        return;
    if (disabled)
        return;

    /* nothing moved: the priorities stay */
    if (!updateLevels && posX == prev.posX && posY == prev.posY && posZ == prev.posZ &&
        zOffset == prev.zOffset)
    {
        return;
    }

    /* the tile box of the object: its width and depth */
    u16 width = tileBoxWidth / ONE_PIXEL;
    s32 depth = tileBoxDepth / ONE_PIXEL;

    /* a tile with a final priority near the object decides at once */
    if (usesFinalPriority)
    {
        s32 centerX = posX / ONE_PIXEL;
        s32 frontY = posY / ONE_PIXEL;

        last = (centerX + ((width >> 1) - 1)) / 16;

        s32 lastY = (frontY - depth) / 16;
        for (y = frontY / 16; y >= lastY; y--)
        {
            for (x = (centerX - (width >> 1)) / 16; x <= last; x++)
            {
                tile = map->tile_at(x, y);
                if (tile->prioFinal)
                {
                    sprite->prio0 = sprite->prio1 = shadowPriority =
                        onUpperFloor ? tile->prioTop : tile->prio;
                    return;
                }
            }
        }
    }

    /* the cell of the object; a cell it was set to is used if there is one */
    if (cellX >= 0)
    {
        x = cellX;
        y = cellY;
    }
    else
    {
        x = posX;
        y = posY;
    }

    /* the tile under the object */
    x /= ONE_CELL;
    y /= ONE_CELL;
    tile = map->tile_at(x, y);

    /* on an upper floor the top priority of the tile decides */
    if (onUpperFloor)
    {
        shadowPriority = lower = upper = tile->prioTop;
    }
    else
    {
        /* on the ground: the tile under the object gives the start */
        lower = upper = tile->prio;

        /* across the object's width: a tile with no top and a higher priority takes over */
        s32 i = (posX - (width >> 1) * ONE_PIXEL) / ONE_CELL;
        last = (posX + ((width >> 1) - 1) * ONE_PIXEL) / ONE_CELL;
        for (; i <= last; i++)
        {
            tile = map->tile_at(i, y);
            if (tile->top == 0 && tile->prio > lower)
            {
                lower = upper = tile->prio;
                x = i;
                if (tile->prioFinal)
                    break;
            }
        }

        /* the shadow is drawn with the priority of the upper part */
        shadowPriority = upper;
        y = posY / ONE_CELL;
        last = (posY - zOffset) / ONE_CELL - 1;

        /* the tiles behind the object, from its feet up to its height, take the priorities down */
        for (;;)
        {
            y--;
            tile = map->tile_at(x, y);
            s32 tilePrio = tile->prio;
            if (lower > tilePrio)
                lower = tilePrio;
            if (y <= last)
                break;

            if (upper > tilePrio)
                upper = tilePrio;
        }
    }

    /* a priority of 0 is replaced by 2 */
    sprite->prio0 = lower > 0 ? lower : 2;
    sprite->prio1 = upper > 0 ? upper : 2;

    /* the shadow is never behind the sprite */
    if (shadowPriority < sprite->prio1)
        shadowPriority = sprite->prio1;

    updateLevels = 0;
}

/* ==========================================================================
 * The shadow of an object
 * ========================================================================== */

/* Draws the object's shadow on the floor below it, smaller the higher it is, and right behind the object it
 * stands on. Returns the next free OAM node. */
OamNode *FieldObj::emit_shadow(OamNode *node, FieldObj **list)
{
    /* no shadow for an object that is inactive, hidden or disabled */
    if (!active || !visible || disabled)
        return node;

    /* a shadow is drawn on the ground, or in the air when it is not standing on something */
    if (shadowKind != SHADOW_NONE && hasShadow &&
        ((shadowOnGround && zOffset >= 0) ||
         (zOffset > 0 && (shadowKind > SHADOW_LARGE || standingOn == -1))))
    {
        s16 height;
        u32 kind = shadowKind;

        /* the shadow picture depends on the height: it changes at 10 and 20 pixels above the ground */
        switch (kind)
        {
        case SHADOW_SMALL:
        case SHADOW_LARGE:
            height = zOffset / ONE_PIXEL - screenZ;
            if (height <= 10)
                shadow = SHADOW_PIC_SMALL;
            else if (height <= 20)
                shadow = SHADOW_PIC_SMALL + 1;
            else
                shadow = SHADOW_PIC_SMALL + 2;

            /* the large shadow uses the large pictures */
            if (shadowKind == SHADOW_LARGE)
                shadow += SHADOW_PIC_LARGE - SHADOW_PIC_SMALL;

            break;

        /* a fixed shadow does not change with the height */
        case SHADOW_SMALL_FIXED:
            shadow = SHADOW_PIC_SMALL_FIXED;
            break;

        case SHADOW_LARGE_FIXED:
            shadow = SHADOW_PIC_LARGE_FIXED;
            break;
        }
    }
    else
    {
        shadow = 0;
    }

    /* the picture is placed at the object's feet */
    if (shadow != 0)
    {
        s16 x = gOamEntryTemplateTable[shadow - 1].dx + screenX;
        s16 y = screenY - screenZ + gOamEntryTemplateTable[shadow - 1].dy;

        /* only when the picture is on the screen */
        if (x >= -16 && x <= SCREEN_WIDTH + 16 && y >= -16 && y <= SCREEN_HEIGHT + 16)
        {
            Sprite *below;

            /* the shadow goes right behind the sprite of the object it is linked to */
            if (linkIndex >= 0)
                below = list[linkIndex]->sprite;
            else
                below = NULL;

            /* the shadow is kept below the priority of the object it stands on */
            s32 prio = shadowPriority;

            if (below != NULL)
            {
                if (prio > below->prio0)
                    prio = below->prio0;
                if (prio > below->prio1)
                    prio = below->prio1;

                /* in the draw order, the shadow goes just behind that sprite */
                node->key = below->oamNodes->key - 1;
            }
            else
            {
                node->key = (prio << 30) | 0x3FFFC000;
            }

            /* the shadow's picture and its place on the screen */
            node->attr0 = gOamEntryTemplateTable[shadow - 1].attr0 | OAM_Y(y);
            node->attr1 = gOamEntryTemplateTable[shadow - 1].attr1 | OAM_X(x);
            node->attr2 = OAM_PRIORITY(prio) | OAM_PALETTE(15) | gOamEntryTemplateTable[shadow - 1].attr2;
            node->attr3 = 0;
            node = node->next;
        }
    }

    return node;
}

/* ==========================================================================
 * The sizes of the object's boxes
 * ========================================================================== */

/* Loads the sizes of the object from gSpriteSizeTables (7 bytes of packed fields for each sprite): its box for
 * other objects, the one for tiles and the sprite's own. Without a table they are 16 x 32 x 8 pixels. The
 * sign extension of boxOfsY tests the value after scaling it, so it never happens. */
void FieldObj::load_boxes()
{
    const u8 *row = gSpriteSizeTables[sprite->bank];

    if (row != NULL)
    {
        row += sprite->spriteId * SIZE_ROW_LENGTH;

        /* each size is a 6 bit number of pixels, plus 1 or 2, taken from the packed bytes */
        boxWidth = ((((row[0] >> 3) << 1) & 0x3F) + 2) * ONE_PIXEL;
        boxHeight = ((((row[0] << 3) | (row[1] >> 5)) & 0x3F) + 1) * ONE_PIXEL;
        boxDepth = ((((row[1] << 1) | (row[2] >> 7)) & 0x3F) + 1) * ONE_PIXEL;

        tileBoxWidth = ((((row[2] >> 2) << 1) & 0x3F) + 2) * ONE_PIXEL;
        tileBoxHeight = ((((row[2] << 4) | (row[3] >> 4)) & 0x3F) + 1) * ONE_PIXEL;
        tileBoxDepth = ((((row[3] << 2) | (row[4] >> 6)) & 0x3F) + 1) * ONE_PIXEL;
        boxOfsY = (row[4] & 0x3F) * ONE_PIXEL;
        spriteWidth = (((row[5] >> 3) << 1) & 0x3F) + 2;
        spriteHeight = (((row[5] << 3) | (row[6] >> 5)) & 0x3F) + 1;

        if (boxOfsY & 0x20)
            boxOfsY |= 0xC0;
    }
    else
    {
        boxWidth = 16 * ONE_PIXEL;
        boxHeight = 32 * ONE_PIXEL;
        boxDepth = 8 * ONE_PIXEL;
        tileBoxWidth = 16 * ONE_PIXEL;

        tileBoxHeight = 32 * ONE_PIXEL;
        tileBoxDepth = 8 * ONE_PIXEL;
        boxOfsY = 0;
        spriteWidth = 16;
        spriteHeight = 32;
    }

    floorBoxWidth = tileBoxWidth;
    floorBoxDepth = tileBoxDepth;

    /* objects of type 0 get a floor box 8 pixels narrower and 2 pixels shallower */
    if (!type)
    {
        floorBoxWidth = tileBoxWidth - 8 * ONE_PIXEL;
        floorBoxDepth = tileBoxDepth - 2 * ONE_PIXEL;
    }
}

/* Sets the size of the object's box for other objects or for tiles, in pixels; 0 takes the one from the
 * table. */
void FieldObj::set_box_size(u32 box, u8 width, u8 depth, u8 height)
{
    const u8 *row = gSpriteSizeTables[sprite->bank];

    /* the sizes come from the sprite's row in the table, if there is one */
    if (row != NULL)
    {
        row += sprite->spriteId * SIZE_ROW_LENGTH;

        if (box == BOX_FOR_OBJS)
        {
            boxWidth = width ? width * ONE_PIXEL : ((((row[0] >> 3) << 1) & 0x3F) + 2) * ONE_PIXEL;
            boxHeight =
                height ? height * ONE_PIXEL : ((((row[0] << 3) | (row[1] >> 5)) & 0x3F) + 1) * ONE_PIXEL;
            boxDepth = depth ? depth * ONE_PIXEL : ((((row[1] << 1) | (row[2] >> 7)) & 0x3F) + 1) * ONE_PIXEL;
        }
        else
        {
            tileBoxWidth = width ? width * ONE_PIXEL : ((((row[2] >> 2) << 1) & 0x3F) + 2) * ONE_PIXEL;
            tileBoxHeight =
                height ? height * ONE_PIXEL : ((((row[2] << 4) | (row[3] >> 4)) & 0x3F) + 1) * ONE_PIXEL;
            tileBoxDepth =
                depth ? depth * ONE_PIXEL : ((((row[3] << 2) | (row[4] >> 6)) & 0x3F) + 1) * ONE_PIXEL;
        }
    }
    else if (box == BOX_FOR_OBJS)
    {
        /* without a table the defaults are 16, 32 and 8 pixels */
        boxWidth = width ? width * ONE_PIXEL : 16 * ONE_PIXEL;
        boxHeight = height ? height * ONE_PIXEL : 32 * ONE_PIXEL;
        boxDepth = depth ? depth * ONE_PIXEL : 8 * ONE_PIXEL;
    }
    else
    {
        tileBoxWidth = width ? width * ONE_PIXEL : 16 * ONE_PIXEL;
        tileBoxHeight = height ? height * ONE_PIXEL : 32 * ONE_PIXEL;
        tileBoxDepth = depth ? depth * ONE_PIXEL : 8 * ONE_PIXEL;
    }
}

/* ==========================================================================
 * Riding a platform and contacts with objects
 * ========================================================================== */

/* Carries the object along with the one it stood on in the last frame. */
void FieldObj::ride_platform(FieldObj **list)
{
    s32 overlap;
    s32 objY;
    u16 platformDepth;

    /* only an object that stands on a platform and follows the floor is carried */
    if (!active || disabled || prev.standingOn == -1 || !followsFloor || jumpFrame > 0)
    {
        return;
    }

    /* carried only when it is not above its last height and not going up */
    if (posZ + zOffset > prev.posZ + prev.zOffset)
        return;
    if (speedZ > 0)
        return;

    FieldObj *platform = list[prev.standingOn];
    if (!platform->active)
        return;

    /* the platform's move is added to the object */
    posX += platform->posX - platform->prev.posX;
    posY += platform->posY - platform->prev.posY;
    posZ = platform->posZ;
    zOffset = platform->zOffset + platform->boxHeight;
    u16 objWidth = boxWidth;
    u16 platformWidth = platform->boxWidth;

    s32 objLeft = posX - (objWidth >> 1);
    s32 platformLeft = platform->posX - (platformWidth >> 1);
    if (platformLeft < objLeft)
        overlap = platformLeft + platformWidth - objLeft;
    else
        overlap = objLeft + objWidth - platformLeft;

    /* the object must overlap the platform on x */
    if (overlap <= 0)
        return;

    u16 objDepth = boxDepth;
    platformDepth = platform->boxDepth;

    /* the same check on the depth: the object must overlap the platform on y */
    objY = posY + boxOfsY;
    s32 platformY = platform->posY + platform->boxOfsY;
    if (platformY > objY)
        overlap = objY - (platformY - platformDepth);
    else
        overlap = platformY - (objY - objDepth);

    if (overlap <= 0)
        return;

    /* the object now stands on the platform */
    if (standingOn == -1)
    {
        standingOn = prev.standingOn;
        jumpFrame = -1;
    }
}

/* Stops the object at those of the list: from the side it is put back, from above it stands on the other,
 * from below it bounces off. The loop ends at the first object that is not touched, although others may
 * follow: the callers with long lists only test the first ones. */
void FieldObj::resolve_contacts(FieldObj **list, s32 count, u8 buried)
{
    s32 objLeft;
    s32 objPosY;
    s32 objBottom;
    s32 remaining;

    if (!active || disabled)
        return;

    u8 byBros = stoppedByBros;
    u8 byObjs = stoppedByObjs;

    /* nothing stops it here: no bros and no objects */
    if (!(byBros | byObjs))
        return;

    /* the box of the object: its left side, front and bottom */
    objLeft = posX - (boxWidth >> 1);
    objPosY = posY;
    objBottom = posZ;

    /* the bottom of the object, with its offset when it is up */
    if (zOffset > 0 || (zOffset < 0 && prev.zOffset < 0))
        objBottom += zOffset;

    /* objects: all of the list; bros: only the first two */
    if (stoppedByObjs)
        remaining = count;
    else
        remaining = 2;

    for (; remaining != 0; remaining--, list++)
    {
        FieldObj *other = *list;

        /* another active object, which may touch this one */
        if (index != other->index && (buried == 0 || other->stopsBuried) && other->active &&
            (!other->disabled || other->index == prev.standingOn) && other->prev.standingOn != index)
        {
            u8 stopsObj, stopsOther;
            s32 otherWidth, otherDepth, objWidth, objDepth;
            s32 otherOfsY, objOfsY;
            s32 otherLeft, otherFront, otherBottom, objFront;
            s32 overlapX, overlapY, overlapZ;
            s32 side, otherSide, contact, otherContact;
            s32 prevX, otherPrevX, prevY, otherPrevY;

            /* what stops what depends on whether the other is a bro */
            if (!other->type)
            {
                stopsObj = stoppedByBros & other->solidToObjs;
                stopsOther = other->stoppedByObjs & solidToBros;
            }
            else
            {
                stopsObj = stoppedByObjs & other->solidToObjs;
                stopsOther = other->stoppedByObjs & solidToObjs;
            }

            /* not solid for this object: skip it */
            if (!stopsObj)
                continue;

            /* do the boxes overlap? */
            otherWidth = other->boxWidth;
            otherLeft = other->posX - (other->boxWidth >> 1);
            objWidth = boxWidth;

            if (otherLeft < objLeft)
                overlapX = otherLeft + otherWidth - objLeft;
            else
                overlapX = objLeft + objWidth - otherLeft;

            if (overlapX <= 0)
                break;

            /* and on y: the fronts and depths of the two boxes */
            otherOfsY = other->boxOfsY;
            otherDepth = other->boxDepth;
            otherFront = other->posY + otherOfsY;
            objOfsY = boxOfsY;
            objDepth = boxDepth;

            objFront = objPosY + objOfsY;
            if (otherFront > objFront)
                overlapY = objFront - (otherFront - otherDepth);
            else
                overlapY = otherFront - (objFront - objDepth);

            if (overlapY <= 0)
                break;

            /* the same on the height, from the bottom of each object */
            s32 bottom = objBottom;
            s32 z = other->posZ;
            if (other->zOffset > 0 || (other->zOffset < 0 && other->prev.zOffset < 0))
                z += other->zOffset;

            otherBottom = z;
            if (otherBottom <= bottom)
                overlapZ = otherBottom + other->boxHeight - bottom;
            else
                overlapZ = bottom + boxHeight - otherBottom;

            if (overlapZ < 0)
                break;

            /* above or below: as it was in the last frame */
            side = 0;
            otherSide = 0;
            contact = 0;
            otherContact = 0;

            /* it stood on the other in the last frame */
            if (prev.standingOn == other->index)
            {
                contact = OBJ_BELOW;
                otherContact = OBJ_ABOVE;
            }
            else if (prev.posZ + prev.zOffset + boxHeight <= otherBottom)
            {
                contact = OBJ_ABOVE;
                otherContact = OBJ_BELOW;
            }
            else if (prev.posZ + prev.zOffset >= otherBottom + other->boxHeight)
            {
                contact = OBJ_BELOW;
                otherContact = OBJ_ABOVE;
            }

            /* it stands on the other now */
            if (contact == OBJ_BELOW)
            {
                /* it is moved up onto the top of the other */
                if (prev.standingOn != other->index)
                    zOffset = (zOffset + overlapZ) & ~PIXEL_FRAC_MASK;

                linkIndex = other->index;
                standingOn = other->index;

                /* a jump that is still going ends on landing */
                if (jumpRuns)
                {
                    end_jump();
                }
                else if (jumpFrame >= 0)
                {
                    jumpFrame = -1;
                    rising = 0;
                    jumpStartZ = jumpStartOffset = -1;
                    moveSpeed = savedMoveSpeed;
                }
            }
            else if (contact == OBJ_ABOVE)
            {
                if (prev.objContact != OBJ_ABOVE && other->prev.standingOn != index)
                {
                    zOffset -= overlapZ;
                    if (jumpFrame >= 0 && speedZ > 0)
                        speedZ = -speedZ;
                }
            }
            else
            {
                s32 stop;

                /* the side it touched from: worked out from the last frame */
                prevY = prev.posY;
                otherPrevY = other->prev.posY;
                prevX = prev.posX;
                otherPrevX = other->prev.posX;

                /* The side: from the direction if both were at the same place. For left and right it is the
                 * wrong one. */
                if (prevX == otherPrevX && prevY == otherPrevY)
                {
                    u32 dir;

                    dir = this->dir % 8;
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
                    /* they were beside each other: left or right, by where they came from */
                    if (prevY + objOfsY - objDepth < otherPrevY + otherOfsY &&
                        prevY + objOfsY > otherPrevY + otherOfsY - otherDepth)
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
                    else if (prev.posY > other->prev.posY)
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
                    if (posX < prevX)
                    {
                        stop = other->posX + (otherWidth + objWidth) / 2;
                        if (stop > prevX)
                            stop = prevX;
                        if (stop > posX)
                            posX = stop;
                    }
                }
                else if (side == OBJ_SIDE_RIGHT)
                {
                    if (posX > prevX)
                    {
                        stop = other->posX - (otherWidth + objWidth) / 2;
                        if (stop < prevX)
                            stop = prevX;
                        if (stop < posX)
                            posX = stop;
                    }
                }
                else if (side == OBJ_SIDE_UP)
                {
                    if (posY < prev.posY)
                    {
                        stop = other->posY + (otherOfsY + objDepth - objOfsY);
                        if (stop > prev.posY)
                            stop = prev.posY;
                        if (stop > posY)
                            posY = stop;
                    }
                }
                else if (posY > prev.posY)
                {
                    stop = other->posY + (otherOfsY - otherDepth - objOfsY);
                    if (stop < prev.posY)
                        stop = prev.posY;
                    if (stop < posY)
                        posY = stop;
                }
            }

            /* the sides it touched are noted */
            if (stopsObj)
            {
                objSides |= side;
                objContact |= contact;
                if (touchedIndex == -1)
                    touchedIndex = other->index;

                if (!other->type)
                    touchedBro = 1;
                else
                    touchedObj = 1;
            }

            /* the other records the side it touched */
            if (stopsOther)
            {
                other->objSides |= otherSide;
                other->objContact |= otherContact;
                if (touchedIndex == -1)
                    touchedIndex = other->index;

                other->touchedObj = 1;
            }
        }
    }

    /* a move that is stopped by objects ends */
    if (objSides && moveMode && moveStopsAtObjs)
    {
        end_move();
        end_jump();
    }
}

/* ==========================================================================
 * Placing the object and its speeds
 * ========================================================================== */

/* Puts the sprite into the draw list, whether it is there or not (FieldObj::set_visible does it only once). */
void FieldObj::show_sprite()
{
    if (spriteKindIndex != NO_SPRITE_KIND)
    {
        visible = 1;
        u32 mode = sprite->endMode;
        sprite_enlist(sprite);
        sprite->endMode = mode;

        if (ownPaletteAnim != 0)
            start_palette_anim(NO_PALETTE_SLOT);
    }
}

/* Puts the object at (x, y, z), or moves it by that if relative is set. With forgetPrev it counts as having
 * been there before, so it does not collide on the way. */
void FieldObj::place(s32 x, s32 y, s32 z, u32 forgetPrev, u32 relative)
{
    if (!relative)
    {
        posX = x;
        posY = y;
        zOffset = z;
    }
    else
    {
        posX += x;
        posY += y;
        zOffset += posZ + z;
    }

    /* the height is kept in zOffset, so posZ is zero */
    posZ = 0;

    if (forgetPrev)
    {
        prev.posX = posX;
        prev.posY = posY;
        prev.posZ = 0;
        prev.zOffset = zOffset;

        /* on a map the object settles onto the tiles below it */
        if (map != 0)
        {
            settle_on_tiles(1);
        }
    }

    updateLevels = 1;
}

/* Sets the speeds for walking and in the air, and how the object jumps. */
void FieldObj::set_speeds(u16 speed, u32 airSpeed, u32 jumpSpeed, u32 gravity)
{
    moveSpeed = speed;
    walkSpeed = speed;
    this->airSpeed = airSpeed;
    defaultJumpSpeed = jumpSpeed;
    defaultGravity = gravity;

    this->jumpSpeed = 0;
    jumpFrame = -1;
    jumpStartZ = -1;
    jumpStartOffset = -1;
}

/* Forgets the jump and goes back to the walking speed. */
void FieldObj::reset_jump()
{
    jumpFrame = -1;
    rising = 0;
    jumpStartZ = jumpStartOffset = -1;
    moveSpeed = savedMoveSpeed;
}

/* The direction the object has moved in since the last frame, -1 if it has not. */
u32 FieldObj::move_angle()
{
    if (posY == prev.posY && posX == prev.posX)
        return -1;

    return arc_tan2(prev.posY - posY, posX - prev.posX);
}

/* ==========================================================================
 * Stopping at the tiles
 * ========================================================================== */

/* Stops the object at the tiles it has run into since the last frame, or lets it slide along slanted corners,
 * and notes the sides in tileSides, which it returns. The first pass takes the cells the box was in (parts of
 * a cell can be solid), the second one those beyond. prev*: the edges of the box in the last frame. */
u8 FieldObj::stop_at_tiles()
{
    if (active && !disabled && stoppedByTiles)
    {
        /* only an object that has moved is stopped */
        if (posX != prev.posX || posY != prev.posY)
        {
            s32 dir = move_angle();

            /* with a direction: the tiles along the step are checked */
            if (dir != -1)
            {
                u32 boxWidth = tileBoxWidth;
                u32 halfWidth = boxWidth >> 1;
                s32 prevLeft = prev.posX - halfWidth;
                s32 prevRight = prevLeft + boxWidth;
                s32 prevBack = prev.posY - (tileBoxDepth - ONE_PIXEL);

                s32 prevFront = prev.posY + ONE_PIXEL;
                s32 z = prev.posZ;
                bool floats = false;
                if (airborne)
                    floats = true;

                u32 height = tileBoxHeight;
                s32 prevTop = z + prev.zOffset + height;

                /* the box now, with its edges */
                s32 left = posX - halfWidth;
                s32 right = left + boxWidth;
                s32 back = posY - (tileBoxDepth - ONE_PIXEL);
                s32 front = back + tileBoxDepth;
                s32 bottom = posZ;

                /* the bottom: its height, plus the jump offset unless it is airborne */
                if (!floats)
                    bottom += zOffset;

                s32 top = bottom + height;
                hitTile = NULL;
                s32 dir2 = dir >> 13;

                /* the angle of the step, in eight directions; an angle in between sets the lowest bit */
                if (dir & 0x3FFF)
                    dir2 |= 1;
                dir = dir2;

                for (s32 pass = 0; pass < 2; pass++)
                {
                    /* the cells to check, in order, for this step's direction */
                    const s8 *steps = gDirStepLists[dir];

                    for (;;)
                    {
                        s32 i;
                        s32 blockTop, blockBottom;
                        s32 floor;

                        /* the object stays where it is unless a tile stops it */
                        s32 stopX = posX;
                        s32 stopY = posY;
                        u32 stopped = 0;
                        s32 step = *steps++;

                        /* the steps to the sides come only in the second pass, or after a hit on a side */
                        if (step > STEP_RIGHT &&
                            (pass == 0 || ((tileSides & OBJ_SIDES_X) || (tileSides & OBJ_SIDES_Y))))
                            break;

                        switch (step)
                        {
                        /* the row behind the object: the object stops at the edge of that row */
                        case STEP_BACK:
                        {
                            s32 row;
                            s32 last;
                            MapTile *tile;
                            s32 margin;
                            s32 blockLeft, blockRight;
                            s32 blockFront;
                            s32 solid;

                            /* the cells the box was in, from left to right */
                            i = prevLeft / ONE_CELL;
                            row = prevBack / ONE_CELL - pass;

                            last = (prevRight - 1) / ONE_CELL;
                            for (; i <= last; i++)
                            {
                                /* the floor and the block in this cell */
                                tile = tile_heights(i, row, &floor, &blockBottom, &blockTop);

                                /* second pass: a slope or the object's layers change the floor */
                                if (pass != 0)
                                {
                                    margin = 0;

                                    /* a slope: the floor depends on where the object is */
                                    if (tile->floorSlope > 3)
                                    {
                                        /* in the air, a slope counts 4 pixels higher */
                                        if (airborne && !climbsInAir)
                                        {
                                            floor += 4 * ONE_PIXEL;
                                        }
                                        else if (tile->layers & layers)
                                        {
                                            margin = ONE_CELL;
                                        }
                                        else if (i * ONE_CELL <= posX && (i + 1) * ONE_CELL > posX)
                                        {
                                            /* in the cell the object is in, the floor follows its x */
                                            if (tile->floorSlope == TILE_RISES_RIGHT)
                                                floor += posX & CELL_OFFSET_MASK;
                                            else if (tile->floorSlope == TILE_RISES_LEFT)
                                                floor += ONE_CELL - (posX & CELL_OFFSET_MASK);
                                        }
                                        else
                                        {
                                            margin = tileBoxWidth >> 1;
                                        }
                                    }
                                    else if (tile->layers & layers)
                                    {
                                        margin = ONE_CELL;
                                    }

                                    /* a floor above the object's feet: it is stopped at the edge of the
                                     * cell */
                                    if ((floor - margin > prev.posZ && floor - margin > bottom) ||
                                        (!passesHardFloor && floor == prev.posZ &&
                                         tile->floorSlope == TILE_HARD && tile->kind == TILE_KIND_HARD))
                                    {
                                        s32 edge = (row + 1) * ONE_CELL;

                                        if (edge > back)
                                        {
                                            stopY = edge + (tileBoxDepth - ONE_PIXEL);
                                            stopped |= STOPPED_Y;
                                            hitTile = tile;
                                            tileSides |= OBJ_SIDE_UP;
                                            break;
                                        }
                                    }
                                }

                                /* in a room with an upper floor, its blocks count too */
                                if (usesUpperFloor)
                                {
                                    margin = 0;

                                    /* second pass: the shape of the block and the margins count */
                                    if (pass != 0)
                                    {
                                        /* slanted blocks: their top changes along the object */
                                        if (tile->blockShape - TILE_RISES_RIGHT <= 2)
                                        {
                                            if (airborne && !climbsInAir)
                                            {
                                                blockTop += 4 * ONE_PIXEL;
                                            }
                                            else if (tile->layers & layers)
                                            {
                                                margin = ONE_CELL;
                                            }
                                            else if (i * ONE_CELL <= posX && (i + 1) * ONE_CELL > posX)
                                            {
                                                /* in the object's cell, the top follows its x */
                                                if (tile->blockShape == TILE_RISES_RIGHT)
                                                    blockTop += posX & CELL_OFFSET_MASK;
                                                else if (tile->blockShape == TILE_RISES_LEFT)
                                                    blockTop += ONE_CELL - (posX & CELL_OFFSET_MASK);
                                            }
                                            else
                                            {
                                                margin = tileBoxWidth >> 1;
                                            }
                                        }
                                        else if (tile->layers & layers)
                                        {
                                            margin = ONE_CELL;
                                        }
                                    }

                                    /* a block that is in the object's height range is hit */
                                    if ((pass != 0 || tile->blockShape >= BLOCK_BACK_HALF) &&
                                        ((blockBottom >= 0 && blockBottom < top &&
                                          blockTop - margin > bottom && blockBottom < prevTop &&
                                          blockTop - margin > prev.posZ) ||
                                         (!passesHardFloor && blockTop == prev.posZ &&
                                          tile->kind == TILE_KIND_HARD && tile->blockShape == TILE_HARD)))
                                    {
                                        /* the edges of the block */
                                        blockLeft = i * ONE_CELL;
                                        blockRight = (i + 1) * ONE_CELL;
                                        blockFront = (row + 1) * ONE_CELL;

                                        /* a slanted corner at the back left: the object slides along it */
                                        if (tile->blockShape == BLOCK_BACK_LEFT && i == prevLeft / ONE_CELL)
                                        {
                                            if (blockFront - back - (left - blockLeft) > 0)
                                            {
                                                s32 inX = left - blockLeft;
                                                s32 blockBack = blockFront - ONE_CELL;
                                                s32 inY = back - blockBack;

                                                stopX = inX + (ONE_CELL - inX - inY) / 2 + blockLeft +
                                                        (tileBoxWidth >> 1);
                                                stopY = inY + (ONE_CELL - inY - inX) / 2 + blockBack +
                                                        (tileBoxDepth - ONE_PIXEL);
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_UP;
                                            }
                                        }
                                        else if (tile->blockShape == BLOCK_BACK_RIGHT && i == last)
                                        {
                                            if (blockFront - back - (blockRight - right) > 0)
                                            {
                                                s32 blockBack = blockFront - ONE_CELL;
                                                s32 inX = right - blockLeft;
                                                s32 inY = back - blockBack;

                                                stopX =
                                                    inY + (inX - inY) / 2 + blockLeft - (tileBoxWidth >> 1);
                                                stopY = inX + (inY - inX) / 2 + blockBack +
                                                        (tileBoxDepth - ONE_PIXEL);
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_UP;
                                            }
                                        }
                                        else if (stoppedByLedges ||
                                                 (tile->kind != TILE_KIND_LEDGE &&
                                                  tile->kind != TILE_KIND_LEDGE_SHOTS_PASS))
                                        {
                                            /* half blocks are always solid; the other blocks only in the
                                             * second pass */
                                            solid = pass;

                                            /* the part of the cell that is solid, cut by the half blocks */
                                            switch (tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                blockFront -= ONE_CELL / 2;
                                                solid = 1;
                                                break;

                                            case BLOCK_FRONT_HALF:
                                                break;

                                            case BLOCK_RIGHT_HALF:
                                                blockLeft += ONE_CELL / 2;
                                                solid = 1;
                                                break;

                                            case BLOCK_LEFT_HALF:
                                                blockRight -= ONE_CELL / 2;
                                                solid = 1;
                                                break;
                                            }

                                            /* beside the block, coming from the front: the object stops at
                                             * the block's front */
                                            if (solid &&
                                                ((blockLeft < prevRight && blockRight > left) ||
                                                 (blockRight > prevLeft && blockLeft < right)) &&
                                                blockFront <= prevBack && blockFront > back)
                                            {
                                                stopY = blockFront + (tileBoxDepth - ONE_PIXEL);
                                                stopped |= STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_UP;
                                            }
                                        }
                                    }
                                }

                                /* in the air, the object stops at the edge of a cell that is below its
                                 * last height */
                                if (airborne && floor < prev.posZ && !(climbsInAir && tile->layers & layers))
                                {
                                    /* no block here to stand on: the cell's edge stops it */
                                    if (blockBottom == NO_HEIGHT || blockTop != prev.posZ)
                                    {
                                        s32 edge = (row + 1) * ONE_CELL;

                                        if (edge > back)
                                        {
                                            stopY = edge + (tileBoxDepth - ONE_PIXEL);
                                            stopped |= STOPPED_Y;
                                            hitTile = tile;
                                            tileSides |= OBJ_SIDE_UP;
                                            break;
                                        }
                                    }
                                    else if (usesUpperFloor)
                                    {
                                        blockLeft = i * ONE_CELL;
                                        blockRight = (i + 1) * ONE_CELL;
                                        blockFront = (row + 1) * ONE_CELL;

                                        /* a slanted corner at the front right: the object slides along it */
                                        if (tile->blockShape == BLOCK_FRONT_RIGHT && i == prevLeft / ONE_CELL)
                                        {
                                            if (blockFront - back - (left - blockLeft) > 0)
                                            {
                                                s32 inX = left - blockLeft;
                                                s32 blockBack = blockFront - ONE_CELL;
                                                s32 inY = back - blockBack;

                                                stopX = inX + (ONE_CELL - inX - inY) / 2 + blockLeft +
                                                        (tileBoxWidth >> 1);
                                                stopY = inY + (ONE_CELL - inY - inX) / 2 + blockBack +
                                                        (tileBoxDepth - ONE_PIXEL);
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_UP;
                                            }
                                        }
                                        else if (tile->blockShape == BLOCK_FRONT_LEFT && i == last)
                                        {
                                            if (blockFront - back - (blockRight - right) > 0)
                                            {
                                                s32 blockBack = blockFront - ONE_CELL;
                                                s32 inX = right - blockLeft;
                                                s32 inY = back - blockBack;

                                                stopX =
                                                    inY + (inX - inY) / 2 + blockLeft - (tileBoxWidth >> 1);
                                                stopY = inX + (inY - inX) / 2 + blockBack +
                                                        (tileBoxDepth - ONE_PIXEL);
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_UP;
                                            }
                                        }
                                        else
                                        {
                                            /* the half blocks are cut down; other shapes are skipped */
                                            switch (tile->blockShape)
                                            {
                                            case BLOCK_FRONT_HALF:
                                                blockFront -= ONE_CELL / 2;
                                                break;
                                            case BLOCK_RIGHT_HALF:
                                                blockRight -= ONE_CELL / 2;
                                                break;
                                            case BLOCK_LEFT_HALF:
                                                blockLeft += ONE_CELL / 2;
                                                break;
                                            default:
                                                continue;
                                            }

                                            /* beside the block, as above */
                                            if (((blockLeft < prevRight && blockRight > left) ||
                                                 (blockRight > prevLeft && blockLeft < right)) &&
                                                blockFront <= prevBack && blockFront > back)
                                            {
                                                stopY = blockFront + (tileBoxDepth - ONE_PIXEL);
                                                stopped |= STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_UP;
                                            }
                                        }
                                    }
                                }
                            }

                            break;
                        }

                        /* the row in front of the object: it stops at the edge of that row */
                        case STEP_FRONT:
                        {
                            s32 row;
                            s32 last;
                            MapTile *tile;
                            s32 margin;
                            s32 blockLeft, blockRight;
                            s32 blockBack;
                            s32 solid;

                            i = prevLeft / ONE_CELL;
                            row = (prevFront - 1) / ONE_CELL + pass;

                            last = (prevRight - 1) / ONE_CELL;
                            for (; i <= last; i++)
                            {
                                tile = tile_heights(i, row, &floor, &blockBottom, &blockTop);

                                if (pass != 0)
                                {
                                    margin = 0;

                                    if (tile->floorSlope > 3)
                                    {
                                        if (airborne && !climbsInAir)
                                        {
                                            floor += 4 * ONE_PIXEL;
                                        }
                                        else if (tile->layers & layers)
                                        {
                                            margin = ONE_CELL;
                                        }
                                        else if (i * ONE_CELL <= posX && (i + 1) * ONE_CELL > posX)
                                        {
                                            if (tile->floorSlope == TILE_RISES_RIGHT)
                                                floor += posX & CELL_OFFSET_MASK;
                                            else if (tile->floorSlope == TILE_RISES_LEFT)
                                                floor += ONE_CELL - (posX & CELL_OFFSET_MASK);
                                        }
                                        else
                                        {
                                            margin = tileBoxWidth >> 1;
                                        }
                                    }
                                    else if (tile->layers & layers)
                                    {
                                        margin = ONE_CELL;
                                    }

                                    if ((floor - margin > prev.posZ && floor - margin > bottom) ||
                                        (!passesHardFloor && floor == prev.posZ &&
                                         tile->floorSlope == TILE_HARD && tile->kind == TILE_KIND_HARD))
                                    {
                                        s32 edge = row * ONE_CELL;

                                        if (edge < front)
                                        {
                                            stopY = edge - ONE_PIXEL;
                                            stopped |= STOPPED_Y;
                                            hitTile = tile;
                                            tileSides |= OBJ_SIDE_DOWN;
                                            break;
                                        }
                                    }
                                }

                                if (usesUpperFloor)
                                {
                                    margin = 0;

                                    if (pass != 0)
                                    {
                                        if (tile->blockShape - TILE_RISES_RIGHT <= 2)
                                        {
                                            if (airborne && !climbsInAir)
                                            {
                                                blockTop += 4 * ONE_PIXEL;
                                            }
                                            else if (tile->layers & layers)
                                            {
                                                margin = ONE_CELL;
                                            }
                                            else if (i * ONE_CELL <= posX && (i + 1) * ONE_CELL > posX)
                                            {
                                                if (tile->blockShape == TILE_RISES_RIGHT)
                                                    blockTop += posX & CELL_OFFSET_MASK;
                                                else if (tile->blockShape == TILE_RISES_LEFT)
                                                    blockTop += ONE_CELL - (posX & CELL_OFFSET_MASK);
                                            }
                                            else
                                            {
                                                margin = tileBoxWidth >> 1;
                                            }
                                        }
                                        else if (tile->layers & layers)
                                        {
                                            margin = ONE_CELL;
                                        }
                                    }

                                    if ((pass != 0 || tile->blockShape >= BLOCK_BACK_HALF) &&
                                        ((blockBottom >= 0 && blockBottom < top &&
                                          blockTop - margin > bottom && blockBottom < prevTop &&
                                          blockTop - margin > prev.posZ) ||
                                         (!passesHardFloor && blockTop == prev.posZ &&
                                          tile->kind == TILE_KIND_HARD && tile->blockShape == TILE_HARD)))
                                    {
                                        blockLeft = i * ONE_CELL;
                                        blockRight = (i + 1) * ONE_CELL;
                                        blockBack = row * ONE_CELL;

                                        if (tile->blockShape == BLOCK_FRONT_LEFT && i == prevLeft / ONE_CELL)
                                        {
                                            if ((front - blockBack) - (left - blockLeft) > 0)
                                            {
                                                s32 inY = front - blockBack;
                                                s32 inX = left - blockLeft;

                                                stopX =
                                                    inY + (inX - inY) / 2 + blockLeft + (tileBoxWidth >> 1);
                                                stopY = inX + (inY - inX) / 2 + blockBack - ONE_PIXEL;
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_DOWN;
                                            }
                                        }
                                        else if (tile->blockShape == BLOCK_FRONT_RIGHT && i == last)
                                        {
                                            if ((front - blockBack) - (blockRight - right) > 0)
                                            {
                                                s32 inY = front - blockBack;
                                                s32 inX = right - blockLeft;

                                                stopX = inX + (ONE_CELL - inX - inY) / 2 + blockLeft -
                                                        (tileBoxWidth >> 1);
                                                stopY =
                                                    inY + (ONE_CELL - inY - inX) / 2 + blockBack - ONE_PIXEL;
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_DOWN;
                                            }
                                        }
                                        else if (stoppedByLedges ||
                                                 (tile->kind != TILE_KIND_LEDGE &&
                                                  tile->kind != TILE_KIND_LEDGE_SHOTS_PASS))
                                        {
                                            solid = pass;

                                            /* the half blocks are cut from the other side, as for the row
                                             * behind */
                                            switch (tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                break;

                                            case BLOCK_FRONT_HALF:
                                                blockBack += ONE_CELL / 2;
                                                solid = 1;
                                                break;

                                            case BLOCK_RIGHT_HALF:
                                                blockLeft += ONE_CELL / 2;
                                                solid = 1;
                                                break;

                                            case BLOCK_LEFT_HALF:
                                                blockRight -= ONE_CELL / 2;
                                                solid = 1;
                                                break;
                                            }

                                            if (solid &&
                                                ((blockLeft < prevRight && blockRight > left) ||
                                                 (blockRight > prevLeft && blockLeft < right)) &&
                                                blockBack >= prevFront && blockBack < front)
                                            {
                                                stopY = blockBack - ONE_PIXEL;
                                                stopped |= STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_DOWN;
                                            }
                                        }
                                    }
                                }

                                if (airborne && floor < prev.posZ && !(climbsInAir && tile->layers & layers))
                                {
                                    if (blockBottom == NO_HEIGHT || blockTop != prev.posZ)
                                    {
                                        s32 edge = row * ONE_CELL;

                                        if (edge < front)
                                        {
                                            stopY = edge - ONE_PIXEL;
                                            stopped |= STOPPED_Y;
                                            hitTile = tile;
                                            tileSides |= OBJ_SIDE_DOWN;
                                            break;
                                        }
                                    }
                                    else if (usesUpperFloor)
                                    {
                                        blockLeft = i * ONE_CELL;
                                        blockRight = (i + 1) * ONE_CELL;
                                        blockBack = row * ONE_CELL;

                                        if (tile->blockShape == BLOCK_BACK_RIGHT && i == prevLeft / ONE_CELL)
                                        {
                                            if ((front - blockBack) - (left - blockLeft) > 0)
                                            {
                                                s32 inY = front - blockBack;
                                                s32 inX = left - blockLeft;

                                                stopX =
                                                    inY + (inX - inY) / 2 + blockLeft + (tileBoxWidth >> 1);
                                                stopY = inX + (inY - inX) / 2 + blockBack - ONE_PIXEL;
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_DOWN;
                                            }
                                        }
                                        else if (tile->blockShape == BLOCK_BACK_LEFT && i == last)
                                        {
                                            if ((front - blockBack) - (blockRight - right) > 0)
                                            {
                                                s32 inY = front - blockBack;
                                                s32 inX = right - blockLeft;

                                                stopX = inX + (ONE_CELL - inX - inY) / 2 + blockLeft -
                                                        (tileBoxWidth >> 1);
                                                stopY =
                                                    inY + (ONE_CELL - inY - inX) / 2 + blockBack - ONE_PIXEL;
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_DOWN;
                                            }
                                        }
                                        else
                                        {
                                            switch (tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                blockBack += ONE_CELL / 2;
                                                break;
                                            case BLOCK_RIGHT_HALF:
                                                blockRight -= ONE_CELL / 2;
                                                break;
                                            case BLOCK_LEFT_HALF:
                                                blockLeft += ONE_CELL / 2;
                                                break;
                                            default:
                                                continue;
                                            }

                                            if (((blockLeft < prevRight && blockRight > left) ||
                                                 (blockRight > prevLeft && blockLeft < right)) &&
                                                blockBack >= prevFront && blockBack < front)
                                            {
                                                stopY = blockBack - ONE_PIXEL;
                                                stopped |= STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_DOWN;
                                            }
                                        }
                                    }
                                }
                            }

                            break;
                        }

                        /* the column to the left of the object: it stops at the edge of that column */
                        case STEP_LEFT:
                        {
                            s32 col = prevLeft / ONE_CELL - pass;
                            s32 last;
                            MapTile *tile;
                            s32 margin;
                            s32 blockRight;
                            s32 blockBack;
                            s32 blockFront;
                            s32 solid;

                            i = prevBack / ONE_CELL;
                            last = (prevFront - 1) / ONE_CELL;
                            for (; i <= last; i++)
                            {
                                tile = tile_heights(col, i, &floor, &blockBottom, &blockTop);

                                if (pass != 0)
                                {
                                    margin = 0;

                                    if (tile->floorSlope > 3)
                                    {
                                        if (airborne && !climbsInAir)
                                        {
                                            floor += 4 * ONE_PIXEL;
                                        }
                                        else if (tile->layers & layers)
                                        {
                                            margin = ONE_CELL;
                                        }
                                        else if (i * ONE_CELL <= posY &&
                                                 (i + 1) * ONE_CELL >= (posY & ~PIXEL_FRAC_MASK))
                                        {
                                            /* on the cell the object is in, the floor follows its y */
                                            if (tile->floorSlope == TILE_RISES_BACK)
                                                floor += ONE_CELL - (posY & CELL_OFFSET_MASK);
                                            else if (tile->floorSlope == TILE_RISES_RIGHT)
                                                floor += ONE_CELL;
                                        }
                                        else
                                        {
                                            margin = tileBoxDepth;
                                        }
                                    }
                                    else if (tile->layers & layers)
                                    {
                                        margin = ONE_CELL;
                                    }

                                    if ((floor - margin > prev.posZ && floor - margin > bottom) ||
                                        (!passesHardFloor && floor == prev.posZ &&
                                         tile->floorSlope == TILE_HARD && tile->kind == TILE_KIND_HARD))
                                    {
                                        s32 edge = (col + 1) * ONE_CELL;

                                        if (edge > left)
                                        {
                                            stopX = edge + (tileBoxWidth >> 1);
                                            stopped |= STOPPED_X;
                                            hitTile = tile;
                                            tileSides |= OBJ_SIDE_LEFT;
                                            break;
                                        }
                                    }
                                }

                                if (usesUpperFloor)
                                {
                                    margin = 0;

                                    if (pass != 0)
                                    {
                                        if (tile->blockShape - TILE_RISES_RIGHT <= 2)
                                        {
                                            if (airborne && !climbsInAir)
                                            {
                                                blockTop += 4 * ONE_PIXEL;
                                            }
                                            else if (tile->layers & layers)
                                            {
                                                margin = ONE_CELL;
                                            }
                                            else if (i * ONE_CELL <= posY &&
                                                     (i + 1) * ONE_CELL >= (posY & ~PIXEL_FRAC_MASK))
                                            {
                                                if (tile->blockShape == TILE_RISES_BACK)
                                                    blockTop += ONE_CELL - (posY & CELL_OFFSET_MASK);
                                                else if (tile->blockShape == TILE_RISES_RIGHT)
                                                    blockTop += ONE_CELL;
                                            }
                                            else
                                            {
                                                margin = tileBoxDepth;
                                            }
                                        }
                                        else if (tile->layers & layers)
                                        {
                                            margin = ONE_CELL;
                                        }
                                    }

                                    if ((pass != 0 || tile->blockShape >= BLOCK_BACK_HALF) &&
                                        ((blockBottom >= 0 && blockBottom < top &&
                                          blockTop - margin > bottom && blockBottom < prevTop &&
                                          blockTop - margin > prev.posZ) ||
                                         (!passesHardFloor && blockTop == prev.posZ &&
                                          tile->kind == TILE_KIND_HARD && tile->blockShape == TILE_HARD)))
                                    {
                                        blockBack = i * ONE_CELL;
                                        blockFront = (i + 1) * ONE_CELL;
                                        blockRight = (col + 1) * ONE_CELL;

                                        if (tile->blockShape == BLOCK_BACK_LEFT && i == prevBack / ONE_CELL)
                                        {
                                            if ((blockRight - left) - (back - blockBack) > 0)
                                            {
                                                s32 inY = back - blockBack;
                                                s32 blockLeft = blockRight - ONE_CELL;
                                                s32 inX = left - blockLeft;

                                                stopX = inX + (ONE_CELL - inX - inY) / 2 +
                                                        (tileBoxWidth >> 1) + blockLeft;
                                                stopY = inY + (ONE_CELL - inY - inX) / 2 +
                                                        (tileBoxDepth - ONE_PIXEL) + blockBack;
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_LEFT;
                                            }
                                        }
                                        else if (tile->blockShape == BLOCK_FRONT_LEFT && i == last)
                                        {
                                            if ((blockRight - left) - (blockFront - front) > 0)
                                            {
                                                s32 blockLeft = blockRight - ONE_CELL;
                                                s32 inX = left - blockLeft;
                                                s32 inY = front - blockBack;

                                                stopX =
                                                    inY + (inX - inY) / 2 + blockLeft + (tileBoxWidth >> 1);
                                                stopY = inX + (inY - inX) / 2 + blockBack - ONE_PIXEL;
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_LEFT;
                                            }
                                        }
                                        else if (stoppedByLedges ||
                                                 (tile->kind != TILE_KIND_LEDGE &&
                                                  tile->kind != TILE_KIND_LEDGE_SHOTS_PASS))
                                        {
                                            solid = pass;

                                            switch (tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                blockFront -= ONE_CELL / 2;
                                                solid = 1;
                                                break;

                                            case BLOCK_FRONT_HALF:
                                                blockBack += ONE_CELL / 2;
                                                solid = 1;
                                                break;

                                            case BLOCK_RIGHT_HALF:
                                                break;

                                            case BLOCK_LEFT_HALF:
                                                blockRight -= ONE_CELL / 2;
                                                solid = 1;
                                                break;
                                            }

                                            if (solid &&
                                                ((blockBack < prevFront && blockFront > back) ||
                                                 (blockFront > prevBack && blockBack < front)) &&
                                                blockRight <= prevLeft && blockRight > left)
                                            {
                                                stopX = blockRight + (tileBoxWidth >> 1);
                                                stopped |= STOPPED_X;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_LEFT;
                                            }
                                        }
                                    }
                                }

                                /* in the air, the column's edge stops it, as above */
                                if (airborne && floor < prev.posZ && !(climbsInAir && tile->layers & layers))
                                {
                                    if (blockBottom == NO_HEIGHT || blockTop != prev.posZ)
                                    {
                                        s32 edge = (col + 1) * ONE_CELL;

                                        if (edge > left)
                                        {
                                            stopX = edge + (tileBoxWidth >> 1);
                                            stopped |= STOPPED_X;
                                            hitTile = tile;
                                            tileSides |= OBJ_SIDE_LEFT;
                                            break;
                                        }
                                    }
                                    else if (usesUpperFloor)
                                    {
                                        blockBack = i * ONE_CELL;
                                        blockFront = (i + 1) * ONE_CELL;
                                        blockRight = (col + 1) * ONE_CELL;

                                        if (tile->blockShape == BLOCK_FRONT_RIGHT && i == prevBack / ONE_CELL)
                                        {
                                            if ((blockRight - left) - (back - blockBack) > 0)
                                            {
                                                s32 inY = back - blockBack;
                                                s32 blockLeft = blockRight - ONE_CELL;
                                                s32 inX = left - blockLeft;

                                                stopX = inX + (ONE_CELL - inX - inY) / 2 +
                                                        (tileBoxWidth >> 1) + blockLeft;
                                                stopY = inY + (ONE_CELL - inY - inX) / 2 +
                                                        (tileBoxDepth - ONE_PIXEL) + blockBack;
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_LEFT;
                                            }
                                        }
                                        else if (tile->blockShape == BLOCK_BACK_RIGHT && i == last)
                                        {
                                            if ((blockRight - left) - (blockFront - front) > 0)
                                            {
                                                s32 blockLeft = blockRight - ONE_CELL;
                                                s32 inX = left - blockLeft;
                                                s32 inY = front - blockBack;

                                                stopX =
                                                    inY + (inX - inY) / 2 + blockLeft + (tileBoxWidth >> 1);
                                                stopY = inX + (inY - inX) / 2 + blockBack - ONE_PIXEL;
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_LEFT;
                                            }
                                        }
                                        else
                                        {
                                            switch (tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                blockBack += ONE_CELL / 2;
                                                break;
                                            case BLOCK_FRONT_HALF:
                                                blockFront -= ONE_CELL / 2;
                                                break;
                                            case BLOCK_RIGHT_HALF:
                                                blockRight -= ONE_CELL / 2;
                                                break;
                                            default:
                                                continue;
                                            }

                                            if (((blockBack < prevFront && blockFront > back) ||
                                                 (blockFront > prevBack && blockBack < front)) &&
                                                blockRight <= prevLeft && blockRight > left)
                                            {
                                                stopX = blockRight + (tileBoxWidth >> 1);
                                                stopped |= STOPPED_X;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_LEFT;
                                            }
                                        }
                                    }
                                }
                            }

                            break;
                        }

                        /* the column to the right of the object: it stops at the edge of that column */
                        case STEP_RIGHT:
                        {
                            s32 col = (prevRight - 1) / ONE_CELL + pass;
                            s32 last;
                            MapTile *tile;
                            s32 margin;
                            s32 blockLeft;
                            s32 blockBack;
                            s32 blockFront;
                            s32 solid;

                            i = prevBack / ONE_CELL;
                            last = (prevFront - 1) / ONE_CELL;
                            for (; i <= last; i++)
                            {
                                tile = tile_heights(col, i, &floor, &blockBottom, &blockTop);

                                if (pass != 0)
                                {
                                    margin = 0;

                                    if (tile->floorSlope > 3)
                                    {
                                        if (airborne && !climbsInAir)
                                        {
                                            floor += 4 * ONE_PIXEL;
                                        }
                                        else if (tile->layers & layers)
                                        {
                                            margin = ONE_CELL;
                                        }
                                        else if (i * ONE_CELL <= posY &&
                                                 (i + 1) * ONE_CELL >= (posY & ~PIXEL_FRAC_MASK))
                                        {
                                            if (tile->floorSlope == TILE_RISES_BACK)
                                                floor += ONE_CELL - (posY & CELL_OFFSET_MASK);
                                            else if (tile->floorSlope == TILE_RISES_LEFT)
                                                floor += ONE_CELL;
                                        }
                                        else
                                        {
                                            margin = tileBoxDepth;
                                        }
                                    }
                                    else if (tile->layers & layers)
                                    {
                                        margin = ONE_CELL;
                                    }

                                    if ((floor - margin > prev.posZ && floor - margin > bottom) ||
                                        (!passesHardFloor && floor == prev.posZ &&
                                         tile->floorSlope == TILE_HARD && tile->kind == TILE_KIND_HARD))
                                    {
                                        s32 edge = col * ONE_CELL;

                                        if (edge < right)
                                        {
                                            stopX = edge - (tileBoxWidth >> 1);
                                            stopped |= STOPPED_X;
                                            hitTile = tile;
                                            tileSides |= OBJ_SIDE_RIGHT;
                                            break;
                                        }
                                    }
                                }

                                if (usesUpperFloor)
                                {
                                    margin = 0;

                                    if (pass != 0)
                                    {
                                        if (tile->blockShape - TILE_RISES_RIGHT <= 2)
                                        {
                                            if (airborne && !climbsInAir)
                                            {
                                                blockTop += 4 * ONE_PIXEL;
                                            }
                                            else if (tile->layers & layers)
                                            {
                                                margin = ONE_CELL;
                                            }
                                            else if (i * ONE_CELL <= posY &&
                                                     (i + 1) * ONE_CELL >= (posY & ~PIXEL_FRAC_MASK))
                                            {
                                                if (tile->blockShape == TILE_RISES_BACK)
                                                    blockTop += ONE_CELL - (posY & CELL_OFFSET_MASK);
                                                else if (tile->blockShape == TILE_RISES_LEFT)
                                                    blockTop += ONE_CELL;
                                            }
                                            else
                                            {
                                                margin = tileBoxDepth;
                                            }
                                        }
                                        else if (tile->layers & layers)
                                        {
                                            margin = ONE_CELL;
                                        }
                                    }

                                    if ((pass != 0 || tile->blockShape >= BLOCK_BACK_HALF) &&
                                        ((blockBottom >= 0 && blockBottom < top &&
                                          blockTop - margin > bottom && blockBottom < prevTop &&
                                          blockTop - margin > prev.posZ) ||
                                         (!passesHardFloor && blockTop == prev.posZ &&
                                          tile->kind == TILE_KIND_HARD && tile->blockShape == TILE_HARD)))
                                    {
                                        blockBack = i * ONE_CELL;
                                        blockFront = (i + 1) * ONE_CELL;
                                        blockLeft = col * ONE_CELL;

                                        if (tile->blockShape == BLOCK_BACK_RIGHT && i == prevBack / ONE_CELL)
                                        {
                                            if ((right - blockLeft) - (back - blockBack) > 0)
                                            {
                                                s32 inX = right - blockLeft;
                                                s32 inY = back - blockBack;

                                                stopX =
                                                    inY + (inX - inY) / 2 + blockLeft - (tileBoxWidth >> 1);
                                                stopY = inX + (inY - inX) / 2 + blockBack +
                                                        (tileBoxDepth - ONE_PIXEL);
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_RIGHT;
                                            }
                                        }
                                        else if (tile->blockShape == BLOCK_FRONT_RIGHT && i == last)
                                        {
                                            if ((right - blockLeft) - (blockFront - front) > 0)
                                            {
                                                s32 inX = right - blockLeft;
                                                s32 inY = front - blockBack;

                                                stopX = inX + (ONE_CELL - inX - inY) / 2 + blockLeft -
                                                        (tileBoxWidth >> 1);
                                                stopY =
                                                    inY + (ONE_CELL - inY - inX) / 2 + blockBack - ONE_PIXEL;
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_RIGHT;
                                            }
                                        }
                                        else if (stoppedByLedges ||
                                                 (tile->kind != TILE_KIND_LEDGE &&
                                                  tile->kind != TILE_KIND_LEDGE_SHOTS_PASS))
                                        {
                                            solid = pass;

                                            switch (tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                blockFront -= ONE_CELL / 2;
                                                solid = 1;
                                                break;

                                            case BLOCK_FRONT_HALF:
                                                blockBack += ONE_CELL / 2;
                                                solid = 1;
                                                break;

                                            case BLOCK_RIGHT_HALF:
                                                blockLeft += ONE_CELL / 2;
                                                solid = 1;
                                                break;

                                            case BLOCK_LEFT_HALF:
                                                break;
                                            }

                                            if (solid &&
                                                ((blockBack < prevFront && blockFront > back) ||
                                                 (blockFront > prevBack && blockBack < front)) &&
                                                blockLeft >= prevRight && blockLeft < right)
                                            {
                                                stopX = blockLeft - (tileBoxWidth >> 1);
                                                stopped |= STOPPED_X;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_RIGHT;
                                            }
                                        }
                                    }
                                }

                                if (airborne && floor < prev.posZ && !(climbsInAir && tile->layers & layers))
                                {
                                    if (blockBottom == NO_HEIGHT || blockTop != prev.posZ)
                                    {
                                        s32 edge = col * ONE_CELL;

                                        if (edge < right)
                                        {
                                            stopX = edge - (tileBoxWidth >> 1);
                                            stopped |= STOPPED_X;
                                            hitTile = tile;
                                            tileSides |= OBJ_SIDE_RIGHT;
                                            break;
                                        }
                                    }
                                    else if (usesUpperFloor)
                                    {
                                        blockBack = i * ONE_CELL;
                                        blockFront = (i + 1) * ONE_CELL;
                                        blockLeft = col * ONE_CELL;

                                        if (tile->blockShape == BLOCK_FRONT_LEFT && i == prevBack / ONE_CELL)
                                        {
                                            if ((right - blockLeft) - (back - blockBack) > 0)
                                            {
                                                s32 inX = right - blockLeft;
                                                s32 inY = back - blockBack;

                                                stopX =
                                                    inY + (inX - inY) / 2 + blockLeft - (tileBoxWidth >> 1);
                                                stopY = inX + (inY - inX) / 2 + blockBack +
                                                        (tileBoxDepth - ONE_PIXEL);
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_RIGHT;
                                            }
                                        }
                                        else if (tile->blockShape == BLOCK_BACK_LEFT && i == last)
                                        {
                                            if ((right - blockLeft) - (blockFront - front) > 0)
                                            {
                                                s32 inX = right - blockLeft;
                                                s32 inY = front - blockBack;

                                                stopX = inX + (ONE_CELL - inX - inY) / 2 + blockLeft -
                                                        (tileBoxWidth >> 1);
                                                stopY =
                                                    inY + (ONE_CELL - inY - inX) / 2 + blockBack - ONE_PIXEL;
                                                stopped = STOPPED_X | STOPPED_Y;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_RIGHT;
                                            }
                                        }
                                        else
                                        {
                                            switch (tile->blockShape)
                                            {
                                            case BLOCK_BACK_HALF:
                                                blockBack += ONE_CELL / 2;
                                                break;
                                            case BLOCK_FRONT_HALF:
                                                blockFront -= ONE_CELL / 2;
                                                break;
                                            case BLOCK_LEFT_HALF:
                                                blockLeft += ONE_CELL / 2;
                                                break;
                                            default:
                                                continue;
                                            }

                                            if (((blockBack < prevFront && blockFront > back) ||
                                                 (blockFront > prevBack && blockBack < front)) &&
                                                blockLeft >= prevRight && blockLeft < right)
                                            {
                                                stopX = blockLeft - (tileBoxWidth >> 1);
                                                stopped |= STOPPED_X;
                                                hitTile = tile;
                                                tileSides |= OBJ_SIDE_RIGHT;
                                            }
                                        }
                                    }
                                }
                            }

                            break;
                        }

                        /* the cell behind and to the left of the object: a tile there stops it */
                        case STEP_BACK_LEFT:
                        {
                            s32 col = prevLeft / ONE_CELL - 1;
                            s32 row = prevBack / ONE_CELL - 1;
                            MapTile *tile;
                            s32 margin;

                            /* the cell must touch the corner of the box */
                            if ((col + 1) * ONE_CELL > left && (row + 1) * ONE_CELL > back)
                            {
                                tile = tile_heights(col, row, &floor, &blockBottom, &blockTop);
                                margin = 0;

                                if (tile->floorSlope > 3)
                                {
                                    if (airborne && !climbsInAir)
                                        floor += 4 * ONE_PIXEL;
                                    else if (tile->layers & layers)
                                        margin = ONE_CELL;
                                }
                                else if (tile->layers & layers)
                                {
                                    margin = ONE_CELL;
                                }

                                if (floor - margin > prev.posZ && floor - margin > bottom &&
                                    (row + 1) * ONE_CELL > back)
                                {
                                    stopY = (row + 1) * ONE_CELL + (tileBoxDepth - ONE_PIXEL);
                                    stopped |= STOPPED_Y;
                                    hitTile = tile;
                                    tileSides |= OBJ_SIDE_UP;
                                }
                                else if (usesUpperFloor)
                                {
                                    margin = 0;

                                    if (tile->blockShape - TILE_RISES_RIGHT <= 2)
                                    {
                                        if (airborne && !climbsInAir)
                                            blockTop += 4 * ONE_PIXEL;
                                        else if (tile->layers & layers)
                                            margin = ONE_CELL;
                                    }
                                    else if (tile->layers & layers)
                                    {
                                        margin = ONE_CELL;
                                    }

                                    if (blockBottom >= 0 && blockBottom < prevTop &&
                                        blockTop - margin > prev.posZ && blockBottom < top &&
                                        blockTop - margin > bottom && (row + 1) * ONE_CELL > back)
                                    {
                                        stopY = (row + 1) * ONE_CELL + (tileBoxDepth - ONE_PIXEL);
                                        stopped |= STOPPED_Y;
                                        hitTile = tile;
                                        tileSides |= OBJ_SIDE_UP;
                                    }
                                }
                            }

                            break;
                        }

                        /* the cell behind and to the right, as above for the other corner */
                        case STEP_BACK_RIGHT:
                        {
                            s32 col = (prevRight - ONE_PIXEL) / ONE_CELL + 1;
                            MapTile *tile;
                            s32 margin;
                            s32 row = prevBack / ONE_CELL - 1;

                            if (col * ONE_CELL < right && (row + 1) * ONE_CELL > back)
                            {
                                tile = tile_heights(col, row, &floor, &blockBottom, &blockTop);
                                margin = 0;

                                if (tile->floorSlope > 3)
                                {
                                    if (airborne && !climbsInAir)
                                        floor += 4 * ONE_PIXEL;
                                    else if (tile->layers & layers)
                                        margin = ONE_CELL;
                                }
                                else if (tile->layers & layers)
                                {
                                    margin = ONE_CELL;
                                }

                                if (floor - margin > prev.posZ && floor - margin > bottom &&
                                    (row + 1) * ONE_CELL > back)
                                {
                                    stopY = (row + 1) * ONE_CELL + (tileBoxDepth - ONE_PIXEL);
                                    stopped |= STOPPED_Y;
                                    hitTile = tile;
                                    tileSides |= OBJ_SIDE_UP;
                                }
                                else if (usesUpperFloor)
                                {
                                    margin = 0;

                                    if (tile->blockShape - TILE_RISES_RIGHT <= 2)
                                    {
                                        if (airborne && !climbsInAir)
                                            blockTop += 4 * ONE_PIXEL;
                                        else if (tile->layers & layers)
                                            margin = ONE_CELL;
                                    }
                                    else if (tile->layers & layers)
                                    {
                                        margin = ONE_CELL;
                                    }

                                    if (blockBottom >= 0 && blockBottom < prevTop &&
                                        blockTop - margin > prev.posZ && blockBottom < top &&
                                        blockTop - margin > bottom && (row + 1) * ONE_CELL > back)
                                    {
                                        stopY = (row + 1) * ONE_CELL + (tileBoxDepth - ONE_PIXEL);
                                        stopped |= STOPPED_Y;
                                        hitTile = tile;
                                        tileSides |= OBJ_SIDE_UP;
                                    }
                                }
                            }

                            break;
                        }

                        /* the cell in front and to the left */
                        case STEP_FRONT_LEFT:
                        {
                            s32 col = prevLeft / ONE_CELL - 1;
                            s32 row = (prevFront - ONE_PIXEL) / ONE_CELL + 1;
                            MapTile *tile;
                            s32 margin;

                            if ((col + 1) * ONE_CELL > left && row * ONE_CELL < front)
                            {
                                tile = tile_heights(col, row, &floor, &blockBottom, &blockTop);
                                margin = 0;

                                if (tile->floorSlope > 3)
                                {
                                    if (airborne && !climbsInAir)
                                        floor += 4 * ONE_PIXEL;
                                    else if (tile->layers & layers)
                                        margin = ONE_CELL;
                                }
                                else if (tile->layers & layers)
                                {
                                    margin = ONE_CELL;
                                }

                                if (floor - margin > prev.posZ && floor - margin > bottom &&
                                    row * ONE_CELL < front)
                                {
                                    stopY = row * ONE_CELL - ONE_PIXEL;
                                    stopped |= STOPPED_Y;
                                    hitTile = tile;
                                    tileSides |= OBJ_SIDE_DOWN;
                                }
                                else if (usesUpperFloor)
                                {
                                    margin = 0;

                                    if (tile->blockShape - TILE_RISES_RIGHT <= 2)
                                    {
                                        if (airborne && !climbsInAir)
                                            blockTop += 4 * ONE_PIXEL;
                                        else if (tile->layers & layers)
                                            margin = ONE_CELL;
                                    }
                                    else if (tile->layers & layers)
                                    {
                                        margin = ONE_CELL;
                                    }

                                    if (blockBottom >= 0 && blockBottom < prevTop &&
                                        blockTop - margin > prev.posZ && blockBottom < top &&
                                        blockTop - margin > bottom && row * ONE_CELL < front)
                                    {
                                        stopY = row * ONE_CELL - ONE_PIXEL;
                                        stopped |= STOPPED_Y;
                                        hitTile = tile;
                                        tileSides |= OBJ_SIDE_DOWN;
                                    }
                                }
                            }

                            break;
                        }

                        /* the cell in front and to the right */
                        case STEP_FRONT_RIGHT:
                        {
                            s32 col = (prevRight - ONE_PIXEL) / ONE_CELL + 1;
                            MapTile *tile;
                            s32 margin;
                            s32 row = (prevFront - ONE_PIXEL) / ONE_CELL + 1;

                            if (col * ONE_CELL < right && row * ONE_CELL < front)
                            {
                                tile = tile_heights(col, row, &floor, &blockBottom, &blockTop);
                                margin = 0;

                                if (tile->floorSlope > 3)
                                {
                                    if (airborne && !climbsInAir)
                                        floor += 4 * ONE_PIXEL;
                                    else if (tile->layers & layers)
                                        margin = ONE_CELL;
                                }
                                else if (tile->layers & layers)
                                {
                                    margin = ONE_CELL;
                                }

                                if (floor - margin > prev.posZ && floor - margin > bottom &&
                                    row * ONE_CELL < front)
                                {
                                    stopY = row * ONE_CELL - ONE_PIXEL;
                                    stopped |= STOPPED_Y;
                                    hitTile = tile;
                                    tileSides |= OBJ_SIDE_DOWN;
                                }
                                else if (usesUpperFloor)
                                {
                                    margin = 0;

                                    if (tile->blockShape - TILE_RISES_RIGHT <= 2)
                                    {
                                        if (airborne && !climbsInAir)
                                            blockTop += 4 * ONE_PIXEL;
                                        else if (tile->layers & layers)
                                            margin = ONE_CELL;
                                    }
                                    else if (tile->layers & layers)
                                    {
                                        margin = ONE_CELL;
                                    }

                                    if (blockBottom >= 0 && blockBottom < prevTop &&
                                        blockTop - margin > prev.posZ && blockBottom < top &&
                                        blockTop - margin > bottom && row * ONE_CELL < front)
                                    {
                                        stopY = row * ONE_CELL - ONE_PIXEL;
                                        stopped |= STOPPED_Y;
                                        hitTile = tile;
                                        tileSides |= OBJ_SIDE_DOWN;
                                    }
                                }
                            }

                            break;
                        }
                        }

                        /* a stop on x moves the box to its stop point */
                        if (stopped & STOPPED_X)
                        {
                            posX = stopX;
                            u32 width = tileBoxWidth;
                            left = stopX - (width >> 1);
                            right = left + width;
                        }

                        /* a stop on y moves the box the same way */
                        if (stopped & STOPPED_Y)
                        {
                            posY = stopY;
                            back = stopY - (tileBoxDepth - ONE_PIXEL);
                            front = back + tileBoxDepth;
                        }

                        /* the list of steps for this direction ends here */
                        if (*steps == STEPS_END)
                            break;
                    }
                }

                /* a move that is stopped by tiles ends */
                if (((tileSides & OBJ_SIDES_X) || (tileSides & OBJ_SIDES_Y)) && moveMode && moveStopsAtTiles)
                    end_move();
            }
        }
    }

    return tileSides;
}

/* The tile the object stands on; one that nothing can stand on has no layers */
static void obj_set_tile(FieldObj *obj, s32 x, s32 y, MapTile *tile)
{
    obj->cellX = x;
    obj->cellY = y;
    obj->tile = tile;

    if (((obj->airborne ^ 1) | obj->climbsInAir) == 0 || tile->layers == 0 ||
        tile->floorSlope == TILE_SECRET || tile->blockShape == TILE_SECRET ||
        tile->kind == TILE_KIND_HAMMER_PASSES)
    {
        obj->layers = 0;
    }
    else
    {
        obj->layers = tile->layers;
    }
}

/* ==========================================================================
 * Standing on the floor and on the blocks
 * ========================================================================== */

/* Puts the object on the highest floor below its box and stops its jump there. With cellStep it does so even
 * if the object has not moved. */
void FieldObj::settle_on_tiles(u8 cellStep)
{
    MapTile *topTile;
    s32 floorLimit;
    s32 topLimit;

    if (cellStep == 0)
    {
        if (!active || disabled)
            return;

        /* in the air: the object is put on the floor or the top of the block under it */
        if (airborne && !climbsInAir)
        {
            bool withSlopes = false;
            s32 floor;
            s32 blockBottom;
            s32 blockTop;

            if (posX != prev.posX || posY != prev.posY || posZ != prev.posZ || zOffset != prev.zOffset)
            {
                this->tile = map->map_tile_heights(posX, posY, &floor, &blockBottom, &blockTop, withSlopes,
                                                   stoppedByTiles);
                s32 overBlock = false;

                /* above a block: it stands on the block's top */
                if (blockTop != NO_HEIGHT && posZ + zOffset >= blockTop)
                    overBlock = true;

                onUpperFloor = overBlock;
                cellX = posX;
                cellY = posY;

                /* the new height: the top of the block, or the floor */
                if (onUpperFloor)
                {
                    zOffset = posZ + zOffset - blockTop;
                    posZ = blockTop;
                }
                else
                {
                    zOffset = posZ + zOffset - floor;
                    posZ = floor;
                }

                layers = 0;
            }

            return;
        }
    }

    /* moved, or a cell step was asked: the floor and the tops around the object are compared */
    if (posX != prev.posX || posY != prev.posY || posZ != prev.posZ || zOffset != prev.zOffset ||
        cellStep != 0)
    {
        s32 floorX, floorY;
        s32 topX, topY;
        s32 hitCeiling = false;
        s32 floor;
        s32 blockBottom;
        s32 blockTop;

        /* the cell the object is on is the best so far */
        topTile = NULL;
        s32 bestTop = 0;
        u8 floorProbe = AT_MIDDLE;
        u8 topProbe = AT_MIDDLE;
        s32 prevBottom = prev.posZ + prev.zOffset;
        s32 prevTop = prevBottom + tileBoxHeight;
        s32 bottom = posZ + zOffset;

        /* the floor and the block under the center of the object */
        MapTile *tile = map->map_tile_heights(posX, posY, &floor, &blockBottom, &blockTop,
                                              (!airborne || climbsInAir), stoppedByTiles);
        floorLimit = floor;

        /* on a slope the limit is a cell higher */
        if (tile->floorSlope >= TILE_RISES_RIGHT)
            floorLimit += ONE_CELL;

        /* the upper floor: the top of its block limits the object */
        if (usesUpperFloor)
        {
            topLimit = blockTop;

            if (blockTop >= 0)
            {
                u32 shape = tile->blockShape;

                if (shape >= TILE_RISES_RIGHT)
                {
                    if (shape <= TILE_RISES_BACK)
                        topLimit += ONE_CELL;
                }
            }
        }
        else
        {
            blockTop = NO_HEIGHT;
            topLimit = NO_HEIGHT;
        }

        s32 bestFloor = floor;
        floorX = posX;
        floorY = posY;
        MapTile *floorTile = tile;

        /* the block at the center is the first candidate to stand on */
        if (bestTop < blockTop)
        {
            bestTop = blockTop;
            topX = floorX;
            topY = floorY;
            topTile = floorTile;
        }

        /* the left edge */
        s32 probeX = floorX - (floorBoxWidth >> 1);
        s32 probeY = floorY;
        tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop,
                                     (!airborne || climbsInAir), stoppedByTiles);
        if (tile->floorSlope == TILE_RISES_LEFT)
            floor -= floorBoxWidth >> 1;

        /* the floor at the left edge is taken if it is higher and reachable */
        if (floorLimit < floor && topLimit <= floor && bestFloor < floor)
        {
            bestFloor = floor;
            floorX = probeX;
            floorY = probeY;
            floorTile = tile;
            floorProbe = AT_LEFT;

            if (tile->floorSlope >= TILE_RISES_RIGHT)
                floorLimit = bestFloor + ONE_CELL;
        }

        /* the upper floor at the left edge, as for the floor */
        if (usesUpperFloor)
        {
            if (tile->blockShape == TILE_RISES_LEFT)
                blockTop -= floorBoxWidth >> 1;

            if (floorLimit < blockTop && topLimit < blockTop && bestTop < blockTop)
            {
                bestTop = blockTop;
                topX = probeX;
                topY = probeY;
                topTile = tile;
                topProbe = AT_LEFT;

                /* a slanted block limits the top a cell higher */
                if (tile->blockShape - TILE_RISES_RIGHT <= 2)
                    topLimit = bestTop + ONE_CELL;
            }
        }

        /* the right edge */
        probeX = posX + ((floorBoxWidth >> 1) - ONE_PIXEL);
        probeY = posY;
        tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop,
                                     (!airborne || climbsInAir), stoppedByTiles);
        if (tile->floorSlope == TILE_RISES_RIGHT)
            floor -= (floorBoxWidth >> 1) - ONE_PIXEL;

        if (floorLimit < floor && topLimit <= floor && bestFloor < floor)
        {
            bestFloor = floor;
            floorX = probeX;
            floorY = probeY;
            floorTile = tile;
            floorProbe = AT_RIGHT;

            if (tile->floorSlope >= TILE_RISES_RIGHT)
                floorLimit = bestFloor + ONE_CELL;
        }

        if (usesUpperFloor)
        {
            if (tile->blockShape == TILE_RISES_RIGHT)
                blockTop -= (floorBoxWidth >> 1) - ONE_PIXEL;

            if (floorLimit < blockTop && topLimit < blockTop && bestTop < blockTop)
            {
                bestTop = blockTop;
                topX = probeX;
                topY = probeY;
                topTile = tile;
                topProbe = AT_RIGHT;

                if (tile->blockShape - TILE_RISES_RIGHT <= 2)
                    topLimit = bestTop + ONE_CELL;
            }
        }

        /* the tile behind the object: its slopes decide the corners at the back */
        MapTile *backTile = map->tile_at((posX & -ONE_CELL) / ONE_CELL,
                                         ((posY - (floorBoxDepth - ONE_PIXEL)) & -ONE_CELL) / ONE_CELL);

        /* the two back corners */
        s32 leftLayers = 0;
        s32 rightLayers;

        probeX = posX - (floorBoxWidth >> 1);
        probeY = posY - (floorBoxDepth - ONE_PIXEL);
        tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop,
                                     (!airborne || climbsInAir), stoppedByTiles);
        if (tile->layers != 0 && (tile->floorSlope != TILE_SECRET || tile->kind != TILE_KIND_HAMMER_PASSES ||
                                  tile->blockShape != TILE_SECRET))
            leftLayers = tile->layers;

        /* the back left corner: its floor comes from the slope there */
        if (tile->floorSlope == TILE_RISES_LEFT)
        {
            floor -= floorBoxWidth >> 1;
        }
        else if (tile->floorSlope == TILE_RISES_RIGHT)
        {
            floor += floorBoxWidth >> 1;
            if (backTile->floorSlope != TILE_RISES_RIGHT && backTile->blockShape != TILE_RISES_RIGHT)
                floor &= -ONE_CELL;
        }
        else if (tile->floorSlope == TILE_RISES_BACK)
        {
            floor -= floorBoxDepth - ONE_PIXEL;
        }

        if (floorLimit < floor && topLimit <= floor && bestFloor < floor)
        {
            bestFloor = floor;
            floorX = probeX;
            floorY = probeY;
            floorTile = tile;
            floorProbe = AT_BACK_LEFT;
        }

        if (usesUpperFloor)
        {
            if (tile->blockShape == TILE_RISES_LEFT)
            {
                blockTop -= floorBoxWidth >> 1;
            }
            else if (tile->blockShape == TILE_RISES_RIGHT)
            {
                blockTop += floorBoxWidth >> 1;
                if (backTile->floorSlope != TILE_RISES_RIGHT && backTile->blockShape != TILE_RISES_RIGHT)
                    blockTop &= -ONE_CELL;
            }
            else if (tile->blockShape == TILE_RISES_BACK)
            {
                blockTop -= floorBoxDepth - ONE_PIXEL;
            }

            if (floorLimit < blockTop && topLimit < blockTop && bestTop < blockTop)
            {
                bestTop = blockTop;
                topX = probeX;
                topY = probeY;
                topTile = tile;
                topProbe = AT_BACK_LEFT;
            }
        }

        /* the back right corner; of two corners on the same layers the left one goes first, except on a
         * slope to the left */
        rightLayers = 0;
        probeX = posX + ((floorBoxWidth >> 1) - ONE_PIXEL);
        probeY = posY - (floorBoxDepth - ONE_PIXEL);
        tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop,
                                     (!airborne || climbsInAir), stoppedByTiles);
        if (tile->layers != 0 && (tile->floorSlope != TILE_SECRET || tile->kind != TILE_KIND_HAMMER_PASSES ||
                                  tile->blockShape != TILE_SECRET))
            rightLayers = tile->layers;

        s32 seam = 0;

        /* the back right corner: its floor comes from the slope there */
        if (tile->floorSlope == TILE_RISES_RIGHT)
        {
            floor -= (floorBoxWidth >> 1) - ONE_PIXEL;
        }
        else if (tile->floorSlope == TILE_RISES_LEFT)
        {
            floor += (floorBoxWidth >> 1) - ONE_PIXEL;
            if (leftLayers & rightLayers)
                seam = ONE_CELL;
        }
        else if (tile->floorSlope == TILE_RISES_BACK)
        {
            floor -= floorBoxDepth - ONE_PIXEL;
        }
        else if (leftLayers & rightLayers)
        {
            seam = -ONE_CELL;
        }

        if (floorLimit < floor && topLimit <= floor && bestFloor < floor + seam)
        {
            bestFloor = floor;
            floorX = probeX;
            floorY = probeY;
            floorTile = tile;
            floorProbe = AT_BACK_RIGHT;
        }

        if (usesUpperFloor)
        {
            seam = 0;

            if (tile->blockShape == TILE_RISES_RIGHT)
            {
                blockTop -= (floorBoxWidth >> 1) - ONE_PIXEL;
            }
            else if (tile->blockShape == TILE_RISES_LEFT)
            {
                s32 toRight = (floorBoxWidth >> 1) - ONE_PIXEL;

                if ((blockTop & 0xFFF) != 0 && ONE_CELL - (blockTop & 0xFFF) > toRight)
                {
                    blockTop += toRight;
                    if (leftLayers & rightLayers)
                        seam = ONE_CELL;
                }
            }
            else if (tile->blockShape == TILE_RISES_BACK)
            {
                blockTop -= floorBoxDepth - ONE_PIXEL;
            }
            else if (leftLayers & rightLayers)
            {
                seam = -ONE_CELL;
            }

            if (floorLimit < blockTop && topLimit < blockTop && bestTop < blockTop + seam)
            {
                bestTop = blockTop;
                topX = probeX;
                topY = probeY;
                topTile = tile;
                topProbe = AT_BACK_RIGHT;
            }
        }

        /* an object that falls comes to rest on what is between its old and its new height */
        s32 height = bottom;
        if (height < prevBottom)
        {
            if (bestTop > 0 && prevTop > bestTop && height < bestTop)
                height = bestTop;
            else if (bottom < bestFloor)
                height = bestFloor;
        }

        /* Whether the object stands on the block or on the floor. It climbs a block on its own layers by one
         * step. */
        s32 climb = 0;
        if (topTile->layers & layers)
            climb = moveSpeed;

        s32 onBlock = false;

        /* the block is stood on if the floor is not above it, or if it can be climbed */
        if (bestTop > 0)
        {
            if (bestFloor >= bestTop)
            {
                if (bestFloor > height)
                    onBlock = true;
            }
            else if (bestTop <= height + climb)
            {
                onBlock = true;
            }
        }

        /* on the block: the slope of its shape, if any, sets the height at the probe point */
        if (onBlock)
        {
            u32 shape = topTile->blockShape;

            if (shape >= TILE_RISES_RIGHT && shape <= TILE_RISES_BACK)
            {
                /* the direction of the slope */
                slopeDir = shape - (TILE_RISES_RIGHT - SLOPE_RISES_RIGHT);

                /* the height depends on the corner the object is over */
                switch (topProbe)
                {
                case AT_LEFT:
                    /* a slope to the side: the height is rounded up to a whole cell */
                    if (topTile->blockShape == TILE_RISES_RIGHT || topTile->blockShape == TILE_RISES_LEFT)
                    {
                        bestTop += ONE_CELL - 1;
                        bestTop &= -ONE_CELL;
                    }
                    else if (topTile->blockShape == TILE_RISES_BACK)
                    {
                        map->map_tile_heights(posX - (floorBoxWidth >> 1), posY, &floor, &blockBottom,
                                              &blockTop, topProbe, stoppedByTiles);
                        bestTop = blockTop;
                    }

                    break;

                case AT_RIGHT:
                    if (topTile->blockShape == TILE_RISES_RIGHT || topTile->blockShape == TILE_RISES_LEFT)
                    {
                        bestTop += ONE_CELL - 1;
                        bestTop &= -ONE_CELL;
                    }
                    else if (topTile->blockShape == TILE_RISES_BACK)
                    {
                        map->map_tile_heights(posX + ((floorBoxWidth >> 1) - ONE_PIXEL), posY, &floor,
                                              &blockBottom, &blockTop, true, stoppedByTiles);
                        bestTop = blockTop;
                    }

                    break;

                case AT_BACK_LEFT:
                    if (topTile->blockShape == TILE_RISES_RIGHT || topTile->blockShape == TILE_RISES_LEFT)
                    {
                        tile = map->map_tile_heights(posX, posY - (floorBoxDepth - ONE_PIXEL), &floor,
                                                     &blockBottom, &blockTop, true, stoppedByTiles);
                        if (topTile->layers & tile->layers)
                        {
                            /* The floor or the block of a tile that belongs to the slope, whichever is at its
                             * height */
                            if (floor >= bestTop - ONE_CELL && floor < bestTop + ONE_CELL)
                                bestTop = floor;
                            else
                                bestTop = blockTop;
                        }
                        else
                        {
                            if (topTile->blockShape == TILE_RISES_LEFT)
                                bestTop += ONE_CELL - 1;
                            bestTop &= -ONE_CELL;
                        }
                    }

                    else if (topTile->blockShape == TILE_RISES_BACK)
                    {
                        tile = map->map_tile_heights(posX - (floorBoxWidth >> 1), posY, &floor, &blockBottom,
                                                     &blockTop, true, stoppedByTiles);
                        if (topTile->layers & tile->layers)
                        {
                            if (floor >= bestTop - ONE_CELL && floor < bestTop + ONE_CELL)
                                bestTop = floor;
                            else
                                bestTop = blockTop;
                        }
                        else
                        {
                            bestTop &= -ONE_CELL;
                        }
                    }

                    break;

                case AT_BACK_RIGHT:
                    if (topTile->blockShape == TILE_RISES_RIGHT || topTile->blockShape == TILE_RISES_LEFT)
                    {
                        tile = map->map_tile_heights(posX, posY - (floorBoxDepth - ONE_PIXEL), &floor,
                                                     &blockBottom, &blockTop, true, stoppedByTiles);
                        if (topTile->layers & tile->layers)
                        {
                            if (floor >= bestTop - ONE_CELL && floor < bestTop + ONE_CELL)
                                bestTop = floor;
                            else
                                bestTop = blockTop;
                        }
                        else
                        {
                            if (topTile->blockShape == TILE_RISES_RIGHT)
                                bestTop += ONE_CELL - 1;
                            bestTop &= -ONE_CELL;
                        }
                    }

                    else if (topTile->blockShape == TILE_RISES_BACK)
                    {
                        tile = map->map_tile_heights(posX + ((floorBoxWidth >> 1) - ONE_PIXEL), posY, &floor,
                                                     &blockBottom, &blockTop, true, stoppedByTiles);
                        if (topTile->layers & tile->layers)
                        {
                            if (floor >= bestTop - ONE_CELL && floor < bestTop + ONE_CELL)
                                bestTop = floor;
                            else
                                bestTop = blockTop;
                        }
                        else
                        {
                            bestTop &= -ONE_CELL;
                        }
                    }

                    break;
                }
            }
            else
            {
                slopeDir = 0;
            }

            /* how far above the block the object is */
            s32 aboveFloor = height - bestTop;

            /* just above the top and small: it is set exactly on it */
            if (cellStep == 0 && zOffset == 0 && aboveFloor <= moveSpeed + ONE_PIXEL &&
                (stoppedByTiles || (prev.zOffset == 0 && (topTile->layers & layers))))
            {
                aboveFloor = 0;
            }

            /* the object is put on the block */
            zOffset = aboveFloor;
            posZ = bestTop;
            onUpperFloor = 1;
            obj_set_tile(this, topX, topY, topTile);
        }
        else
        {
            /* standing on the floor: its slope sets the height at the probe */
            u32 shape = floorTile->floorSlope;

            if (shape >= TILE_RISES_RIGHT && shape <= TILE_RISES_BACK)
            {
                slopeDir = shape - (TILE_RISES_RIGHT - SLOPE_RISES_RIGHT);

                /* as above, for the floor */
                switch (floorProbe)
                {
                case AT_LEFT:
                    if (floorTile->floorSlope == TILE_RISES_RIGHT || floorTile->floorSlope == TILE_RISES_LEFT)
                    {
                        bestFloor += ONE_CELL - 1;
                        bestFloor &= -ONE_CELL;
                    }
                    else if (floorTile->floorSlope == TILE_RISES_BACK)
                    {
                        map->map_tile_heights(posX - (floorBoxWidth >> 1), posY, &floor, &blockBottom,
                                              &blockTop, floorProbe, stoppedByTiles);
                        bestFloor = floor;
                    }

                    break;

                case AT_RIGHT:
                    if (floorTile->floorSlope == TILE_RISES_RIGHT || floorTile->floorSlope == TILE_RISES_LEFT)
                    {
                        bestFloor += ONE_CELL - 1;
                        bestFloor &= -ONE_CELL;
                    }
                    else if (floorTile->floorSlope == TILE_RISES_BACK)
                    {
                        map->map_tile_heights(posX + ((floorBoxWidth >> 1) - ONE_PIXEL), posY, &floor,
                                              &blockBottom, &blockTop, true, stoppedByTiles);
                        bestFloor = floor;
                    }

                    break;

                case AT_BACK_LEFT:
                    if (floorTile->floorSlope == TILE_RISES_RIGHT || floorTile->floorSlope == TILE_RISES_LEFT)
                    {
                        tile = map->map_tile_heights(posX, posY - (floorBoxDepth - ONE_PIXEL), &floor,
                                                     &blockBottom, &blockTop, true, stoppedByTiles);
                        if (floorTile->layers & tile->layers)
                        {
                            if (floor >= bestFloor - ONE_CELL && floor < bestFloor + ONE_CELL)
                                bestFloor = floor;
                            else
                                bestFloor = blockTop;
                        }
                        else
                        {
                            if (floorTile->floorSlope == TILE_RISES_LEFT)
                                bestFloor += ONE_CELL - 1;
                            bestFloor &= -ONE_CELL;
                        }
                    }

                    else if (floorTile->floorSlope == TILE_RISES_BACK)
                    {
                        map->map_tile_heights(posX - (floorBoxWidth >> 1), posY, &floor, &blockBottom,
                                              &blockTop, true, stoppedByTiles);
                        bestFloor = floor;
                    }

                    break;

                case AT_BACK_RIGHT:
                    if (floorTile->floorSlope == TILE_RISES_RIGHT || floorTile->floorSlope == TILE_RISES_LEFT)
                    {
                        tile = map->map_tile_heights(posX, posY - (floorBoxDepth - ONE_PIXEL), &floor,
                                                     &blockBottom, &blockTop, true, stoppedByTiles);
                        if (floorTile->layers & tile->layers)
                        {
                            if (floor >= bestFloor - ONE_CELL && floor < bestFloor + ONE_CELL)
                                bestFloor = floor;
                            else
                                bestFloor = blockTop;
                        }
                        else
                        {
                            if (floorTile->floorSlope == TILE_RISES_RIGHT)
                                bestFloor += ONE_CELL - 1;
                            bestFloor &= -ONE_CELL;
                        }
                    }

                    else if (floorTile->floorSlope == TILE_RISES_BACK)
                    {
                        map->map_tile_heights(posX + ((floorBoxWidth >> 1) - ONE_PIXEL), posY, &floor,
                                              &blockBottom, &blockTop, true, stoppedByTiles);
                        bestFloor = floor;
                    }

                    break;
                }
            }
            else
            {
                slopeDir = 0;
            }

            /* how far above the floor the object is */
            s32 aboveFloor = height - bestFloor;

            /* as above: close to the floor, it is set exactly on it */
            if (cellStep == 0 && zOffset == 0 && aboveFloor <= moveSpeed + ONE_PIXEL &&
                (stoppedByTiles || (prev.zOffset == 0 && (floorTile->layers & layers))))
            {
                aboveFloor = 0;
            }

            /* the object is put on the floor */
            zOffset = aboveFloor;
            posZ = bestFloor;

            /* below height 0, the object is put at 0 */
            if (bestFloor + aboveFloor < 0)
            {
                zOffset = 0;
                posZ = 0;
            }

            onUpperFloor = 0;
            obj_set_tile(this, floorX, floorY, floorTile);
        }

        /* What the object touches; a jump that goes on counts its height from the new floor. */
        if (jumpFrame >= 0)
            jumpStartOffset += prev.posZ - posZ;

        /* what it touches: the ceiling, or the floor when it stands on it */
        if (hitCeiling)
            tileContact = TILE_ABOVE;
        else if (zOffset == 0)
            tileContact = TILE_BELOW;
    }

    /* The floor went down under the object: down a slope or stairs it walks on, else it falls. */
    if (zOffset > 0 && jumpFrame == -1 && followsFloor && standingOn == -1 && cellStep == 0)
    {
        /* a small drop while it has layers: it stays on the floor, else it falls */
        if (zOffset <= moveSpeed && layers != 0)
            zOffset = 0;
        else
            jump_at_speed(0, -1, moveSpeed);
    }
}

/* ==========================================================================
 * The heights of a tile, and the palettes
 * ========================================================================== */

/* The heights of the tile at (x, y) for the object: its floor, and the bottom and top of the block above it,
 * -1 without one. Returns the tile. */
MapTile *FieldObj::tile_heights(s32 x, s32 y, s32 *floor, s32 *blockBottom, s32 *blockTop)
{
    MapTile *tile = map->tile_at(x, y);

    /* a tile of no kind is an endless drop with no block */
    if (tile->kind != TILE_KIND_NONE)
    {
        s32 z = (tile->floor << 11) << tile->doubled;

        *floor = z;

        /* a block above the floor counts when the object uses upper floors */
        if (usesUpperFloor && (tile->top != 0 || (tile->openTop & blockedByOpenTop)))
        {
            s32 top;

            z += (tile->height << 11) << tile->doubled;
            *blockBottom = z;

            /* when the open top blocks, the block's top is endless */
            if (!(tile->openTop & blockedByOpenTop))
                top = z + ((tile->top << 11) << tile->doubled);
            else
                top = ENDLESS_HEIGHT;

            *blockTop = top;
        }
        else
        {
            *blockTop = NO_HEIGHT;
            *blockBottom = NO_HEIGHT;
        }
    }
    else
    {
        *floor = ENDLESS_HEIGHT;
        *blockTop = NO_HEIGHT;
        *blockBottom = NO_HEIGHT;
    }

    return tile;
}

/* Gives the palette of the object's sprite another animation. */
void FieldObj::set_palette_anim(u16 anim)
{
    paletteAnim = anim;
    ownPaletteAnim = 1;
    start_palette_anim(paletteSlot);
}

/* Starts the animation of the first palette the sprite uses, in slot useSlot of the fader or a free one. */
void FieldObj::start_palette_anim(u8 useSlot)
{
    u16 anim = paletteAnim;

    if (anim != NO_PALETTE_ANIM)
    {
        u32 firstSlot = 0;

        while (!(sprite->palMask & (1 << firstSlot)))
            firstSlot++;

        paletteSlot =
            paletteFader->anim_start(useSlot, paletteAnim, firstSlot + 16, ALL_PALETTES, ALL_PALETTES);
        paletteAnimStarted = 1;
    }
}

/* Ends the animation of the palette; restorePalette: it gets its old colors back. */
void FieldObj::stop_palette_anim(u8 restorePalette)
{
    paletteFader->anim_stop(paletteSlot, restorePalette);
    ownPaletteAnim = 0;
    paletteSlot = NO_PALETTE_SLOT;
    paletteAnim = NO_PALETTE_ANIM;
}

void FieldObj::pause_palette_anim()
{
    paletteFader->anim_pause(paletteSlot);
}

void FieldObj::resume_palette_anim()
{
    paletteFader->anim_resume(paletteSlot);
}

/* Forgets what the object touches and stands on. */
void FieldObj::clear_contacts()
{
    touchedIndex = -1;
    standingOn = -1;
    linkIndex = -1;
    objSides = 0;
    objContact = 0;
    touchedBro = 0;
    touchedObj = 0;
    tileSides = 0;
    tileContact = 0;
}

/* Lets the object settle on the floor and works out its height in the draw order. One that is linked to
 * another counts as standing on it until it is above that one's top. */
void FieldObj::update_depth(FieldObj **list, u8 index)
{
    settle_on_tiles(index);
    FieldObj *carrier = NULL;

    if (linkIndex != -1)
    {
        carrier = list[linkIndex];
        if (posZ >= carrier->posZ + carrier->zOffset + carrier->boxHeight)
        {
            prev.standingOn = -1;
            standingOn = -1;
            linkIndex = -1;
            carrier = NULL;
        }
    }

    s32 depth = posZ;
    if (carrier != NULL)
        depth += carrier->zOffset + carrier->boxHeight;
    this->depth = depth;
}

/* Compares two objects by height for the draw order. Objects on the same map layer with a slope below one of
 * them count as equal. */
s32 FieldObj::compare_depth(FieldObj *b)
{
    if (depth != b->depth && ((slopeDir == 0 && b->slopeDir == 0) || !(tile->layers & b->tile->layers)))
    {
        return depth - b->depth;
    }

    return 0;
}

/* Starts blinking slower and slower or faster and faster. */
void FieldObj::start_blink(u32 blinkMode)
{
    blinkEnd = sprite->endMode;
    this->blinkMode = blinkMode;
    blinkPtr = blinkMode == BLINK_SLOWER ? &gBlinkTimes[23] : &gBlinkTimes[1];
    blinkTimer = *blinkPtr;
    set_visible(0);
}

bool FieldObj::move_running()
{
    return moveMode != 0;
}

/* Sets the gravity of the next jump; FieldObj::end_jump puts the old one back. */
void FieldObj::set_jump_gravity(s16 gravity)
{
    savedGravity = defaultGravity;
    defaultGravity = gravity;
}

/* Starts a jump with the launch speed `value` (mode 0) or `value` pixels high. */
void FieldObj::start_jump(u32 mode, u32 speedOrHeight)
{
    s32 speed = moveSpeed;

    if (mode == 0)
        jump_at_speed(speedOrHeight, -1, -1);
    else
        jump_to_height(speedOrHeight, -1, -1);

    moveSpeed = speed;
    jumpRuns = 1;
}

/* Whether a jump started by FieldObj::start_jump goes on. */
bool FieldObj::jump_running()
{
    return jumpRuns != 0;
}

/* Starts to turn the sprite by angle (0x100 = a full turn); the sign of turn is the way round. TWEEN_STEP
 * turns by stepOrFrames a frame, TWEEN_TIMED takes that many frames. */
bool FieldObj::tween_rotation(u32 mode, u16 angle, s32 turn, u16 stepOrFrames)
{
    if (mode == TWEEN_TIMED && angle == 0)
        return false;

    rotationStart = sprite->rotation;

    if (turn >= 0)
        turn = 1;
    else
        turn = -1;

    rotationTarget = angle * (turn << 8);

    if (mode == TWEEN_STEP)
        rotationStep = stepOrFrames * turn;
    else
        rotationFrames = stepOrFrames;

    rotationOffset = 0;
    rotationCount = 0;
    rotationMode = mode;
    return true;
}

bool FieldObj::scale_x_tween_running()
{
    return scaleXMode != 0;
}

bool FieldObj::scale_y_tween_running()
{
    return scaleYMode != 0;
}

bool FieldObj::stretch_x_tween_running()
{
    return stretchXMode != 0;
}

bool FieldObj::stretch_y_tween_running()
{
    return stretchYMode != 0;
}

bool FieldObj::rotation_tween_running()
{
    return rotationMode != 0;
}

void FieldObj::stop_scale_x_tween()
{
    scaleXMode = 0;
}

void FieldObj::stop_scale_y_tween()
{
    scaleYMode = 0;
}

void FieldObj::stop_stretch_x_tween()
{
    stretchXMode = 0;
}

void FieldObj::stop_stretch_y_tween()
{
    stretchYMode = 0;
}

void FieldObj::stop_rotation_tween()
{
    rotationMode = 0;
}

void FieldObj::set_move_speed(s16 speed)
{
    moveSpeed = speed;
}

/* Starts the current animation again. */
void FieldObj::reload_anim()
{
    sprite_set_anim(sprite, sprite->anim, 0, NULL, 0);
}

/* Sets the speed of the object's animations (0x10 = 1.0). */
void FieldObj::set_anim_speed(s8 speed)
{
    animSpeed = speed;
    sprite->animSpeed = speed;
}

/* Turns the object to direction `dir` (0-7). */
void FieldObj::set_dir(u8 dir)
{
    this->dir = dir;
    heading = dir << 5;
    prev.dir = this->dir;
    prev.heading = heading;
    sync_facing(0);
}

/* Shows sprite idx of the object's table for a while; FieldObj::undo_override_0 undoes it. */
void FieldObj::override_table_sprite(u8 kindIndex)
{
    u16 newId = spriteKinds[kindIndex];

    savedKind0 = spriteKind;
    spriteKind = newId;

    if (savedKind0 != newId)
    {
        load_sprite();
        restart_anim(1, -1, -1);
    }

    kindSaved0 = 1;
}

/* Shows sprite tableIdx of the object's table; FieldObj::undo_override_1 undoes it. */
void FieldObj::set_table_sprite(u8 tableIdx)
{
    u16 newId = spriteKinds[tableIdx];

    savedKind1 = spriteKind;
    spriteKind = newId;

    if (savedKind1 != newId)
    {
        load_sprite();
        restart_anim(1, -1, -1);
    }

    kindSaved1 = 1;
}

/* Fixes the sprite's priorities: `low` below and `high` above the upper layer; the shadow takes `high`. */
void FieldObj::set_priority(u32 low, u32 high)
{
    autoPriority = 0;
    sprite->prio0 = low;
    sprite->prio1 = high;
    shadowPriority = high;
}

/* Lets the sprite's priority follow the map cell again. */
void FieldObj::set_auto_priority()
{
    autoPriority = 1;
    updateLevels = 1;
}

/* Whether the object moves and takes part in contacts. */
void FieldObj::set_active(u32 on)
{
    active = on;
}

/* Is the buried bro in a passage too low to come out of the ground? */
bool FieldObj::in_low_passage()
{
    for (u32 i = 0; i < 10; i++)
    {
        s32 blockTop, blockBottom;
        s32 floor;
        MapTile *tile = map->map_tile_heights(posX + gTableLedge[i * 2], posY + gTableLedge[i * 2 + 1],
                                              &floor, &blockBottom, &blockTop, false, stoppedByTiles);

        if ((tile->kind == TILE_KIND_LEDGE || tile->kind == TILE_KIND_LEDGE_SHOTS_PASS) && blockTop > posZ &&
            blockBottom <= posZ + tileBoxHeight)
        {
            return true;
        }
    }

    return false;
}

/* One frame of blinking: blinkPtr points to pairs of times, hidden and shown. */
void FieldObj::step_blink()
{
    if (blinkMode)
    {
        /* the blink timer counts down, then the next time of the list starts */
        if (--blinkTimer == 0)
        {
            if (visible)
            {
                u8 *next;

                set_visible(0);
                u8 *times = blinkPtr;

                /* a slower blink walks back through the times, the other blinks walk forward */
                if (blinkMode == BLINK_SLOWER)
                    next = times - 2;
                else
                    next = times + 2;

                blinkPtr = next;
                blinkTimer = *next;
            }
            else
            {
                set_visible(1);
                blinkTimer = blinkPtr[1];
            }
        }

        /* at the end the object is shown only after a slower blink, and its sprite goes back to its end
         * mode */
        if (blinkTimer == BLINK_END)
        {
            set_visible(blinkMode == BLINK_SLOWER);
            blinkMode = BLINK_OFF;
            sprite->endMode = blinkEnd;
        }
    }
}

/* ==========================================================================
 * Moves: straight lines, swings and their steps
 * ========================================================================== */

/* Starts a move in a straight line to pixel (x, y, z), or by (x, y, z) if relative is 1. speedOrFrames
 * depends on kind (enum MoveKind); 0 takes moveSpeed. Returns 0 if the object is there already. */
bool FieldObj::start_straight_move(s32 kind, s32 relative, s32 x, s32 y, s32 z, u16 speedOrFrames)
{
    s32 dz;
    s32 product;

    x *= ONE_PIXEL;
    y *= ONE_PIXEL;
    z *= ONE_PIXEL;

    /* relative: the target is counted from the object */
    if (relative == 1)
    {
        x += posX;
        y += posY;
        z += posZ + zOffset;
    }

    /* where the move starts, and where it ends */
    moveStartX = posX;
    moveStartY = posY;
    moveStartZ = posZ + zOffset;
    moveDestX = x;
    moveDestY = y;
    moveDestZ = z;

    /* already there in whole pixels: nothing to do */
    if (moveStartX >> 8 == moveDestX >> 8 && moveStartY >> 8 == moveDestY >> 8 &&
        (followsFloor || moveStartZ >> 8 == (z >> 8)))
    {
        return false;
    }

    /* the way to go; dy is the way in which y decreases */
    s32 dx = moveDestX - moveStartX;
    s32 dy = moveStartY - moveDestY;

    if (!followsFloor)
        dz = moveDestZ - moveStartZ;
    else
        dz = 0;

    s32 dxPixels = dx / ONE_PIXEL;
    s32 dyPixels = dy / ONE_PIXEL;
    s32 dzPixels = dz / ONE_PIXEL;

    /* beyond 16 pixels the squares would overflow: work in whole pixels */
    if (dx < -16 * ONE_PIXEL || dx > 16 * ONE_PIXEL || dy < -16 * ONE_PIXEL || dy > 16 * ONE_PIXEL ||
        dz < -16 * ONE_PIXEL || dz > 16 * ONE_PIXEL)
    {
        dx = dxPixels;
        dy = dyPixels;
        dz = dzPixels;
    }

    /* the heading of the move, in the units of headings */
    s32 angle = arc_tan2(dy, dx);
    heading = angle / HEADING_UNIT + ((angle / (HEADING_UNIT / 2)) & 1);

    /* in the air the move also gets a pitch */
    if (!followsFloor)
    {
        angle = arc_tan2(gSqrt(dx * dx + dy * dy), dz);
        pitch = angle / HEADING_UNIT + ((angle / (HEADING_UNIT / 2)) & 1);
    }

    /* a move at a speed: the steps come from the speed and the heading */
    if (kind == MOVE_BY_SPEED)
    {
        s16 speed;

        if (speedOrFrames == 0)
            speed = moveSpeed;
        else
            speed = speedOrFrames;

        /* on the floor the steps are on the ground, with no height */
        if (followsFloor)
        {
            s32 wideSpeed = speed;

            moveStepX = gSineTable[heading] * wideSpeed / SINE_ONE +
                        ((gSineTable[heading] * wideSpeed / (SINE_ONE / 2)) & 1);
            moveStepY = -(gCosineTable[heading] * wideSpeed / SINE_ONE +
                          ((gCosineTable[heading] * wideSpeed / (SINE_ONE / 2)) & 1));
            moveStepZ = 0;
            moveLock = MOVE_LOCK_Z;
        }
        else
        {
            /* split the speed into ground and height parts by the pitch */
            s32 wideSpeed = speed;

            product = gSineTable[heading] * wideSpeed;
            s32 groundX = product / SINE_ONE + ((product / (SINE_ONE / 2)) & 1);
            moveStepX = gCosineTable[pitch] * groundX / SINE_ONE +
                        ((gCosineTable[pitch] * groundX / (SINE_ONE / 2)) & 1);

            product = gCosineTable[heading] * wideSpeed;
            s32 groundY = product / SINE_ONE + ((product / (SINE_ONE / 2)) & 1);
            moveStepY = -(gCosineTable[pitch] * groundY / SINE_ONE +
                          ((gCosineTable[pitch] * groundY / (SINE_ONE / 2)) & 1));
            moveStepZ = gSineTable[pitch] * wideSpeed / SINE_ONE +
                        ((gSineTable[pitch] * wideSpeed / (SINE_ONE / 2)) & 1);
            moveLock = 0;
        }

        /* the steps become the speeds of the object */
        speedX = moveStepX;
        speedY = moveStepY;
    }
    else
    {
        /* step = distance / frames */
        moveDuration = speedOrFrames;
        product = gSqrt(dxPixels * dxPixels + dyPixels * dyPixels + dzPixels * dzPixels);
        s16 stepLen = (product << 8) / moveDuration;
        speedX = (stepLen * gSineTable[heading]) / SINE_ONE;
        speedY = -((stepLen * gCosineTable[heading]) / SINE_ONE);
    }

    /* the move starts now */
    moveTime = 0;
    moveMode = kind;
    return true;
}

/* Starts a move on an arc of `angle` (a heading) around the pixel (pivotX, pivotY, pivotZ) or, if pivotEntry
 * is not negative, around that object. The arc goes around the axis (24.8, of length 1); `scale` flattens it
 * (struct Swing). The sign of `direction` is the way round. Returns 0 if there is nothing to move. */
bool FieldObj::start_swing_move(u32 kind, u32 relative, s32 pivotX, s32 pivotY, s32 pivotZ, s32 axisX,
                                s32 axisY, s32 axisZ, u16 scaleX, u16 scaleY, u16 scaleZ, u16 angle,
                                u16 speedOrFrames, s32 direction, u32 pivotEntry)
{
    /* a timed swing of no angle has nothing to do */
    if (kind == SWING_BY_FRAMES && angle == 0)
        return false;

    /* the pivot is in pixels */
    pivotX *= ONE_PIXEL;
    pivotY *= ONE_PIXEL;
    pivotZ *= ONE_PIXEL;

    /* relative: the pivot is counted from the object */
    if (relative == 1)
    {
        pivotX += posX;
        pivotY += posY;
        pivotZ += posZ + zOffset;
    }

    /* where the swing starts */
    moveStartX = posX;
    moveStartY = posY;
    moveStartZ = posZ + zOffset;

    /* the object is at the pivot: there is no arc */
    if (pivotX == moveStartX && pivotY == moveStartY && pivotZ == moveStartZ)
        return false;

    /* the pivot is kept for the steps */
    this->pivotX = pivotX;
    this->pivotY = pivotY;
    this->pivotZ = pivotZ;

    /* the direction is only plus or minus one */
    if (direction >= 0)
        direction = 1;
    else
        direction = -1;

    /* the arc's total angle, in the direction */
    arcAngle = (angle * direction) * HEADING_UNIT;
    arcPos = 0;

    /* a timed swing takes its frames as given */
    if (kind == SWING_BY_FRAMES)
    {
        moveDuration = speedOrFrames;
    }
    else
    {
        if (kind == SWING_BY_SPEED)
        {
            if (speedOrFrames == 0)
                speedOrFrames = moveSpeed;

            /* the angle that is as far on the circle as the speed */
            s32 radiusX = (this->pivotX - moveStartX) * (AXIS_ONE - axisX) / AXIS_ONE;
            s32 radiusY = (this->pivotY - moveStartY) * (AXIS_ONE - axisY) / AXIS_ONE;
            s32 radiusZ = (this->pivotZ - moveStartZ) * (AXIS_ONE - axisZ) / AXIS_ONE;
            s32 circumference = (gSqrt(radiusX * radiusX + radiusY * radiusY + radiusZ * radiusZ) << 1) * PI;
            s32 frames = DIV(circumference, speedOrFrames);
            speedOrFrames = DIV(FULL_TURN << 12, frames);
        }

        /* the angle per frame, with the sign of the direction */
        arcStep = speedOrFrames * direction;
    }

    moveTime = 0;
    moveMode = kind;
    this->pivotEntry = pivotEntry;

    /* the arm starts at the offset from the pivot; in the air its height counts too */
    swing_init(&ai.swing, moveStartX - pivotX, moveStartY - pivotY,
               (!followsFloor && jumpFrame == -1) ? moveStartZ - pivotZ : 0, axisX, axisY, axisZ, scaleX,
               scaleY, scaleZ);
    return true;
}

/* One frame of the object's move and jump. On a slope the height follows. */
void FieldObj::step_move(FieldObj **entries)
{
    if (active)
    {
        /* a move is running */
        if (moveMode)
        {
            s32 angle;
            s32 armZ;
            s32 armY;
            s32 armX;

            /* one more frame of the move */
            moveTime++;

            switch (moveMode)
            {
            /* a move at a speed: each axis moves by its step until it has arrived */
            case MOVE_BY_SPEED:
                if (!(moveLock & MOVE_LOCK_X) && moveDestX != moveStartX)
                    posX += moveStepX;
                if (!(moveLock & MOVE_LOCK_Y) && moveDestY != moveStartY)
                    posY += moveStepY;

                if (!(moveLock & MOVE_LOCK_Z) && moveDestZ != moveStartZ && jumpFrame == -1)
                {
                    zOffset += moveStepZ;
                }

                break;

            /* a timed move: the position is the share of the frames done */
            case MOVE_BY_FRAMES:
                posX = moveStartX + DIV((moveDestX - moveStartX) * moveTime, moveDuration);
                posY = moveStartY + DIV((moveDestY - moveStartY) * moveTime, moveDuration);

                /* in the air, the height is a share of the frames too */
                if (!followsFloor && jumpFrame == -1)
                {
                    zOffset = moveStartZ + DIV((moveDestZ - moveStartZ) * moveTime, moveDuration) - prev.posZ;
                }

                break;

            /* a swing: the arm turns by its step, or by a share of the frames */
            case SWING_BY_SPEED:
            case SWING_BY_FRAMES:
            case SWING_BY_ANGLE:
                if (moveMode == SWING_BY_FRAMES)
                    arcPos = DIV(arcAngle * moveTime, moveDuration);
                else
                    arcPos += arcStep;

                /* the arc stops at its total angle */
                if (arcAngle > 0)
                {
                    if (arcPos > arcAngle)
                        arcPos = arcAngle;
                }
                else if (arcAngle < 0)
                {
                    if (arcPos < arcAngle)
                        arcPos = arcAngle;
                }

                /* the arm's place on the arc, as an offset */
                swing_rotate(&ai.swing, arcPos / HEADING_UNIT, &armX, &armY, &armZ);

                /* the pivot is another object, if one was given */
                if (pivotEntry >= 0)
                {
                    pivotX = entries[pivotEntry]->posX;
                    pivotY = entries[pivotEntry]->posY;
                    pivotZ = entries[pivotEntry]->posZ + entries[pivotEntry]->zOffset;
                }

                /* the object is where the arm is, around the pivot */
                posX = pivotX + armX;
                posY = pivotY + armY;

                /* in the air, the height is around the pivot too */
                if (!followsFloor && jumpFrame == -1)
                {
                    posZ = 0;
                    zOffset = pivotZ + armZ;
                }

                /* the speed is the last step of the arc */
                if (prev.posX != posX || prev.posY != posY)
                {
                    speedX = prev.posX - posX;
                    speedY = prev.posY - posY;
                }

                /* the heading follows the step */
                angle = move_angle();

                if (angle != -1)
                    heading = angle / HEADING_UNIT;

                break;
            }

            /* the height follows the slope */
            s32 rise = 0;

            switch (prev.slopeDir)
            {
            case SLOPE_RISES_RIGHT:
                rise = posX - prev.posX;
                break;
            case SLOPE_RISES_LEFT:
                rise = prev.posX - posX;
                break;
            case SLOPE_RISES_BACK:
                rise = prev.posY - posY;
                break;
            }

            /* the rise moves the height, and the offset is taken back */
            if (rise != 0)
            {
                posZ += rise;
                zOffset -= rise;
                if (zOffset < 0)
                    zOffset = 0;
            }
        }

        /* a jump goes on with the move */
        if (jumpRuns)
            step_jump();
    }
}

/* Ends the move once it has arrived: a straight move when its fastest axis is there, a swing at the end of
 * its arc, a timed move after its frames. Ends the jump and the sprite tweens that are done as well. */
void FieldObj::check_move_end()
{
    s32 speedX, speedY, speedZ;
    u32 mainAxis;

    if (active)
    {
        switch (moveMode)
        {
        /* each axis is done once its position has passed the target */
        case MOVE_BY_SPEED:
            if (!(moveLock & MOVE_LOCK_X) && ((moveDestX >= moveStartX && moveDestX <= posX) ||
                                              (moveDestX <= moveStartX && moveDestX >= posX)))
            {
                posX = moveDestX;
                moveLock |= MOVE_LOCK_X;
            }

            if (!(moveLock & MOVE_LOCK_Y) && ((moveDestY >= moveStartY && moveDestY <= posY) ||
                                              (moveDestY <= moveStartY && moveDestY >= posY)))
            {
                posY = moveDestY;
                moveLock |= MOVE_LOCK_Y;
            }

            /* the height is done the same way, in the air only */
            if (!(moveLock & MOVE_LOCK_Z) && !followsFloor && jumpFrame == -1 &&
                ((moveDestZ >= moveStartZ && moveDestZ <= posZ + zOffset) ||
                 (moveDestZ <= moveStartZ && moveDestZ >= posZ + zOffset)))
            {
                zOffset = moveDestZ;
                posZ = 0;
                moveLock |= MOVE_LOCK_Z;
            }

            speedX = abs(moveStepX);
            speedY = abs(moveStepY);
            speedZ = abs(moveStepZ);

            /* the axis that moves fastest */
            if (speedX >= speedY)
                mainAxis = speedX >= speedZ ? MOVE_LOCK_X : MOVE_LOCK_Z;
            else
                mainAxis = speedY >= speedZ ? MOVE_LOCK_Y : MOVE_LOCK_Z;

            /* when the fastest axis is done, the whole move ends at the target */
            if (moveLock & mainAxis)
            {
                posX = moveDestX;
                posY = moveDestY;
                if (!followsFloor && jumpFrame == -1)
                    zOffset = moveDestZ - posZ;

                end_move();
            }

            break;

        /* a swing ends at the end of its arc */
        case SWING_BY_SPEED:
        case SWING_BY_ANGLE:
            if (arcAngle > 0)
            {
                if (arcPos >= arcAngle)
                    end_move();
            }
            else if (arcAngle < 0)
            {
                if (arcPos <= arcAngle)
                    end_move();
            }

            break;

        /* a timed move ends after its frames */
        case MOVE_BY_FRAMES:
        case SWING_BY_FRAMES:
            if (moveTime >= moveDuration)
                end_move();

            break;
        }

        /* a jump that has landed ends here */
        if (jumpRuns && jumpFrame == -1)
            end_jump();
    }

    if (visible)
    {
        /* a scale tween that has reached its target is done */
        if (scaleXMode && sprite->scaleX == scaleXTarget)
            scaleXMode = 0;
        if (scaleYMode && sprite->scaleY == scaleYTarget)
            scaleYMode = 0;

        /* FieldObj::tween_stretch_x keeps its target in scaleXTarget. BUG: FieldObj::tween_stretch_y does not
         * do so. */
        if (stretchXMode && sprite->stretchX == scaleXTarget)
            stretchXMode = 0;
        if (stretchYMode && sprite->stretchY == scaleYTarget)
            stretchYMode = 0;
        if (rotationMode && rotationStart + rotationOffset == rotationTarget)
            rotationMode = 0;
    }
}

/* Ends the current move on whole pixels. */
void FieldObj::end_move()
{
    if (moveMode)
    {
        posX = (posX + (posX & 0x80) * 2) & ~PIXEL_FRAC_MASK;
        posY = (posY + (posY & 0x80) * 2) & ~PIXEL_FRAC_MASK;

        if (!followsFloor)
        {
            posZ = (posZ + (posZ & 0x80) * 2) & ~PIXEL_FRAC_MASK;
            zOffset = (zOffset + (zOffset & 0x80) * 2) & ~PIXEL_FRAC_MASK;
        }

        moveDuration = 0;
        speedX = 0;
        speedY = 0;
        moveMode = MOVE_NONE;
    }
}

/* Ends the jump and gives back the speed and gravity from before it. */
void FieldObj::end_jump()
{
    if (jumpRuns)
    {
        reset_jump();

        if (savedGravity != -1)
        {
            defaultGravity = savedGravity;
            savedGravity = -1;
        }

        jumpRuns = 0;
    }
}

/* Starts the scaleX tween toward value (added to the current scale when relative is 1): TWEEN_STEP moves by
 * speed each frame, TWEEN_TIMED takes speed frames. Returns false (and starts nothing) if the scale is
 * already there, else true. */
bool FieldObj::tween_scale_x(u32 mode, u32 relative, s16 value, u16 speed)
{
    if (relative == 1)
        value += sprite->scaleX;

    scaleXStart = sprite->scaleX;
    scaleXTarget = value;
    s16 now = scaleXStart;
    if (now == value)
        return false;

    if (mode == TWEEN_STEP)
    {
        s32 step = speed;

        if (now >= value)
            step = -speed;
        scaleXStep = step;
    }
    else
    {
        scaleXFrames = speed;
    }

    scaleXCount = 0;
    scaleXMode = mode;
    return true;
}

/* The same for scaleY. */
bool FieldObj::tween_scale_y(u32 mode, u32 relative, s16 value, u16 speed)
{
    if (relative == 1)
        value += sprite->scaleY;

    scaleYStart = sprite->scaleY;
    scaleYTarget = value;
    s16 now = scaleYStart;
    if (now == value)
        return false;

    if (mode == TWEEN_STEP)
    {
        s32 step = speed;

        if (now >= value)
            step = -speed;
        scaleYStep = step;
    }
    else
    {
        scaleYFrames = speed;
    }

    scaleYCount = 0;
    scaleYMode = mode;
    return true;
}

/* The same for stretchX. The game stores start and target in scaleX's fields here (a bug), so the check
 * reads the old ones of stretchX. */
bool FieldObj::tween_stretch_x(u32 mode, u32 relative, u16 value, u16 speed)
{
    if (relative == 1)
    {
        s16 offset = value;

        value = offset + sprite->stretchX;
    }

    scaleXStart = sprite->stretchX;
    scaleXTarget = value;
    s16 now = stretchXStart;
    s16 goal = stretchXTarget;

    /* already at the target: nothing to tween */
    if (now == goal)
        return false;

    /* a step tween moves by speed each frame; the other mode takes speed frames */
    if (mode == TWEEN_STEP)
    {
        s32 step = speed;

        if (now >= goal)
            step = -speed;
        stretchXStep = step;
    }
    else
    {
        stretchXFrames = speed;
    }

    stretchXCount = 0;
    stretchXMode = mode;
    return true;
}

/* The same for stretchY. */
bool FieldObj::tween_stretch_y(u32 mode, u32 relative, u16 value, u16 speed)
{
    if (relative == 1)
    {
        s16 offset = value;

        value = offset + sprite->stretchY;
    }

    stretchYStart = sprite->stretchY;
    stretchYTarget = value;
    s16 now = stretchYStart;
    s16 goal = value;

    /* already at the target: nothing to tween */
    if (now == goal)
        return false;

    /* a step tween moves by speed each frame; the other mode takes speed frames */
    if (mode == TWEEN_STEP)
    {
        s32 step = speed;

        if (now >= goal)
            step = -speed;
        stretchYStep = step;
    }
    else
    {
        stretchYFrames = speed;
    }

    stretchYCount = 0;
    stretchYMode = mode;
    return true;
}

/* ==========================================================================
 * Tweens of the sprite: scale, stretch and turn
 * ========================================================================== */

/* One frame of all the running tweens of the sprite. */
void FieldObj::step_tweens()
{
    if (visible)
    {
        /* each frame, a step tween adds its step; a timed one goes by the share of frames */
        if (scaleXMode == TWEEN_STEP)
        {
            scaleXCount++;
            sprite->scaleX += scaleXStep;

            /* a step never goes past the target */
            if (scaleXStep > 0)
            {
                if (sprite->scaleX > scaleXTarget)
                    sprite->scaleX = scaleXTarget;
            }
            else if (sprite->scaleX < scaleXTarget)
            {
                sprite->scaleX = scaleXTarget;
            }
        }
        else if (scaleXMode == TWEEN_TIMED)
        {
            scaleXCount++;
            sprite->scaleX = scaleXStart + DIV((scaleXTarget - scaleXStart) * scaleXCount, scaleXFrames);
        }

        /* the same for scale Y */
        if (scaleYMode == TWEEN_STEP)
        {
            scaleYCount++;
            sprite->scaleY += scaleYStep;

            if (scaleYStep > 0)
            {
                if (sprite->scaleY > scaleYTarget)
                    sprite->scaleY = scaleYTarget;
            }
            else if (sprite->scaleY < scaleYTarget)
            {
                sprite->scaleY = scaleYTarget;
            }
        }
        else if (scaleYMode == TWEEN_TIMED)
        {
            scaleYCount++;
            sprite->scaleY = scaleYStart + DIV((scaleYTarget - scaleYStart) * scaleYCount, scaleYFrames);
        }

        /* the stretch tweens work the same way */
        if (stretchXMode == TWEEN_STEP)
        {
            stretchXCount++;
            sprite->stretchX += stretchXStep;

            if (stretchXStep > 0)
            {
                if (sprite->stretchX > stretchXTarget)
                    sprite->stretchX = stretchXTarget;
            }
            else if (sprite->stretchX < stretchXTarget)
            {
                sprite->stretchX = stretchXTarget;
            }
        }
        else if (stretchXMode == TWEEN_TIMED)
        {
            stretchXCount++;
            sprite->stretchX =
                stretchXStart + DIV((stretchXTarget - stretchXStart) * stretchXCount, stretchXFrames);
        }

        if (stretchYMode == TWEEN_STEP)
        {
            stretchYCount++;
            sprite->stretchY += stretchYStep;

            if (stretchYStep > 0)
            {
                if (sprite->stretchY > stretchYTarget)
                    sprite->stretchY = stretchYTarget;
            }
            else if (sprite->stretchY < stretchYTarget)
            {
                sprite->stretchY = stretchYTarget;
            }
        }
        else if (stretchYMode == TWEEN_TIMED)
        {
            stretchYCount++;
            sprite->stretchY =
                stretchYStart + DIV((stretchYTarget - stretchYStart) * stretchYCount, stretchYFrames);
        }

        /* the rotation tween turns by its step, up to the target */
        if (rotationMode == TWEEN_STEP)
        {
            rotationCount++;
            rotationOffset += rotationStep;

            /* a negative target is reached from above */
            s32 target = rotationTarget;
            if (target > 0)
            {
                if (rotationOffset > target)
                    rotationOffset = target;
            }
            else if (target < 0)
            {
                if (rotationOffset < target)
                    rotationOffset = target;
            }

            sprite->rotation = rotationStart + rotationOffset;
        }
        else if (rotationMode == TWEEN_TIMED)
        {
            /* a timed turn: its offset is the share of the frames done */
            rotationCount++;
            s32 offset = DIV((rotationTarget - rotationStart) * rotationCount, rotationFrames);
            rotationOffset = offset;
            sprite->rotation = rotationStart + offset;
        }
    }
}

/* ==========================================================================
 * The animations and the direction of the sprite
 * ========================================================================== */

/* Shows animation `index` of an object that is drawn in several directions: index = group * directions +
 * direction (0-3 or 0-7, FieldObj.dirMode). The object turns to that direction; directions that are not
 * drawn are mirrored (gFrameAttrTable). With one direction index is the animation itself. */
void FieldObj::set_dir_anim(s32 index, u32 loadFlags)
{
    u32 groupStart = 0;
    u32 flipped = 0;

    if (dirMode != 0)
    {
        if (!allDirsDrawn)
        {
            if (dirMode == 1)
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
        else if (dirMode == 1)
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

        dir = index;
        prev.dir = index;

        /* [dirMode][allDirsDrawn][direction] */
        u8 attr = gFrameAttrTable[(dirMode << 4) + (allDirsDrawn << 3) + index];
        index = attr & 0x7F;
        flipped = attr >> 7;
    }

    sprite_set_anim(sprite, groupStart + index, loadFlags, NULL, 0);
    sprite->flipX = flipped;
}

/* Keeps the sprite's animation and its flip in slot 0 or 1, for FieldObj::undo_override_0 and _1. */
void FieldObj::save_anim(s32 slot)
{
    if (slot == 0)
    {
        slotAnim[0] = sprite->anim;
        flipAnim0 = sprite->flipX;
        hasAnim0 = 1;
    }
    else
    {
        slotAnim[1] = sprite->anim;
        flipAnim1 = sprite->flipX;
        hasAnim1 = 1;
    }
}

/* Puts the object one step in front of `src` in the draw order, or one behind it (`behind`). Without `src` it
 * goes to the very front or back. */
void FieldObj::set_depth_layer(FieldObj *src, u32 behind)
{
    FieldObjDepthWord *depth = (FieldObjDepthWord *)this;

    if (src != NULL)
    {
        depth->layer = src->depthLayer;

        if (behind)
        {
            if (depth->layer < DEPTH_LAYER_BACK)
                depth->layer++;
        }
        else if (depthLayer != 0)
        {
            depth->layer--;
        }
    }
    else if (behind)
    {
        depth->layer = DEPTH_LAYER_BACK;
    }
    else
    {
        depth->layer = 0;
    }
}

/* Changes what the sprite shows; the old state is kept for FieldObj::undo_override_0 and _1. */
void FieldObj::set_state(u8 state)
{
    prevState = this->state;
    this->state = state;

    if (this->state >= OBJ_STATE_TURN_WALK)
    {
        heading = dir << 5;
        if (this->state == OBJ_STATE_TURN_WALK)
            reload_anim();
    }

    stateChanged = 1;
}

/* Puts back what was there before a temporary change: the state, the sprite of
 * FieldObj::override_table_sprite and the animation in slot 0. */
void FieldObj::undo_override_0()
{
    if (stateChanged)
    {
        state = prevState;
        if (state >= OBJ_STATE_TURN_WALK)
            heading = dir << 5;

        stateChanged = 0;
    }

    if (kindSaved0 && savedKind0 != spriteKind)
    {
        spriteKind = savedKind0;
        load_sprite();
    }

    restart_anim(kindSaved0, hasAnim0 ? slotAnim[0] : -1, hasAnim0 ? flipAnim0 : -1);
    kindSaved0 = 0;
    hasAnim0 = 0;
    sync_facing(1);
}

/* The same for the sprite of FieldObj::set_table_sprite and slot 1. */
void FieldObj::undo_override_1()
{
    if (stateChanged)
    {
        state = prevState;
        if (state >= OBJ_STATE_TURN_WALK)
            heading = dir << 5;

        stateChanged = 0;
    }

    if (kindSaved1 && savedKind1 != spriteKind)
    {
        spriteKind = savedKind1;
        load_sprite();
    }

    restart_anim(kindSaved1 != 0, hasAnim1 ? slotAnim[1] : -1, hasAnim1 ? flipAnim1 : -1);
    kindSaved1 = 0;
    hasAnim1 = 0;
}

/* Gives the sprite the palette of table entry `slot` (ObjListHead.palSlots) and marks the palettes it
 * takes up from there on. */
void FieldObj::set_palette_slot(u32 slot)
{
    u16 key = gObjLists.palSlots[slot];
    u32 kind = (key >> 10) & 0xF;
    u16 id = key & 0x3FF;

    spriteExtra = ((kind + 1) << 12) | id;
    sprite->paletteBank = kind;
    sprite->paletteId = id;
    sprite->palMask = 0;

    for (u32 i = 0; i < sprite->paletteCount; i++, slot++)
        sprite->palMask |= 1 << slot;
}

/* ==========================================================================
 * Showing and hiding the object
 * ========================================================================== */

/* Shows or hides the object's sprite. The animation of its palette goes on or stops with it. */
void FieldObj::set_visible(u32 visible)
{
    if (spriteKindIndex == NO_SPRITE_KIND)
        return;
    if (this->visible == visible)
        return;

    this->visible = visible;

    if (visible)
    {
        u32 mode = sprite->endMode;

        /* the sprite goes back into the list of drawn sprites, keeping its end mode */
        sprite_enlist(sprite);
        sprite->endMode = mode;

        /* an own palette animation starts or resumes with the object */
        if (ownPaletteAnim)
        {
            if (paletteSlot != NO_PALETTE_SLOT)
                paletteFader->anim_resume(paletteSlot);
            else
                start_palette_anim(NO_PALETTE_SLOT);
        }
    }
    else
    {
        if (paletteSlot != NO_PALETTE_SLOT)
            paletteFader->anim_pause(paletteSlot);

        /* the shadow is hidden with the object */
        shadow = visible;
        sprite_delist(sprite);
    }
}
