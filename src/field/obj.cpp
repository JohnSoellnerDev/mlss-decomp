/* The base class of the objects on the map (struct FieldObj): set-up, jumps, animation, boxes, shadow and
 * contacts, the floor below it, scripted moves, tweens of its scale and rotation. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bro_sounds.h"
#include "field/field_map_load.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_floor.h"
#include "field/obj_move.h"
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

extern const u8 gSpriteFacingTable[];
extern const s8 gMovementModeYOffsetTable[];

/* An object's shadow: offset from the object's place on the floor and its OAM attributes. */
struct OamTemplate
{
    s8 dx;
    s8 dy; /* signed, read as (s8) */
    u16 attr0;
    u16 attr1;
    u16 attr2;
};

extern const struct OamTemplate gOamEntryTemplateTable[];
extern const u8 *const gTablePartRows[];

/* The steps for each of the eight directions of the move */
extern const s8 gDirStepLists[][4];

#define BLINK_END (-1) /* the time that ends the sequence */

extern s16 gTableLedge[];

/* FieldObj.moveMode as an unsigned field */
struct FieldObjMoveMode
{
    u8 filler0[0x2B5];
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
    u8 filler0[0x214];
    u32 state : 13;
    u32 layer : 4;
    u32 rest  : 15;
};

extern u8 gBlinkTimes[]; /* 0xFF at both ends */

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
    passesLedges = 1;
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

/* Keeps this frame's position for the next one and notes which coordinates have changed. */
void FieldObj::store_previous()
{
    s32 moved;

    if (!disabled)
    {
        CpuCopy32(this, &prev, sizeof(struct FieldObjPose));
        moved = prev.posX != posX;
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
    s32 speed;
    s32 fallen;

    this->gravity = gravity == -1 ? defaultGravity : gravity;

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
        speed = 0;
        fallen = 0;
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

    rising = speedZ > 0;
    jumpFrame = 0;
    jumpStartZ = posZ + zOffset;
    jumpStartOffset = zOffset;
    savedMoveSpeed = moveSpeed;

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

/* Creates the object's sprite from what FieldObj::save_sprite has saved, else from its definition; 0x8006 is the
 * sprite of an object without one. */
void FieldObj::create_sprite(const u16 *kinds, const u16 *extras, struct PaletteFader *fader)
{
    struct Sprite *sprite;

    const struct SpriteEntry *entry;
    u8 anim;
    s32 frame;
    u32 flip;
    u8 attr;

    spriteKinds = kinds;
    spriteExtras = extras;
    paletteFader = fader;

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
    entry = (const struct SpriteEntry *)(gSpriteTables[sprite->bank] + (sprite->spriteId << 2));
    dirMode = entry->dirMode;
    allDirsDrawn = entry->allDirsDrawn;
    frame = -1;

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
        attr = gFrameAttrTable[(dirMode << 4) + (allDirsDrawn << 3) + this->dir];
        anim = attr & 0x7F;
        flip = attr >> 7;
    }
    else
    {
        anim = defaultRecord;
        flip = 0;
    }

    sprite_set_anim(sprite, anim, -1, NULL, 0);
    if (frame != -1)
        sprite_set_anim(sprite, anim, frame, NULL, 0);
    if (sprite->tileJob != NULL)
    {
        s32 width = read_packed_length(sprite->tileJob->src) >> 5;

        if (width > sprite->tileCount)
            sprite->tileCount = width;
    }

    sprite->flipX = flip;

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

    sprite->animSpeed = animSpeed;
    spriteSave.valid = 0;

    if (state == OBJ_STATE_STILL || state == OBJ_STATE_WALK || state == OBJ_STATE_TURN_WALK ||
        state == OBJ_STATE_TURN_STILL)
    {
        sprite->hold = 1;
    }

    this->sprite = sprite;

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
    u8 attr;
    const struct SpriteEntry *entry;

    if (mode == 0)
    {
        paletteAnim = paletteFader->anim_find(sprite->spriteId | ((sprite->bank + 1) << 12));
        paletteAnimStarted = 0;
    }

    entry = (const struct SpriteEntry *)(gSpriteTables[sprite->bank] + (sprite->spriteId << 2));

    dirMode = entry->dirMode;
    allDirsDrawn = entry->allDirsDrawn;
    attr = gFrameAttrTable[(dirMode << 4) + (allDirsDrawn << 3) + dir];

    if (anim == -1)
        anim = attr & 0x7F;
    if (flip == -1)
        flip = attr >> 7;

    sprite_set_anim(sprite, anim, mode == 1 ? -1 : 0, NULL, 0);
    if (mode == 1 && sprite->tileJob != NULL)
    {
        s32 width = read_packed_length(sprite->tileJob->src) / 32;

        if (width > sprite->tileCount)
            sprite->tileCount = width;
    }

    sprite->flipX = flip;

    if (state == OBJ_STATE_STILL || state == OBJ_STATE_WALK || state == OBJ_STATE_TURN_WALK ||
        state == OBJ_STATE_TURN_STILL)
    {
        sprite->hold = 1;
    }

    sprite->animSpeed = animSpeed;

    if (visible)
    {
        u32 animMode = sprite->endMode;

        sprite_enlist(sprite);
        sprite->endMode = animMode;
        if (mode != 0 && ownPaletteAnim)
            start_palette_anim(NO_PALETTE_SLOT);
    }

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
    s32 reload;
    s32 still;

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

        reload = force;
        still = 0;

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

        if (reload != 0)
        {
            u32 animMode = sprite->endMode;

            sync_facing(1);
            sprite->endMode = animMode;
        }

        sprite->hold = still;
    }
}

/* Shows the animation for the object's direction (gFrameAttrTable, as in FieldObj::set_dir_anim). */
void FieldObj::sync_facing(u8 force)
{
    u8 anim;
    u32 flip;
    u8 attr;

    if (!dirMode)
    {
        anim = sprite->anim;
        flip = 0;
    }
    else
    {
        /* [dirMode][allDirsDrawn][facing] */
        attr = gFrameAttrTable[(dirMode << 4) + (allDirsDrawn << 3) + dir];
        anim = attr & 0x7F;
        flip = attr >> 7;
    }

    if (sprite->anim != anim || sprite->flipX != flip || force != 0)
    {
        sprite_set_anim(sprite, anim, 0, NULL, 0);
        sprite->flipX = flip;
    }
}

/* Places the sprite for a camera at (camX, camY). Outside the screen it is taken off the draw list, and most
 * objects stand still (disabled). */
void FieldObj::place_sprite(s16 camX, s16 camY, struct FieldObj **objs)
{
    s16 spriteX;
    s16 spriteY;
    u32 mode;

    if (spriteKindIndex == NO_SPRITE_KIND)
        return;

    screenX = posX / ONE_PIXEL - camX;
    screenY = (posY - posZ) / ONE_PIXEL - camY - gMovementModeYOffsetTable[shadowKind];
    spriteX = screenX + spriteOfsX;
    spriteY = screenY - zOffset / ONE_PIXEL + gMovementModeYOffsetTable[shadowKind] + (s16)(spriteOfsY + 1);
    sprite->x = spriteX;
    sprite->y = spriteY;
    sprite->depth = (depthLayer << 12) | (0x800 - posY / ONE_PIXEL);

    if (shadowKind <= SHADOW_LARGE)
    {
        struct FieldObj *linked = linkIndex >= 0 ? objs[linkIndex] : NULL;

        if (linked != NULL)
            screenZ = (linked->zOffset - (posZ - linked->posZ) + linked->boxHeight) / ONE_PIXEL;
        else
            screenZ = 0;
    }
    else
    {
        screenZ = 0;
    }

    if (type == FIELD_OBJ_BLOCK && ((struct Block *)this)->fromMap)
        return;
    if (alwaysOnScreen || (spriteX >= -16 - spriteWidth && spriteX <= spriteWidth + SCREEN_WIDTH + 16 &&
                           spriteY <= spriteHeight + SCREEN_HEIGHT + 48 &&
                           (screenY <= spriteY || screenY >= -16 - spriteHeight)))
    {
        disabled = 0;

        if (visible && sprite->hidden)
        {
            updateLevels = 1;
            mode = sprite->endMode;
            sprite_enlist(sprite);
            sprite->endMode = mode;

            if (paletteSlot != NO_PALETTE_SLOT)
                paletteFader->anim_resume(paletteSlot);
        }

        return;
    }

    disabled = activeOffscreen ^ 1;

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

    if (!autoPriority || !visible)
        return;
    if (disabled)
        return;
    if (!updateLevels && posX == prev.posX && posY == prev.posY && posZ == prev.posZ &&
        zOffset == prev.zOffset)
    {
        return;
    }

    width = tileBoxWidth / ONE_PIXEL;
    depth = tileBoxDepth / ONE_PIXEL;

    if (usesFinalPriority)
    {
        s32 centreX = posX / ONE_PIXEL;
        s32 frontY = posY / ONE_PIXEL;

        last = (centreX + ((width >> 1) - 1)) / 16;
        lastY = (frontY - depth) / 16;
        for (y = frontY / 16; y >= lastY; y--)
        {
            for (x = (centreX - (width >> 1)) / 16; x <= last; x++)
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

    x = x / ONE_CELL;
    y = y / ONE_CELL;
    tile = map->tile_at(x, y);

    if (onUpperFloor)
    {
        shadowPriority = lower = upper = tile->prioTop;
    }
    else
    {
        lower = upper = tile->prio;

        i = (posX - (width >> 1) * ONE_PIXEL) / ONE_CELL;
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

        shadowPriority = upper;

        y = posY / ONE_CELL;
        last = (posY - zOffset) / ONE_CELL - 1;
        for (;;)
        {
            y--;
            tile = map->tile_at(x, y);
            if (lower > (s32)tile->prio)
                lower = tile->prio;
            if (y <= last)
                break;
            if (upper > (s32)tile->prio)
                upper = tile->prio;
        }
    }

    sprite->prio0 = lower > 0 ? lower : 2;
    sprite->prio1 = upper > 0 ? upper : 2;
    if (shadowPriority < sprite->prio1)
        shadowPriority = sprite->prio1;
    updateLevels = 0;
}

/* Draws the object's shadow on the floor below it, smaller the higher it is, and right behind the object it
 * stands on. Returns the next free OAM node. */
struct OamNode *FieldObj::emit_shadow(struct OamNode *node, struct FieldObj **list)
{
    s16 height;
    struct Sprite *below;
    s32 prio;

    if (!active || !visible || disabled)
        return node;

    if (shadowKind != SHADOW_NONE && hasShadow &&
        ((shadowOnGround && zOffset >= 0) ||
         (zOffset > 0 && (shadowKind > SHADOW_LARGE || standingOn == -1))))
    {
        u32 kind = shadowKind;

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

            if (shadowKind == SHADOW_LARGE)
                shadow += SHADOW_PIC_LARGE - SHADOW_PIC_SMALL;
            break;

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

    if (shadow != 0)
    {
        s16 x = gOamEntryTemplateTable[shadow - 1].dx + screenX;
        s16 y = screenY - screenZ + gOamEntryTemplateTable[shadow - 1].dy;

        if (x >= -16 && x <= SCREEN_WIDTH + 16 && y >= -16 && y <= SCREEN_HEIGHT + 16)
        {
            if (linkIndex >= 0)
                below = list[linkIndex]->sprite;
            else
                below = NULL;

            prio = shadowPriority;

            if (below != NULL)
            {
                if (prio > below->prio0)
                    prio = below->prio0;
                if (prio > below->prio1)
                    prio = below->prio1;
                node->key = below->oamNodes->key - 1;
            }
            else
            {
                node->key = (prio << 30) | 0x3FFFC000;
            }

            node->attr0 = gOamEntryTemplateTable[shadow - 1].attr0 | OAM_Y(y);
            node->attr1 = gOamEntryTemplateTable[shadow - 1].attr1 | OAM_X(x);
            node->attr2 = OAM_PRIORITY(prio) | OAM_PALETTE(15) | gOamEntryTemplateTable[shadow - 1].attr2;
            node->attr3 = 0;
            node = node->next;
        }
    }

    return node;
}

/* Loads the sizes of the object from gTablePartRows (7 bytes of packed fields for each sprite): its box for
 * other objects, the one for tiles and the sprite's own. Without a table they are 16 x 32 x 8 pixels. The
 * sign extension of boxOfsY tests the value after scaling it, so it never happens. */
void FieldObj::load_boxes()
{
    const u8 *row = gTablePartRows[sprite->bank];

    if (row != NULL)
    {
        row += sprite->spriteId * SIZE_ROW_LENGTH;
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
    const u8 *row = gTablePartRows[sprite->bank];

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

/* Carries the object along with the one it stood on in the last frame. */
void FieldObj::ride_platform(struct FieldObj **list)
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

    if (!active || disabled || prev.standingOn == -1 || !followsFloor || jumpFrame > 0)
    {
        return;
    }

    if (posZ + zOffset > prev.posZ + prev.zOffset)
        return;
    if (speedZ > 0)
        return;

    platform = list[prev.standingOn];
    if (!platform->active)
        return;

    posX += platform->posX - platform->prev.posX;
    posY += platform->posY - platform->prev.posY;
    posZ = platform->posZ;
    zOffset = platform->zOffset + platform->boxHeight;

    objWidth = boxWidth;
    platformWidth = platform->boxWidth;

    objLeft = posX - (objWidth >> 1);
    platformLeft = platform->posX - (platformWidth >> 1);
    if (platformLeft < objLeft)
        overlap = platformLeft + platformWidth - objLeft;
    else
        overlap = objLeft + objWidth - platformLeft;

    if (overlap <= 0)
        return;

    objDepth = boxDepth;
    platformDepth = platform->boxDepth;

    objY = posY + boxOfsY;
    platformY = platform->posY + platform->boxOfsY;
    if (platformY > objY)
        overlap = objY - (platformY - platformDepth);
    else
        overlap = platformY - (objY - objDepth);

    if (overlap <= 0)
        return;

    if (standingOn == -1)
    {
        standingOn = prev.standingOn;
        jumpFrame = -1;
    }
}

/* Stops the object at those of the list: from the side it is put back, from above it stands on the other,
 * from below it bounces off. The loop ends at the first object that is not touched, although others may
 * follow: the callers with long lists only test the first ones. */
void FieldObj::resolve_contacts(struct FieldObj **list, s32 count, u8 buried)
{
    s32 objLeft;
    s32 objPosY;
    s32 objBottom;
    s32 remaining;

    if (!active || disabled)
        return;

    u8 byBros = stoppedByBros;
    u8 byObjs = stoppedByObjs;
    if (!(byBros | byObjs))
        return;

    objLeft = posX - (boxWidth >> 1);
    objPosY = posY;
    objBottom = posZ;

    if (zOffset > 0 || (zOffset < 0 && prev.zOffset < 0))
        objBottom += zOffset;

    if (stoppedByObjs)
        remaining = count;
    else
        remaining = 2;

    for (; remaining != 0; remaining--, list++)
    {
        struct FieldObj *other = *list;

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
            s32 stop;
            u32 dir;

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

            if (contact == OBJ_BELOW)
            {
                if (prev.standingOn != other->index)
                    zOffset = (zOffset + overlapZ) & ~0xFF;

                linkIndex = other->index;
                standingOn = other->index;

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
                prevY = prev.posY;
                otherPrevY = other->prev.posY;
                prevX = prev.posX;
                otherPrevX = other->prev.posX;

                /* The side: from the direction if both were at the same place. For left and right it is the
                 * wrong one. */
                if (prevX == otherPrevX && prevY == otherPrevY)
                {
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

    if (objSides && moveMode && moveStopsAtObjs)
    {
        end_move();
        end_jump();
    }
}

/* Stops the object at the tiles it has run into since the last frame, or lets it slide along slanted corners,
 * and notes the sides in tileSides, which it returns. The first pass takes the cells the box was in (parts of
 * a cell can be solid), the second one those beyond. prev*: the edges of the box in the last frame. */
u8 FieldObj::stop_at_tiles()
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 dir;
    s32 prevLeft;
    s32 prevRight;
    s32 prevBack;
    s32 prevFront;
    s32 prevTop;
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

    if (active && !disabled && stoppedByTiles)
    {
        if (posX != prev.posX || posY != prev.posY)
        {
            /* The angle of the object's last step, -1 without one */
            if (posY == prev.posY && posX == prev.posX)
                dir = -1;
            else
                dir = arc_tan2(prev.posY - posY, posX - prev.posX);

            if (dir != -1)
            {
                s32 pass;
                const s8 *steps;
                s32 stopX;
                s32 stopY;
                u32 stopped;
                s32 step;
                u32 boxWidth = tileBoxWidth;
                u32 halfWidth = boxWidth >> 1;

                prevLeft = prev.posX - halfWidth;
                prevRight = prevLeft + boxWidth;
                prevBack = prev.posY - (tileBoxDepth - ONE_PIXEL);
                prevFront = prev.posY + ONE_PIXEL;
                z = prev.posZ;
                floats = airborne << 5; /* only 0 or not */
                height = tileBoxHeight;
                prevTop = z + prev.zOffset + height;

                left = posX - halfWidth;
                right = left + boxWidth;
                back = posY - (tileBoxDepth - ONE_PIXEL);
                front = back + tileBoxDepth;
                bottom = posZ;

                if (!floats)
                    bottom += zOffset;
                top = bottom + height;
                hitTile = NULL;

                s32 dir2 = dir >> 13;
                if (dir & 0x3FFF)
                    dir2 |= 1;
                dir = dir2;

                for (pass = 0; pass < 2; pass++)
                {
                    steps = gDirStepLists[dir];
                    for (;;)
                    {
                        stopX = posX;
                        stopY = posY;
                        stopped = 0;
                        step = *steps++;
                        if (step > STEP_RIGHT &&
                            (pass == 0 || ((tileSides & OBJ_SIDES_X) || (tileSides & OBJ_SIDES_Y))))
                            break;

                        switch (step)
                        {
                        case STEP_BACK:
                        {
                            s32 row;
                            s32 last;
                            struct MapTile *tile;
                            s32 margin;
                            s32 blockLeft;
                            s32 blockRight;
                            s32 blockFront;
                            s32 solid;

                            i = prevLeft / ONE_CELL;
                            row = prevBack / ONE_CELL - pass;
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
                                                floor += posX & 0xF00;
                                            else if (tile->floorSlope == TILE_RISES_LEFT)
                                                floor += ONE_CELL - (posX & 0xF00);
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
                                                    blockTop += posX & 0xF00;
                                                else if (tile->blockShape == TILE_RISES_LEFT)
                                                    blockTop += ONE_CELL - (posX & 0xF00);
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
                                        blockFront = (row + 1) * ONE_CELL;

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
                                        else if (passesLedges || (tile->kind != TILE_KIND_LEDGE &&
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

                                if (airborne && floor < prev.posZ && !(climbsInAir && tile->layers & layers))
                                {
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

                        case STEP_FRONT:
                        {
                            s32 row;
                            s32 last;
                            struct MapTile *tile;
                            s32 margin;
                            s32 blockLeft;
                            s32 blockRight;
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
                                                floor += posX & 0xF00;
                                            else if (tile->floorSlope == TILE_RISES_LEFT)
                                                floor += ONE_CELL - (posX & 0xF00);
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
                                                    blockTop += posX & 0xF00;
                                                else if (tile->blockShape == TILE_RISES_LEFT)
                                                    blockTop += ONE_CELL - (posX & 0xF00);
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
                                        else if (passesLedges || (tile->kind != TILE_KIND_LEDGE &&
                                                                  tile->kind != TILE_KIND_LEDGE_SHOTS_PASS))
                                        {
                                            solid = pass;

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

                        case STEP_LEFT:
                        {
                            s32 col = prevLeft / ONE_CELL - pass;
                            s32 last;
                            struct MapTile *tile;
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
                                        else if (i * ONE_CELL <= posY && (i + 1) * ONE_CELL >= (posY & ~0xFF))
                                        {
                                            if (tile->floorSlope == TILE_RISES_BACK)
                                                floor += ONE_CELL - (posY & 0xF00);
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
                                                     (i + 1) * ONE_CELL >= (posY & ~0xFF))
                                            {
                                                if (tile->blockShape == TILE_RISES_BACK)
                                                    blockTop += ONE_CELL - (posY & 0xF00);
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
                                        else if (passesLedges || (tile->kind != TILE_KIND_LEDGE &&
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

                        case STEP_RIGHT:
                        {
                            s32 col = (prevRight - 1) / ONE_CELL + pass;
                            s32 last;
                            struct MapTile *tile;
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
                                        else if (i * ONE_CELL <= posY && (i + 1) * ONE_CELL >= (posY & ~0xFF))
                                        {
                                            if (tile->floorSlope == TILE_RISES_BACK)
                                                floor += ONE_CELL - (posY & 0xF00);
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
                                                     (i + 1) * ONE_CELL >= (posY & ~0xFF))
                                            {
                                                if (tile->blockShape == TILE_RISES_BACK)
                                                    blockTop += ONE_CELL - (posY & 0xF00);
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
                                        else if (passesLedges || (tile->kind != TILE_KIND_LEDGE &&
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

                        case STEP_BACK_LEFT:
                        {
                            s32 col = prevLeft / ONE_CELL - 1;
                            s32 row = prevBack / ONE_CELL - 1;
                            struct MapTile *tile;
                            s32 margin;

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

                        case STEP_BACK_RIGHT:
                        {
                            s32 col = (prevRight - ONE_PIXEL) / ONE_CELL + 1;
                            struct MapTile *tile;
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

                        case STEP_FRONT_LEFT:
                        {
                            s32 col = prevLeft / ONE_CELL - 1;
                            s32 row = (prevFront - ONE_PIXEL) / ONE_CELL + 1;
                            struct MapTile *tile;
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

                        case STEP_FRONT_RIGHT:
                        {
                            s32 col = (prevRight - ONE_PIXEL) / ONE_CELL + 1;
                            struct MapTile *tile;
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

                        if (stopped & STOPPED_X)
                        {
                            u32 width;

                            posX = stopX;
                            width = tileBoxWidth;
                            left = stopX - (width >> 1);
                            right = left + width;
                        }

                        if (stopped & STOPPED_Y)
                        {
                            posY = stopY;
                            back = stopY - (tileBoxDepth - ONE_PIXEL);
                            front = back + tileBoxDepth;
                        }

                        if (*steps == STEPS_END)
                            break;
                    }
                }

                if (((tileSides & OBJ_SIDES_X) || (tileSides & OBJ_SIDES_Y)) && moveMode && moveStopsAtTiles)
                    end_move();
            }
        }
    }

    return tileSides;
}

/* The tile the object stands on; one that nothing can stand on has no layers */
static void obj_set_tile(struct FieldObj *obj, s32 x, s32 y, struct MapTile *tile)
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

/* Puts the object on the highest floor below its box and stops its jump there. With cellStep it does so even
 * if the object has not moved. */
void FieldObj::settle_on_tiles(u8 cellStep)
{
    struct MapTile *topTile;
    s32 floorLimit;
    s32 topLimit;
    s32 floorX;
    s32 floorY;
    s32 topX;
    s32 topY;
    u8 floorProbe;
    u8 topProbe;
    s32 prevBottom;
    s32 prevTop;
    s32 bottom;
    struct MapTile *backTile;
    struct MapTile *tile;
    struct MapTile *floorTile;
    s32 bestFloor;
    s32 bestTop;
    s32 probeX;
    s32 probeY;
    s32 seam;
    s32 height;
    s32 climb;
    s32 onBlock;
    s32 aboveFloor;

    if (cellStep == 0)
    {
        if (!active || disabled)
            return;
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

                if (blockTop != NO_HEIGHT && posZ + zOffset >= blockTop)
                    overBlock = true;
                onUpperFloor = overBlock;
                cellX = posX;
                cellY = posY;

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

    if (posX != prev.posX || posY != prev.posY || posZ != prev.posZ || zOffset != prev.zOffset ||
        cellStep != 0)
    {
        s32 hitCeiling = false;
        s32 floor;
        s32 blockBottom;
        s32 blockTop;

        topTile = NULL;
        bestTop = 0;
        floorProbe = AT_MIDDLE;
        topProbe = AT_MIDDLE;
        prevBottom = prev.posZ + prev.zOffset;
        prevTop = prevBottom + tileBoxHeight;
        bottom = posZ + zOffset;

        tile = map->map_tile_heights(posX, posY, &floor, &blockBottom, &blockTop, (!airborne || climbsInAir),
                                     stoppedByTiles);
        floorLimit = floor;
        if (tile->floorSlope >= TILE_RISES_RIGHT)
            floorLimit += ONE_CELL;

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

        bestFloor = floor;
        floorX = posX;
        floorY = posY;
        floorTile = tile;

        if (bestTop < blockTop)
        {
            bestTop = blockTop;
            topX = floorX;
            topY = floorY;
            topTile = floorTile;
        }

        /* the left edge */

        probeX = floorX - (floorBoxWidth >> 1);
        probeY = floorY;
        tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop,
                                     (!airborne || climbsInAir), stoppedByTiles);
        if (tile->floorSlope == TILE_RISES_LEFT)
            floor -= floorBoxWidth >> 1;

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

        backTile = map->tile_at((posX & -ONE_CELL) / ONE_CELL,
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

        seam = 0;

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
        height = bottom;
        if (height < prevBottom)
        {
            if (bestTop > 0 && prevTop > bestTop && height < bestTop)
                height = bestTop;
            else if (bottom < bestFloor)
                height = bestFloor;
        }

        /* Whether the object stands on the block or on the floor. It climbs a block on its own layers by one step. */
        climb = 0;
        if (topTile->layers & layers)
            climb = moveSpeed;

        onBlock = false;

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

        if (onBlock)
        {
            u32 shape = topTile->blockShape;

            if (shape >= TILE_RISES_RIGHT && shape <= TILE_RISES_BACK)
            {
                slopeDir = shape - (TILE_RISES_RIGHT - SLOPE_RISES_RIGHT);

                switch (topProbe)
                {
                case AT_LEFT:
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
                            /* The floor or the block of a tile that belongs to the slope, whichever is at its height */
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
                            /* The floor or the block of a tile that belongs to the slope, whichever is at its height */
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
                            /* The floor or the block of a tile that belongs to the slope, whichever is at its height */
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
                            /* The floor or the block of a tile that belongs to the slope, whichever is at its height */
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

            aboveFloor = height - bestTop;
            if (cellStep == 0 && zOffset == 0 && aboveFloor <= moveSpeed + ONE_PIXEL &&
                (stoppedByTiles || (prev.zOffset == 0 && (topTile->layers & layers))))
            {
                aboveFloor = 0;
            }
            zOffset = aboveFloor;
            posZ = bestTop;

            onUpperFloor = 1;
            obj_set_tile(this, topX, topY, topTile);
        }
        else
        {
            u32 shape = floorTile->floorSlope;

            if (shape >= TILE_RISES_RIGHT && shape <= TILE_RISES_BACK)
            {
                slopeDir = shape - (TILE_RISES_RIGHT - SLOPE_RISES_RIGHT);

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
                            /* The floor or the block of a tile that belongs to the slope, whichever is at its height */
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
                            /* The floor or the block of a tile that belongs to the slope, whichever is at its height */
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

            aboveFloor = height - bestFloor;
            if (cellStep == 0 && zOffset == 0 && aboveFloor <= moveSpeed + ONE_PIXEL &&
                (stoppedByTiles || (prev.zOffset == 0 && (floorTile->layers & layers))))
            {
                aboveFloor = 0;
            }
            zOffset = aboveFloor;
            posZ = bestFloor;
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
        if (hitCeiling)
            tileContact = TILE_ABOVE;
        else if (zOffset == 0)
            tileContact = TILE_BELOW;
    }

    /* The floor went down under the object: down a slope or stairs it walks on, else it falls. */
    if (zOffset > 0 && jumpFrame == -1 && followsFloor && standingOn == -1 && cellStep == 0)
    {
        if (zOffset <= moveSpeed && layers != 0)
            zOffset = 0;
        else
            jump_at_speed(0, -1, moveSpeed);
    }
}

/* The heights of the tile at (x, y) for the object: its floor, and the bottom and top of the block above it,
 * -1 without one. Returns the tile. */
struct MapTile *FieldObj::tile_heights(s32 x, s32 y, s32 *floor, s32 *blockBottom, s32 *blockTop)
{
    struct MapTile *tile = map->tile_at(x, y);
    s32 top;

    if (tile->kind != TILE_KIND_NONE)
    {
        s32 z = (tile->floor << 11) << tile->doubled;

        *floor = z;

        if (usesUpperFloor && (tile->top != 0 || (tile->openTop & blockedByOpenTop)))
        {
            z += (tile->height << 11) << tile->doubled;
            *blockBottom = z;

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

/* Destructor; bit 0 of flags: frees the object, too. */

/* Puts the sprite into the draw list, whether it is there or not (FieldObj::set_visible does it only once). */
void FieldObj::show_sprite()
{
    if (spriteKindIndex != NO_SPRITE_KIND)
    {
        u32 mode;

        visible = 1;
        mode = sprite->endMode;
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

    posZ = 0;

    if (forgetPrev)
    {
        prev.posX = posX;
        prev.posY = posY;
        prev.posZ = 0;
        prev.zOffset = zOffset;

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

/* Ends the animation of the palette; restorePalette: it gets its old colours back. */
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
void FieldObj::update_depth(struct FieldObj **list, u8 index)
{
    struct FieldObj *carrier;
    s32 depth;

    settle_on_tiles(index);
    carrier = NULL;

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

    depth = posZ;
    if (carrier != NULL)
        depth += carrier->zOffset + carrier->boxHeight;
    this->depth = depth;
}

/* Compares two objects by height for the draw order. Objects on the same map layer with a slope below one of
 * them count as equal. */
s32 FieldObj::compare_depth(struct FieldObj *b)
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
void FieldObj::set_jump_gravity(s32 gravity)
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
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    u32 i;

    for (i = 0; i < 10; i++)
    {
        struct MapTile *tile = map->map_tile_heights(posX + gTableLedge[i * 2], posY + gTableLedge[i * 2 + 1],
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
        if (--blinkTimer == 0)
        {
            if (visible)
            {
                u8 *times;
                u8 *next;

                set_visible(0);
                times = blinkPtr;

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

        if (blinkTimer == BLINK_END)
        {
            set_visible(blinkMode == BLINK_SLOWER);
            blinkMode = BLINK_OFF;
            sprite->endMode = blinkEnd;
        }
    }
}

/* Starts a move in a straight line to pixel (x, y, z), or by (x, y, z) if relative is 1. speedOrFrames
 * depends on kind (enum MoveKind); 0 takes moveSpeed. Returns 0 if the object is there already. */
bool FieldObj::start_straight_move(s32 kind, s32 relative, s32 x, s32 y, s32 z, u16 speedOrFrames)
{
    s32 dx;
    s32 dy;
    s32 dz;
    s32 dxPixels;
    s32 dyPixels;
    s32 dzPixels;
    s32 angle;
    s16 speed;
    s32 groundX;
    s32 groundY;
    s32 product;
    s16 stepLen;

    x = x * ONE_PIXEL;
    y = y * ONE_PIXEL;
    z = z * ONE_PIXEL;

    if (relative == 1)
    {
        x += posX;
        y += posY;
        z += posZ + zOffset;
    }

    moveStartX = posX;
    moveStartY = posY;
    moveStartZ = posZ + zOffset;
    moveDestX = x;
    moveDestY = y;
    moveDestZ = z;

    /* already there in whole pixels: nothing to do */
    if (moveStartX >> 8 == moveDestX >> 8 && moveStartY >> 8 == moveDestY >> 8 &&
        (followsFloor || (moveStartZ >> 8) == (z >> 8)))
    {
        return false;
    }

    dx = moveDestX - moveStartX;
    dy = moveStartY - moveDestY;

    if (!followsFloor)
        dz = moveDestZ - moveStartZ;
    else
        dz = 0;

    dxPixels = dx / ONE_PIXEL;
    dyPixels = dy / ONE_PIXEL;
    dzPixels = dz / ONE_PIXEL;

    /* beyond 16 pixels the squares would overflow: work in whole pixels */
    if (dx < -16 * ONE_PIXEL || dx > 16 * ONE_PIXEL || dy < -16 * ONE_PIXEL || dy > 16 * ONE_PIXEL ||
        dz < -16 * ONE_PIXEL || dz > 16 * ONE_PIXEL)
    {
        dx = dxPixels;
        dy = dyPixels;
        dz = dzPixels;
    }

    angle = arc_tan2(dy, dx);
    heading = angle / HEADING_UNIT + ((angle / (HEADING_UNIT / 2)) & 1);

    if (!followsFloor)
    {
        angle = arc_tan2(gSqrt(dx * dx + dy * dy), dz);
        pitch = angle / HEADING_UNIT + ((angle / (HEADING_UNIT / 2)) & 1);
    }

    if (kind == MOVE_BY_SPEED)
    {
        if (speedOrFrames == 0)
            speed = moveSpeed;
        else
            speed = speedOrFrames;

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
            groundX = product / SINE_ONE + ((product / (SINE_ONE / 2)) & 1);
            moveStepX = gCosineTable[pitch] * groundX / SINE_ONE +
                        ((gCosineTable[pitch] * groundX / (SINE_ONE / 2)) & 1);
            product = gCosineTable[heading] * wideSpeed;
            groundY = product / SINE_ONE + ((product / (SINE_ONE / 2)) & 1);
            moveStepY = -(gCosineTable[pitch] * groundY / SINE_ONE +
                          ((gCosineTable[pitch] * groundY / (SINE_ONE / 2)) & 1));
            moveStepZ = gSineTable[pitch] * wideSpeed / SINE_ONE +
                        ((gSineTable[pitch] * wideSpeed / (SINE_ONE / 2)) & 1);
            moveLock = 0;
        }

        speedX = moveStepX;
        speedY = moveStepY;
    }
    else
    {
        /* step = distance / frames */
        moveDuration = speedOrFrames;
        product = gSqrt(dxPixels * dxPixels + dyPixels * dyPixels + dzPixels * dzPixels);
        stepLen = (product << 8) / moveDuration;
        speedX = (stepLen * gSineTable[heading]) / SINE_ONE;
        speedY = -((stepLen * gCosineTable[heading]) / SINE_ONE);
    }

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
    s32 radiusX;
    s32 radiusY;
    s32 radiusZ;
    s32 circumference;
    s32 frames;

    if (kind == SWING_BY_FRAMES && angle == 0)
        return false;

    pivotX = pivotX * ONE_PIXEL;
    pivotY = pivotY * ONE_PIXEL;
    pivotZ = pivotZ * ONE_PIXEL;

    if (relative == 1)
    {
        pivotX += posX;
        pivotY += posY;
        pivotZ += posZ + zOffset;
    }

    moveStartX = posX;
    moveStartY = posY;
    moveStartZ = posZ + zOffset;
    if (pivotX == moveStartX && pivotY == moveStartY && pivotZ == moveStartZ)
        return false;

    this->pivotX = pivotX;
    this->pivotY = pivotY;
    this->pivotZ = pivotZ;

    if (direction >= 0)
        direction = 1;
    else
        direction = -1;

    arcAngle = (angle * direction) * HEADING_UNIT;
    arcPos = 0;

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
            radiusX = (this->pivotX - moveStartX) * (AXIS_ONE - axisX) / AXIS_ONE;
            radiusY = (this->pivotY - moveStartY) * (AXIS_ONE - axisY) / AXIS_ONE;
            radiusZ = (this->pivotZ - moveStartZ) * (AXIS_ONE - axisZ) / AXIS_ONE;
            circumference = (gSqrt(radiusX * radiusX + radiusY * radiusY + radiusZ * radiusZ) << 1) * PI;
            frames = DIV(circumference, speedOrFrames);
            speedOrFrames = DIV(FULL_TURN << 12, frames);
        }

        arcStep = speedOrFrames * direction;
    }

    moveTime = 0;
    moveMode = kind;
    this->pivotEntry = pivotEntry;
    swing_init(&ai.swing, moveStartX - pivotX, moveStartY - pivotY,
               (!followsFloor && jumpFrame == -1) ? moveStartZ - pivotZ : 0, axisX, axisY, axisZ, scaleX,
               scaleY, scaleZ);

    return true;
}

/* One frame of the object's move and jump. On a slope the height follows. */
void FieldObj::step_move(struct FieldObj **entries)
{
    s32 armX;
    s32 armY;
    s32 armZ;
    s32 angle;
    s32 rise;

    if (active)
    {
        if (moveMode)
        {
            moveTime++;

            switch (moveMode)
            {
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

            case MOVE_BY_FRAMES:
                posX = moveStartX + DIV((moveDestX - moveStartX) * moveTime, moveDuration);
                posY = moveStartY + DIV((moveDestY - moveStartY) * moveTime, moveDuration);

                if (!followsFloor && jumpFrame == -1)
                {
                    zOffset = moveStartZ + DIV((moveDestZ - moveStartZ) * moveTime, moveDuration) - prev.posZ;
                }
                break;

            case SWING_BY_SPEED:
            case SWING_BY_FRAMES:
            case SWING_BY_ANGLE:
                if (moveMode == SWING_BY_FRAMES)
                    arcPos = DIV(arcAngle * moveTime, moveDuration);
                else
                    arcPos += arcStep;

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

                swing_rotate(&ai.swing, arcPos / HEADING_UNIT, &armX, &armY, &armZ);
                if (pivotEntry >= 0)
                {
                    pivotX = entries[pivotEntry]->posX;
                    pivotY = entries[pivotEntry]->posY;
                    pivotZ = entries[pivotEntry]->posZ + entries[pivotEntry]->zOffset;
                }

                posX = pivotX + armX;
                posY = pivotY + armY;

                if (!followsFloor && jumpFrame == -1)
                {
                    posZ = 0;
                    zOffset = pivotZ + armZ;
                }

                if (prev.posX != posX || prev.posY != posY)
                {
                    speedX = prev.posX - posX;
                    speedY = prev.posY - posY;
                }

                if (posY == prev.posY && posX == prev.posX)
                    angle = -1;
                else
                    angle = arc_tan2(prev.posY - posY, posX - prev.posX);

                if (angle != -1)
                    heading = angle / HEADING_UNIT;
                break;
            }

            /* the height follows the slope */
            rise = 0;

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

            if (rise != 0)
            {
                posZ += rise;
                zOffset -= rise;
                if (zOffset < 0)
                    zOffset = 0;
            }
        }

        if (jumpRuns)
            step_jump();
    }
}

/* Ends the move once it has arrived: a straight move when its fastest axis is there, a swing at the end of
 * its arc, a timed move after its frames. Ends the jump and the sprite tweens that are done as well. */
void FieldObj::check_move_end()
{
    s32 speedX;
    s32 speedY;
    s32 speedZ;
    u32 mainAxis;

    if (active)
    {
        switch (moveMode)
        {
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

            if (moveLock & mainAxis)
            {
                posX = moveDestX;
                posY = moveDestY;
                if (!followsFloor && jumpFrame == -1)
                    zOffset = moveDestZ - posZ;
                end_move();
            }
            break;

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

        case MOVE_BY_FRAMES:
        case SWING_BY_FRAMES:
            if (moveTime >= moveDuration)
                end_move();
            break;
        }

        if (jumpRuns && jumpFrame == -1)
            end_jump();
    }

    if (visible)
    {
        if (scaleXMode && sprite->scaleX == scaleXTarget)
            scaleXMode = 0;
        if (scaleYMode && sprite->scaleY == scaleYTarget)
            scaleYMode = 0;

        /* FieldObj::tween_stretch_x keeps its target in scaleXTarget. BUG: FieldObj::tween_stretch_y does not do so. */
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
        posX = (posX + (posX & 0x80) * 2) & ~0xFF;
        posY = (posY + (posY & 0x80) * 2) & ~0xFF;

        if (!followsFloor)
        {
            posZ = (posZ + (posZ & 0x80) * 2) & ~0xFF;
            zOffset = (zOffset + (zOffset & 0x80) * 2) & ~0xFF;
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
    s16 now;

    if (relative == 1)
        value += sprite->scaleX;

    scaleXStart = sprite->scaleX;
    scaleXTarget = value;
    now = scaleXStart;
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
    s16 now;

    if (relative == 1)
        value += sprite->scaleY;

    scaleYStart = sprite->scaleY;
    scaleYTarget = value;
    now = scaleYStart;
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
    s16 now;
    s16 goal;

    if (relative == 1)
    {
        s16 offset = value;

        value = offset + sprite->stretchX;
    }

    scaleXStart = sprite->stretchX;
    scaleXTarget = value;
    now = stretchXStart;
    goal = stretchXTarget;
    if (now == goal)
        return false;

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
    s16 now;
    s16 goal;

    if (relative == 1)
    {
        s16 offset = value;

        value = offset + sprite->stretchY;
    }

    stretchYStart = sprite->stretchY;
    stretchYTarget = value;
    now = stretchYStart;
    goal = value;
    if (now == goal)
        return false;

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

/* One frame of all the running tweens of the sprite. */
void FieldObj::step_tweens()
{
    s32 offset;
    s32 target;

    if (visible)
    {
        if (scaleXMode == TWEEN_STEP)
        {
            scaleXCount++;
            sprite->scaleX += scaleXStep;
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

        if (rotationMode == TWEEN_STEP)
        {
            rotationCount++;
            rotationOffset += rotationStep;

            target = rotationTarget;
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
            rotationCount++;
            offset = DIV((rotationTarget - rotationStart) * rotationCount, rotationFrames);
            rotationOffset = offset;
            sprite->rotation = rotationStart + offset;
        }
    }
}

/* Shows animation `index` of an object that is drawn in several directions: index = group * directions +
 * direction (0-3 or 0-7, FieldObj.dirMode). The object turns to that direction; directions that are not
 * drawn are mirrored (gFrameAttrTable). With one direction index is the animation itself. */
void FieldObj::set_dir_anim(s32 index, u32 loadFlags)
{
    u32 groupStart = 0;
    u32 flipped = 0;
    u8 attr;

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
        attr = gFrameAttrTable[(dirMode << 4) + (allDirsDrawn << 3) + index];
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

/* Puts the object one step in front of `src` in the draw order, or one behind it. Without `src` it goes to
 * the very front or back. */
void FieldObj::set_depth_layer(struct FieldObj *src, u32 advance)
{
    struct FieldObjDepthWord *depth = (struct FieldObjDepthWord *)this;

    if (src != NULL)
    {
        depth->layer = src->depthLayer;

        if (advance)
        {
            if (depth->layer < DEPTH_LAYER_FRONT)
                depth->layer++;
        }
        else if (depthLayer != 0)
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

/* Puts back what was there before a temporary change: the state, the sprite of FieldObj::override_table_sprite and
 * the animation in slot 0. */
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
    u16 key = *(gObjLists.palSlots + slot);
    u32 kind = (key >> 10) & 0xF;
    u16 id = key & 0x3FF;
    u32 i;

    spriteExtra = ((kind + 1) << 12) | id;
    sprite->paletteBank = kind;
    sprite->paletteId = id;
    sprite->palMask = 0;

    for (i = 0; i < sprite->paletteCount; i++, slot++)
        sprite->palMask |= 1 << slot;
}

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

        sprite_enlist(sprite);
        sprite->endMode = mode;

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

        shadow = visible;
        sprite_delist(sprite);
    }
}
