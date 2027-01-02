/* A bro on the map: how he differs from the other objects, what he touches, how walls stop him, what his
 * hammer and hand hit, and the shots (fireballs, sparks, water). */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bros.h"
#include "field/field_map_load.h"
#include "field/obj.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "field/room_sprites.h"
#include "field/tile_settle.h"
#include "field/tile_stop.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/emote.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/room.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/water_shot.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#include "data/field/bros/bro/gBroTouchableKinds_refs.inc"

/* What a bro can touch during each action (enum BroAction), for the one in front and the one behind: bits for
 * Bro.meetsChars and the ones after it */
u8 *gBroTouchableKinds[] = {
#include "data/field/bros/bro/gBroTouchableKinds.inc"
};

#include "data/field/bros/bro/gBroDoingByAction_refs.inc"

s8 *gBroDoingByAction[] = {
#include "data/field/bros/bro/gBroDoingByAction.inc"
};

/* [enum GlowPlace][direction]: x, y and depth of the glow at a bro's hand */
u8 gAuxOffsetTable[] = {
#include "data/field/bros/bro/gAuxOffsetTable.inc"
};

#define MEETS_BOARDS 2

u16 gTableCornerMask = 0x953E;

u8 gTableDirClass[] = {
#include "data/field/bros/bro/gTableDirClass.inc"
};

/* The height of the lower part of a sprite, which has a priority of its own (prio1) */
#define LOWER_PART 16

/* The corners of a bro's box, from above */
enum BoxCorner
{
    CORNER_BACK_LEFT = 1,
    CORNER_BACK_RIGHT = 2,
    CORNER_FRONT_LEFT = 4,
    CORNER_FRONT_RIGHT = 8,
    ALL_CORNERS = 15
};

/* Whose box is smaller the higher the other one touches it */
enum Tapers
{
    TAPERS_NONE,
    TAPERS_OTHER,
    TAPERS_BRO
};

/* No ceiling found yet */
#define NO_CEILING 0x00FFFFFF

/* The places along the side he walks against, from the left or from the back */
#define FIRST_PLACE (1 << 0)

#define BEFORE_MIDDLE (1 << 1)
#define BEHIND_MIDDLE (1 << 2)
#define LAST_PLACE    (1 << 3)

/* whether an area overlaps the ground area of an object */
static s32 area_hits_obj(FieldObj *other, s32 left, s32 right, s32 back, s32 front)
{
    s32 width = other->boxWidth;
    s32 objLeft = other->posX - width / 2;
    s32 objFront;

    if (left >= objLeft + width || right <= objLeft)
        return 0;

    objFront = other->posY + other->boxOfsY;
    if (back <= objFront - other->boxDepth || front >= objFront)
        return 0;

    return 1;
}

/* gFrameAttrTable row for eight directions with mirrored ones sharing frames
   (see FieldObj::set_dir_anim): frame in bits 0-6, drawn flipped in bit 7. */
#define FRAME_ATTR_8DIR_MIRRORED 0x20

/* From the animation of a flying shot to that of its splash */
#define SHOT_SPLASH 5

#define MAX_HEIGHT 0xFFFFFF

/* Bro.slowdown by direction and FieldObj.slopeDir */
u8 gFacingTable[] = {
#include "data/field/bros/bro/gFacingTable.inc"
};

/* Per direction: the side that counts as blocked when only the back left, back right, front left or front
 * right corner is (enum BoxCorner) */
u8 gTileFacingDirATable[] = {
#include "data/field/bros/bro/gTileFacingDirATable.inc"
};

u8 gTileFacingDirBTable[] = {
#include "data/field/bros/bro/gTileFacingDirBTable.inc"
};

u8 gTileFacingDirCTable[] = {
#include "data/field/bros/bro/gTileFacingDirCTable.inc"
};

u8 gTileFacingDirDTable[] = {
#include "data/field/bros/bro/gTileFacingDirDTable.inc"
};

/* The areas the hammer and the hand reach, one for enemies and one for other objects: for each direction
 * left, right, back and front, from the bro's position */
s16 gBoxOffsetTable[][32] = {
#include "data/field/bros/bro/gBoxOffsetTable.inc"
};

u8 gDirFrontSides[] = {
#include "data/field/bros/bro/gDirFrontSides.inc"
};

u8 gDirRearSides[] = {
#include "data/field/bros/bro/gDirRearSides.inc"
};

s16 gProbeRows[][8][6] = {
#include "data/field/bros/bro/gProbeRows.inc"
};

u8 gShotProbePoints[] = {
#include "data/field/bros/bro/gShotProbePoints.inc"
};

u16 gAttachedSpriteProtoTable[] = {
#include "data/field/bros/bro/gAttachedSpriteProtoTable.inc"
};

u16 gAttachedSpriteSpeedTable[] = {
#include "data/field/bros/bro/gAttachedSpriteSpeedTable.inc"
};

s16 gAttachedSpriteLimitTable[] = {
#include "data/field/bros/bro/gAttachedSpriteLimitTable.inc"
};

u8 gSpriteFlipTable[] = {
#include "data/field/bros/bro/gSpriteFlipTable.inc"
};

s16 gAttachedSpriteZOffsetTable[] = {
#include "data/field/bros/bro/gAttachedSpriteZOffsetTable.inc"
};

s16 gAttachedSpriteOffsetTable[] = {
#include "data/field/bros/bro/gAttachedSpriteOffsetTable.inc"
};

/* The steps for each of the eight directions of the flight */
s8 gWallSnapCommandTable[] = {
#include "data/field/bros/bro/gWallSnapCommandTable.inc"
};

/* ==========================================================================
 * A bro's state and his sprites
 * ========================================================================== */

/* Constructor of a bro. */
Bro::Bro(s32 def, u32 index) : FieldObj(def, index)
{
    counter = 0;
    contactIndex = -1;
    prevContactIndex = -1;
    blockIndex = -1;
    zoneWidth = 14;
    zoneHeight = 7;

    contactTrigger = 0;
    busy = 0;
    joined = 0;
    queuePos = 0;
    queueing = 0;

    meetsChars = 0;
    meetsBoards = 0;
    meetsBlocks = 0;
    meetsEnemies = 0;
    meetsUnused1 = 0;
    meetsUnused2 = 0;

    alwaysOnScreen = 1;
    usesFinalPriority = 1;
    canTurn = 1;
    attached = NULL;
}

/* Works out what the scripts are told that the bro is doing (enum BroDoing): by his action and by the pair
 * move he is in (`move`). A hammer that has hit something, or was already down, counts as used. */
void Bro::update_doing(u32 move)
{
    s32 doing = gBroDoingByAction[index][action];

    /* the pair move changes what he is doing only in these actions */
    if ((action >= ACTION_STAND && action <= BRO_SWIM) || action == BRO_APPROACH)
    {
        switch (move)
        {
        case PAIR_MOVE_NONE:
            /* coming down from a jump counts as doing nothing */
            if (doing == DOING_JUMP && !rising)
                doing = DOING_NOTHING;

            break;

        case PAIR_MOVE_WATER:
            /* only Mario is full of water */
            if (index == 0)
                doing = DOING_FULL_OF_WATER;

            break;

        case PAIR_MOVE_MINI:
            if (index == 0)
            {
                /* rising from a jump, mini Mario counts as a mini jump */
                if (doing == DOING_JUMP && rising)
                    doing = DOING_MINI_JUMP;
                else
                    doing = DOING_MINI;
            }

            break;

        case PAIR_MOVE_UNDERGROUND:
            /* Luigi under the ground counts as buried */
            if (index == 1)
                doing = DOING_BURIED;

            break;

        case PAIR_MOVE_BARREL:
            /* Luigi in a barrel counts as riding the barrel */
            if (index == 1)
                doing = DOING_BARREL;

            break;

        case PAIR_MOVE_DASH:
        case PAIR_MOVE_SYNC:
        default:
            break;
        }
    }

    /* mini Mario has his own names for the hammer and Firebrand */
    if (index == 0 && move == PAIR_MOVE_MINI)
    {
        if (doing == DOING_HAMMER)
            doing = DOING_MINI_HAMMER;
        else if (doing == DOING_FIREBRAND)
            doing = DOING_MINI_FIREBRAND;
    }

    if (doing == DOING_HAMMER)
    {
        if (prevDoing == DOING_HAMMER_USED || prevContactTool != -1 || prev.action == BRO_HAMMER_STOP_HIGH ||
            prev.action == BRO_HAMMER_STOP_LOW)
        {
            doing = DOING_HAMMER_USED;
        }
    }
    else if (doing == DOING_MINI_HAMMER)
    {
        if (prevDoing == DOING_MINI_HAMMER_USED || prevContactTool != -1 ||
            prev.action == BRO_HAMMER_STOP_HIGH || prev.action == BRO_HAMMER_STOP_LOW)
        {
            doing = DOING_MINI_HAMMER_USED;
        }
    }

    this->doing = doing;
}

/* Keeps what this frame found out about the bro for the next one. */
void Bro::store_previous()
{
    FieldObj::store_previous();
    prevContactIndex = contactIndex;
    prevContactByShot = contactByShot;

    prevContactChild = contactChild;
    prevBlockIndex = blockIndex;
    prevContactTrigger = contactTrigger;
    prevContactTool = contactTool;
    prevSides = sides;

    prevContact = contact;
    prevDoing = doing;
    prevLinkIndex = linkIndex;
    prevSpeedX = speedX;
    prevSpeedY = speedY;

    wasInZone = inZone;
    button->prevBlockReasons = button->blockReasons;
    button->prevBlocked = button->blocked;
    button->blockReasons = 0;
}

/* Places the bro's sprite and the second one attached to him for a camera at (camX, camY). */
void Bro::place_sprite(s16 camX, s16 camY, FieldObj **objs)
{
    if (drawnBelowAll)
    {
        if (visible && !disabled)
        {
            screenX = posX / ONE_PIXEL - camX;
            screenY = (posY - posZ) / ONE_PIXEL - camY - 3;
            sprite->x = screenX + spriteOfsX;
            sprite->y = screenY - zOffset / ONE_PIXEL + 4 + spriteOfsY;
            sprite->depth = DEPTH_LAST;
            screenZ = 0;
        }
    }
    else
    {
        FieldObj::place_sprite(camX, camY, objs);
    }

    if (!attached->hidden && attachedFollows)
    {
        attached->x = sprite->x + attachedX;
        attached->y = sprite->y + attachedY;
        attached->depth = sprite->depth + attachedDepth;
        attached->prio0 = sprite->prio0;
    }
}

/* Creates the bro's two sprites, from what Bro::save_sprite has saved if there is something. */
void Bro::create_sprite(const u16 *ids, const u16 *extras, PaletteFader *table)
{
    FieldObj::create_sprite(ids, extras, table);

    if (attachedSave.valid)
    {
        attached = sprite_new(0, attachedKind, 1, -1, -1, -1, -1);
        sprite_set_anim(attached, attachedSave.anim, -1, NULL, 0);
        sprite_set_anim(attached, attachedSave.anim, attachedSave.frame, NULL, 0);
        sprite_enlist(attached);
        attached->flipX = attachedSave.flipX;
        attached->prio0 = attachedSave.prio0;
        attached->prio1 = attachedSave.prio1;

        attached->endMode = attachedSave.mode;
        attached->animDone = attachedSave.animDone;
        attached->hold = attachedSave.hold;
        attached->frameTime = attachedSave.frameTime;
        attached->animTime = attachedSave.animTime;
        attached->scaleX = attachedSave.scaleX;
        attached->scaleY = attachedSave.scaleY;
        attachedSave.valid = 0;
    }
    else
    {
        attached = sprite_new(0, -1, 1, -1, -1, -1, -1);
    }
}

/* Saves the bro's two sprites, so that Bro::create_sprite can build them again. */
void Bro::save_sprite()
{
    FieldObj::save_sprite();

    if (!attached->hidden)
    {
        attachedSave.flipX = attached->flipX;
        attachedSave.prio0 = attached->prio0;
        attachedSave.prio1 = attached->prio1;
        attachedSave.mode = attached->endMode;
        attachedSave.animDone = attached->animDone;
        attachedSave.hold = attached->hold;

        attachedSave.anim = attached->anim;
        attachedSave.frame = attached->frame;
        attachedSave.frameTime = attached->frameTime;
        attachedSave.animTime = attached->animTime;
        attachedSave.scaleX = attached->scaleX;
        attachedSave.scaleY = attached->scaleY;
        attachedSave.valid = 1;
    }
}

/* ==========================================================================
 * The frames of the bro's body
 * ========================================================================== */

/* Animates the bro and places the sprites that belong to him. */
void Bro::sync_facing(u8 force)
{
    u8 frameIndex;
    u32 flipX;

    /* standing, walking, rising and falling: the frame comes from the animation or from the direction */
    if (action >= ACTION_STAND && action <= ACTION_FALL)
    {
        s32 restart = 0;

        if (!dirMode)
        {
            frameIndex = sprite->anim;
            flipX = 0;
        }
        else
        {
            u8 dirFrame = gFrameAttrTable[dirMode * 16 + allDirsDrawn * 8 + dir];

            frameIndex = dirFrame & 0x7F;
            flipX = dirFrame >> 7;

            /* walking while rising or falling: the default sprite takes frames further on */
            if (defaultSprite && (state == OBJ_STATE_WALK || state == OBJ_STATE_TURN_WALK) &&
                (action == ACTION_RISE || action == ACTION_FALL))
            {
                frameIndex += (action - 1) * 5;
            }
        }

        /* a walk that starts from standing begins its animation again */
        if (action == ACTION_WALK && prev.action == ACTION_STAND &&
            (state == OBJ_STATE_WALK || state == OBJ_STATE_TURN_WALK))
        {
            restart = 1;
        }

        /* the sprite is only changed when its frame or its mirroring changed */
        if (sprite->anim != frameIndex || sprite->flipX != flipX || force)
        {
            sprite_set_anim(sprite, frameIndex, restart, NULL, 0);
            sprite->flipX = flipX;
        }
    }
    else
    {
        /* the technique actions: the frame comes from the direction and from the phase of the technique */
        u8 dirFrame = gFrameAttrTable[dirMode * 16 + allDirsDrawn * 8 + dir];

        frameIndex = dirFrame & 0x7F;
        flipX = dirFrame >> 7;

        /* each phase of a technique has five frames of its own, one for each direction */
        if (leads)
        {
            switch (action)
            {
            /* the hammer swings: high and low */
            case BRO_HAMMER_STOP_HIGH:
            case BRO_HAMMER_HIT_HIGH:
                frameIndex += 10;
                break;

            case BRO_HAMMER_STOP_LOW:
            case BRO_HAMMER_HIT_LOW:
                frameIndex += 5;
                break;

            /* the hand throws and flames have their own row of frames */
            case BRO_HAND_THROW:
            case BRO_HAND_FLAME:
                frameIndex += 5;
                break;

            /* the high jump: the spring and the flight */
            case BRO_HIGH_JUMP_SPRING:
                frameIndex += 20;
                break;

            case BRO_HIGH_JUMP_FLY_UP:
            case BRO_HIGH_JUMP_FLY_DOWN:
                frameIndex += 15;
                break;

            /* the spin, from its ready pose to the whirl */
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

            /* the dig out, and the turns after squashing, burning and zapping */
            case BRO_DIG_OUT_JUMP:
            case BRO_SQUASH_LUIGI_TURN:
            case BRO_SQUASH_MARIO_TURN:
            case BRO_BURN_LUIGI_TURN:
            case BRO_ZAP_MARIO_TURN:
                frameIndex += 5;
                break;

            /* the fall of a dash or of a sync */
            case BRO_DASH_FALL:
            case BRO_SYNC_FALL:
                frameIndex += 10;
                break;

            /* in the barrel and the mini jump: rising or falling by the speed */
            case BRO_BARREL_BREAK:
            case BRO_BARREL_BATTLE:
            case BRO_MINI_JUMP:
                if (defaultSprite && jumpFrame >= 0)
                {
                    if (speedZ > 0)
                        frameIndex += 5;
                    else if (speedZ < 0)
                        frameIndex += 10;
                }

                break;

            case BRO_DASH_CRASH_PAUSE:
                frameIndex += 5;
                break;

            /* surfing: from setting out to shaking the water off */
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
            switch (action)
            {
            /* the throws and flames, when he is not the one who leads */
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

            /* jumps, spins and sprays while going up */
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

            /* the same moves while going down */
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
                /* the mini jump: rising or falling by the speed, as before */
                if (defaultSprite && jumpFrame >= 0)
                {
                    if (speedZ > 0)
                        frameIndex += 5;
                    else if (speedZ < 0)
                        frameIndex += 10;
                }

                break;

            /* the high jump: the spring and the flight */
            case BRO_HIGH_JUMP_SPRING:
            case BRO_HIGH_JUMP_FLY_UP:
            case BRO_HIGH_JUMP_FLY_DOWN:
                frameIndex += 20;
                break;

            /* surfing: setting out, lying down, pushing off, the splash and the pull up */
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

            /* the spin, and the surf shaking the water off */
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

        if (sprite->anim != frameIndex || sprite->flipX != flipX || force)
        {
            sprite_set_anim(sprite, frameIndex, 0, NULL, 0);
            sprite->flipX = flipX;
        }
    }
}

/* Shows sprite `spriteId` as the bro's body, on the palettes it asks for itself. */
void Bro::set_sprite(u16 spriteId)
{
    if (spriteKind != spriteId)
    {
        spriteKind = spriteId;

        if (paletteSlot != NO_PALETTE_SLOT)
        {
            paletteFader->anim_stop(paletteSlot, 0);
            paletteAnim = NO_PALETTE_ANIM;
            paletteSlot = NO_PALETTE_SLOT;
        }

        defaultSprite = spriteKind == BRO_SPRITE_MARIO || spriteKind == BRO_SPRITE_LUIGI ||
                        spriteKind == BRO_SPRITE_MINI_MARIO;
        sprite_change(sprite, 0, spriteKind, 1, -1, -1, -1, -1);
        spriteExtra = (sprite->paletteBank + 1) << 12 | sprite->paletteId;
        restart_anim(1, -1, -1);
    }
}

/* ==========================================================================
 * Standing, walking and swimming
 * ========================================================================== */

/* Standing, walking, rising or coming down, by how the bro moves. Under water, being in the air is swimming:
 * he takes the swimming sprite and gives it back on the ground. */
void Bro::update_action(bool underwater)
{
    /* an inactive or disabled bro keeps his action */
    if (!active)
        return;
    if (disabled)
        return;

    /* in the air: swimming under water, otherwise rising or falling */
    if (jumpFrame >= 0)
    {
        if (underwater && !moveMode && !jumpRuns)
        {
            action = BRO_SWIM;
            u32 spriteId;

            /* Mario and Luigi have their own swimming sprites */
            if (index == 0)
                spriteId = mini ? BRO_SPRITE_MINI_MARIO_SWIM : BRO_SPRITE_MARIO_SWIM;
            else
                spriteId = BRO_SPRITE_LUIGI_SWIM;

            set_sprite(spriteId);
            if (state != OBJ_STATE_TURN_PLAY)
                state = OBJ_STATE_TURN_STILL;
        }
        else if (posZ + zOffset >= prev.posZ + prev.zOffset)
        {
            action = ACTION_RISE;
        }
        else
        {
            action = ACTION_FALL;
        }
    }
    else if (speedX != 0)
    {
        action = ACTION_WALK;
    }
    else if (speedY != 0)
    {
        action = ACTION_WALK;
    }
    else
    {
        action = ACTION_STAND;
    }

    /* a bro who leaves the water gets his ground sprite back */
    if (!underwater)
        return;
    if (moveMode || jumpRuns)
        return;

    if (prev.action != BRO_SWIM)
        return;
    if (action == BRO_SWIM)
        return;

    u32 spriteId;

    if (index == 0)
        spriteId = mini ? BRO_SPRITE_MINI_MARIO : BRO_SPRITE_MARIO;
    else
        spriteId = BRO_SPRITE_LUIGI;

    set_sprite(spriteId);
    state = OBJ_STATE_TURN_WALK;
}

/* A stroke that takes the bro up in the water. */
void Bro::swim_up()
{
    state = OBJ_STATE_TURN_PLAY;

    if (action != BRO_SWIM)
    {
        u32 spriteId;

        if (index == 0)
            spriteId = mini ? BRO_SPRITE_MINI_MARIO_SWIM : BRO_SPRITE_MARIO_SWIM;
        else
            spriteId = BRO_SPRITE_LUIGI_SWIM;

        set_sprite(spriteId);
    }
    else if (sprite->hold)
    {
        restart_anim(1, -1, -1);
    }

    jump_at_speed(defaultJumpSpeed, defaultGravity, -1);
    counter = 1;
    action = BRO_SWIM;
    play_sound(SE_SWIM, -1);
}

/* The bro has his breath back: ends the exhausted pose if he shows it. */
void Bro::end_exhausted()
{
    if ((index == 0 && spriteKind == BRO_SPRITE_MARIO_EXHAUSTED) ||
        (index == 1 && spriteKind == BRO_SPRITE_LUIGI_EXHAUSTED))
    {
        state = OBJ_STATE_TURN_WALK;
        u32 spriteId;

        if (index == 0)
            spriteId = mini ? BRO_SPRITE_MINI_MARIO : BRO_SPRITE_MARIO;
        else
            spriteId = BRO_SPRITE_LUIGI;

        set_sprite(spriteId);
    }

    exhausted = 0;
}

/* ==========================================================================
 * Hammer and hand techniques
 * ========================================================================== */

/* Starts a hammer swing. The sound is the same under water. */
void Bro::swing_hammer(bool underwater)
{
    state = OBJ_STATE_TURN_PLAY;
    u32 spriteId;

    if (index == 0)
        spriteId = mini ? BRO_SPRITE_MINI_MARIO_HAMMER : BRO_SPRITE_MARIO_HAMMER;
    else
        spriteId = BRO_SPRITE_LUIGI_HAMMER;

    set_sprite(spriteId);
    sprite->endMode = ANIM_HOLD_LAST;

    if (!underwater)
        play_sound(SE_HAMMER_SWING, -1);
    else
        play_sound(SE_HAMMER_SWING, -1);

    action = BRO_HAMMER_SWING;
    shadowOnGround = 1;
    queueing = 0;
    hasStruck = 0;
}

/* Mario begins to charge Firebrand or Luigi Thunderhand, with the glow at his hand. */
void Bro::charge_hand()
{
    state = OBJ_STATE_TURN_PLAY;
    u32 spriteId;

    if (index == 0)
        spriteId = mini ? BRO_SPRITE_MINI_MARIO_HAND : BRO_SPRITE_MARIO_HAND;
    else
        spriteId = BRO_SPRITE_LUIGI_HAND;

    set_sprite(spriteId);
    attach_glow(button->actionSet == ACTIONS_MINI ? GLOW_IN_FRONT_MINI : GLOW_IN_FRONT);
    play_sound(index == 0 ? SE_FIRE_CHARGE : SE_THUNDER_SPARK, -1);
    action = BRO_HAND_CHARGE;
    counter = 0;
    queueing = 0;
}

/* Ends Firebrand or Thunderhand: glow and sounds go, the bro stands. */
void Bro::end_hand()
{
    state = OBJ_STATE_TURN_WALK;
    sprite_delist(attached);
    u32 spriteId;

    if (index == 0)
        spriteId = mini ? BRO_SPRITE_MINI_MARIO : BRO_SPRITE_MARIO;
    else
        spriteId = BRO_SPRITE_LUIGI;

    set_sprite(spriteId);
    sound_stop_song(index == 0 ? SE_FIRE_CHARGE : SE_THUNDER_SPARK);
    sound_stop_song(index == 0 ? SE_FIRE_READY : SE_THUNDER_READY);
    action = ACTION_STAND;
}

/* ==========================================================================
 * Glows, debris, signs and stars on the bro
 * ========================================================================== */

/* Shows the glow of Firebrand or Thunderhand at the bro's hand. The place depends on his direction. */
void Bro::attach_glow(u32 place)
{
    u8 *offsets;

    attachedKind = index == 0 ? BRO_SPRITE_FIRE_GLOW : BRO_SPRITE_THUNDER_GLOW;
    sprite_change(attached, 0, attachedKind, 1, -1, -1, -1, -1);
    sprite_set_anim(attached, 0, -1, NULL, 0);
    sprite_enlist(attached);
    offsets = &gAuxOffsetTable[place * 8 * 3];

    attachedFollows = 1;
    attachedX = offsets[dir * 3];
    attachedY = offsets[dir * 3 + 1];
    attachedDepth = offsets[dir * 3 + 2];

    attached->flipX = 0;
    attached->prio0 = sprite->prio0;
    attached->prio1 = sprite->prio1;
    attached->x = attachedX + sprite->x;
    attached->y = attachedY + sprite->y;
    attached->depth = attachedDepth + sprite->depth;
    attached->endMode = ANIM_LOOP;
}

/* Shows the barrel falling apart in front of the bro. */
void Bro::attach_barrel_debris()
{
    attachedKind = BRO_SPRITE_BARREL;
    sprite_change(attached, 0, BRO_SPRITE_BARREL, 1, -1, -1, -1, -1);
    sprite_set_anim(attached, 1, -1, NULL, 0);
    sprite_enlist(attached);

    attachedFollows = 1;
    attachedX = 0;
    attachedY = 0;
    attachedDepth = -4;

    attached->flipX = 0;
    attached->prio0 = sprite->prio0;
    attached->prio1 = sprite->prio1;
    attached->x = sprite->x;
    attached->y = sprite->y;
    attached->depth = sprite->depth;
    attached->endMode = ANIM_VANISH;
}

/* Shows the sign over the bro that something is buried here. */
void Bro::attach_bean_sign()
{
    attachedKind = BRO_SPRITE_BEAN_SIGN;
    sprite_change(attached, 0, BRO_SPRITE_BEAN_SIGN, 1, -1, -1, -1, -1);
    sprite_set_anim(attached, 0, -1, NULL, 0);
    sprite_enlist(attached);

    attachedFollows = 1;
    attachedX = 0;
    attachedY = -16;
    attachedDepth = -4;

    attached->flipX = 0;
    attached->prio0 = sprite->prio0;
    attached->prio1 = sprite->prio1;
    attached->x = attachedX + sprite->x;
    attached->y = attachedY + sprite->y;
    attached->depth = attachedDepth + sprite->depth;
    attached->endMode = ANIM_LOOP;
}

/* Shows an emote above the bro. */
void Bro::attach_sign_unused()
{
    attachedKind = SPRITE_EMOTES;
    sprite_change(attached, 0, SPRITE_EMOTES, 1, -1, -1, -1, -1);
    sprite_set_anim(attached, 0, -1, NULL, 0);
    sprite_enlist(attached);

    attachedFollows = 1;
    attachedX = 0;
    attachedY = -32;
    attachedDepth = -4;

    attached->flipX = 0;
    attached->prio0 = sprite->prio0;
    attached->prio1 = sprite->prio1;
    attached->x = attachedX + sprite->x;
    attached->y = attachedY + sprite->y;
    attached->depth = attachedDepth + sprite->depth;
    attached->endMode = ANIM_LOOP;
}

/* Shows the star of a hit where the bro is; it stays there. */
void Bro::attach_hit_star()
{
    attachedKind = BRO_SPRITE_HIT_STAR;
    sprite_change(attached, 2, BRO_SPRITE_HIT_STAR, 1, -1, -1, -1, -1);
    sprite_set_anim(attached, 2, -1, NULL, 0);
    sprite_enlist(attached);

    attachedFollows = 0;
    attachedX = 0;
    attachedY = 0;
    attachedDepth = 0;

    attached->flipX = 0;
    attached->prio0 = sprite->prio0;
    attached->prio1 = sprite->prio1;
    attached->x = sprite->x;
    attached->y = sprite->y;
    attached->depth = sprite->depth;
    attached->endMode = ANIM_VANISH;
}

/* ==========================================================================
 * Battle hits and action sets
 * ========================================================================== */

/* At the start of a battle: the attached sprite is the star of a hit (animation anim), or the bro himself
 * gets hurt. */
void Bro::show_battle_hit(u32 what, u32 anim)
{
    switch (what)
    {
    case BATTLE_HIT_STAR:
        attachedKind = BRO_SPRITE_HIT_STAR;
        sprite_change(attached, 2, BRO_SPRITE_HIT_STAR, 1, -1, -1, -1, -1);
        sprite_set_anim(attached, anim, -1, NULL, 0);
        sprite_enlist(attached);
        attachedFollows = 0;

        /* the star is not flipped and takes the bro's priority and depth */
        attached->flipX = 0;
        attached->prio0 = sprite->prio0;
        attached->prio1 = sprite->prio1;
        attached->depth = sprite->depth;
        break;

    /* the bro himself is hurt: his sprite is swapped, and the old one is saved */
    case BATTLE_HIT_HURTS:
        FieldObj::save_sprite();
        savedSpriteKind = spriteKind;
        savedDir = dir;
        u32 spriteId;

        /* Mario has a hurt sprite of his own, and a mini one */
        if (index == 0)
            spriteId = mini ? BRO_SPRITE_MINI_MARIO_HURT : BRO_SPRITE_MARIO_HURT;
        else
            spriteId = BRO_SPRITE_LUIGI_HURT;

        set_sprite(spriteId);
        break;
    }
}

/* Changes to another list of actions. The first change remembers the old list and the place in it, for
 * Bro::restore_action_set. */
void Bro::set_action_set(u32 actionSet)
{
    u8 old = button->actionSet;

    if (old != actionSet)
    {
        if (button->savedPos[1] == -1)
        {
            button->nextActionSet = old;
            button->savedPos[1] = button->listPos[!leads];
        }

        button->actionSet = actionSet;
        button->listPos[!leads] = 0;
    }
}

/* ==========================================================================
 * Movement and the table sprite
 * ========================================================================== */

/* Moves the bro by his speed, and up or down if he jumps. */
void Bro::step_motion(FieldObj **entries)
{
    if (active != 0)
    {
        if (moveMode == 0)
        {
            posX += speedX;
            posY += speedY;
        }

        if (!jumpRuns)
            step_jump();
    }
}

/* The same for FieldObj::override_table_sprite. */
void Bro::override_table_sprite(u8 tableIndex)
{
    u32 state = this->state;
    u32 dir = this->dir;

    if (action >= BRO_HAMMER_SWING && action <= BRO_HAMMER_HIT_LOW)
    {
        end_hammer();
    }
    else if (action >= BRO_HAND_CHARGE && action <= BRO_HAND_FLAME)
    {
        end_hand();
    }

    this->state = state;
    this->dir = dir;
    FieldObj::override_table_sprite(tableIndex);
}

/* FieldObj::set_table_sprite for a bro, who puts away the tool he is using. */
void Bro::set_table_sprite(u8 tableIndex)
{
    u32 state = this->state;
    u32 dir = this->dir;

    if (action >= BRO_HAMMER_SWING && action <= BRO_HAMMER_HIT_LOW)
    {
        end_hammer();
    }
    else if (action >= BRO_HAND_CHARGE && action <= BRO_HAND_FLAME)
    {
        end_hand();
    }

    this->state = state;
    this->dir = dir;
    FieldObj::set_table_sprite(tableIndex);
}

/* The bro bends over (Bro::end_exhausted). */
void Bro::start_exhausted()
{
    u32 spriteId;

    state = OBJ_STATE_TURN_PLAY;

    if (index == 0)
        spriteId = BRO_SPRITE_MARIO_EXHAUSTED;
    else
        spriteId = BRO_SPRITE_LUIGI_EXHAUSTED;

    set_sprite(spriteId);
    exhausted = 1;
}

/* Puts the hammer away. */
void Bro::end_hammer()
{
    u32 spriteId;

    state = OBJ_STATE_TURN_WALK;

    if (index == 0)
    {
        if (mini)
            spriteId = BRO_SPRITE_MINI_MARIO;
        else
            spriteId = BRO_SPRITE_MARIO;
    }
    else
    {
        spriteId = BRO_SPRITE_LUIGI;
    }

    set_sprite(spriteId);
    action = ACTION_STAND;
    shadowOnGround = 0;
}

/* Ends talking or looking: the bro's button gets back the actions and the choice it had before. */
void Bro::restore_action_set()
{
    if (button->savedPos[1] != -1)
    {
        button->actionSet = button->nextActionSet;
        button->listPos[!leads] = button->savedPos[1];
        button->savedPos[1] = -1;
    }
}

/* How much the stairs slow the bro down, by his direction. */
void Bro::update_slowdown()
{
    if (jumpFrame == -1 && moveMode == 0)
    {
        u32 slowdown = gFacingTable[(heading >> 5) * 4 + slopeDir];

        this->slowdown = slowdown;
    }
}

/* FieldObj::stop_at_tiles for a bro, who can stand on the corners of tiles during a technique. */
u8 Bro::stop_at_tiles()
{
    u8 stoppedSides = 0;

    if (active && stoppedByTiles && onTileCorners == 0)
    {
        slideX = posX;
        slideY = posY;
        stoppedSides = FieldObj::stop_at_tiles();
    }

    return stoppedSides;
}

/* ==========================================================================
 * Standing on floors and draw order
 * ========================================================================== */

/* Puts the bro on the floor, then works out his height in the draw order: on top of what he stands on, until
 * he is above it. */
void Bro::settle_on_floor(FieldObj **entries, bool cellStep, bool force)
{
    FieldObj *below;
    s32 depth;

    land_on_tiles(cellStep, force);
    below = NULL;

    if (linkIndex != -1)
    {
        below = entries[linkIndex];
        if (posZ >= below->posZ + below->zOffset + below->boxHeight)
        {
            prev.standingOn = -1;
            standingOn = -1;
            linkIndex = -1;
            below = NULL;
        }
    }

    depth = posZ;
    if (below != NULL)
        depth += below->zOffset + below->boxHeight;
    this->depth = depth;
}

/* Brings the object's sprite into the right order with those it covers: both halves take the priority of the
 * one they stand behind or in front of. */
void Bro::sort_among(FieldObj **list, s32 count)
{
    s32 i;

    if (disabled)
        return;
    if (!autoPriority || !visible)
        return;

    /* each object of the list that could cover this bro or be covered by him */
    for (i = 0; i < count; i++, list++)
    {
        FieldObj *other = *list;
        s32 x;
        s32 halfWidth;

        /* only objects that are on and sorted by their position count */
        if (index == other->index)
            continue;
        if (other->disabled)
            continue;
        if (!other->autoPriority || !other->visible)
            continue;

        /* they overlap on the screen, in x and in y */
        x = screenX;
        halfWidth = spriteWidth >> 1;
        if (x - halfWidth >= other->screenX + (other->spriteWidth >> 1))
            continue;
        if (x + halfWidth <= other->screenX - (other->spriteWidth >> 1))
            continue;

        if (sprite->y >= other->sprite->y + other->spriteHeight)
            continue;
        if (sprite->y <= other->sprite->y - other->spriteHeight)
            continue;

        /* in front of or above the other one: the bro is drawn over it */
        if ((posY / ONE_PIXEL >= other->posY / ONE_PIXEL ||
             posZ + zOffset >= other->posZ + other->zOffset + other->boxHeight) &&
            !drawnBelowAll)
        {
            /* the lower half of the sprite takes the order of the other's lower half */
            if (sprite->y - LOWER_PART < other->sprite->y && sprite->prio1 > other->sprite->prio1)
            {
                sprite->prio1 = other->sprite->prio1;
            }

            if (sprite->y - spriteHeight < other->sprite->y - LOWER_PART &&
                sprite->prio0 > other->sprite->prio0)
            {
                sprite->prio0 = other->sprite->prio0;
            }

            if (sprite->y - LOWER_PART > other->sprite->y && sprite->prio0 > other->sprite->prio1)
            {
                sprite->prio0 = other->sprite->prio1;
            }

            if (sprite->y < other->sprite->y && sprite->prio1 > other->sprite->prio0)
            {
                sprite->prio1 = other->sprite->prio0;
            }

            /* on the same depth layer the depth decides as well */
            if (depthLayer == other->depthLayer && sprite->depth >= other->sprite->depth)
                sprite->depth = other->sprite->depth - 1;
        }
        else
        {
            /* otherwise the other object is drawn over the bro, and the same rules run the other way */
            if (other->sprite->y - LOWER_PART < sprite->y && other->sprite->prio1 > sprite->prio1)
            {
                other->sprite->prio1 = sprite->prio1;
                other->updateLevels = 1;
            }

            if (other->sprite->y - other->spriteHeight < sprite->y - LOWER_PART &&
                other->sprite->prio0 > sprite->prio0)
            {
                other->sprite->prio0 = sprite->prio0;
                other->updateLevels = 1;
            }

            if (other->sprite->y - LOWER_PART > sprite->y && other->sprite->prio0 > sprite->prio1)
            {
                other->sprite->prio0 = sprite->prio1;
                other->updateLevels = 1;
            }

            if (other->sprite->y < sprite->y && other->sprite->prio1 > sprite->prio0)
            {
                other->sprite->prio1 = sprite->prio0;
                other->updateLevels = 1;
            }

            if (other->depthLayer == depthLayer && other->sprite->depth >= sprite->depth)
                other->sprite->depth = sprite->depth - 1;
        }
    }
}

/* The number of the link the object stands on (TILE_SECRET), -1 if none. */
s32 FieldObj::link_on_floor()
{
    if (tile->floorSlope == TILE_SECRET || tile->blockShape == TILE_SECRET)
        return tile->layers;

    return -1;
}

/* ==========================================================================
 * Zones and exits of the room
 * ========================================================================== */

/* Finds the first zone the bro is in, in pixels. Zones that only need to be touched grow by the size of his
 * feet. Returns NULL when he is in none. */
RoomZone *Bro::find_zone(RoomZoneTable *table)
{
    s32 x, y, z;
    u16 width;
    s32 depth;
    s32 zoneCount;
    s32 i;
    s32 lastY;
    s32 zoneBottom;
    s32 zoneTop;
    s32 zoneHeight;
    RoomZone *zone;

    /* only an active bro who interacts with zones is looked for */
    if (active && interacts)
    {
        /* the position in pixels, and the height he is at */
        x = posX / ONE_PIXEL;
        y = posY / ONE_PIXEL;
        z = (posZ + zOffset) / ONE_PIXEL;
        width = tileBoxWidth >> 8;
        depth = tileBoxDepth >> 8;

        /* the zones of the room: how many there are and where the first one is */
        zoneCount = table->count;
        zone = (RoomZone *)((u8 *)table - ((table->offset[1] << 8) | table->offset[0]));
        for (i = 0; i < zoneCount; i++, zone++)
        {
            s32 firstX = zone->cellX * 16;
            s32 right = firstX + zone->width * 16;
            s32 lastX = right - 1;
            s32 firstY = zone->cellY * 16;
            s32 bottom = firstY + zone->depth * 16;
            lastY = bottom - 1;
            zoneBottom = (zone->z & ZONE_SIZE_MASK) * 8;
            s32 height = zone->height & ZONE_SIZE_MASK;
            zoneHeight = 255 * 8;

            /* an endless zone goes on up to the top of the room */
            if (height != ZONE_ENDLESS)
                zoneHeight = height * 8;
            zoneTop = zoneBottom + zoneHeight;

            /* a zone that is only touched grows by half his width at each side */
            if ((zone->trigger & 3) == ZONE_TOUCH)
            {
                firstX -= width >> 1;
                lastX += width >> 1;
                firstY -= 1;
                lastY = bottom + (depth - 2);
            }
            else
            {
                /* otherwise he must be well inside: the zone shrinks by a few pixels */
                firstX += 4;
                lastX = right - 5;
                firstY += 7;
            }

            /* outside this zone: try the next one */
            if (x < firstX || x > lastX || y < firstY || y > lastY || z < zoneBottom || z > zoneTop)
                continue;

            /* a zone without height only counts on the ground */
            if (zoneHeight == 0 && zOffset > 0)
                continue;

            return zone;
        }
    }

    return NULL;
}

/* Finds the exit the bro stands in with his whole width, on the floor if `grounded` and facing its way if
 * useDir; offsetX and offsetY get his place in it. (`back` is tested before it is set.) */
RoomExit *Bro::find_exit(RoomExit *exit, s32 *offsetX, s32 *offsetY, bool grounded, bool useDir)
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 left, right;
    s32 back;
    s32 front;
    u8 corners;
    s32 cellZ;
    const u8 *dirs;
    s32 i;
    u32 width;

    /* an exit that needs the floor is not found in the air */
    if (grounded && zOffset != 0)
        return NULL;
    if (exit == NULL)
        return NULL;

    /* his size for the exits: the whole width, from his middle */
    width = zoneWidth;
    left = posX - (width >> 1) * ONE_PIXEL;
    right = left + (width - 1) * ONE_PIXEL;
    if (left < 0 || back < 0)
        return NULL;

    /* his back and front edges */
    back = posY - (zoneHeight - 1) * ONE_PIXEL;
    front = back + (zoneHeight - 1) * ONE_PIXEL;
    corners = 0;

    /* which corners are on the height he is at */
    cellZ = posZ / ONE_CELL;
    map->map_tile_heights(left, back, &floor, &blockBottom, &blockTop, false, stoppedByTiles);
    if (cellZ == floor / ONE_CELL || (blockTop != NO_HEIGHT && cellZ == blockTop / ONE_CELL))
        corners |= CORNER_BACK_LEFT;

    map->map_tile_heights(right, back, &floor, &blockBottom, &blockTop, false, stoppedByTiles);
    if (cellZ == floor / ONE_CELL || (blockTop != NO_HEIGHT && cellZ == blockTop / ONE_CELL))
        corners |= CORNER_BACK_RIGHT;

    map->map_tile_heights(left, front, &floor, &blockBottom, &blockTop, false, stoppedByTiles);
    if (cellZ == floor / ONE_CELL || (blockTop != NO_HEIGHT && cellZ == blockTop / ONE_CELL))
        corners |= CORNER_FRONT_LEFT;

    map->map_tile_heights(right, front, &floor, &blockBottom, &blockTop, false, stoppedByTiles);
    if (cellZ == floor / ONE_CELL || (blockTop != NO_HEIGHT && cellZ == blockTop / ONE_CELL))
        corners |= CORNER_FRONT_RIGHT;

    /* not only two corners across from each other, or three */
    if (((gTableCornerMask >> corners) & 1) == 0)
        return NULL;

    /* the cells he stands on */
    left /= ONE_CELL;
    right /= ONE_CELL;
    back /= ONE_CELL;
    front /= ONE_CELL;

    switch (corners)
    {
    case CORNER_BACK_LEFT:
        right = left;
        front = back;
        break;

    case CORNER_BACK_RIGHT:
        left = right;
        back = front;
        break;

    case CORNER_BACK_LEFT | CORNER_BACK_RIGHT:
        front = back;
        break;

    case CORNER_FRONT_LEFT:
        right = left;
        back = front;
        break;

    case CORNER_BACK_LEFT | CORNER_FRONT_LEFT:
        right = left;
        break;

    case CORNER_FRONT_RIGHT:
        left = right;
        back = front;
        break;

    case CORNER_BACK_RIGHT | CORNER_FRONT_RIGHT:
        left = right;
        break;

    case CORNER_FRONT_LEFT | CORNER_FRONT_RIGHT:
        back = front;
        break;

    case ALL_CORNERS:
        break;
    }

    /* with useDir the exit must lead in one of the three directions next to his */
    if (useDir)
        dirs = &gTableDirClass[dir];

    /* the exits of the room, in order; the last one is marked */
    for (;;)
    {
        /* his whole box is inside this exit, on the same floor */
        if (left >= exit->left && right <= exit->right && back >= exit->top && front <= exit->bottom &&
            onUpperFloor == exit->upperFloor)
        {
            if (useDir)
            {
                u32 exitDir = exit->dir;

                for (i = 0; i < 3; i++)
                {
                    if (dirs[i] == exitDir)
                    {
                        *offsetX = posX - exit->left * ONE_CELL;
                        *offsetY = posY - exit->top * ONE_CELL;
                        return exit;
                    }
                }
            }
            else
            {
                *offsetX = posX - exit->left * ONE_CELL;
                *offsetY = posY - exit->top * ONE_CELL;
                return exit;
            }
        }

        /* not the last exit: look at the next one */
        if (!exit->last)
        {
            exit++;
            continue;
        }

        break;
    }

    return NULL;
}

/* ==========================================================================
 * Pushing and standing on other objects
 * ========================================================================== */

/* Forgets what the bro touches, and looks up what he can touch while he does what he does now. */
void Bro::clear_contacts()
{
    u8 kinds;

    FieldObj::clear_contacts();
    contactIndex = -1;
    contactByShot = 0;
    contactChild = 0;
    sides = 0;
    contact = 0;

    blockIndex = -1;
    contactTrigger = 0;
    contactTool = TOOL_NONE;
    inZone = 0;

    /* a bro in a barrel meets only boards */
    if (onlyMeetsBoards)
        kinds = MEETS_BOARDS;
    else
        kinds = gBroTouchableKinds[leads ^ 1][action];

    /* one bit each for what he meets: characters, boards, blocks, enemies, and two unused kinds */
    meetsChars = kinds % 2;
    kinds >>= 1;
    meetsBoards = kinds % 2;
    kinds >>= 1;
    meetsBlocks = kinds % 2;

    kinds >>= 1;
    meetsEnemies = kinds % 2;
    kinds >>= 1;
    meetsUnused1 = kinds % 2;
    kinds >>= 1;
    meetsUnused2 = kinds % 2;
}

/* FieldObj::resolve_contacts for a bro. Also goes through the bodies of the enemies, and notes who he touches
 * and how. */
void Bro::resolve_contacts(FieldObj **list, s32 count, u8 buried)
{
    s32 boxLeft;
    s32 posY;
    s32 bottom;
    s16 nearestBelow;

    if (!active || disabled)
        return;

    /* nothing stops him here: there are no contacts to work out */
    if (!(stoppedByBros | stoppedByObjs))
        return;

    /* his box now: the left side and the bottom */
    boxLeft = posX - (boxWidth >> 1);
    posY = this->posY;
    bottom = posZ;
    if (zOffset > 0 || (zOffset < 0 && prev.zOffset < 0))
        bottom += zOffset;

    /* how far below him the object is that he would land on */
    nearestBelow = linkIndex != -1 ? posZ + zOffset - (list[linkIndex]->posZ + list[linkIndex]->zOffset) : 0;

    /* without objects that stop him, only the first two entries of the list are looked at */
    s32 remaining = stoppedByObjs ? count : 2;
    FieldObj *other;

    for (; remaining != 0; remaining--, list++)
    {
        other = *list;

        /* not himself; a buried bro only meets objects that stop buried ones */
        if (index != other->index && (buried == 0 || other->stopsBuried))
        {
            s32 bodies = 0;
            Enemy *enemy;

            do
            {
                u8 stopsBro;
                u8 stopsOther;

                /* an object that is on, and does not stand on him, can touch him */
                if (other->active && (!other->disabled || other->index == prev.standingOn) &&
                    other->prev.standingOn != index)
                {
                    /* two bros use their own flags; other objects use the flags for objects */
                    if (other->type == FIELD_OBJ_BRO)
                    {
                        stopsBro = stoppedByBros & other->solidToBros;
                        stopsOther = other->stoppedByBros & solidToBros;
                    }
                    else
                    {
                        stopsBro = stoppedByObjs & other->solidToBros;
                        stopsOther = other->stoppedByBros & solidToObjs;
                    }

                    /* the object stops him: find out whether the boxes overlap */
                    if (stopsBro)
                    {
                        s32 otherWidth, otherDepth, otherOfsY, broWidth, broDepth, broOfsY;
                        s32 otherLeft, otherFront, otherBottom, broLeft, broFront, broBottom;
                        s32 overlapX, overlapY, overlapZ;

                        /* the sides: how far the two boxes overlap in x */
                        otherWidth = other->boxWidth;
                        otherLeft = other->posX - (other->boxWidth >> 1);
                        broWidth = boxWidth;

                        broLeft = boxLeft;
                        if (otherLeft < broLeft)
                            overlapX = otherLeft + otherWidth - broLeft;
                        else
                            overlapX = broLeft + broWidth - otherLeft;

                        if (overlapX <= 0)
                            continue;

                        /* the same in y, from the front edges */
                        otherOfsY = other->boxOfsY;
                        otherDepth = other->boxDepth;
                        otherFront = other->posY + otherOfsY;
                        broOfsY = boxOfsY;
                        broDepth = boxDepth;

                        broFront = posY + broOfsY;
                        if (otherFront > broFront)
                            overlapY = broFront - (otherFront - otherDepth);
                        else
                            overlapY = otherFront - (broFront - broDepth);

                        if (overlapY <= 0)
                            continue;

                        /* the bottoms and tops of the two boxes, in height */
                        broBottom = bottom;
                        s32 z = other->posZ;
                        if (other->zOffset > 0 || (other->zOffset < 0 && other->prev.zOffset < 0))
                            z += other->zOffset;

                        otherBottom = z;

                        /* the object is below him: how far its top reaches into him */
                        if (otherBottom <= broBottom)
                        {
                            overlapZ = otherBottom + other->boxHeight - broBottom;

                            /* the nearest object below him, which he could land on */
                            if (overlapZ <= 0 && otherBottom + other->boxHeight >= posZ &&
                                (linkIndex == -1 || -overlapZ < nearestBelow))
                            {
                                nearestBelow = -overlapZ;
                                linkIndex = other->index;
                            }
                        }
                        else
                        {
                            overlapZ = broBottom + boxHeight - otherBottom;
                        }

                        /* the boxes touch in height: now the side */
                        if (overlapZ >= 0)
                        {
                            s32 broSide, otherSide, contact, otherContact, tapers;
                            s32 prevX, otherPrevX, prevY, otherPrevY;
                            u32 dir;

                            /* above or below: as it was in the last frame */
                            broSide = 0;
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

                            /* he lands on an object that can be stood on */
                            if (other->standable && contact == OBJ_BELOW)
                            {
                                /* when he lands he is put on its top, in whole pixels */
                                if (prev.standingOn != other->index)
                                    zOffset = (zOffset + overlapZ) & ~PIXEL_FRAC_MASK;

                                linkIndex = other->index;
                                standingOn = other->index;
                                nearestBelow = 0;

                                /* landing ends a jump, or resets the jump he was making */
                                if (jumpRuns)
                                    end_jump();
                                else if (jumpFrame >= 0)
                                    reset_jump();
                            }
                            else if (contact == OBJ_ABOVE)
                            {
                                /* the object is above him: he bumps into it from below */
                                if (prev.objContact != OBJ_ABOVE && other->prev.standingOn != index)
                                {
                                    zOffset -= overlapZ;
                                    if (jumpFrame >= 0 && speedZ > 0)
                                        speedZ = -speedZ;
                                }
                            }
                            else
                            {
                                /* beside it. What cannot be stood on tapers off toward its
                                 * top when one of the two comes from above */
                                tapers = TAPERS_NONE;

                                if (!other->standable)
                                {
                                    if (otherBottom <= broBottom && prev.zOffset > 0)
                                    {
                                        otherWidth = DIV(otherWidth * overlapZ, other->boxHeight);
                                        otherLeft = other->posX - otherWidth / 2;
                                        otherDepth = DIV(otherDepth * overlapZ, other->boxHeight);
                                        otherOfsY = DIV(otherOfsY * overlapZ, other->boxHeight);
                                        otherFront = other->posY + otherOfsY;
                                        tapers = TAPERS_OTHER;
                                    }
                                    else if (contact == 0 && broBottom <= otherBottom &&
                                             other->prev.zOffset > 0)
                                    {
                                        broWidth = DIV(broWidth * overlapZ, boxHeight);
                                        broLeft = posX - broWidth / 2;
                                        broDepth = DIV(broDepth * overlapZ, boxHeight);
                                        broOfsY = DIV(broOfsY * overlapZ, boxHeight);
                                        broFront = this->posY + broOfsY;
                                        tapers = TAPERS_BRO;
                                    }

                                    /* the overlap again, with the narrowed box */
                                    if (tapers != TAPERS_NONE)
                                    {
                                        if (otherLeft < broLeft)
                                            overlapX = otherLeft + otherWidth - broLeft;
                                        else
                                            overlapX = broLeft + broWidth - otherLeft;

                                        if (overlapX <= 0)
                                            continue;

                                        if (otherFront > broFront)
                                            overlapY = broFront - (otherFront - otherDepth);
                                        else
                                            overlapY = otherFront - (broFront - broDepth);

                                        if (overlapY <= 0)
                                            continue;
                                    }
                                }

                                /* the side: from where they were in the last frame, or from
                                 * the direction if that was the same place (for left and
                                 * right it is the wrong one) */
                                prevX = prev.posX;
                                otherPrevX = other->prev.posX;

                                prevY = prev.posY;
                                otherPrevY = other->prev.posY;

                                if (prevX == otherPrevX && prevY == otherPrevY)
                                {
                                    /* the side he faces is the side he touches */
                                    dir = this->dir;
                                    if (dir <= DIR8_UP_RIGHT)
                                    {
                                        broSide = OBJ_SIDE_UP;
                                        otherSide = OBJ_SIDE_DOWN;
                                    }
                                    else if (dir <= DIR8_RIGHT)
                                    {
                                        broSide = OBJ_SIDE_LEFT;
                                        otherSide = OBJ_SIDE_RIGHT;
                                    }
                                    else if (dir <= DIR8_DOWN_LEFT)
                                    {
                                        broSide = OBJ_SIDE_DOWN;
                                        otherSide = OBJ_SIDE_UP;
                                    }
                                    else if (dir <= DIR8_LEFT)
                                    {
                                        broSide = OBJ_SIDE_RIGHT;
                                        otherSide = OBJ_SIDE_LEFT;
                                    }
                                    else
                                    {
                                        broSide = OBJ_SIDE_UP;
                                        otherSide = OBJ_SIDE_DOWN;
                                    }
                                }
                                else
                                {
                                    /* the depth and the offset as they were in the last frame */
                                    s32 prevDepth = broDepth;
                                    s32 otherPrevDepth = otherDepth;
                                    s32 prevOfsY = broOfsY;
                                    s32 otherPrevOfsY = otherOfsY;

                                    if (tapers == TAPERS_OTHER)
                                    {
                                        s32 prevBottom = prev.posZ + prev.zOffset;
                                        s32 prevOverlapZ = other->prev.posZ + other->prev.zOffset +
                                                           other->boxHeight - prevBottom;

                                        otherPrevDepth =
                                            DIV(other->boxDepth * prevOverlapZ, other->boxHeight);
                                        otherPrevOfsY = DIV(other->boxOfsY * prevOverlapZ, other->boxHeight);
                                    }
                                    else if (tapers == TAPERS_BRO)
                                    {
                                        s32 prevBottom = prev.posZ + prev.zOffset;
                                        s32 otherPrevBottom = other->prev.posZ + other->prev.zOffset;
                                        s32 prevOverlapZ = prevBottom + boxHeight - otherPrevBottom;

                                        prevDepth = DIV(boxDepth * prevOverlapZ, boxHeight);
                                        prevOfsY = DIV(boxOfsY * prevOverlapZ, boxHeight);
                                    }

                                    /* they overlapped in y last frame: he came from the left or the right */
                                    if (prevY + prevOfsY - prevDepth < otherPrevY + otherPrevOfsY &&
                                        prevY + prevOfsY > otherPrevY + otherPrevOfsY - otherPrevDepth)
                                    {
                                        if (prev.posX < other->prev.posX)
                                        {
                                            broSide = OBJ_SIDE_RIGHT;
                                            otherSide = OBJ_SIDE_LEFT;
                                        }
                                        else
                                        {
                                            broSide = OBJ_SIDE_LEFT;
                                            otherSide = OBJ_SIDE_RIGHT;
                                        }
                                    }
                                    else if (prev.posY > other->prev.posY)
                                    {
                                        broSide = OBJ_SIDE_UP;
                                        otherSide = OBJ_SIDE_DOWN;
                                    }
                                    else
                                    {
                                        broSide = OBJ_SIDE_DOWN;
                                        otherSide = OBJ_SIDE_UP;
                                    }
                                }

                                /* back to the edge of the other */
                                if (broSide == OBJ_SIDE_LEFT)
                                {
                                    if (posX < prev.posX || (tapers == TAPERS_OTHER && prev.zOffset > 0))
                                    {
                                        s32 furthest, stop;

                                        /* how far he may go: past the other, or only back to where he was */
                                        if (stopsOther || (followsFloor && (zOffset > 0 || prev.zOffset > 0)))
                                            furthest = other->posX + ((other->boxWidth + boxWidth) >> 1);
                                        else
                                            furthest = prev.posX;

                                        /* the place where his box touches the other's edge */
                                        stop = other->posX + (otherWidth + broWidth) / 2;
                                        if (stop > furthest)
                                            stop = furthest;
                                        if (stop > posX)
                                            posX = stop;
                                    }
                                }
                                else if (broSide == OBJ_SIDE_RIGHT)
                                {
                                    if (posX > prev.posX || (tapers == TAPERS_OTHER && prev.zOffset > 0))
                                    {
                                        s32 furthest, stop;

                                        if (stopsOther || (followsFloor && (zOffset > 0 || prev.zOffset > 0)))
                                            furthest = other->posX - ((other->boxWidth + boxWidth) >> 1);
                                        else
                                            furthest = prev.posX;

                                        stop = other->posX - (otherWidth + broWidth) / 2;
                                        if (stop < furthest)
                                            stop = furthest;
                                        if (stop < posX)
                                            posX = stop;
                                    }
                                }
                                else if (broSide == OBJ_SIDE_UP)
                                {
                                    if (this->posY < prev.posY ||
                                        (tapers == TAPERS_OTHER && prev.zOffset > 0))
                                    {
                                        s32 furthest, stop;

                                        if (stopsOther || (followsFloor && (zOffset > 0 || prev.zOffset > 0)))
                                            furthest = other->posY + (other->boxOfsY + boxDepth - boxOfsY);
                                        else
                                            furthest = prev.posY;

                                        stop = other->posY + (otherOfsY + broDepth - broOfsY);
                                        if (stop > furthest)
                                            stop = furthest;
                                        if (stop > this->posY)
                                            this->posY = stop;
                                    }
                                }
                                else
                                {
                                    if (this->posY > prev.posY ||
                                        (tapers == TAPERS_OTHER && prev.zOffset > 0))
                                    {
                                        s32 furthest, stop;

                                        if (stopsOther || (followsFloor && (zOffset > 0 || prev.zOffset > 0)))
                                            furthest =
                                                other->posY + (other->boxOfsY - other->boxDepth - boxOfsY);
                                        else
                                            furthest = prev.posY;

                                        stop = other->posY + (otherOfsY - otherDepth - broOfsY);
                                        if (stop < furthest)
                                            stop = furthest;
                                        if (stop < this->posY)
                                            this->posY = stop;
                                    }
                                }
                            }

                            /* what he touches is noted for him and for the object */
                            if (stopsBro)
                            {
                                objSides |= broSide;
                                objContact |= contact;
                                if (touchedIndex == -1)
                                    touchedIndex = other->index;

                                if (other->type == FIELD_OBJ_BRO)
                                    touchedBro = 1;
                                else
                                    touchedObj = 1;
                            }

                            /* the same for the object: it is touched by him */
                            if (stopsOther)
                            {
                                other->objSides |= otherSide;
                                other->objContact |= otherContact;
                                if (touchedIndex == -1)
                                    touchedIndex = other->index;

                                other->touchedBro = 1;
                            }
                        }
                    }
                }

                /* then the body of the enemy */
            } while ((other->type == FIELD_OBJ_ENEMY && (enemy = (Enemy *)other)->body != NULL &&
                      enemy->body->active)
                         ? (other = enemy->body, ++bodies <= 1)
                         : false);
        }
    }

    /* a move that stops at objects ends when he touches one */
    if (objSides && moveMode && moveStopsAtObjs)
    {
        end_move();
        end_jump();
    }
}

/* ==========================================================================
 * What the bro touches and is inside
 * ========================================================================== */

/* The height of the lower side of an object. An offset below zero counts from its second frame on. */
static s32 obj_bottom(FieldObj *obj)
{
    s32 bottom = obj->posZ;
    s32 zOffset = obj->zOffset;

    if (zOffset > 0 || (zOffset < 0 && obj->prev.zOffset < 0))
        bottom += zOffset;

    return bottom;
}

/* How far the two boxes overlap in x; below zero it is the gap between them. Both are given by their left sides. */
static s32 overlap_x(s32 left, s32 width, s32 otherLeft, s32 otherWidth)
{
    if (otherLeft < left)
        return otherLeft + otherWidth - left;

    return left + width - otherLeft;
}

/* The same in y, where the boxes are given by their front sides */
static s32 overlap_y(s32 front, s32 depth, s32 otherFront, s32 otherDepth)
{
    if (otherFront > front)
        return front - (otherFront - otherDepth);

    return otherFront - (front - depth);
}

/* The same in height, from the lower sides */
static s32 overlap_z(s32 bottom, s32 height, s32 otherBottom, s32 otherHeight)
{
    if (otherBottom <= bottom)
        return otherBottom + otherHeight - bottom;

    return bottom + height - otherBottom;
}

/* Works out on which side the bro touches `other` (ObjSides) and whether he is below or above it
 * (enum ObjContact, in bits 4 and 5), keeps both and returns them; 0 when the boxes do not touch. */
u8 Bro::touches_obj(FieldObj *other)
{
    s32 width, depth, height;
    u16 otherWidth, otherDepth, otherHeight;
    s32 otherLeft, left, overlapX, otherFront, front, overlapY, otherBottom, bottom, overlapZ;
    s32 contact, prevBottom, otherPrevX, prevMiddle, otherPrevMiddle, reach;

    /* only an object that is on and can be touched counts */
    if (other->active && !other->disabled && other->touchable != 0)
    {
        width = boxWidth;
        depth = boxDepth;
        height = boxHeight;
        otherWidth = other->boxWidth;
        otherDepth = other->boxDepth;
        otherHeight = other->boxHeight;

        /* how far the two boxes overlap in x */
        otherLeft = other->posX - (otherWidth >> 1);
        left = boxX;
        overlapX = overlap_x(left, width, otherLeft, otherWidth);

        if (overlapX >= 0)
        {
            /* the same in y, from the front edges */
            otherFront = other->posY + other->boxOfsY;
            front = boxY;
            overlapY = overlap_y(front, depth, otherFront, otherDepth);

            if (overlapY >= 0 && (overlapY != 0 || overlapX != 0))
            {
                /* the overlap in height */
                otherBottom = obj_bottom(other);

                bottom = boxZ;
                overlapZ = overlap_z(bottom, height, otherBottom, otherHeight);

                if (overlapZ >= 0)
                {
                    u8 sides = 0;

                    contact = 0;

                    /* standing on it in the last frame: it is below him */
                    if (prev.standingOn == other->index)
                    {
                        contact = OBJ_BELOW;
                    }
                    else if (overlapX > 0 && overlapY > 0)
                    {
                        /* his last height: above the object or below it */
                        prevBottom = prev.posZ + prev.zOffset;
                        if (prevBottom + height <= otherBottom)
                            contact = OBJ_ABOVE;
                        else if (prevBottom >= otherBottom + otherHeight)
                            contact = OBJ_BELOW;
                    }

                    otherPrevX = other->prev.posX;

                    prevMiddle = prev.posY + boxOfsY - depth / 2;
                    otherPrevMiddle = other->prev.posY + other->boxOfsY - (otherDepth >> 1);

                    /* in the same place as before: the side he faces counts */
                    if (prev.posX == otherPrevX && prevMiddle == otherPrevMiddle)
                    {
                        u32 facing = dir;

                        if (facing <= DIR8_UP_RIGHT)
                            sides |= OBJ_SIDE_UP;
                        else if (facing <= DIR8_RIGHT)
                            sides |= OBJ_SIDE_LEFT;
                        else if (facing <= DIR8_DOWN_LEFT)
                            sides |= OBJ_SIDE_DOWN;
                        else if (facing <= DIR8_LEFT)
                            sides |= OBJ_SIDE_RIGHT;
                        else
                            sides |= OBJ_SIDE_UP;
                    }
                    else
                    {
                        /* they moved: the side comes from the middles of the boxes */
                        reach = (depth + otherDepth) >> 1;
                        if (prevMiddle < otherPrevMiddle + reach && prevMiddle > otherPrevMiddle - reach)
                        {
                            if (prev.posX < other->posX)
                                sides |= OBJ_SIDE_RIGHT;
                            else
                                sides |= OBJ_SIDE_LEFT;
                        }
                        else if (prevMiddle > otherFront - depth / 2)
                        {
                            sides |= OBJ_SIDE_UP;
                        }
                        else
                        {
                            sides |= OBJ_SIDE_DOWN;
                        }
                    }

                    /* keep the side and the contact for the scripts, and return them */
                    contactIndex = other->index;
                    this->sides = sides;
                    this->contact = contact;
                    return sides | (contact << 4);
                }
            }
        }
    }

    return 0;
}

/* Is the bro inside the box of `other`, which stops him? */
bool Bro::overlaps_obj(FieldObj *other)
{
    s32 width, depth, height, otherDepth, otherHeight;
    u32 otherWidth;
    s32 otherLeft, left, overlapX, otherFront, front, overlapY, otherBottom, bottom, overlapZ;

    /* an object that is off, or does not stop bros, does not count */
    if (!other->active)
        return false;
    if (other->disabled)
        return false;
    if (!other->solidToBros)
        return false;

    /* what he stands on does not stop him */
    if (standingOn == other->index)
        return false;

    width = boxWidth;
    depth = boxDepth;
    height = boxHeight;
    otherWidth = other->boxWidth;
    otherDepth = other->boxDepth;
    otherHeight = other->boxHeight;

    /* all three overlaps must be positive: in x, in y and in height */
    otherLeft = other->posX - (otherWidth >> 1);
    left = boxX;
    overlapX = overlap_x(left, width, otherLeft, otherWidth);

    if (overlapX <= 0)
        return false;

    otherFront = other->posY + other->boxOfsY;
    front = boxY;
    overlapY = overlap_y(front, depth, otherFront, otherDepth);

    if (overlapY <= 0)
        return false;

    otherBottom = obj_bottom(other);

    bottom = boxZ;
    overlapZ = overlap_z(bottom, height, otherBottom, otherHeight);

    if (overlapZ <= 0)
        return false;

    return true;
}

/* ==========================================================================
 * Standing on tiles, blocks and slopes
 * ========================================================================== */

/* The tile he stands on; one that no one can stand on has no layers */
static void bro_set_tile(Bro *bro, s32 x, s32 y, MapTile *tile)
{
    bro->cellX = x;
    bro->cellY = y;
    bro->tile = tile;

    if (((bro->airborne ^ 1) | bro->climbsInAir) == 0 || tile->layers == 0 ||
        tile->floorSlope == TILE_SECRET || tile->blockShape == TILE_SECRET ||
        tile->kind == TILE_KIND_HAMMER_PASSES)
    {
        bro->layers = 0;
    }
    else
    {
        bro->layers = tile->layers;
    }
}

/* Puts a bro on the highest floor below his box and stops his jump there or at a ceiling, then pushes him out
 * of the tiles his corners are in. With cellStep he is put there even if he has not moved, with `force` also
 * in the air. */
void Bro::land_on_tiles(bool cellStep, bool force)
{
    MapTile *floorTile;
    MapTile *topTile;
    s32 ceiling;
    s32 floorLimit;
    s32 topLimit;
    s32 floorX, floorY;
    s32 topX, topY;
    u8 floorProbe;
    u8 topProbe;

    /* the bro is put on the floor only when he is in play, or when a cell step needs it */
    if (cellStep != 0 || (active && !disabled))
    {
        /* in the air he is put on the floor, or on a block, that is under him */
        if (cellStep == 0 && airborne && !climbsInAir)
        {
            s32 floor;
            s32 blockBottom;
            s32 blockTop;

            /* only when he has moved since the last frame */
            if (posX != prev.posX || posY != prev.posY || posZ != prev.posZ || zOffset != prev.zOffset)
            {
                this->tile =
                    map->map_tile_heights(posX, posY, &floor, &blockBottom, &blockTop, false, stoppedByTiles);
                s32 overBlock = false;
                if (blockTop != NO_HEIGHT && posZ + zOffset >= blockTop)
                    overBlock = true;

                onUpperFloor = overBlock;
                cellX = posX;
                cellY = posY;

                /* on a block he is on its top, otherwise on the floor; what is left over is his offset */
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
        }
        else
        {
            /* he moved, or a cell step asks for it: the tiles under him are looked at again */
            if (posX != prev.posX || posY != prev.posY || posZ != prev.posZ || zOffset != prev.zOffset ||
                cellStep != 0)
            {
                s32 maxStep;
                MapTile *tile;
                s32 floor;
                s32 blockBottom;
                s32 blockTop;

                /* nothing found yet: no block to stand on and no ceiling */
                topTile = NULL;
                ceiling = NO_CEILING;
                s32 bestTop = 0;
                floorProbe = AT_MIDDLE;
                topProbe = AT_MIDDLE;

                /* his bottom and top, now and in the last frame */
                s32 prevBottom = prev.posZ + prev.zOffset;
                s32 prevTop = prevBottom + tileBoxHeight;
                s32 bottom = posZ + zOffset;
                s32 top = bottom + tileBoxHeight;

                /* the floor and the block under the middle of his feet */
                tile =
                    map->map_tile_heights(posX, posY, &floor, &blockBottom, &blockTop, true, stoppedByTiles);
                floorLimit = floor;

                /* on a slope that rises, the floor may be one cell higher */
                if (tile->floorSlope >= TILE_RISES_RIGHT)
                    floorLimit += ONE_CELL;

                /* a block counts only when he may use the upper floor */
                if (usesUpperFloor)
                {
                    topLimit = blockTop;

                    if (blockTop >= 0)
                    {
                        u32 shape = tile->blockShape;

                        /* a block that slopes: its top may be one cell higher */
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

                /* the best floor and block so far: the middle first */
                s32 bestFloor = floor;
                floorX = posX;
                floorY = posY;
                floorTile = tile;

                /* a higher block under the middle becomes the top he may stand on */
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
                tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop, true,
                                             stoppedByTiles);
                if (tile->floorSlope == TILE_RISES_LEFT)
                    floor -= floorBoxWidth >> 1;

                /* a floor at the left edge that is higher and that he can reach */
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

                /* the same for the block at the left edge */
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

                        if (topTile->blockShape - TILE_RISES_RIGHT <= 2)
                            topLimit = bestTop + ONE_CELL;
                    }

                    map->map_tile_heights(posX - (tileBoxWidth >> 1), posY, &floor, &blockBottom, &blockTop,
                                          false, stoppedByTiles);

                    /* the lowest block bottom over his head is the ceiling */
                    if (blockBottom >= 0 && ceiling > blockBottom)
                        ceiling = blockBottom;
                }

                /* the right edge */
                probeX = posX + ((floorBoxWidth >> 1) - ONE_PIXEL);
                probeY = posY;
                tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop, true,
                                             stoppedByTiles);

                /* on a slope the floor at the right edge is lower */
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

                        if (topTile->blockShape - TILE_RISES_RIGHT <= 2)
                            topLimit = bestTop + ONE_CELL;
                    }

                    map->map_tile_heights(posX + ((tileBoxWidth >> 1) - ONE_PIXEL), posY, &floor,
                                          &blockBottom, &blockTop, false, stoppedByTiles);
                    if (blockBottom >= 0 && ceiling > blockBottom)
                        ceiling = blockBottom;
                }

                /* the cell behind him: a slope there changes how the floor is rounded */
                MapTile *backTile =
                    map->tile_at((posX & -ONE_CELL) / ONE_CELL,
                                 ((posY - (floorBoxDepth - ONE_PIXEL)) & -ONE_CELL) / ONE_CELL);

                /* the two back corners */
                s32 leftLayers = 0;
                s32 rightLayers;

                probeX = posX - (floorBoxWidth >> 1);
                probeY = posY - (floorBoxDepth - ONE_PIXEL);
                tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop, true,
                                             stoppedByTiles);

                /* the layers of a tile count, except for a secret tile the hammer passes through */
                if (tile->layers != 0 &&
                    (tile->floorSlope != TILE_SECRET || tile->kind != TILE_KIND_HAMMER_PASSES ||
                     tile->blockShape != TILE_SECRET))
                    leftLayers = tile->layers;

                /* on a slope the floor at this corner is moved by the slope */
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
                        if (backTile->floorSlope != TILE_RISES_RIGHT &&
                            backTile->blockShape != TILE_RISES_RIGHT)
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

                    /* the ceiling at the back left corner */
                    map->map_tile_heights(posX - (tileBoxWidth >> 1), posY - (tileBoxDepth - ONE_PIXEL),
                                          &floor, &blockBottom, &blockTop, false, stoppedByTiles);
                    if (blockBottom >= 0 && ceiling > blockBottom)
                        ceiling = blockBottom;
                }

                /* of two corners on the same layers the left one goes first, except on a slope to the
                 * left */
                rightLayers = 0;
                probeX = posX + ((floorBoxWidth >> 1) - ONE_PIXEL);
                probeY = posY - (floorBoxDepth - ONE_PIXEL);
                tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop, true,
                                             stoppedByTiles);
                if (tile->layers != 0 &&
                    (tile->floorSlope != TILE_SECRET || tile->kind != TILE_KIND_HAMMER_PASSES ||
                     tile->blockShape != TILE_SECRET))
                    rightLayers = tile->layers;

                /* where both back corners have layers, the seam between them moves the floor by a cell */
                s32 seam = 0;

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

                /* the same for the block behind him on the right */
                if (usesUpperFloor)
                {
                    seam = 0;

                    if (tile->blockShape == TILE_RISES_RIGHT)
                    {
                        blockTop -= (floorBoxWidth >> 1) - ONE_PIXEL;
                    }
                    else if (tile->blockShape == TILE_RISES_LEFT)
                    {
                        /* on a slope to the left the top rises by half his width, if that stays in the
                         * same cell */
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

                    map->map_tile_heights(posX + ((tileBoxWidth >> 1) - ONE_PIXEL),
                                          posY - (tileBoxDepth - ONE_PIXEL), &floor, &blockBottom, &blockTop,
                                          false, stoppedByTiles);
                    if (blockBottom >= 0 && ceiling > blockBottom)
                        ceiling = blockBottom;
                }

                /* no block over him: there is no ceiling, so it is zero */
                if (ceiling == NO_CEILING)
                    ceiling = 0;

                /* his height, if nothing stops him */
                s32 height = bottom;
                s32 hitCeiling = false;

                if (height > prevBottom)
                {
                    /* he rises: a ceiling throws him back, a block he comes up through carries him */
                    if (stoppedByTiles && ceiling > 0)
                    {
                        /* his head reaches the ceiling from below: he is stopped under it */
                        if (prevTop < ceiling + 8 * ONE_PIXEL && top > ceiling)
                        {
                            height = ceiling - tileBoxHeight;
                            hitCeiling = true;

                            /* a jump that was rising turns round at the ceiling */
                            if (jumpFrame >= 0 && speedZ > 0)
                                speedZ = -speedZ;
                        }
                        else if (prevTop >= bestTop && bottom < bestTop)
                        {
                            height = bestTop;
                        }
                    }
                }
                else if (height < prevBottom)
                {
                    /* he falls: he comes to rest on what is between his old and his new height */
                    if (bestTop > 0 && prevTop > bestTop && height < bestTop)
                        height = bestTop;
                    else if (bottom < bestFloor)
                        height = bestFloor;
                }

                /* Whether the object stands on the block or on the floor. It climbs a block on its own layers
                 * by one step. */
                s32 climb = 0;
                if (topTile->layers & layers)
                    climb = moveSpeed;

                s32 onBlock = false;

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

                /* he stands on the block: its slope sets the direction and the top */
                if (onBlock)
                {
                    u32 shape = topTile->blockShape;

                    /* a sloped block counts, except the surf slope */
                    if (shape - TILE_RISES_RIGHT <= 2 && topTile->kind != TILE_KIND_SURF_SLOPE)
                    {
                        slopeDir = shape - (TILE_RISES_RIGHT - SLOPE_RISES_RIGHT);

                        /* the top on a slope depends on the corner that found it */
                        switch (topProbe)
                        {
                        case AT_LEFT:
                            /* a slope that rises to the side: the top goes up to the next whole cell */
                            if (topTile->blockShape == TILE_RISES_RIGHT ||
                                topTile->blockShape == TILE_RISES_LEFT)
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
                            if (topTile->blockShape == TILE_RISES_RIGHT ||
                                topTile->blockShape == TILE_RISES_LEFT)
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
                            if (topTile->blockShape == TILE_RISES_RIGHT ||
                                topTile->blockShape == TILE_RISES_LEFT)
                            {
                                tile = map->map_tile_heights(posX, posY - (floorBoxDepth - ONE_PIXEL), &floor,
                                                             &blockBottom, &blockTop, true, stoppedByTiles);

                                /* a tile behind him on the same layers: its floor if that is at the height
                                 * of the top, else its block */
                                if (topTile->layers & tile->layers)
                                {
                                    /* The floor or the block of a tile that belongs to the slope, whichever
                                     * is at its height */
                                    if (floor >= bestTop - ONE_CELL && floor < bestTop + ONE_CELL)
                                        bestTop = floor;
                                    else
                                        bestTop = blockTop;
                                }
                                else
                                {
                                    /* otherwise the top is rounded to the cell */
                                    if (topTile->blockShape == TILE_RISES_LEFT)
                                        bestTop += ONE_CELL - 1;
                                    bestTop &= -ONE_CELL;
                                }
                            }

                            else if (topTile->blockShape == TILE_RISES_BACK)
                            {
                                tile = map->map_tile_heights(posX - (floorBoxWidth >> 1), posY, &floor,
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

                        case AT_BACK_RIGHT:
                            if (topTile->blockShape == TILE_RISES_RIGHT ||
                                topTile->blockShape == TILE_RISES_LEFT)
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
                                tile = map->map_tile_heights(posX + ((floorBoxWidth >> 1) - ONE_PIXEL), posY,
                                                             &floor, &blockBottom, &blockTop, true,
                                                             stoppedByTiles);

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

                    /* how far he is above the top he stands on */
                    s32 aboveFloor = height - bestTop;

                    /* a bro who follows the floor may step up by his speed plus a pixel */
                    if (followsFloor)
                        maxStep = moveSpeed + ONE_PIXEL;
                    else
                        maxStep = 0;

                    /* a small step up counts as standing on the top */
                    if (cellStep == 0 && zOffset <= 0 && aboveFloor <= maxStep &&
                        (stoppedByTiles || (prev.zOffset == 0 && (topTile->layers & layers))))
                    {
                        aboveFloor = 0;
                    }

                    /* a fall as fast as the gap lands him on the top */
                    if (aboveFloor > 0 && zOffset == 0 && -speedZ >= aboveFloor && followsFloor)
                        aboveFloor = 0;

                    /* he stands on the top of the block, the rest is his offset */
                    zOffset = aboveFloor;
                    posZ = bestTop;
                    onUpperFloor = 1;
                    bro_set_tile(this, topX, topY, topTile);
                }
                else
                {
                    /* he stands on the floor; a sloped floor sets the direction */
                    u32 shape = floorTile->floorSlope;

                    if (shape - TILE_RISES_RIGHT <= 2 && floorTile->kind != TILE_KIND_SURF_SLOPE)
                    {
                        slopeDir = shape - (TILE_RISES_RIGHT - SLOPE_RISES_RIGHT);

                        switch (floorProbe)
                        {
                        case AT_LEFT:
                            if (floorTile->floorSlope == TILE_RISES_RIGHT ||
                                floorTile->floorSlope == TILE_RISES_LEFT)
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
                            if (floorTile->floorSlope == TILE_RISES_RIGHT ||
                                floorTile->floorSlope == TILE_RISES_LEFT)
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
                            if (floorTile->floorSlope == TILE_RISES_RIGHT ||
                                floorTile->floorSlope == TILE_RISES_LEFT)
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
                            if (floorTile->floorSlope == TILE_RISES_RIGHT ||
                                floorTile->floorSlope == TILE_RISES_LEFT)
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

                    /* the same on the floor: how far he is above it */
                    s32 aboveFloor = height - bestFloor;

                    if (followsFloor)
                        maxStep = moveSpeed + ONE_PIXEL;
                    else
                        maxStep = 0;

                    if (cellStep == 0 && zOffset <= 0 && aboveFloor <= maxStep &&
                        (stoppedByTiles || (prev.zOffset == 0 && (floorTile->layers & layers))))
                    {
                        aboveFloor = 0;
                    }

                    if (aboveFloor > 0 && zOffset == 0 && -speedZ >= aboveFloor && followsFloor)
                        aboveFloor = 0;
                    zOffset = aboveFloor;
                    posZ = bestFloor;

                    if (bestFloor + aboveFloor < 0)
                    {
                        zOffset = 0;
                        posZ = 0;
                    }

                    onUpperFloor = 0;
                    bro_set_tile(this, floorX, floorY, floorTile);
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
                /* a short drop onto a layered floor: he is set down */
                if (zOffset <= moveSpeed && layers != 0)
                    zOffset = 0;
                else
                    jump_at_speed(0, -1, moveSpeed);
            }
        }
    }

    /* flying into a tile or with `force`: he stands */
    if (cellStep == 0 && (airborne || force) && !climbsInAir && hits_tile())
    {
        posZ += zOffset;
        zOffset = 0;
        jumpFrame = -1;
    }

    /* forced, on a floor he follows, a jump that is still up ends */
    if (force && followsFloor && zOffset > 0 && jumpFrame >= 0)
    {
        zOffset = 0;
        jumpFrame = -1;
    }

    /* on his way down he does not end up with a corner in a tile */
    if (stoppedByTiles)
    {
        /* on the ground in both frames: no corner can be in a tile */
        if (zOffset == 0 && prev.zOffset == 0)
            return;

        /* he is going down: his corners are checked against the tiles */
        if (posZ + zOffset < prev.posZ + prev.zOffset)
        {
            u32 half = tileBoxWidth >> 1;
            s32 left = posX - half;
            s32 right = (posX + (half - ONE_PIXEL) + (ONE_PIXEL - 1)) & -ONE_PIXEL;
            s32 back = posY - (tileBoxDepth - ONE_PIXEL);
            s32 front = (posY + (ONE_PIXEL - 1)) & -ONE_PIXEL;
            s32 z = posZ + zOffset;
            u16 inBlocks;
            u16 slantedBlock;
            u16 onSlopes;
            u8 corners;
            MapTile *backLeft;
            MapTile *backRight;
            MapTile *frontLeft;
            MapTile *frontRight;
            s32 floor;
            s32 blockBottom;
            s32 blockTop;

            if (z < 0)
                z = 0;

            inBlocks = 0;
            slantedBlock = 0;
            onSlopes = 0;
            corners = 0;

            /* the four corners one after the other, back left first */
            backLeft =
                map->map_tile_heights(left, back, &floor, &blockBottom, &blockTop, true, stoppedByTiles);

            /* a slope on a tile with other layers: its floor and top count as the next whole cell */
            if (slopeDir == 0 && !(backLeft->layers & layers))
            {
                if (backLeft->floorSlope >= TILE_RISES_RIGHT)
                    floor = (floor + ONE_CELL) & -ONE_CELL;
                if (backLeft->blockShape - TILE_RISES_RIGHT <= 2)
                    blockTop = (blockTop + ONE_CELL) & -ONE_CELL;
            }

            /* the floor is above his foot: the corner stops him unless he can step up onto it */
            if (z > 0 && z < floor)
            {
                s32 stepUp = 0;

                if (backLeft->layers != 0)
                {
                    if (layers & backLeft->layers)
                        stepUp = ONE_CELL;
                    else if (backLeft->floorSlope == TILE_RISES_LEFT ||
                             backLeft->floorSlope == TILE_RISES_BACK)
                        onSlopes |= CORNER_BACK_LEFT;
                }

                if (floor >= z + stepUp)
                    corners |= CORNER_BACK_LEFT;
            }
            else if (z >= blockBottom && z < blockTop)
            {
                s32 stepUp = 0;

                if (backLeft->layers != 0)
                {
                    if (layers & backLeft->layers)
                        stepUp = ONE_CELL;
                    else if (backLeft->blockShape == TILE_RISES_LEFT ||
                             backLeft->blockShape == TILE_RISES_BACK)
                        onSlopes |= CORNER_BACK_LEFT;
                }
                else if (backLeft->blockShape == BLOCK_BACK_LEFT)
                {
                    slantedBlock = backLeft->blockShape;
                }

                if (blockTop >= z + stepUp)
                {
                    corners |= CORNER_BACK_LEFT;
                    inBlocks |= CORNER_BACK_LEFT;
                }
            }

            /* a slanted block at this corner: the other corners are not looked at */
            if (slantedBlock == 0)
            {
                backRight =
                    map->map_tile_heights(right, back, &floor, &blockBottom, &blockTop, true, stoppedByTiles);
                if (slopeDir == 0 && !(backRight->layers & layers))
                {
                    if (backRight->floorSlope >= TILE_RISES_RIGHT)
                        floor = (floor + ONE_CELL) & -ONE_CELL;
                    if (backRight->blockShape - TILE_RISES_RIGHT <= 2)
                        blockTop = (blockTop + ONE_CELL) & -ONE_CELL;
                }

                if (z > 0 && z < floor)
                {
                    s32 stepUp = 0;

                    if (backRight->layers != 0)
                    {
                        if (layers & backRight->layers)
                            stepUp = ONE_CELL;
                        else if (backRight->floorSlope == TILE_RISES_RIGHT ||
                                 backRight->floorSlope == TILE_RISES_BACK)
                            onSlopes |= CORNER_BACK_RIGHT;
                    }

                    if (floor >= z + stepUp)
                        corners |= CORNER_BACK_RIGHT;
                }
                else if (z >= blockBottom && z < blockTop)
                {
                    s32 stepUp = 0;

                    if (backRight->layers != 0)
                    {
                        if (layers & backRight->layers)
                            stepUp = ONE_CELL;
                        else if (backRight->blockShape == TILE_RISES_RIGHT ||
                                 backRight->blockShape == TILE_RISES_BACK)
                            onSlopes |= CORNER_BACK_RIGHT;
                    }
                    else if (backRight->blockShape == BLOCK_BACK_RIGHT)
                    {
                        slantedBlock = backRight->blockShape;
                    }

                    if (blockTop >= z + stepUp)
                    {
                        corners |= CORNER_BACK_RIGHT;
                        inBlocks |= CORNER_BACK_RIGHT;
                    }
                }

                if (slantedBlock == 0)
                {
                    frontLeft = map->map_tile_heights(left, front, &floor, &blockBottom, &blockTop, true,
                                                      stoppedByTiles);
                    if (slopeDir == 0 && !(frontLeft->layers & layers))
                    {
                        if (frontLeft->floorSlope >= TILE_RISES_RIGHT)
                            floor = (floor + ONE_CELL) & -ONE_CELL;
                        if (frontLeft->blockShape - TILE_RISES_RIGHT <= 2)
                            blockTop = (blockTop + ONE_CELL) & -ONE_CELL;
                    }

                    if (z > 0 && z < floor)
                    {
                        s32 stepUp = 0;

                        if (frontLeft->layers != 0)
                        {
                            if (layers & frontLeft->layers)
                                stepUp = ONE_CELL;
                            else if (frontLeft->floorSlope == TILE_RISES_LEFT ||
                                     frontLeft->floorSlope == TILE_RISES_BACK)
                                onSlopes |= CORNER_FRONT_LEFT;
                        }

                        if (floor >= z + stepUp)
                            corners |= CORNER_FRONT_LEFT;
                    }
                    else if (z >= blockBottom && z < blockTop)
                    {
                        s32 stepUp = 0;

                        if (frontLeft->layers != 0)
                        {
                            if (layers & frontLeft->layers)
                                stepUp = ONE_CELL;
                            else if (frontLeft->blockShape == TILE_RISES_LEFT ||
                                     frontLeft->blockShape == TILE_RISES_BACK)
                                onSlopes |= CORNER_FRONT_LEFT;
                        }
                        else if (frontLeft->blockShape == BLOCK_FRONT_LEFT)
                        {
                            slantedBlock = frontLeft->blockShape;
                        }

                        if (blockTop >= z + stepUp)
                        {
                            corners |= CORNER_FRONT_LEFT;
                            inBlocks |= CORNER_FRONT_LEFT;
                        }
                    }

                    if (slantedBlock == 0)
                    {
                        frontRight = map->map_tile_heights(right, front, &floor, &blockBottom, &blockTop,
                                                           true, stoppedByTiles);
                        if (slopeDir == 0 && !(frontRight->layers & layers))
                        {
                            if (frontRight->floorSlope >= TILE_RISES_RIGHT)
                                floor = (floor + ONE_CELL) & -ONE_CELL;
                            if (frontRight->blockShape - TILE_RISES_RIGHT <= 2)
                                blockTop = (blockTop + ONE_CELL) & -ONE_CELL;
                        }

                        if (z > 0 && z < floor)
                        {
                            s32 stepUp = 0;

                            if (frontRight->layers != 0)
                            {
                                if (layers & frontRight->layers)
                                    stepUp = ONE_CELL;
                                else if (frontRight->floorSlope == TILE_RISES_RIGHT ||
                                         frontRight->floorSlope == TILE_RISES_BACK)
                                    onSlopes |= CORNER_FRONT_RIGHT;
                            }

                            if (floor >= z + stepUp)
                                corners |= CORNER_FRONT_RIGHT;
                        }
                        else if (z >= blockBottom && z < blockTop)
                        {
                            s32 stepUp = 0;

                            if (frontRight->layers != 0)
                            {
                                if (layers & frontRight->layers)
                                    stepUp = ONE_CELL;
                                else if (frontRight->blockShape == TILE_RISES_RIGHT ||
                                         frontRight->blockShape == TILE_RISES_BACK)
                                    onSlopes |= CORNER_FRONT_RIGHT;
                            }
                            else if (frontRight->blockShape == BLOCK_FRONT_RIGHT)
                            {
                                slantedBlock = frontRight->blockShape;
                            }

                            if (blockTop >= z + stepUp)
                            {
                                corners |= CORNER_FRONT_RIGHT;
                                inBlocks |= CORNER_FRONT_RIGHT;
                            }
                        }
                    }
                }
            }

            /* a corner is in a tile: work out which sides are blocked */
            if (corners != 0)
            {
                /* two corners of a side: that side is blocked; with only one it depends on the way he goes */
                u8 blockedSides = 0;

                if ((corners & CORNER_BACK_LEFT) == CORNER_BACK_LEFT &&
                    (corners & CORNER_BACK_RIGHT) == CORNER_BACK_RIGHT)
                {
                    blockedSides = OBJ_SIDE_UP;
                }
                else if ((corners & CORNER_FRONT_LEFT) == CORNER_FRONT_LEFT &&
                         (corners & CORNER_FRONT_RIGHT) == CORNER_FRONT_RIGHT)
                {
                    blockedSides = OBJ_SIDE_DOWN;
                }

                if ((corners & CORNER_BACK_LEFT) == CORNER_BACK_LEFT &&
                    (corners & CORNER_FRONT_LEFT) == CORNER_FRONT_LEFT)
                {
                    blockedSides |= OBJ_SIDE_LEFT;
                }
                else if ((corners & CORNER_BACK_RIGHT) == CORNER_BACK_RIGHT &&
                         (corners & CORNER_FRONT_RIGHT) == CORNER_FRONT_RIGHT)
                {
                    blockedSides |= OBJ_SIDE_RIGHT;
                }

                /* no whole side is blocked: the single corners decide, those on a slope do not count */
                if (blockedSides == 0)
                {
                    corners &= ~onSlopes;
                    if (corners & CORNER_BACK_LEFT)
                        blockedSides = gTileFacingDirATable[heading >> 5];
                    if (corners & CORNER_BACK_RIGHT)
                        blockedSides = gTileFacingDirBTable[heading >> 5];
                    if (corners & CORNER_FRONT_LEFT)
                        blockedSides = gTileFacingDirCTable[heading >> 5];
                    if (corners & CORNER_FRONT_RIGHT)
                        blockedSides = gTileFacingDirDTable[heading >> 5];
                }

                /* to the border of the cell, the middle of one that is half solid, or the slant */
                if (blockedSides & OBJ_SIDE_UP)
                {
                    s32 y = (back + ONE_CELL) & -ONE_CELL;

                    /* on a half block the edge lies half a cell in; on a slanted block it follows the
                     * slant */
                    if (((inBlocks & CORNER_BACK_LEFT) && backLeft->blockShape == BLOCK_BACK_HALF) ||
                        ((inBlocks & CORNER_BACK_RIGHT) && backRight->blockShape == BLOCK_BACK_HALF))
                    {
                        y -= ONE_CELL / 2;
                    }
                    else if ((inBlocks & CORNER_BACK_LEFT) && backLeft->blockShape == BLOCK_BACK_LEFT)
                    {
                        y -= left & (ONE_CELL - 1);
                    }
                    else if ((inBlocks & CORNER_BACK_RIGHT) && backRight->blockShape == BLOCK_BACK_RIGHT)
                    {
                        y -= ONE_CELL - (right & (ONE_CELL - 1));
                    }

                    /* he is moved back to the edge, with his box touching it */
                    posY = y + (tileBoxDepth - ONE_PIXEL);
                }
                else if (blockedSides & OBJ_SIDE_DOWN)
                {
                    s32 y = front & -ONE_CELL;

                    if (((inBlocks & CORNER_FRONT_LEFT) && frontLeft->blockShape == BLOCK_FRONT_HALF) ||
                        ((inBlocks & CORNER_FRONT_RIGHT) && frontRight->blockShape == BLOCK_FRONT_HALF))
                    {
                        y += ONE_CELL / 2;
                    }
                    else if ((inBlocks & CORNER_FRONT_LEFT) && frontLeft->blockShape == BLOCK_FRONT_LEFT)
                    {
                        y += left & (ONE_CELL - 1);
                    }
                    else if ((inBlocks & CORNER_FRONT_RIGHT) && frontRight->blockShape == BLOCK_FRONT_RIGHT)
                    {
                        y += ONE_CELL - (right & (ONE_CELL - 1));
                    }

                    posY = y - ONE_PIXEL;
                }

                /* the left and the right side are put against the tile the same way */
                if (blockedSides & OBJ_SIDE_LEFT)
                {
                    s32 x = (left + ONE_CELL) & -ONE_CELL;

                    if (((inBlocks & CORNER_BACK_LEFT) && backLeft->blockShape == BLOCK_LEFT_HALF) ||
                        ((inBlocks & CORNER_FRONT_LEFT) && frontLeft->blockShape == BLOCK_LEFT_HALF))
                    {
                        x -= ONE_CELL / 2;
                    }
                    else if ((inBlocks & CORNER_BACK_LEFT) && backLeft->blockShape == BLOCK_BACK_LEFT)
                    {
                        x -= back & (ONE_CELL - 1);
                    }
                    else if ((inBlocks & CORNER_FRONT_LEFT) && frontLeft->blockShape == BLOCK_FRONT_LEFT)
                    {
                        x -= ONE_CELL - (front & (ONE_CELL - 1));
                    }

                    posX = x + (tileBoxWidth >> 1);
                }
                else if (blockedSides & OBJ_SIDE_RIGHT)
                {
                    s32 x = right & -ONE_CELL;

                    if (((inBlocks & CORNER_BACK_RIGHT) && backRight->blockShape == BLOCK_RIGHT_HALF) ||
                        ((inBlocks & CORNER_FRONT_RIGHT) && frontRight->blockShape == BLOCK_RIGHT_HALF))
                    {
                        x += ONE_CELL / 2;
                    }
                    else if ((inBlocks & CORNER_BACK_RIGHT) && backRight->blockShape == BLOCK_BACK_RIGHT)
                    {
                        x += back & (ONE_CELL - 1);
                    }
                    else if ((inBlocks & CORNER_FRONT_RIGHT) && frontRight->blockShape == BLOCK_FRONT_RIGHT)
                    {
                        x += ONE_CELL - (front & (ONE_CELL - 1));
                    }

                    posX = x - (tileBoxWidth >> 1);
                }

                /* the corners in a tile are kept in tileSides */
                tileSides |= corners;
            }
        }
    }
}

/* ==========================================================================
 * Walls, corners and narrow passages
 * ========================================================================== */

/* Is mini Mario in a passage only he fits through? */
bool Bro::in_mini_passage()
{
    if (index != 0)
        return false;
    if (!mini)
        return false;

    if (map->tile_at(prev.posX / ONE_CELL, prev.posY / ONE_CELL)->kind == TILE_KIND_MINI_PASSAGE)
    {
        return true;
    }

    if ((map->tile_at(prev.posX / ONE_CELL, (prev.posY - tileBoxDepth) / ONE_CELL))->kind !=
        TILE_KIND_MINI_PASSAGE)
    {
        return false;
    }

    return true;
}

/* Is one of the bro's four corners inside a tile? */
bool Bro::hits_tile()
{
    u32 width = tileBoxWidth;
    s32 left = posX - (width >> 1);
    s32 right = left + (width - ONE_PIXEL);
    s32 back = posY - (tileBoxDepth - ONE_PIXEL);
    s32 front = posY;
    s32 bottom = posZ + zOffset;
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 top;

    /* the bottom of the box is never below the ground */
    if (bottom < 0)
        bottom = 0;
    top = tileBoxHeight + bottom;
    map->map_tile_heights(left, back, &floor, &blockBottom, &blockTop, true, true);

    /* a floor above the bottom, or a block at his height, is a hit */
    if (bottom < floor)
        return 1;
    if (bottom < blockTop && top >= blockBottom)
        return 1;

    /* the same for the right back corner */
    map->map_tile_heights(right, back, &floor, &blockBottom, &blockTop, true, true);
    if (bottom < floor)
        return 1;
    if (bottom < blockTop && top >= blockBottom)
        return 1;

    map->map_tile_heights(left, front, &floor, &blockBottom, &blockTop, true, true);
    if (bottom < floor)
        return 1;
    if (bottom < blockTop && top >= blockBottom)
        return 1;

    map->map_tile_heights(right, front, &floor, &blockBottom, &blockTop, true, true);
    if (bottom < floor)
        return 1;
    if (bottom < blockTop && top >= blockBottom)
        return 1;

    return false;
}

/* A bro who walks straight against a corner that only stops one edge of him is moved a pixel or two around
 * it. Returns the direction of that, -1 if there is none. */
s32 Bro::slip_around_corner()
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    u8 stopped;
    s32 bottom;
    s32 top;
    s32 aheadX;
    s32 frontY;
    s32 posX;

    if (tileSides != 0 && prev.objSides == 0 && (speedX == 0 || speedY == 0))
    {
        s32 rightX;
        s32 aheadY;
        s32 i;
        u8 side;

        /* only one side may be blocked */
        u8 sideCount = 0;

        for (side = 1, i = 4; i != 0; side <<= 1, i--)
        {
            if ((tileSides & side) && ++sideCount == 2)
                break;
        }

        /* not exactly one blocked side: nothing to slip around */
        if (sideCount != 1)
            return -1;

        stopped = 0;

        /* the height of his box, bottom and top */
        bottom = posZ + zOffset;
        top = tileBoxHeight + bottom;

        /* walking sideways: the corners are checked at his front and back */
        if (speedX != 0)
        {
            if (slideY != posY)
                return -1;

            /* the edge he walks toward */
            if (speedX < 0)
            {
                aheadX = slideX - (tileBoxWidth >> 1);
            }
            else
            {
                s32 x = slideX - ONE_PIXEL;

                aheadX = (x + (tileBoxWidth >> 1) + (ONE_PIXEL - 1)) & -ONE_PIXEL;
            }

            /* the rows at his back and at his front, one pixel further on */
            s32 y = slideY;
            y += ONE_PIXEL;
            s32 backY = y - tileBoxDepth;
            frontY = ((y + (ONE_PIXEL - 1)) & -ONE_PIXEL) - ONE_PIXEL;

            /* the back row: stopped by the floor there, or by a block he would bump into */
            map->map_tile_heights(aheadX, backY, &floor, &blockBottom, &blockTop, true, stoppedByTiles);
            if (bottom < floor || (blockBottom >= 0 && top > blockBottom && bottom < blockTop) ||
                (airborne && bottom > floor && bottom != blockTop))
                stopped = FIRST_PLACE;

            /* the same for the front row */
            map->map_tile_heights(aheadX, frontY, &floor, &blockBottom, &blockTop, true, stoppedByTiles);
            if (bottom < floor || (blockBottom >= 0 && top > blockBottom && bottom < blockTop) ||
                (airborne && bottom > floor && bottom != blockTop))
                stopped |= LAST_PLACE;

            /* only the back row is blocked: he is moved one pixel toward the front */
            if (stopped == FIRST_PLACE)
            {
                posY = (posY + ONE_PIXEL) & -ONE_PIXEL;
                return DIR8_DOWN;
            }

            if (stopped != LAST_PLACE)
                return -1;

            /* only the front row is blocked: he is moved back a pixel */
            posY = ((posY + (ONE_PIXEL - 1)) & -ONE_PIXEL) - ONE_PIXEL;
            return DIR8_UP;
        }

        /* walking up or down: the corners are checked on the left and the right */
        if (speedY == 0)
            return -1;
        if (slideX != this->posX)
            return -1;

        /* the row he walks into */
        if (speedY > 0)
            aheadY = posY + ONE_PIXEL;
        else
            aheadY = posY - tileBoxDepth;

        /* the left edge, the middle and the right edge of his box */
        u32 width = tileBoxWidth;
        s32 x = this->posX - (width >> 1);
        posX = this->posX;
        rightX = (x + width + (ONE_PIXEL - 1)) & -ONE_PIXEL;

        map->map_tile_heights(x, aheadY, &floor, &blockBottom, &blockTop, true, stoppedByTiles);
        if (bottom < floor || (blockBottom >= 0 && top > blockBottom && bottom < blockTop) ||
            (airborne && bottom > floor && bottom != blockTop))
            stopped = FIRST_PLACE;

        map->map_tile_heights(posX - ONE_PIXEL, aheadY, &floor, &blockBottom, &blockTop, true,
                              stoppedByTiles);
        if (bottom < floor || (blockBottom >= 0 && top > blockBottom && bottom < blockTop) ||
            (airborne && bottom > floor && bottom != blockTop))
            stopped |= BEFORE_MIDDLE;

        map->map_tile_heights(posX, aheadY, &floor, &blockBottom, &blockTop, true, stoppedByTiles);
        if (bottom < floor || (blockBottom >= 0 && top > blockBottom && bottom < blockTop) ||
            (airborne && bottom > floor && bottom != blockTop))
            stopped |= BEHIND_MIDDLE;

        map->map_tile_heights(rightX, aheadY, &floor, &blockBottom, &blockTop, true, stoppedByTiles);
        if (bottom < floor || (blockBottom >= 0 && top > blockBottom && bottom < blockTop) ||
            (airborne && bottom > floor && bottom != blockTop))
            stopped |= LAST_PLACE;

        /* only the left edge is blocked: he moves right, onto the two-pixel grid */
        if (stopped == FIRST_PLACE)
        {
            this->posX = (this->posX + 2 * ONE_PIXEL) & -2 * ONE_PIXEL;
            return DIR8_RIGHT;
        }

        if (stopped != LAST_PLACE)
            return -1;

        /* only the right edge is blocked: he moves left */
        this->posX = (this->posX - ONE_PIXEL) & -2 * ONE_PIXEL;
        return DIR8_LEFT;
    }

    return -1;
}

/* ==========================================================================
 * What the hammer and hand hit
 * ========================================================================== */

/* Looks for an object that the bro's hammer or hand reaches, in front of him or, for enemies, a
 * little further. The hammer only hits while its sprite comes down. Returns 1 when it is stopped by the
 * object. */
bool Bro::tool_hits_obj(u32 tool, FieldObj **list, u32 count)
{
    s32 reachTop, reachBottom;
    s32 enemyLeft;
    s32 objLeft;
    s32 enemyRight;
    s32 objRight;
    s32 enemyBack;
    s32 objBack;
    s32 enemyFront;
    s32 objFront;

    /* only the hand hits in every frame; the hammer hits in frames 3 and 4 */
    if (tool != TOOL_HAND && (!mini || sprite->frame < 3 || sprite->frame > 4) &&
        (sprite->frame < 3 || sprite->frame > 4))
        return false;

    /* the hammer's reach depends on its frame; mini Mario has a shorter one */
    if (tool == TOOL_HAMMER)
    {
        if (mini)
        {
            switch (sprite->frame)
            {
            case 3:
                reachTop = 24 * ONE_PIXEL;
                reachBottom = ONE_PIXEL;
                break;

            case 4:
                reachTop = 16 * ONE_PIXEL;
                reachBottom = 0;
                break;
            }
        }
        else
        {
            switch (sprite->frame)
            {
            case 3:
                reachTop = 40 * ONE_PIXEL;
                reachBottom = 16 * ONE_PIXEL;
                break;

            case 4:
                reachTop = 16 * ONE_PIXEL;
                reachBottom = 0;
                break;
            }
        }
    }
    else if (mini)
    {
        reachTop = 16 * ONE_PIXEL;
        reachBottom = ONE_PIXEL;
    }
    else
    {
        reachTop = 32 * ONE_PIXEL;
        reachBottom = ONE_PIXEL;
    }

    /* the reach boxes of the tool in front of him: for enemies, and for other objects */
    enemyLeft = posX + gBoxOffsetTable[tool * 2][this->dir * 4];
    enemyRight = posX + gBoxOffsetTable[tool * 2][this->dir * 4 + 1];
    enemyBack = posY + gBoxOffsetTable[tool * 2][this->dir * 4 + 2];
    enemyFront = posY + gBoxOffsetTable[tool * 2][this->dir * 4 + 3];

    objLeft = posX + gBoxOffsetTable[tool * 2 + 1][this->dir * 4];
    objRight = posX + gBoxOffsetTable[tool * 2 + 1][this->dir * 4 + 1];
    objBack = posY + gBoxOffsetTable[tool * 2 + 1][this->dir * 4 + 2];
    objFront = posY + gBoxOffsetTable[tool * 2 + 1][this->dir * 4 + 3];

    s32 broZ = posZ + zOffset;
    reachTop += broZ;
    reachBottom += broZ;

    /* each object of the list; an enemy has a second part */
    for (s32 remaining = count; remaining != 0; remaining--, list++)
    {
        FieldObj *other = *list;
        s32 part = 0;

        while (1)
        {
            /* an object that is on, is not himself and can be hit, or stops him */
            if (other->index != index && other->active && !other->disabled &&
                other->type != FIELD_OBJ_SCREEN && (other->solidToBros || other->touchable))
            {
                /* enemies are hit in their own box, other objects in theirs */
                if (other->type == FIELD_OBJ_ENEMY
                        ? area_hits_obj(other, enemyLeft, enemyRight, enemyBack, enemyFront)
                        : area_hits_obj(other, objLeft, objRight, objBack, objFront))
                {
                    /* the tool must reach the height of the object */
                    s32 otherZ = other->posZ + other->zOffset;

                    if (reachBottom < otherZ + other->boxHeight && reachTop > otherZ)
                    {
                        /* the object stops him: his front side is blocked */
                        if (stoppedByObjs &
                            (tool == TOOL_HAMMER ? other->savedSolidToBros : other->solidToBros))
                        {
                            objSides |= gDirFrontSides[this->dir];
                        }

                        /* the object is blocked on its rear side */
                        if (other->stoppedByBros & solidToObjs)
                            (*list)->objSides |= gDirRearSides[this->dir];

                        /* a bro who interacts with things notes the first contact */
                        if (interacts)
                        {
                            u8 stopped = stoppedByObjs;
                            u8 touchable = other->touchable;

                            /* the first thing the tool touches is noted as the contact, with its part */
                            if ((stopped & touchable) && sides == 0)
                            {
                                contactIndex = other->index;
                                contactChild = part;
                                sides = gDirFrontSides[this->dir];
                                contactTool = tool;
                            }
                        }

                        /* a solid object stops the tool: the hit is found, the search ends */
                        if (tool == TOOL_HAMMER ? other->savedSolidToBros : other->solidToBros)
                            return true;
                    }
                }
            }

            /* the second part of an enemy */
            if (other->type != FIELD_OBJ_ENEMY)
                break;

            Enemy *enemy = (Enemy *)other;
            if (enemy->body == NULL || !enemy->body->active)
                break;

            other = enemy->body;
            if (++part > 1)
                break;
        }
    }

    return false;
}

/* Does the bro's hammer or hand hit a wall? The hammer passes some tiles (TILE_KIND_HAMMER_PASSES), by their
 * layers. */
bool Bro::tool_hits_tile(u32 tool)
{
    const s16 *offsets;
    s32 reachTop, reachBottom;
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    u32 i;
    MapTile *tile;

    if (tool != TOOL_HAND && (!mini || sprite->frame < 3 || sprite->frame > 4) &&
        (sprite->frame < 3 || sprite->frame > 4))
        return false;

    /* the probe points of this tool in this direction */
    offsets = gProbeRows[tool][dir];

    /* the reach depends on the hammer's frame, as for objects */
    if (tool == TOOL_HAMMER)
    {
        if (mini)
        {
            switch (sprite->frame)
            {
            case 3:
                reachTop = 24 * ONE_PIXEL;
                reachBottom = ONE_PIXEL;
                break;

            case 4:
                reachTop = 16 * ONE_PIXEL;
                reachBottom = 0;
                break;
            }
        }
        else
        {
            switch (sprite->frame)
            {
            case 3:
                reachTop = 40 * ONE_PIXEL;
                reachBottom = 16 * ONE_PIXEL;
                break;

            case 4:
                reachTop = 16 * ONE_PIXEL;
                reachBottom = 0;
                break;
            }
        }
    }
    else if (mini)
    {
        reachTop = 16 * ONE_PIXEL;
        reachBottom = ONE_PIXEL;
    }
    else
    {
        reachTop = 32 * ONE_PIXEL;
        reachBottom = ONE_PIXEL;
    }

    /* the reach is measured from his height */
    reachTop += posZ;
    reachBottom += posZ;

    /* nine points of the tool, from the probe table */
    for (i = 0; i <= 8; i++)
    {
        s32 x = posX + offsets[gShotProbePoints[i * 2]];
        s32 y = posY + offsets[gShotProbePoints[i * 2 + 1]];

        tile = map->map_tile_heights(x, y, &floor, &blockBottom, &blockTop, true, stoppedByTiles);

        /* the floor is in reach: a wall, unless the hammer passes through that tile */
        if (reachBottom <= floor)
        {
            if (tool != TOOL_HAMMER || tile->kind != TILE_KIND_HAMMER_PASSES || !(tile->layers & 1))
                return true;
        }
        else if (blockBottom >= 0 && reachBottom <= blockTop && reachTop > blockBottom &&
                 (!(tile->openTop & stoppedByTiles) || tile->floor + tile->height + tile->top != 0) &&
                 (tool != TOOL_HAMMER || tile->kind != TILE_KIND_HAMMER_PASSES || !(tile->layers & 2)))
        {
            return true;
        }
    }

    return false;
}

/* ==========================================================================
 * A buried bro and what is above him
 * ========================================================================== */

/* Looks for something above the buried bro. He cannot come out there unless it allows it. */
void Bro::scan_objs_above(FieldObj **list, s32 count)
{
    s32 left = posX - (boxWidth >> 1);
    s32 front = posY + boxOfsY;
    FieldObj *found = NULL;
    s32 i;
    s32 overlapRight;
    s32 overlapY;

    /* looks through the objects: the first one over him that is in reach is the one */
    for (i = 0; i < count; i++, list++)
    {
        FieldObj *other = *list;
        s32 part = 0;

        while (1)
        {
            /* only objects that are on and can be touched count */
            if (other->active && other->touchable)
            {
                u16 otherWidth = other->boxWidth;
                u16 otherDepth = other->boxDepth;
                u16 width = boxWidth;
                u16 depth = boxDepth;

                s32 overlapLeft = otherWidth;
                overlapLeft = other->posX - (overlapLeft >> 1);

                /* the overlap in x with his box */
                if (overlapLeft < left)
                {
                    overlapRight = overlapLeft + otherWidth;
                    overlapLeft = left;
                }
                else
                {
                    overlapRight = left + width;
                }

                /* they overlap in x; now the overlap in y, from the front edges */
                if (overlapRight - overlapLeft > 0)
                {
                    s32 otherFront = other->posY + other->boxOfsY;

                    overlapY = overlap_y(front, depth, otherFront, otherDepth);

                    if (overlapY > 0)
                    {
                        /* how far the object's bottom is above his bottom */
                        s32 above = other->posZ + other->zOffset - posZ;

                        /* a solid object counts up to 40 pixels above him, any other only when it is not
                         * above */
                        if (other->solidToBros ? above <= 40 * ONE_PIXEL : above <= 0)
                        {
                            /* this object is the one over him */
                            blockIndex = other->index;
                            found = other;

                            /* an object with a trigger beyond touching is the contact for the scripts */
                            if (other->trigger > TRIGGER_TOUCHING)
                            {
                                contactIndex = other->index;
                                contactChild = part;
                            }

                            break;
                        }
                    }
                }
            }

            /* the second part of an enemy */
            if (other->type != FIELD_OBJ_ENEMY)
                break;

            other = ((Enemy *)other)->body;
            if (other == NULL || !other->active)
                break;
            if (++part > 1)
                break;
        }
    }

    /* the bro gets back his own actions */
    restore_action_set();

    /* an object that does not allow actions blocks the jump button */
    if (found != NULL && !found->allowsActions)
        button->blockReasons |= BLOCK_JUMP;
}

/* ==========================================================================
 * Water shots: start and flight
 * ========================================================================== */

/* Gives the shot a new sprite after a menu or battle, an empty one while it is not active. The sprite's
 * colors use palette slot 12; the animation goes by the direction. */
void WaterShot::create_sprite()
{
    u16 paletteSlots;
    u32 spriteId;
    u32 anim;
    u32 flipped;
    u8 attr;

    if (!active)
    {
        sprite = sprite_new(0, -1, 1, -1, -1, -1, -1);
        return;
    }

    /* the sprite is the one of the tool that made the shot */
    spriteId = gAttachedSpriteProtoTable[kind - TOOL_SPRAY];
    obj_palettes_load(0, PALETTES_WATER, 0, 0, 0, &paletteSlots, 12);
    sprite = sprite_new(0, spriteId, 1, -1, -1, -1, -1);
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + dir];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    sprite_enlist(sprite);

    /* the animation can start at a later frame; a frame past the end wraps */
    if (startFrame != 0)
    {
        s32 frame = startFrame;

        while (frame >= sprite->frameCount)
            frame -= sprite->frameCount;
        sprite_set_anim(sprite, anim, frame, NULL, 0);
    }

    sprite->flipX = flipped;
}

/* Starts a shot of the given kind from the bro src, in the direction the bro faces. */
void WaterShot::start(u32 kind, Bro *bro, s32 frame)
{
    Sprite *sprite;
    const u8 *shape;
    u32 spriteId;
    u32 anim;
    u32 flipped;
    u8 attr;
    s32 x, y;

    /* the kind of the shot picks its sprite, its speed and its range */
    this->kind = kind;
    kind -= TOOL_SPRAY;
    spriteId = gAttachedSpriteProtoTable[kind];
    sprite_change(this->sprite, 0, spriteId, 1, -1, -1, -1, -1);
    sprite = this->sprite;

    /* it flies in the direction the bro faces */
    dir = bro->dir;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + dir];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    sprite_enlist(this->sprite);

    /* the shot may start in the middle of its animation */
    if (frame != 0)
    {
        startFrame = frame;
        while (frame >= this->sprite->frameCount)
            frame -= this->sprite->frameCount;
        sprite_set_anim(this->sprite, anim, frame, NULL, 0);
    }

    this->sprite->flipX = flipped;

    /* it starts at the bro, a little above the ground */
    posX = prevX = x = bro->posX;
    posY = prevY = y = bro->posY;
    posZ = prevZ = bro->posZ;
    zOffset = prevZOffset = bro->zOffset + gAttachedSpriteZOffsetTable[kind];

    /* the sizes of its box and of its tile box, from the sprite's shape */
    shape = &gSpriteSizes0[this->sprite->spriteId * SIZE_ROW_LENGTH];
    boxWidth = ((((shape[0] >> 3) << 1) & 0x3F) + 2) * ONE_PIXEL;
    boxHeight = ((((shape[0] << 3) | (shape[1] >> 5)) & 0x3F) + 1) * ONE_PIXEL;
    boxDepth = ((((shape[1] << 1) | (shape[2] >> 7)) & 0x3F) + 1) * ONE_PIXEL;
    tileBoxWidth = ((((shape[2] >> 2) << 1) & 0x3F) + 2) * ONE_PIXEL;
    tileBoxHeight = ((((shape[2] << 4) | (shape[3] >> 4)) & 0x3F) + 1) * ONE_PIXEL;
    tileBoxDepth = ((((shape[3] << 2) | (shape[4] >> 6)) & 0x3F) + 1) * ONE_PIXEL;

    /* the speed, split into x and y by the direction */
    speed = gAttachedSpriteSpeedTable[kind];
    speedX = (s16)speed * gDirectionStepVectors[dir * 2] / ONE_PIXEL;
    speedY = (s16)speed * gDirectionStepVectors[dir * 2 + 1] / ONE_PIXEL;
    range = gAttachedSpriteLimitTable[kind] * ONE_PIXEL;

    /* the shot starts in front of the bro, by the offset of its kind and direction */
    posX = x + gAttachedSpriteOffsetTable[kind * 16 + dir * 2];
    posY = y + gAttachedSpriteOffsetTable[kind * 16 + dir * 2 + 1];

    /* the depth layer depends on the direction he faces */
    depthLayer = (dir >= DIR8_DOWN_RIGHT && dir <= DIR8_DOWN_LEFT) ? 13 : 14;

    map = bro->map;

    /* whether the shot stops at walls comes from its kind */
    solid = gSpriteFlipTable[kind];
    active = 1;
    traveled = 0;
    objSides = 0;
    tileSides = 0;
    owner = bro;
}

/* One frame of a shot. Animation n + 5 is the splash of animation n; when it has ended the shot is no longer
 * active. Kind 4 splashes at once, the others fly until they hit something or reach their range. */
void WaterShot::step(FieldObj **list, u32 count)
{
    s32 frame;

    if (active)
    {
        /* the splash is done: the shot goes inactive once its sprite is hidden */
        if (sprite->anim >= SHOT_SPLASH)
        {
            if (sprite->hidden)
                active = 0;
        }
        else if (kind == TOOL_SPIT_ALL)
        {
            /* this kind splashes at once, where it is */
            sprite_set_anim(sprite, sprite->anim + SHOT_SPLASH, 0, NULL, 0);
            resolve_contacts(list, count);
        }
        else
        {
            posX += speedX;
            posY += speedY;

            /* the flight is counted; past its range the shot ends */
            traveled += speed;
            if (traveled > range)
            {
                end();
            }
            else
            {
                resolve_contacts(list, count);

                /* a wall or an object stops it: it splashes */
                if (stop_at_tiles() != 0 || objSides != 0)
                {
                    sprite_set_anim(sprite, sprite->anim + SHOT_SPLASH, 0, NULL, 0);

                    if (startFrame != 0)
                    {
                        frame = startFrame;
                        while (frame >= sprite->frameCount)
                            frame -= sprite->frameCount;
                        sprite_set_anim(sprite, sprite->anim, frame, NULL, 0);
                    }

                    sprite->endMode = ANIM_VANISH;
                }

                /* it is put on the ground it has reached */
                settle_on_tiles();
            }
        }
    }
}

/* ==========================================================================
 * Water shots: priority, zones and contacts
 * ========================================================================== */

/* Takes the priority of the shot's sprite from the map, as FieldObj::update_priority does. */
void WaterShot::update_priority()
{
    s32 x = posX / ONE_CELL;
    s32 y = posY / ONE_CELL;
    MapTile *tile = map->tile_at(x, y);
    s32 i;
    s32 last;
    s32 lastRow;
    s32 prio;
    s32 tilePrio;

    /* on the upper floor the tile's top priority is used */
    if (onUpperFloor)
    {
        prio = tile->prioTop;
    }
    else
    {
        prio = tile->prio;

        /* the tiles the shot covers along x: from 8 pixels left to 7 pixels right */
        i = (posX - 8 * ONE_PIXEL) / ONE_CELL;
        last = (posX + 7 * ONE_PIXEL) / ONE_CELL;
        for (; i <= last; i++)
        {
            tile = map->tile_at(i, y);

            /* only tiles with no top count */
            if (tile->top == 0)
            {
                if (tile->prio > prio)
                {
                    prio = tile->prio;
                    x = i;
                    if (tile->prioFinal)
                        break;
                }
            }
        }

        /* the cells behind the shot, up to its height, can lower the priority */
        y = posY / ONE_CELL;
        lastRow = (posY - zOffset) / ONE_CELL - 1;

        do
        {
            y--;
            tile = map->tile_at(x, y);
            tilePrio = tile->prio;
            if (prio > tilePrio)
                prio = tilePrio;
            if (y <= lastRow)
                break;
        } while (1);
    }

    sprite->prio0 = prio;
}

/* Returns the first zone that contains a shot of kind TOOL_SPIT_ALL, or NULL. A zone without a height only
 * counts when the shot is on the ground. */
RoomZone *WaterShot::find_zone(RoomZoneTable *table)
{
    s32 pointX, pointY, pointZ;
    u16 width;
    s32 depth;
    s32 zoneCount;
    s32 i;
    s32 front;
    s32 bottom;
    s32 top;
    s32 height;
    RoomZone *zone;

    /* only an active shot of kind TOOL_SPIT_ALL is looked for */
    if (active && kind == TOOL_SPIT_ALL)
    {
        pointX = posX / ONE_PIXEL;
        pointY = posY / ONE_PIXEL;
        pointZ = (posZ + zOffset) / ONE_PIXEL;
        width = tileBoxWidth / ONE_PIXEL;
        depth = tileBoxDepth / ONE_PIXEL;

        /* the zones of the room, as listed in the table */
        zoneCount = table->count;
        zone = (RoomZone *)((u8 *)table - ((table->offset[1] << 8) | table->offset[0]));
        for (i = 0; i < zoneCount; i++, zone++)
        {
            s32 left = zone->cellX * 16;
            s32 rightEnd = left + zone->width * 16;
            s32 right = rightEnd - 1;
            s32 back = zone->cellY * 16;
            s32 frontEnd = back + zone->depth * 16;
            front = frontEnd - 1;
            bottom = (zone->z & ZONE_SIZE_MASK) << 3;
            s32 eighths = zone->height & ZONE_SIZE_MASK;
            height = 255 * 8;

            /* an endless zone goes on up to the top */
            if (eighths != ZONE_ENDLESS)
                height = eighths << 3;
            top = bottom + height;

            /* a zone that is only touched grows by half the shot's width at each side */
            if ((zone->trigger & 3) == ZONE_TOUCH)
            {
                left -= width >> 1;
                right += width >> 1;
                back -= 1;
                front = frontEnd + (depth - 2);
            }
            else
            {
                /* otherwise the zone shrinks by a few pixels, as for the bro */
                left += 4;
                right = rightEnd - 5;
                back += 7;
            }

            /* outside this zone: try the next one */
            if (pointX < left || pointX > right || pointY < back || pointY > front || pointZ < bottom ||
                pointZ > top)
            {
                continue;
            }

            /* a zone without height only counts on the ground */
            if (height == 0 && zOffset != 0)
                continue;

            return zone;
        }
    }

    return NULL;
}

/* Stops the shot at the first object it hits; one that puts up a script gets it as the leading bro's
 * touch. */
void WaterShot::resolve_contacts(FieldObj **list, s32 count)
{
    FieldObj *other;
    s32 left;
    s32 front;
    s32 bottom;
    s32 i;
    s32 part;
    s32 otherWidth, otherHeight;
    s32 shotHeight;

    left = posX - (boxWidth >> 1);
    front = posY;
    bottom = posZ + zOffset;

    /* each object of the list; an enemy has a body as its second part */
    for (i = 0; i < count; i++, list++)
    {
        other = *list;

        /* the object itself, then its body: two parts */
        for (part = 0; part <= 1; part++)
        {
            /* not the bro who shot it, and only objects that are on */
            if (owner->index != other->index && other->active && !other->disabled)
            {
                s32 shotWidth;
                s32 shotDepth;

                otherWidth = other->boxWidth;
                s32 otherDepth = other->boxDepth;
                otherHeight = other->boxHeight;
                shotWidth = boxWidth;
                shotDepth = boxDepth;
                shotHeight = boxHeight;

                /* the overlap in x, then in y, then in height */
                s32 otherLeft = other->posX - otherWidth / 2;
                s32 overlapX;

                if (otherLeft < left)
                    overlapX = otherLeft + otherWidth - left;
                else
                    overlapX = left + shotWidth - otherLeft;

                if (overlapX > 0)
                {
                    s32 overlapY;
                    s32 otherFront = other->posY;

                    if (otherFront > front)
                        overlapY = front - (otherFront - otherDepth);
                    else
                        overlapY = otherFront - (front - shotDepth);

                    if (overlapY > 0)
                    {
                        s32 otherBottom = other->posZ + other->zOffset;
                        s32 overlapZ;

                        /* the object is below the shot: how far its top reaches into it */
                        if (otherBottom <= bottom)
                            overlapZ = otherBottom + otherHeight - bottom;
                        else
                            overlapZ = bottom + shotHeight - otherBottom;

                        /* they touch: now the side */
                        if (overlapZ > 0)
                        {
                            s32 otherPrevX;
                            u8 otherSide;
                            u8 side;

                            /* the side, from where both were in the last frame */
                            otherPrevX = other->prev.posX;
                            s32 prevMiddle = prevY - (shotDepth / 2);

                            s32 otherPrevMiddle = other->prev.posY - (otherDepth / 2);
                            s32 prevX = this->prevX;

                            /* in the same place as before: the side comes from the direction */
                            if (prevX == otherPrevX && prevMiddle == otherPrevMiddle)
                            {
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
                                /* they are in line: the side is left or right */
                                if (prevMiddle < otherPrevMiddle + (shotDepth + otherDepth) / 2 &&
                                    prevMiddle > otherPrevMiddle - (shotDepth + otherDepth) / 2)
                                {
                                    if (prevX < other->posX)
                                    {
                                        side = OBJ_SIDE_RIGHT;
                                        otherSide = OBJ_SIDE_LEFT;

                                        /* a solid object stops the shot at its edge */
                                        if (other->solidToBros && solid)
                                        {
                                            posX = other->posX - ((boxWidth + other->boxWidth) / 2);
                                        }
                                    }
                                    else
                                    {
                                        side = OBJ_SIDE_LEFT;
                                        otherSide = OBJ_SIDE_RIGHT;

                                        if (other->solidToBros && solid)
                                        {
                                            posX = other->posX + ((boxWidth + other->boxWidth) / 2);
                                        }
                                    }
                                }
                                else if (prevMiddle > otherFront - (shotDepth / 2))
                                {
                                    side = OBJ_SIDE_UP;
                                    otherSide = OBJ_SIDE_DOWN;
                                    if (other->solidToBros && solid)
                                        posY = other->posY + boxDepth;
                                }
                                else
                                {
                                    side = OBJ_SIDE_DOWN;
                                    otherSide = OBJ_SIDE_UP;
                                    if (other->solidToBros && solid)
                                        posY = other->posY - other->boxDepth;
                                }
                            }

                            /* a solid object: the sides are kept for it and for the shot */
                            if (other->solidToBros && solid)
                            {
                                objSides |= side;
                                other->objSides |= otherSide;
                            }

                            /* the bro who shot gets the first object as his contact */
                            if (owner->sides == 0 || !owner->contactByShot)
                            {
                                owner->contactByShot = 1;
                                owner->contactIndex = other->index;
                                owner->contactChild = part;
                                owner->sides |= side;
                                owner->contactTool = kind;
                            }
                        }
                    }
                }
            }

            /* the second part: an enemy's body */
            if (other->type != FIELD_OBJ_ENEMY)
                break;

            Enemy *enemy = (Enemy *)other;
            if (enemy->body == NULL || !enemy->body->active)
                break;

            other = enemy->body;
        }
    }
}

/* ==========================================================================
 * Water shots: walls and sliding
 * ========================================================================== */

/* Stops the shot at the walls it has flown into since the last frame, or lets it slide along slanted corners,
 * and notes the sides in tileSides, which it returns. It works like FieldObj::stop_at_tiles. */
u8 WaterShot::stop_at_tiles()
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 prevLeft, prevRight;
    s32 prevBack;
    s32 prevFront;
    s32 prevTop;
    s32 left, right;
    s32 back;
    s32 front;

    /* a shot that is not solid is never stopped by walls */
    if (!this->solid)
        return tileSides;

    /* the box of the shot in the last frame and now */
    prevLeft = prevX - tileBoxWidth / 2;
    prevRight = prevLeft + tileBoxWidth;
    prevBack = prevY - (tileBoxDepth - ONE_PIXEL);
    prevFront = prevY + ONE_PIXEL;
    prevTop = prevZ + prevZOffset + tileBoxHeight;
    left = posX - tileBoxWidth / 2;
    right = left + tileBoxWidth;
    back = posY - (tileBoxDepth - ONE_PIXEL);
    front = back + tileBoxDepth;

    s32 bottom = posZ + zOffset;
    s32 top = bottom + tileBoxHeight;
    s32 dir = this->dir;

    /* the first pass looks at blocks; the second also stops it at floors above it */
    for (s32 pass = 0; pass < 2; pass++)
    {
        /* the steps to check for its direction: sides, then corners */
        const s8 *steps = &gWallSnapCommandTable[dir * 4];

        do
        {
            s32 stopX = posX;
            s32 stopY = posY;
            s32 stopped = 0;
            s32 step = *steps++;

            /* the corner steps run only in the second pass, and only when no side was hit */
            if (step > STEP_RIGHT && (pass == 0 || tileSides != 0))
                break;

            switch (step)
            {
            /* toward the back: the row of cells behind the shot, from its left to its right */
            case STEP_BACK:
            {
                s32 i = prevLeft / ONE_CELL;
                s32 row = prevBack / ONE_CELL - pass;
                s32 last = (prevRight - ONE_PIXEL) / ONE_CELL;

                for (; i <= last; i++)
                {
                    s32 blockLeft, blockRight;
                    s32 blockFront;
                    s32 solid;
                    MapTile *tile = tile_heights(i, row, &floor, &blockBottom, &blockTop);

                    /* a floor over its height stops it at the edge of the row */
                    if (pass && (floor > prevZ && floor > bottom) && (row + 1) * ONE_CELL > back)
                    {
                        stopY = (row + 1) * ONE_CELL + (tileBoxDepth - ONE_PIXEL);
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_UP;
                        break;
                    }

                    /* the first pass only takes tiles with a block */
                    if (!pass && tile->blockShape < BLOCK_BACK_HALF)
                        continue;
                    if (blockBottom < 0 || blockBottom >= top || blockTop <= bottom ||
                        blockBottom >= prevZ + prevZOffset + tileBoxHeight || blockTop <= prevZ)
                        continue;

                    /* the block's edges in this cell */
                    blockLeft = i * ONE_CELL;
                    blockRight = (i + 1) * ONE_CELL;
                    blockFront = (row + 1) * ONE_CELL;

                    /* a block slanted at the back left corner: the shot slides along its slant */
                    if (tile->blockShape == BLOCK_BACK_LEFT && i == prevLeft / ONE_CELL)
                    {
                        if (blockFront - back - (left - blockLeft) > 0)
                        {
                            s32 inX = left - blockLeft;
                            s32 blockBack = blockFront - ONE_CELL;
                            s32 inY = back - blockBack;

                            stopX = (inX + (ONE_CELL - inX - inY) / 2 + blockLeft + tileBoxWidth / 2) &
                                    ~PIXEL_FRAC_MASK;
                            stopY =
                                (inY + (ONE_CELL - inY - inX) / 2 + blockBack + (tileBoxDepth - ONE_PIXEL)) &
                                ~PIXEL_FRAC_MASK;
                            stopped = STOPPED_X | STOPPED_Y;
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

                            stopX = (inY + (inX - inY) / 2 + blockLeft - tileBoxWidth / 2) & ~PIXEL_FRAC_MASK;
                            stopY = (inX + (inY - inX) / 2 + blockBack + (tileBoxDepth - ONE_PIXEL)) &
                                    ~PIXEL_FRAC_MASK;
                            stopped = STOPPED_X | STOPPED_Y;
                            tileSides |= OBJ_SIDE_UP;
                        }
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;

                        /* a half block covers only half of its cell */
                        switch (tile->blockShape)
                        {
                        case BLOCK_BACK_HALF:
                            blockFront -= ONE_CELL / 2;
                            break;

                        case BLOCK_RIGHT_HALF:
                            blockLeft += ONE_CELL / 2;
                            break;

                        case BLOCK_LEFT_HALF:
                            blockRight -= ONE_CELL / 2;
                            solid = true;

                            /* fallthrough */

                        case BLOCK_FRONT_HALF:
                        default:
                            if (!solid)
                                continue;
                        }

                        /* the block is in its way: the shot stops against it */
                        if (((blockLeft < prevRight && blockRight > left) ||
                             (blockRight > prevLeft && blockLeft < right)) &&
                            blockFront <= prevBack && blockFront > back)
                        {
                            stopY = blockFront + (tileBoxDepth - ONE_PIXEL);
                            stopped |= STOPPED_Y;
                            tileSides |= OBJ_SIDE_UP;
                        }
                    }
                }

                break;
            }

            /* toward the front: the row of cells in front of the shot */
            case STEP_FRONT:
            {
                s32 i = prevLeft / ONE_CELL;
                s32 row = (prevFront - ONE_PIXEL) / ONE_CELL + pass;
                s32 last = (prevRight - ONE_PIXEL) / ONE_CELL;

                for (; i <= last; i++)
                {
                    s32 blockLeft, blockRight;
                    s32 blockBack;
                    s32 solid;
                    MapTile *tile = tile_heights(i, row, &floor, &blockBottom, &blockTop);

                    if (pass && (floor > prevZ && floor > bottom) && row * ONE_CELL < front)
                    {
                        stopY = row * ONE_CELL - ONE_PIXEL;
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_DOWN;
                        break;
                    }

                    if (!pass && tile->blockShape < BLOCK_BACK_HALF)
                        continue;
                    if (blockBottom < 0 || blockBottom >= top || blockTop <= bottom ||
                        blockBottom >= prevZ + prevZOffset + tileBoxHeight || blockTop <= prevZ)
                        continue;

                    blockLeft = i * ONE_CELL;
                    blockRight = (i + 1) * ONE_CELL;
                    blockBack = row * ONE_CELL;

                    /* a block slanted at the front left corner: the shot slides along its slant */
                    if (tile->blockShape == BLOCK_FRONT_LEFT && i == prevLeft / ONE_CELL)
                    {
                        if ((front - blockBack) - (left - blockLeft) > 0)
                        {
                            s32 inY = front - blockBack;
                            s32 inX = left - blockLeft;

                            stopX = (inY + (inX - inY) / 2 + blockLeft + tileBoxWidth / 2) & ~PIXEL_FRAC_MASK;
                            stopY = (inX + (inY - inX) / 2 + blockBack - ONE_PIXEL) & ~PIXEL_FRAC_MASK;
                            stopped = STOPPED_X | STOPPED_Y;
                            tileSides |= OBJ_SIDE_DOWN;
                        }
                    }
                    else if (tile->blockShape == BLOCK_FRONT_RIGHT && i == last)
                    {
                        if ((front - blockBack) - (blockRight - right) > 0)
                        {
                            s32 inX = right - blockLeft;
                            s32 inY = front - blockBack;

                            stopX = (inX + (ONE_CELL - inX - inY) / 2 + blockLeft - tileBoxWidth / 2) &
                                    ~PIXEL_FRAC_MASK;
                            stopY =
                                (inY + (ONE_CELL - inY - inX) / 2 + blockBack - ONE_PIXEL) & ~PIXEL_FRAC_MASK;
                            stopped = STOPPED_X | STOPPED_Y;
                            tileSides |= OBJ_SIDE_DOWN;
                        }
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;

                        switch (tile->blockShape)
                        {
                        case BLOCK_FRONT_HALF:
                            blockBack += ONE_CELL / 2;
                            break;

                        case BLOCK_RIGHT_HALF:
                            blockLeft += ONE_CELL / 2;
                            break;

                        case BLOCK_LEFT_HALF:
                            blockRight -= ONE_CELL / 2;
                            solid = true;

                            /* fallthrough */

                        case BLOCK_BACK_HALF:
                        default:
                            if (!solid)
                                continue;
                        }

                        /* the block is in its way: the shot stops against it */
                        if (((blockLeft < prevRight && blockRight > left) ||
                             (blockRight > prevLeft && blockLeft < right)) &&
                            blockBack >= prevFront && blockBack < front)
                        {
                            stopY = blockBack - ONE_PIXEL;
                            stopped |= STOPPED_Y;
                            tileSides |= OBJ_SIDE_DOWN;
                        }
                    }
                }

                break;
            }

            /* toward the left: the column of cells to the left of the shot */
            case STEP_LEFT:
            {
                s32 col = prevLeft / ONE_CELL - pass;
                s32 i = prevBack / ONE_CELL;
                s32 last = (prevFront - ONE_PIXEL) / ONE_CELL;

                for (; i <= last; i++)
                {
                    s32 blockBack;
                    s32 blockFront;
                    s32 blockRight;
                    s32 solid;
                    MapTile *tile = tile_heights(col, i, &floor, &blockBottom, &blockTop);

                    /* a floor over its height stops it at the edge of the column */
                    if (pass && (floor > prevZ && floor > bottom) && (col + 1) * ONE_CELL > left)
                    {
                        stopX = (col + 1) * ONE_CELL + tileBoxWidth / 2;
                        stopped |= STOPPED_X;
                        tileSides |= OBJ_SIDE_LEFT;
                        break;
                    }

                    if (!pass && tile->blockShape < BLOCK_BACK_HALF)
                        continue;
                    if (blockBottom < 0 || blockBottom >= top || blockTop <= bottom ||
                        blockBottom >= prevZ + prevZOffset + tileBoxHeight || blockTop <= prevZ)
                        continue;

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

                            stopX = (inX + (ONE_CELL - inX - inY) / 2 + tileBoxWidth / 2 + blockLeft) &
                                    ~PIXEL_FRAC_MASK;
                            stopY =
                                (inY + (ONE_CELL - inY - inX) / 2 + (tileBoxDepth - ONE_PIXEL) + blockBack) &
                                ~PIXEL_FRAC_MASK;
                            stopped = STOPPED_X | STOPPED_Y;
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

                            stopX = (inY + (inX - inY) / 2 + blockLeft + tileBoxWidth / 2) & ~PIXEL_FRAC_MASK;
                            stopY = (inX + (inY - inX) / 2 + blockBack - ONE_PIXEL) & ~PIXEL_FRAC_MASK;
                            stopped = STOPPED_X | STOPPED_Y;
                            tileSides |= OBJ_SIDE_LEFT;
                        }
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;

                        switch (tile->blockShape)
                        {
                        case BLOCK_BACK_HALF:
                            blockFront -= ONE_CELL / 2;
                            break;

                        case BLOCK_FRONT_HALF:
                            blockBack += ONE_CELL / 2;
                            break;

                        case BLOCK_LEFT_HALF:
                            blockRight -= ONE_CELL / 2;
                            solid = true;

                            /* fallthrough */

                        case BLOCK_RIGHT_HALF:
                        default:
                            if (!solid)
                                continue;
                        }

                        /* the block is in its way: the shot stops against it */
                        if (((blockBack < prevFront && blockFront > back) ||
                             (blockFront > prevBack && blockBack < front)) &&
                            blockRight <= prevLeft && blockRight > left)
                        {
                            stopX = blockRight + tileBoxWidth / 2;
                            stopped |= STOPPED_X;
                            tileSides |= OBJ_SIDE_LEFT;
                        }
                    }
                }

                break;
            }

            /* toward the right: the column of cells to the right of the shot */
            case STEP_RIGHT:
            {
                s32 col = (prevRight - ONE_PIXEL) / ONE_CELL + pass;
                s32 i = prevBack / ONE_CELL;
                s32 last = (prevFront - ONE_PIXEL) / ONE_CELL;

                for (; i <= last; i++)
                {
                    s32 blockBack;
                    s32 blockFront;
                    s32 blockLeft;
                    s32 solid;
                    MapTile *tile = tile_heights(col, i, &floor, &blockBottom, &blockTop);

                    if (pass && (floor > prevZ && floor > bottom) && col * ONE_CELL < right)
                    {
                        stopX = col * ONE_CELL - tileBoxWidth / 2;
                        stopped |= STOPPED_X;
                        tileSides |= OBJ_SIDE_RIGHT;
                        break;
                    }

                    if (!pass && tile->blockShape < BLOCK_BACK_HALF)
                        continue;
                    if (blockBottom < 0 || blockBottom >= top || blockTop <= bottom ||
                        blockBottom >= prevZ + prevZOffset + tileBoxHeight || blockTop <= prevZ)
                        continue;

                    blockBack = i * ONE_CELL;
                    blockFront = (i + 1) * ONE_CELL;
                    blockLeft = col * ONE_CELL;

                    if (tile->blockShape == BLOCK_BACK_RIGHT && i == prevBack / ONE_CELL)
                    {
                        if ((right - blockLeft) - (back - blockBack) > 0)
                        {
                            s32 inX = right - blockLeft;
                            s32 inY = back - blockBack;

                            stopX = (inY + (inX - inY) / 2 + blockLeft - tileBoxWidth / 2) & ~PIXEL_FRAC_MASK;
                            stopY = (inX + (inY - inX) / 2 + blockBack + (tileBoxDepth - ONE_PIXEL)) &
                                    ~PIXEL_FRAC_MASK;
                            stopped = STOPPED_X | STOPPED_Y;
                            tileSides |= OBJ_SIDE_RIGHT;
                        }
                    }
                    else if (tile->blockShape == BLOCK_FRONT_RIGHT && i == last)
                    {
                        if ((right - blockLeft) - (blockFront - front) > 0)
                        {
                            s32 inX = right - blockLeft;
                            s32 inY = front - blockBack;

                            stopX = (inX + (ONE_CELL - inX - inY) / 2 + blockLeft - tileBoxWidth / 2) &
                                    ~PIXEL_FRAC_MASK;
                            stopY =
                                (inY + (ONE_CELL - inY - inX) / 2 + blockBack - ONE_PIXEL) & ~PIXEL_FRAC_MASK;
                            stopped = STOPPED_X | STOPPED_Y;
                            tileSides |= OBJ_SIDE_RIGHT;
                        }
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;

                        switch (tile->blockShape)
                        {
                        case BLOCK_BACK_HALF:
                            blockFront -= ONE_CELL / 2;
                            break;

                        case BLOCK_FRONT_HALF:
                            blockBack += ONE_CELL / 2;
                            break;

                        case BLOCK_RIGHT_HALF:
                            blockLeft += ONE_CELL / 2;
                            solid = true;

                            /* fallthrough */

                        default:
                            if (!solid)
                                continue;
                        }

                        /* the block is in its way: the shot stops against it */
                        if (((blockBack < prevFront && blockFront > back) ||
                             (blockFront > prevBack && blockBack < front)) &&
                            blockLeft >= prevRight && blockLeft < right)
                        {
                            stopX = blockLeft - tileBoxWidth / 2;
                            stopped |= STOPPED_X;
                            tileSides |= OBJ_SIDE_RIGHT;
                        }
                    }
                }

                break;
            }

            /* diagonal: the cell behind and to the left of the shot */
            case STEP_BACK_LEFT:
            {
                s32 prevCol = prevLeft / ONE_CELL;
                s32 col = prevCol - 1;
                s32 prevRow = prevBack / ONE_CELL;
                s32 row = prevRow - 1;

                if (prevCol * ONE_CELL > left && prevRow * ONE_CELL > back)
                {
                    tile_heights(col, row, &floor, &blockBottom, &blockTop);

                    /* a floor over its height stops it at the corner; a block there does the same */
                    if (floor > prevZ && floor > bottom)
                    {
                        stopY = prevRow * ONE_CELL + (tileBoxDepth - ONE_PIXEL);
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_UP;
                    }
                    else if (blockBottom >= 0 && blockBottom < prevZ + prevZOffset + tileBoxHeight &&
                             blockTop > prevZ && blockBottom < top && blockTop > bottom &&
                             (row + 1) * ONE_CELL > back)
                    {
                        stopY = (row + 1) * ONE_CELL + (tileBoxDepth - ONE_PIXEL);
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_UP;
                    }
                }

                break;
            }

            /* diagonal: the cell behind and to the right */
            case STEP_BACK_RIGHT:
            {
                s32 col = (prevRight - ONE_PIXEL) / ONE_CELL + 1;
                s32 prevRow = prevBack / ONE_CELL;
                s32 row = prevRow - 1;

                if (col * ONE_CELL < right && prevRow * ONE_CELL > back)
                {
                    tile_heights(col, row, &floor, &blockBottom, &blockTop);

                    if (floor > prevZ && floor > bottom)
                    {
                        stopY = prevRow * ONE_CELL + (tileBoxDepth - ONE_PIXEL);
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_UP;
                    }
                    else if (blockBottom >= 0 && blockBottom < prevZ + prevZOffset + tileBoxHeight &&
                             blockTop > prevZ && blockBottom < top && blockTop > bottom &&
                             (row + 1) * ONE_CELL > back)
                    {
                        stopY = (row + 1) * ONE_CELL + (tileBoxDepth - ONE_PIXEL);
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_UP;
                    }
                }

                break;
            }

            /* diagonal: the cell in front and to the left */
            case STEP_FRONT_LEFT:
            {
                s32 prevCol = prevLeft / ONE_CELL;
                s32 col = prevCol - 1;
                s32 row = (prevFront - ONE_PIXEL) / ONE_CELL + 1;

                if (prevCol * ONE_CELL > left && row * ONE_CELL < front)
                {
                    tile_heights(col, row, &floor, &blockBottom, &blockTop);

                    if (floor > prevZ && floor > bottom)
                    {
                        stopY = row * ONE_CELL - ONE_PIXEL;
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_DOWN;
                    }
                    else if (blockBottom >= 0 && blockBottom < prevZ + prevZOffset + tileBoxHeight &&
                             blockTop > prevZ && blockBottom < top && blockTop > bottom &&
                             row * ONE_CELL < front)
                    {
                        stopY = row * ONE_CELL - ONE_PIXEL;
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_DOWN;
                    }
                }

                break;
            }

            /* diagonal: the cell in front and to the right */
            case STEP_FRONT_RIGHT:
            {
                s32 col = (prevRight - ONE_PIXEL) / ONE_CELL + 1;
                s32 row = (prevFront - ONE_PIXEL) / ONE_CELL + 1;

                if (col * ONE_CELL < right && row * ONE_CELL < front)
                {
                    tile_heights(col, row, &floor, &blockBottom, &blockTop);

                    if (floor > prevZ && floor > bottom)
                    {
                        stopY = row * ONE_CELL - ONE_PIXEL;
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_DOWN;
                    }
                    else if (blockBottom >= 0 && blockBottom < prevZ + prevZOffset + tileBoxHeight &&
                             blockTop > prevZ && blockBottom < top && blockTop > bottom &&
                             row * ONE_CELL < front)
                    {
                        stopY = row * ONE_CELL - ONE_PIXEL;
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_DOWN;
                    }
                }

                break;
            }
            }

            /* the shot is moved to the stop that was found */
            if (stopped & STOPPED_X)
            {
                posX = stopX;
                left = stopX - tileBoxWidth / 2;
                right = left + tileBoxWidth;
            }

            if (stopped & STOPPED_Y)
            {
                posY = stopY;
                back = stopY - (tileBoxDepth - ONE_PIXEL);
                front = back + tileBoxDepth;
            }
        } while (*steps != STEPS_END);
    }

    return tileSides;
}

/* ==========================================================================
 * Water shots: landing and bookkeeping
 * ========================================================================== */

/*
 * Gives a shot that has moved its new ground: the top of the block below it (then it is on the upper floor)
 * or the floor of the cell.
 */
void WaterShot::settle_on_tiles()
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 blockZ; /* the top of the block below him */
    s32 ceilZ;
    s32 floorZ;
    s32 shotZ;
    s32 height;
    MapTile tile;
    u8 onBlock;

    /* the shot did not move: nothing to settle */
    if (posX == prevX && posY == prevY && posZ == prevZ && zOffset == prevZOffset)
    {
        return;
    }

    ceilZ = MAX_HEIGHT;
    blockZ = 0;
    shotZ = posZ + zOffset;

    /* the tile under the middle of the shot */
    tile = *map->map_tile_heights(posX, posY, &floor, &blockBottom, &blockTop, true, true);

    if (blockTop >= 0)
    {
        u32 shape = tile.blockShape;

        if (shape == TILE_RISES_BACK)
            shape = 0; /* not used */
    }

    floorZ = floor;

    /* the top of the block under the shot, if it is higher */
    if (blockZ < blockTop)
        blockZ = blockTop;

    map->map_tile_heights(posX + ((tileBoxWidth >> 1) - ONE_PIXEL), posY - (tileBoxDepth - ONE_PIXEL), &floor,
                          &blockBottom, &blockTop, false, true);

    /* a block over the back right corner lowers the ceiling */
    if (blockBottom >= 0 && ceilZ > blockBottom)
        ceilZ = blockBottom;
    if (ceilZ == MAX_HEIGHT)
        ceilZ = 0;

    height = shotZ;
    onBlock = false;

    /* the block or the floor under the shot: which one is the ground */
    if (blockZ > 0)
    {
        if (floorZ >= blockZ)
        {
            if (floorZ > height)
                onBlock = true;
        }
        else if (blockZ <= height)
        {
            onBlock = true;
        }
    }

    if (onBlock)
    {
        /* on the block: what is left above it is the offset */
        zOffset = height - blockZ;
        if (zOffset < 0)
            zOffset = 0;

        posZ = blockZ;
        onUpperFloor = 1;
    }
    else
    {
        /* on the floor: what is left above it is the offset */
        zOffset = height - floorZ;
        if (zOffset < 0)
            zOffset = 0;

        posZ = floorZ;

        /* below the room's floor: the shot is put at zero */
        if (floorZ + zOffset < 0)
        {
            zOffset = 0;
            posZ = 0;
        }

        onUpperFloor = 0;
    }
}

/* Constructor of shot number `slot`. */
WaterShot::WaterShot(u32 slot)
{
    this->slot = slot;
}

/* Keeps this frame's position for the next one. */
void WaterShot::store_previous()
{
    prevX = posX;
    prevY = posY;
    prevZ = posZ;
    prevZOffset = zOffset;
}

/* Ends the shot and takes its sprite off the list. */
void WaterShot::end()
{
    sprite_delist(sprite);
    active = 0;
}

/* Places the shot's sprite on the screen. */
void WaterShot::place_sprite(s16 camX, s16 camY)
{
    sprite->x = posX / ONE_PIXEL - camX;
    sprite->y = (posY - posZ - zOffset) / ONE_PIXEL - camY;
    sprite->depth = (depthLayer << 12) | (0x800 - posY / ONE_PIXEL);
}

/* The map cell at (x, y) and its heights: the floor, the upper floor and the ceiling, -1 for the last two if
 * there is no block in it. */
MapTile *WaterShot::tile_heights(s32 x, s32 y, s32 *floor, s32 *blockBottom, s32 *blockTop)
{
    MapTile *tile = map->tile_at(x, y);

    *floor = (tile->floor << 11) << tile->doubled;

    if (tile->top != 0)
    {
        *blockBottom = *floor + ((tile->height << 11) << tile->doubled);
        *blockTop = *blockBottom + ((tile->top << 11) << tile->doubled);
    }
    else
    {
        *blockTop = NO_HEIGHT;
        *blockBottom = NO_HEIGHT;
    }

    return tile;
}
