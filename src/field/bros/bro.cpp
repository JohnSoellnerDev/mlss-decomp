/* A bro on the map: how he differs from the other objects, what he touches, how walls stop him, what his
 * hammer and hand hit, and the shots (fireballs, sparks, water). */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_contacts.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_tools.h"
#include "field/bros/bro_walls.h"
#include "field/bros/bros.h"
#include "field/field_map_load.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "field/room_sprites.h"
#include "field/shot.h"
#include "field/tile_settle.h"
#include "field/tile_stop.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/water_shot.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"

extern s8 *gBroDoingByAction[];

/* [enum GlowPlace][direction]: x, y and depth of the glow at a bro's hand */
extern u8 gAuxOffsetTable[];

/* What a bro can touch during each action (enum BroAction), for the one in front and the one behind: bits for
 * Bro.meetsChars and the ones after it */
extern u8 *gBroTouchableKinds[];

#define MEETS_BOARDS 2

extern const u16 gTableCornerMask;
extern const u8 gTableDirClass[];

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

/* Per direction: the side that counts as blocked when only the back left, back right, front left or front
 * right corner is (enum BoxCorner) */
extern const u8 gTileFacingDirATable[];

extern const u8 gTileFacingDirBTable[];
extern const u8 gTileFacingDirCTable[];
extern const u8 gTileFacingDirDTable[];

/* No ceiling found yet */
#define NO_CEILING 0x00FFFFFF

/* The byte of a FieldObj that has tileSides in it */
union TileSidesByte
{
    u8 raw;

    struct
    {
        u8       : 3;
        u8 sides : 4;
        u8       : 1;
    } __attribute__((packed)) bits;
} __attribute__((packed));

/* The places along the side he walks against, from the left or from the back */
#define FIRST_PLACE (1 << 0)

#define BEFORE_MIDDLE (1 << 1)
#define BEHIND_MIDDLE (1 << 2)
#define LAST_PLACE    (1 << 3)

struct MapTile;
struct FieldMap;

/* The areas the hammer and the hand reach, one for enemies and one for other objects: for each direction
 * left, right, back and front, from the bro's position */
extern const s16 gBoxOffsetTable[][32];

extern const u8 gDirFrontSides[];
extern const u8 gDirRearSides[];

/* whether an area overlaps the ground area of an object */
static s32 area_hits_obj(struct FieldObj *other, s32 left, s32 right, s32 back, s32 front)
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

extern const s16 gProbeRows[][8][6];
extern const u8 gShotProbePoints[];

/* gFrameAttrTable row for eight directions with mirrored ones sharing frames
   (see FieldObj::set_dir_anim): frame in bits 0-6, drawn flipped in bit 7. */
#define FRAME_ATTR_8DIR_MIRRORED 0x20

extern const u16 gAttachedSpriteProtoTable[];

/* From the animation of a flying shot to that of its splash */
#define SHOT_SPLASH 5

extern const s16 gAttachedSpriteZOffsetTable[];
extern const u8 gPartShapeRow00[];
extern const u16 gAttachedSpriteSpeedTable[];
extern const s16 gDirectionStepVectors[];
extern const s16 gAttachedSpriteLimitTable[];
extern const s16 gAttachedSpriteOffsetTable[];
extern const u8 gSpriteFlipTable[];

/* The steps for each of the eight directions of the flight */
extern const s8 gWallSnapCommandTable[];

#define MAX_HEIGHT 0xFFFFFF

extern const u8 gFacingTable[]; /* Bro.slowdown by direction and FieldObj.slopeDir */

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

    if ((action >= ACTION_STAND && action <= BRO_SWIM) || action == BRO_APPROACH)
    {
        switch (move)
        {
        case PAIR_MOVE_NONE:
            if (doing == DOING_JUMP && !rising)
                doing = DOING_NOTHING;
            break;

        case PAIR_MOVE_WATER:
            if (index == 0)
                doing = DOING_FULL_OF_WATER;
            break;

        case PAIR_MOVE_MINI:
            if (index == 0)
            {
                if (doing == DOING_JUMP && rising)
                    doing = DOING_MINI_JUMP;
                else
                    doing = DOING_MINI;
            }
            break;

        case PAIR_MOVE_UNDERGROUND:
            if (index == 1)
                doing = DOING_BURIED;
            break;

        case PAIR_MOVE_BARREL:
            if (index == 1)
                doing = DOING_BARREL;
            break;

        case PAIR_MOVE_DASH:
        case PAIR_MOVE_SYNC:
        default:
            break;
        }
    }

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
void Bro::place_sprite(s16 camX, s16 camY, struct FieldObj **objs)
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
void Bro::create_sprite(const u16 *ids, const u16 *extras, struct PaletteFader *table)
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

/* Animates the bro and places the sprites that belong to him. */
void Bro::sync_facing(u8 force)
{
    u8 frameIndex;
    u32 flipX;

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
            u8 dirFrame = gFrameAttrTable[(dirMode << 4) + (allDirsDrawn << 3) + dir];

            frameIndex = dirFrame & 0x7F;
            flipX = dirFrame >> 7;

            if (defaultSprite && (state == OBJ_STATE_WALK || state == OBJ_STATE_TURN_WALK) &&
                (action == ACTION_RISE || action == ACTION_FALL))
            {
                frameIndex += (action - 1) * 5;
            }
        }

        if (action == ACTION_WALK && prev.action == ACTION_STAND &&
            (state == OBJ_STATE_WALK || state == OBJ_STATE_TURN_WALK))
        {
            restart = 1;
        }

        if (sprite->anim != frameIndex || sprite->flipX != flipX || force)
        {
            sprite_set_anim(sprite, frameIndex, restart, NULL, 0);
            sprite->flipX = flipX;
        }
    }
    else
    {
        u8 dirFrame = gFrameAttrTable[(dirMode << 4) + (allDirsDrawn << 3) + dir];

        frameIndex = dirFrame & 0x7F;
        flipX = dirFrame >> 7;

        /* each phase of a technique has five frames of its own, one for each direction */
        if (leads)
        {
            switch (action)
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
                if (defaultSprite && jumpFrame >= 0)
                {
                    if (speedZ > 0)
                        frameIndex += 5;
                    else if (speedZ < 0)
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

/* Standing, walking, rising or coming down, by how the bro moves. Under water, being in the air is swimming:
 * he takes the swimming sprite and gives it back on the ground. */
void Bro::update_action(bool underwater)
{
    if (!active)
        return;
    if (disabled)
        return;

    if (jumpFrame >= 0)
    {
        if (underwater && !moveMode && !jumpRuns)
        {
            action = BRO_SWIM;

            u32 spriteId;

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
    play_sound(SOUND_SWIM, -1);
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
        play_sound(SOUND_HAMMER_SWING, -1);
    else
        play_sound(SOUND_HAMMER_SWING, -1);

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
    play_sound(index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE, -1);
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

    sound_stop_song(index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE);
    sound_stop_song(index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY);
    action = ACTION_STAND;
}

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
    attachedKind = BRO_SPRITE_EMOTE;
    sprite_change(attached, 0, BRO_SPRITE_EMOTE, 1, -1, -1, -1, -1);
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

        attached->flipX = 0;
        attached->prio0 = sprite->prio0;
        attached->prio1 = sprite->prio1;
        attached->depth = sprite->depth;
        break;

    case BATTLE_HIT_HURTS:
        FieldObj::save_sprite();
        savedSpriteKind = spriteKind;
        savedDir = dir;

        u32 spriteId;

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

/* Moves the bro by his speed, and up or down if he jumps. */
void Bro::step_motion(struct FieldObj **entries)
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

/* Puts the bro on the floor, then works out his height in the draw order: on top of what he stands on, until
 * he is above it. */
void Bro::settle_on_floor(struct FieldObj **entries, bool cellStep, bool force)
{
    struct FieldObj *below;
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
void Bro::sort_among(struct FieldObj **list, s32 count)
{
    s32 i;

    if (disabled)
        return;
    if (!autoPriority || !visible)
        return;

    for (i = 0; i < count; i++, list++)
    {
        struct FieldObj *other = *list;
        s32 x;
        s32 halfWidth;
        s32 y;

        if (index == other->index)
            continue;
        if (other->disabled)
            continue;
        if (!other->autoPriority || !other->visible)
            continue;

        x = screenX;
        halfWidth = spriteWidth >> 1;
        if (x - halfWidth >= other->screenX + (other->spriteWidth >> 1))
            continue;
        if (x + halfWidth <= other->screenX - (other->spriteWidth >> 1))
            continue;

        y = sprite->y;
        if (y >= other->sprite->y + other->spriteHeight)
            continue;
        if (y <= other->sprite->y - other->spriteHeight)
            continue;

        if ((posY / ONE_PIXEL >= other->posY / ONE_PIXEL ||
             posZ + zOffset >= other->posZ + other->zOffset + other->boxHeight) &&
            !drawnBelowAll)
        {
            if (y - LOWER_PART < other->sprite->y && sprite->prio1 > other->sprite->prio1)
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

            if (depthLayer == other->depthLayer && sprite->depth >= other->sprite->depth)
                sprite->depth = other->sprite->depth - 1;
        }
        else
        {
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

/* Finds the first zone the bro is in, in pixels. Zones that only need to be touched grow by the size of his
 * feet. Returns NULL when he is in none. */
struct RoomZone *Bro::find_zone(struct RoomZoneTable *table)
{
    s32 x;
    s32 y;
    s32 z;
    u16 width;
    s32 depth;
    s32 zoneCount;
    s32 i;
    s32 lastY;
    s32 zoneBottom;
    s32 zoneTop;
    s32 zoneHeight;
    s32 height;
    struct RoomZone *zone;

    if (active && interacts)
    {
        x = posX / ONE_PIXEL;
        y = posY / ONE_PIXEL;
        z = (posZ + zOffset) / ONE_PIXEL;
        width = tileBoxWidth >> 8;
        depth = tileBoxDepth >> 8;
        zoneCount = table->count;

        zone = (struct RoomZone *)((u8 *)table - ((table->offset[1] << 8) | table->offset[0]));
        for (i = 0; i < zoneCount; i++, zone++)
        {
            s32 firstX = zone->cellX * 16;
            s32 right = firstX + zone->width * 16;
            s32 lastX = right - 1;
            s32 firstY = zone->cellY * 16;
            s32 bottom = firstY + zone->depth * 16;

            lastY = bottom - 1;
            zoneBottom = (zone->z & ZONE_SIZE_MASK) * 8;
            height = zone->height & ZONE_SIZE_MASK;
            zoneHeight = 255 * 8;

            if (height != ZONE_ENDLESS)
                zoneHeight = height * 8;
            zoneTop = zoneBottom + zoneHeight;

            if ((zone->trigger & 3) == ZONE_TOUCH)
            {
                firstX -= width >> 1;
                lastX += width >> 1;
                firstY -= 1;
                lastY = bottom + (depth - 2);
            }
            else
            {
                firstX += 4;
                lastX = right - 5;
                firstY += 7;
            }

            if (x < firstX || x > lastX || y < firstY || y > lastY || z < zoneBottom || z > zoneTop)
                continue;
            if (zoneHeight == 0 && zOffset > 0)
                continue;
            return zone;
        }
    }

    return NULL;
}

/* Finds the exit the bro stands in with his whole width, on the floor if `grounded` and facing its way if
 * useDir; offsetX and offsetY get his place in it. (`back` is tested before it is set.) */
struct RoomExit *Bro::find_exit(struct RoomExit *exit, s32 *offsetX, s32 *offsetY, bool grounded, bool useDir)
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 left;
    s32 right;
    s32 back;
    s32 front;
    u8 corners;
    s32 cellZ;
    const u8 *dirs;
    s32 i;
    u32 width;

    if (grounded && zOffset != 0)
        return NULL;
    if (exit == NULL)
        return NULL;

    width = zoneWidth;
    left = posX - (width >> 1) * ONE_PIXEL;
    right = left + (width - 1) * ONE_PIXEL;

    if (left < 0 || back < 0)
        return NULL;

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

    if (useDir)
        dirs = &gTableDirClass[dir];
    for (;;)
    {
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

        if (!exit->last)
        {
            exit++;
            continue;
        }
        break;
    }

    return NULL;
}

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

    if (onlyMeetsBoards)
        kinds = MEETS_BOARDS;
    else
        kinds = gBroTouchableKinds[(((u8 *)this)[0x352] >> 7) ^ 1][action];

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

/* FieldObj::resolve_contacts for a bro. Also goes through the bodies of the enemies, and notes who he touches and
 * how. */
void Bro::resolve_contacts(struct FieldObj **list, s32 count, u8 buried)
{
    s32 boxLeft;
    s32 posY;
    s32 bottom;
    s16 nearestBelow;

    if (!active || disabled)
        return;

    if (!(stoppedByBros | stoppedByObjs))
        return;

    boxLeft = posX - (boxWidth >> 1);
    posY = this->posY;
    bottom = posZ;

    if (zOffset > 0 || (zOffset < 0 && prev.zOffset < 0))
        bottom += zOffset;

    /* how far below him the object is that he would land on */
    nearestBelow = linkIndex != -1 ? posZ + zOffset - (list[linkIndex]->posZ + list[linkIndex]->zOffset) : 0;
    s32 remaining = stoppedByObjs ? count : 2;
    struct Enemy *other;

    for (; remaining != 0; remaining--, list++)
    {
        other = (struct Enemy *)*list;
        if (index != other->index && (buried == 0 || other->stopsBuried))
        {
            s32 bodies = 0;

            do
            {
                u8 stopsBro;
                u8 stopsOther;

                if (other->active && (!other->disabled || other->index == prev.standingOn) &&
                    other->prev.standingOn != index)
                {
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

                    if (stopsBro)
                    {
                        s32 otherWidth, otherDepth, otherOfsY, broWidth, broDepth, broOfsY;
                        s32 otherLeft, otherFront, otherBottom, broLeft, broFront, broBottom;
                        s32 overlapX, overlapY, overlapZ;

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

                        broBottom = bottom;

                        s32 z = other->posZ;
                        if (other->zOffset > 0 || (other->zOffset < 0 && other->prev.zOffset < 0))
                            z += other->zOffset;
                        otherBottom = z;

                        if (otherBottom <= broBottom)
                        {
                            overlapZ = otherBottom + other->boxHeight - broBottom;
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

                            if (other->standable && contact == OBJ_BELOW)
                            {
                                if (prev.standingOn != other->index)
                                    zOffset = (zOffset + overlapZ) & ~0xFF;

                                linkIndex = other->index;
                                standingOn = other->index;
                                nearestBelow = 0;

                                if (jumpRuns)
                                    end_jump();
                                else if (jumpFrame >= 0)
                                    reset_jump();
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
                                /* beside it. What cannot be stood on tapers off towards its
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

                                        if (stopsOther || (followsFloor && (zOffset > 0 || prev.zOffset > 0)))
                                            furthest = other->posX + ((other->boxWidth + boxWidth) >> 1);
                                        else
                                            furthest = prev.posX;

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
            } while ((other->type == FIELD_OBJ_ENEMY && other->body != NULL && other->body->active)
                         ? (other = (struct Enemy *)other->body, ++bodies <= 1)
                         : false);
        }
    }

    if (objSides && moveMode && moveStopsAtObjs)
    {
        end_move();
        end_jump();
    }
}

/* Works out on which side the bro touches `other` (ObjSides) and whether he is below or above it
 * (enum ObjContact, in bits 4 and 5), keeps both and returns them; 0 when the boxes do not touch. */
u8 Bro::touches_obj(struct FieldObj *other)
{
    s32 width, depth, height;
    u16 otherWidth, otherDepth, otherHeight;
    s32 otherLeft, left, overlapX, otherFront, front, overlapY, otherBottom, zOffset, bottom, overlapZ;
    s32 contact, prevBottom, otherPrevX, prevMiddle, otherPrevMiddle, reach;

    if (other->active && !other->disabled && other->touchable != 0)
    {
        width = boxWidth;
        depth = boxDepth;
        height = boxHeight;
        otherWidth = other->boxWidth;
        otherDepth = other->boxDepth;
        otherHeight = other->boxHeight;

        otherLeft = other->posX - (otherWidth >> 1);
        left = boxX;

        if (otherLeft < left)
            overlapX = otherLeft + otherWidth - left;
        else
            overlapX = left + width - otherLeft;

        if (overlapX >= 0)
        {
            otherFront = other->posY + other->boxOfsY;
            front = boxY;

            if (otherFront > front)
                overlapY = front - (otherFront - otherDepth);
            else
                overlapY = otherFront - (front - depth);

            if (overlapY >= 0 && (overlapY != 0 || overlapX != 0))
            {
                otherBottom = other->posZ;
                zOffset = other->zOffset;
                if (zOffset > 0 || (zOffset < 0 && other->prev.zOffset < 0))
                    otherBottom += zOffset;

                bottom = boxZ;
                if (otherBottom <= bottom)
                    overlapZ = otherBottom + otherHeight - bottom;
                else
                    overlapZ = bottom + height - otherBottom;

                if (overlapZ >= 0)
                {
                    u8 sides = 0;

                    contact = 0;

                    if (prev.standingOn == other->index)
                    {
                        contact = OBJ_BELOW;
                    }
                    else if (overlapX > 0 && overlapY > 0)
                    {
                        prevBottom = prev.posZ + prev.zOffset;
                        if (prevBottom + height <= otherBottom)
                            contact = OBJ_ABOVE;
                        else if (prevBottom >= otherBottom + otherHeight)
                            contact = OBJ_BELOW;
                    }

                    otherPrevX = other->prev.posX;
                    prevMiddle = prev.posY + boxOfsY - depth / 2;
                    otherPrevMiddle = other->prev.posY + other->boxOfsY - (otherDepth >> 1);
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
bool Bro::overlaps_obj(struct FieldObj *other)
{
    s32 width, depth, height, otherDepth, otherHeight;
    u32 otherWidth;
    s32 otherLeft, left, overlapX, otherFront, front, overlapY, otherBottom, zOffset, bottom, overlapZ;

    if (!other->active)
        return false;
    if (other->disabled)
        return false;
    if (!other->solidToBros)
        return false;
    if (standingOn == other->index)
        return false;

    width = boxWidth;
    depth = boxDepth;
    height = boxHeight;
    otherWidth = other->boxWidth;
    otherDepth = other->boxDepth;
    otherHeight = other->boxHeight;

    otherLeft = other->posX - (otherWidth >> 1);
    left = boxX;

    if (otherLeft < left)
        overlapX = otherLeft + otherWidth - left;
    else
        overlapX = left + width - otherLeft;

    if (overlapX <= 0)
        return false;

    otherFront = other->posY + other->boxOfsY;
    front = boxY;

    if (otherFront > front)
        overlapY = front - (otherFront - otherDepth);
    else
        overlapY = otherFront - (front - depth);

    if (overlapY <= 0)
        return false;

    otherBottom = other->posZ;
    zOffset = other->zOffset;
    if (zOffset > 0 || (zOffset < 0 && other->prev.zOffset < 0))
        otherBottom += zOffset;

    bottom = boxZ;
    if (otherBottom <= bottom)
        overlapZ = otherBottom + otherHeight - bottom;
    else
        overlapZ = bottom + height - otherBottom;

    if (overlapZ <= 0)
        return false;
    return true;
}

/* The tile he stands on; one that no one can stand on has no layers */
static void bro_set_tile(struct Bro *bro, s32 x, s32 y, struct MapTile *tile)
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
    struct MapTile *floorTile;
    struct MapTile *topTile;
    s32 ceiling;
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
    s32 top;
    struct MapTile *backTile;
    struct MapTile *tile;
    s32 bestFloor;
    s32 bestTop;
    s32 probeX;
    s32 probeY;
    s32 seam;
    s32 height;
    s32 climb;
    s32 onBlock;
    s32 aboveFloor;
    s32 maxStep;
    s32 hitCeiling;

    if (cellStep != 0 || (active && !disabled))
    {
        if (cellStep == 0 && airborne && !climbsInAir)
        {
            s32 floor;
            s32 blockBottom;
            s32 blockTop;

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
            if (posX != prev.posX || posY != prev.posY || posZ != prev.posZ || zOffset != prev.zOffset ||
                cellStep != 0)
            {
                s32 floor;
                s32 blockBottom;
                s32 blockTop;

                topTile = NULL;
                ceiling = NO_CEILING;
                bestTop = 0;
                floorProbe = AT_MIDDLE;
                topProbe = AT_MIDDLE;
                prevBottom = prev.posZ + prev.zOffset;
                prevTop = prevBottom + tileBoxHeight;
                bottom = posZ + zOffset;
                top = bottom + tileBoxHeight;

                tile =
                    map->map_tile_heights(posX, posY, &floor, &blockBottom, &blockTop, true, stoppedByTiles);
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
                tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop, true,
                                             stoppedByTiles);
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
                        if (topTile->blockShape - TILE_RISES_RIGHT <= 2)
                            topLimit = bestTop + ONE_CELL;
                    }

                    map->map_tile_heights(posX - (tileBoxWidth >> 1), posY, &floor, &blockBottom, &blockTop,
                                          false, stoppedByTiles);
                    if (blockBottom >= 0 && ceiling > blockBottom)
                        ceiling = blockBottom;
                }

                /* the right edge */

                probeX = posX + ((floorBoxWidth >> 1) - ONE_PIXEL);
                probeY = posY;
                tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop, true,
                                             stoppedByTiles);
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

                backTile = map->tile_at((posX & -ONE_CELL) / ONE_CELL,
                                        ((posY - (floorBoxDepth - ONE_PIXEL)) & -ONE_CELL) / ONE_CELL);

                /* the two back corners */
                s32 leftLayers = 0;
                s32 rightLayers;

                probeX = posX - (floorBoxWidth >> 1);
                probeY = posY - (floorBoxDepth - ONE_PIXEL);
                tile = map->map_tile_heights(probeX, probeY, &floor, &blockBottom, &blockTop, true,
                                             stoppedByTiles);
                if (tile->layers != 0 &&
                    (tile->floorSlope != TILE_SECRET || tile->kind != TILE_KIND_HAMMER_PASSES ||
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

                    map->map_tile_heights(posX + ((tileBoxWidth >> 1) - ONE_PIXEL),
                                          posY - (tileBoxDepth - ONE_PIXEL), &floor, &blockBottom, &blockTop,
                                          false, stoppedByTiles);
                    if (blockBottom >= 0 && ceiling > blockBottom)
                        ceiling = blockBottom;
                }

                if (ceiling == NO_CEILING)
                    ceiling = 0;

                height = bottom;
                hitCeiling = false;

                if (height > prevBottom)
                {
                    /* he rises: a ceiling throws him back, a block he comes up through carries him */
                    if (stoppedByTiles && ceiling > 0)
                    {
                        if (prevTop < ceiling + 8 * ONE_PIXEL && top > ceiling)
                        {
                            height = ceiling - tileBoxHeight;
                            hitCeiling = true;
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

                    if (shape - TILE_RISES_RIGHT <= 2 && topTile->kind != TILE_KIND_SURF_SLOPE)
                    {
                        slopeDir = shape - (TILE_RISES_RIGHT - SLOPE_RISES_RIGHT);

                        switch (topProbe)
                        {
                        case AT_LEFT:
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
                                tile = map->map_tile_heights(posX - (floorBoxWidth >> 1), posY, &floor,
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

                        case AT_BACK_RIGHT:
                            if (topTile->blockShape == TILE_RISES_RIGHT ||
                                topTile->blockShape == TILE_RISES_LEFT)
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
                                tile = map->map_tile_heights(posX + ((floorBoxWidth >> 1) - ONE_PIXEL), posY,
                                                             &floor, &blockBottom, &blockTop, true,
                                                             stoppedByTiles);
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

                    if (followsFloor)
                        maxStep = moveSpeed + ONE_PIXEL;
                    else
                        maxStep = 0;

                    if (cellStep == 0 && zOffset <= 0 && aboveFloor <= maxStep &&
                        (stoppedByTiles || (prev.zOffset == 0 && (topTile->layers & layers))))
                    {
                        aboveFloor = 0;
                    }

                    if (aboveFloor > 0 && zOffset == 0 && -speedZ >= aboveFloor && followsFloor)
                        aboveFloor = 0;
                    zOffset = aboveFloor;
                    posZ = bestTop;

                    onUpperFloor = 1;
                    bro_set_tile(this, topX, topY, topTile);
                }
                else
                {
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
                            if (floorTile->floorSlope == TILE_RISES_RIGHT ||
                                floorTile->floorSlope == TILE_RISES_LEFT)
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

    if (force && followsFloor && zOffset > 0 && jumpFrame >= 0)
    {
        zOffset = 0;
        jumpFrame = -1;
    }

    /* on his way down he does not end up with a corner in a tile */
    if (stoppedByTiles)
    {
        if (zOffset == 0 && prev.zOffset == 0)
            return;

        if (posZ + zOffset < prev.posZ + prev.zOffset)
        {
            u32 half = tileBoxWidth >> 1;
            s32 left = posX - half;
            s32 right = (posX + (half - ONE_PIXEL) + (ONE_PIXEL - 1)) & -ONE_PIXEL;
            s32 back = posY - (tileBoxDepth - ONE_PIXEL);
            s32 front = (posY + (ONE_PIXEL - 1)) & -ONE_PIXEL;
            s32 z = posZ + zOffset;
            u16 inBlocks;
            u32 slantedBlock;
            u16 onSlopes;
            u8 corners;
            struct MapTile *backLeft;
            struct MapTile *backRight;
            struct MapTile *frontLeft;
            struct MapTile *frontRight;
            s32 x;
            s32 y;
            u8 blockedSides;
            s32 floor;
            s32 blockBottom;
            s32 blockTop;

            if (z < 0)
                z = 0;

            inBlocks = 0;
            slantedBlock = 0;
            onSlopes = 0;
            corners = 0;
            backLeft =
                map->map_tile_heights(left, back, &floor, &blockBottom, &blockTop, true, stoppedByTiles);

            if (slopeDir == 0 && !(backLeft->layers & layers))
            {
                if (backLeft->floorSlope >= TILE_RISES_RIGHT)
                    floor = (floor + ONE_CELL) & -ONE_CELL;
                if (backLeft->blockShape - TILE_RISES_RIGHT <= 2)
                    blockTop = (blockTop + ONE_CELL) & -ONE_CELL;
            }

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
                    slantedBlock = (*(u32 *)backLeft & 0xF0000) >> 16;
                }

                if (blockTop >= z + stepUp)
                {
                    corners |= CORNER_BACK_LEFT;
                    inBlocks |= CORNER_BACK_LEFT;
                }
            }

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
                        slantedBlock = (*(u32 *)backRight & 0xF0000) >> 16;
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
                            slantedBlock = (*(u32 *)frontLeft & 0xF0000) >> 16;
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
                                slantedBlock = (*(u32 *)frontRight & 0xF0000) >> 16;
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

            if (corners != 0)
            {
                /* two corners of a side: that side is blocked; with only one it depends on the way he goes */
                blockedSides = 0;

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
                    y = (back + ONE_CELL) & -ONE_CELL;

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

                    posY = y + (tileBoxDepth - ONE_PIXEL);
                }
                else if (blockedSides & OBJ_SIDE_DOWN)
                {
                    y = front & -ONE_CELL;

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

                if (blockedSides & OBJ_SIDE_LEFT)
                {
                    x = (left + ONE_CELL) & -ONE_CELL;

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
                    x = right & -ONE_CELL;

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

                tileSides |= corners;
            }
        }
    }
}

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

    if (bottom < 0)
        bottom = 0;
    top = tileBoxHeight + bottom;

    map->map_tile_heights(left, back, &floor, &blockBottom, &blockTop, true, true);
    if (bottom < floor)
        return 1;
    if (bottom < blockTop && top >= blockBottom)
        return 1;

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
    s32 backY;
    s32 frontY;
    s32 aheadY;
    s32 posX;
    s32 rightX;

    union TileSidesByte hit;
    u8 side;
    s32 i;
    u8 sideCount;

    hit.raw = ((u8 *)this)[0x25];
    if (hit.bits.sides == 0)
        return -1;
    if (prev.objSides != 0)
        return -1;
    if (speedX != 0 && speedY != 0)
        return -1;

    /* only one side may be blocked */
    sideCount = 0;
    for (side = 1, i = 4; i != 0; side <<= 1, i--)
    {
        if (((((u32)hit.raw << 25) >> 28) & side) && ++sideCount == 2)
            break;
    }

    if (sideCount != 1)
        return -1;

    stopped = 0;
    bottom = posZ + zOffset;
    top = tileBoxHeight + bottom;

    if (speedX != 0)
    {
        s32 y;

        if (slideY != posY)
            return -1;

        if (speedX < 0)
        {
            aheadX = slideX - (tileBoxWidth >> 1);
        }
        else
        {
            s32 x = slideX - ONE_PIXEL;

            aheadX = (x + (tileBoxWidth >> 1) + (ONE_PIXEL - 1)) & -ONE_PIXEL;
        }

        y = slideY;
        y += ONE_PIXEL;
        backY = y - tileBoxDepth;
        frontY = ((y + (ONE_PIXEL - 1)) & -ONE_PIXEL) - ONE_PIXEL;

        map->map_tile_heights(aheadX, backY, &floor, &blockBottom, &blockTop, true, stoppedByTiles);
        if (bottom < floor || (blockBottom >= 0 && top > blockBottom && bottom < blockTop) ||
            (airborne && bottom > floor && bottom != blockTop))
            stopped = FIRST_PLACE;

        map->map_tile_heights(aheadX, frontY, &floor, &blockBottom, &blockTop, true, stoppedByTiles);
        if (bottom < floor || (blockBottom >= 0 && top > blockBottom && bottom < blockTop) ||
            (airborne && bottom > floor && bottom != blockTop))
            stopped |= LAST_PLACE;

        if (stopped == FIRST_PLACE)
        {
            posY = (posY + ONE_PIXEL) & -ONE_PIXEL;
            return DIR8_DOWN;
        }

        if (stopped != LAST_PLACE)
            return -1;

        posY = ((posY + (ONE_PIXEL - 1)) & -ONE_PIXEL) - ONE_PIXEL;
        return DIR8_UP;
    }

    if (speedY == 0)
        return -1;
    if (slideX != this->posX)
        return -1;

    if (speedY > 0)
        aheadY = posY + ONE_PIXEL;
    else
        aheadY = posY - tileBoxDepth;

    u32 width = tileBoxWidth;
    s32 x = this->posX - (width >> 1);

    posX = this->posX;
    rightX = (x + width + (ONE_PIXEL - 1)) & -ONE_PIXEL;

    map->map_tile_heights(x, aheadY, &floor, &blockBottom, &blockTop, true, stoppedByTiles);

    if (bottom < floor || (blockBottom >= 0 && top > blockBottom && bottom < blockTop) ||
        (airborne && bottom > floor && bottom != blockTop))
        stopped = FIRST_PLACE;

    map->map_tile_heights(posX - ONE_PIXEL, aheadY, &floor, &blockBottom, &blockTop, true, stoppedByTiles);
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

    if (stopped == FIRST_PLACE)
    {
        this->posX = (this->posX + 2 * ONE_PIXEL) & -2 * ONE_PIXEL;
        return DIR8_RIGHT;
    }

    if (stopped != LAST_PLACE)
        return -1;

    this->posX = (this->posX - ONE_PIXEL) & -2 * ONE_PIXEL;
    return DIR8_LEFT;
}

/* Looks for an object that the bro's hammer or hand reaches, in front of him or, for enemies, a
 * little further. The hammer only hits while its sprite comes down. Returns 1 when it is stopped by the
 * object. */
bool Bro::tool_hits_obj(u32 tool, struct FieldObj **list, u32 count)
{
    s32 reachTop;
    s32 reachBottom;
    s32 enemyLeft;
    s32 objLeft;
    s32 enemyRight;
    s32 objRight;
    s32 enemyBack;
    s32 objBack;
    s32 enemyFront;
    s32 objFront;
    s32 remaining;

    if (tool != TOOL_HAND && (!mini || sprite->frame < 3 || sprite->frame > 4) &&
        (sprite->frame < 3 || sprite->frame > 4))
        return false;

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

    for (remaining = count; remaining != 0; remaining--, list++)
    {
        struct Enemy *other = (struct Enemy *)*list;
        s32 part = 0;

        while (1)
        {
            if (other->index != index && other->active && !other->disabled &&
                other->type != FIELD_OBJ_SCREEN && (other->solidToBros || other->touchable))
            {
                if (other->type == FIELD_OBJ_ENEMY
                        ? area_hits_obj(other, enemyLeft, enemyRight, enemyBack, enemyFront)
                        : area_hits_obj(other, objLeft, objRight, objBack, objFront))
                {
                    s32 otherZ = other->posZ + other->zOffset;

                    if (reachBottom < otherZ + other->boxHeight && reachTop > otherZ)
                    {
                        if (stoppedByObjs &
                            (tool == TOOL_HAMMER ? other->savedSolidToBros : other->solidToBros))
                        {
                            objSides |= gDirFrontSides[this->dir];
                        }

                        if (other->stoppedByBros & solidToObjs)
                            (*list)->objSides |= gDirRearSides[this->dir];

                        if (interacts)
                        {
                            u8 stopped = stoppedByObjs;
                            u8 touchable = other->touchable;
                            if ((stopped & touchable) && sides == 0)
                            {
                                contactIndex = other->index;
                                contactChild = part;
                                sides = gDirFrontSides[this->dir];
                                contactTool = tool;
                            }
                        }

                        if (tool == TOOL_HAMMER ? other->savedSolidToBros : other->solidToBros)
                            return true;
                    }
                }
            }

            /* the second part of an enemy */
            if (other->type != FIELD_OBJ_ENEMY || other->body == NULL || !other->body->active)
                break;

            other = (struct Enemy *)other->body;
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
    s32 reachTop;
    s32 reachBottom;
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    u32 i;
    struct MapTile *tile;

    if (tool != TOOL_HAND && (!mini || sprite->frame < 3 || sprite->frame > 4) &&
        (sprite->frame < 3 || sprite->frame > 4))
        return false;

    offsets = gProbeRows[tool][dir];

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

    reachTop += posZ;
    reachBottom += posZ;
    for (i = 0; i <= 8; i++)
    {
        s32 x = posX + offsets[gShotProbePoints[i * 2]];
        s32 y = posY + offsets[gShotProbePoints[i * 2 + 1]];

        tile = map->map_tile_heights(x, y, &floor, &blockBottom, &blockTop, true, stoppedByTiles);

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

/* Looks for something above the buried bro. He cannot come out there unless it allows it. */
void Bro::scan_objs_above(struct FieldObj **list, s32 count)
{
    s32 left = posX - (boxWidth >> 1);
    s32 front = posY + boxOfsY;
    struct FieldObj *found = NULL;
    s32 i;
    s32 overlapRight;
    s32 overlapY;

    for (i = 0; i < count; i++, list++)
    {
        struct Enemy *other = (struct Enemy *)*list;
        s32 part = 0;

        while (1)
        {
            if (other->active && other->touchable)
            {
                u16 otherWidth = other->boxWidth;
                u16 otherDepth = other->boxDepth;
                u16 width = boxWidth;
                u16 depth = boxDepth;
                s32 overlapLeft = otherWidth;

                overlapLeft = other->posX - (overlapLeft >> 1);
                if (overlapLeft < left)
                {
                    overlapRight = overlapLeft + otherWidth;
                    overlapLeft = left;
                }
                else
                {
                    overlapRight = left + width;
                }

                if (overlapRight - overlapLeft > 0)
                {
                    s32 otherFront = other->posY + other->boxOfsY;

                    if (otherFront > front)
                        overlapY = front - (otherFront - otherDepth);
                    else
                        overlapY = otherFront - (front - depth);

                    if (overlapY > 0)
                    {
                        s32 above = other->posZ + other->zOffset - posZ;

                        if (other->solidToBros ? above <= 40 * ONE_PIXEL : above <= 0)
                        {
                            blockIndex = other->index;
                            found = other;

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

            other = (struct Enemy *)other->body;
            if (other == NULL || !other->active)
                break;
            if (++part > 1)
                break;
        }
    }

    restore_action_set();
    if (found != NULL && !found->allowsActions)
        button->blockReasons |= BLOCK_JUMP;
}

/* Gives the shot a new sprite after a menu or battle, an empty one while it is not active. The sprite's
 * colours use palette slot 12; the animation goes by the direction. */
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

    spriteId = gAttachedSpriteProtoTable[kind - TOOL_SPRAY];
    obj_palettes_load(0, PALETTES_WATER, 0, 0, 0, &paletteSlots, 12);
    sprite = sprite_new(0, spriteId, 1, -1, -1, -1, -1);
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + dir];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    sprite_set_anim(sprite, anim, -1, NULL, 0);

    sprite_enlist(sprite);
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
void WaterShot::start(u32 kind, struct FieldObj *bro, s32 frame)
{
    struct Sprite *sprite;
    const u8 *shape;
    u32 spriteId;
    u32 anim;
    u32 flipped;
    u8 attr;
    s32 x;
    s32 y;

    this->kind = kind;
    kind -= TOOL_SPRAY;
    spriteId = gAttachedSpriteProtoTable[kind];
    sprite_change(this->sprite, 0, spriteId, 1, -1, -1, -1, -1);
    sprite = this->sprite;

    dir = bro->dir;
    attr = gFrameAttrTable[FRAME_ATTR_8DIR_MIRRORED + dir];
    anim = attr & 0x7F;
    flipped = attr >> 7;
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    sprite_enlist(this->sprite);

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

    shape = &gPartShapeRow00[this->sprite->spriteId * SIZE_ROW_LENGTH];
    boxWidth = ((((shape[0] >> 3) << 1) & 0x3F) + 2) * ONE_PIXEL;
    boxHeight = ((((shape[0] << 3) | (shape[1] >> 5)) & 0x3F) + 1) * ONE_PIXEL;
    boxDepth = ((((shape[1] << 1) | (shape[2] >> 7)) & 0x3F) + 1) * ONE_PIXEL;
    tileBoxWidth = ((((shape[2] >> 2) << 1) & 0x3F) + 2) * ONE_PIXEL;
    tileBoxHeight = ((((shape[2] << 4) | (shape[3] >> 4)) & 0x3F) + 1) * ONE_PIXEL;
    tileBoxDepth = ((((shape[3] << 2) | (shape[4] >> 6)) & 0x3F) + 1) * ONE_PIXEL;

    speed = gAttachedSpriteSpeedTable[kind];
    speedX = (s16)speed * gDirectionStepVectors[dir * 2] / ONE_PIXEL;
    speedY = (s16)speed * gDirectionStepVectors[dir * 2 + 1] / ONE_PIXEL;
    range = gAttachedSpriteLimitTable[kind] * ONE_PIXEL;

    posX = x + gAttachedSpriteOffsetTable[kind * 16 + dir * 2];
    posY = y + gAttachedSpriteOffsetTable[kind * 16 + dir * 2 + 1];
    depthLayer = (dir >= DIR8_DOWN_RIGHT && dir <= DIR8_DOWN_LEFT) ? 13 : 14;

    map = bro->map;
    solid = gSpriteFlipTable[kind];
    active = 1;
    travelled = 0;
    objSides = 0;
    tileSides = 0;
    owner = (struct Bro *)bro;
}

/* One frame of a shot. Animation n + 5 is the splash of animation n; when it has ended the shot is no longer
 * active. Kind 4 splashes at once, the others fly until they hit something or reach their range. */
void WaterShot::step(struct FieldObj **list, u32 count)
{
    s32 frame;

    if (active)
    {
        if (sprite->anim >= SHOT_SPLASH)
        {
            if (sprite->hidden)
                active = 0;
        }
        else if (kind == TOOL_SPIT_ALL)
        {
            sprite_set_anim(sprite, sprite->anim + SHOT_SPLASH, 0, NULL, 0);
            resolve_contacts(list, count);
        }
        else
        {
            posX += speedX;
            posY += speedY;

            travelled += speed;
            if (travelled > range)
            {
                end();
            }
            else
            {
                resolve_contacts(list, count);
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

                settle_on_tiles();
            }
        }
    }
}

/* Takes the priority of the shot's sprite from the map, as FieldObj::update_priority does. */
void WaterShot::update_priority()
{
    s32 x = posX / ONE_CELL;
    s32 y = posY / ONE_CELL;
    struct MapTile *tile = map->tile_at(x, y);
    s32 i;
    s32 last;
    s32 lastRow;
    s32 prio;
    s32 tilePrio;

    if (onUpperFloor)
    {
        prio = tile->prioTop;
    }
    else
    {
        prio = tile->prio;
        i = (posX - 8 * ONE_PIXEL) / ONE_CELL;
        last = (posX + 7 * ONE_PIXEL) / ONE_CELL;
        for (; i <= last; i++)
        {
            tile = map->tile_at(i, y);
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
struct RoomZone *WaterShot::find_zone(struct RoomZoneTable *table)
{
    s32 pointX;
    s32 pointY;
    s32 pointZ;
    u16 width;
    s32 depth;
    s32 zoneCount;
    s32 i;
    s32 front;
    s32 bottom;
    s32 top;
    s32 height;
    s32 eighths;
    struct RoomZone *zone;

    if (active && kind == TOOL_SPIT_ALL)
    {
        pointX = posX / ONE_PIXEL;
        pointY = posY / ONE_PIXEL;
        pointZ = (posZ + zOffset) / ONE_PIXEL;
        width = tileBoxWidth / ONE_PIXEL;

        depth = tileBoxDepth / ONE_PIXEL;
        zoneCount = table->count;
        zone = (struct RoomZone *)((u8 *)table - ((table->offset[1] << 8) | table->offset[0]));
        for (i = 0; i < zoneCount; i++, zone++)
        {
            s32 left = zone->cellX * 16;
            s32 rightEnd = left + zone->width * 16;
            s32 right = rightEnd - 1;
            s32 back = zone->cellY * 16;
            s32 frontEnd = back + zone->depth * 16;

            front = frontEnd - 1;
            bottom = (zone->z & ZONE_SIZE_MASK) << 3;
            eighths = zone->height & ZONE_SIZE_MASK;
            height = 255 * 8;

            if (eighths != ZONE_ENDLESS)
                height = eighths << 3;
            top = bottom + height;

            if ((zone->trigger & 3) == ZONE_TOUCH)
            {
                left -= width >> 1;
                right += width >> 1;
                back -= 1;
                front = frontEnd + (depth - 2);
            }
            else
            {
                left += 4;
                right = rightEnd - 5;
                back += 7;
            }

            if (pointX < left || pointX > right || pointY < back || pointY > front || pointZ < bottom ||
                pointZ > top)
            {
                continue;
            }

            if (height == 0 && zOffset != 0)
                continue;
            return zone;
        }
    }

    return NULL;
}

/* Stops the shot at the first object it hits; one that puts up a script gets it as the leading bro's
 * touch. */
void WaterShot::resolve_contacts(struct FieldObj **list, s32 count)
{
    struct Enemy *other;
    s32 left;
    s32 front;
    s32 bottom;
    s32 i;
    s32 part;
    s32 otherWidth;
    s32 otherDepth;
    s32 otherHeight;
    s32 shotDepth;
    s32 shotHeight;
    s32 shotWidth;
    s32 overlapY;
    s32 otherPrevX;
    s32 prevX;
    s32 prevMiddle;
    s32 otherPrevMiddle;
    u8 side;
    u8 otherSide;

    left = posX - (boxWidth >> 1);
    front = posY;
    bottom = posZ + zOffset;
    for (i = 0; i < count; i++, list++)
    {
        other = (struct Enemy *)*list;
        for (part = 0; part <= 1; part++)
        {
            if (owner->index != other->index && other->active && !other->disabled)
            {
                otherWidth = other->boxWidth;

                otherDepth = other->boxDepth;
                otherHeight = other->boxHeight;
                shotWidth = boxWidth;
                shotDepth = boxDepth;
                shotHeight = boxHeight;

                s32 otherLeft = other->posX - otherWidth / 2;
                s32 overlapX;
                if (otherLeft < left)
                    overlapX = otherLeft + otherWidth - left;
                else
                    overlapX = left + shotWidth - otherLeft;

                if (overlapX > 0)
                {
                    s32 otherFront = other->posY;
                    if (otherFront > front)
                        overlapY = front - (otherFront - otherDepth);
                    else
                        overlapY = otherFront - (front - shotDepth);

                    if (overlapY > 0)
                    {
                        s32 otherBottom = other->posZ + other->zOffset;
                        s32 overlapZ;
                        if (otherBottom <= bottom)
                            overlapZ = otherBottom + otherHeight - bottom;
                        else
                            overlapZ = bottom + shotHeight - otherBottom;

                        if (overlapZ > 0)
                        {
                            otherPrevX = other->prev.posX;
                            prevMiddle = prevY - (shotDepth / 2);
                            otherPrevMiddle = other->prev.posY - (otherDepth / 2);
                            prevX = this->prevX;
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
                                if (prevMiddle < otherPrevMiddle + (shotDepth + otherDepth) / 2 &&
                                    prevMiddle > otherPrevMiddle - (shotDepth + otherDepth) / 2)
                                {
                                    if (prevX < other->posX)
                                    {
                                        side = OBJ_SIDE_RIGHT;
                                        otherSide = OBJ_SIDE_LEFT;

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

                            if (other->solidToBros && solid)
                            {
                                objSides |= side;
                                other->objSides |= otherSide;
                            }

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

            if (other->type != FIELD_OBJ_ENEMY || other->body == NULL || !other->body->active)
                break;
            other = (struct Enemy *)other->body;
        }
    }
}

/* Stops the shot at the walls it has flown into since the last frame, or lets it slide along slanted corners,
 * and notes the sides in tileSides, which it returns. It works like FieldObj::stop_at_tiles. */
u8 WaterShot::stop_at_tiles()
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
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
    s32 dir;
    s32 pass;

    if (!this->solid)
        return tileSides;

    prevLeft = prevX - tileBoxWidth / 2;
    prevRight = prevLeft + tileBoxWidth;
    prevBack = prevY - (tileBoxDepth - ONE_PIXEL);
    prevFront = prevY + ONE_PIXEL;
    prevTop = prevZ + prevZOffset + tileBoxHeight;
    left = posX - tileBoxWidth / 2;
    right = left + tileBoxWidth;
    back = posY - (tileBoxDepth - ONE_PIXEL);
    front = back + tileBoxDepth;

    bottom = posZ + zOffset;
    top = bottom + tileBoxHeight;
    dir = this->dir;
    for (pass = 0; pass < 2; pass++)
    {
        const s8 *steps = &gWallSnapCommandTable[dir * 4];

        do
        {
            s32 stopX = posX;
            s32 stopY = posY;
            s32 stopped = 0;
            s32 step = *steps++;

            if (step > STEP_RIGHT && (pass == 0 || tileSides != 0))
                break;

            switch (step)
            {
            case STEP_BACK:
            {
                s32 i = prevLeft / ONE_CELL;
                s32 row = prevBack / ONE_CELL - pass;
                s32 last = (prevRight - ONE_PIXEL) / ONE_CELL;

                for (; i <= last; i++)
                {
                    s32 blockLeft;
                    s32 blockRight;
                    s32 blockFront;
                    s32 solid;
                    struct MapTile *tile = tile_heights(i, row, &floor, &blockBottom, &blockTop);

                    if (pass && (floor > prevZ && floor > bottom) && (row + 1) * ONE_CELL > back)
                    {
                        stopY = (row + 1) * ONE_CELL + (tileBoxDepth - ONE_PIXEL);
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_UP;

                        break;
                    }

                    if (!pass && (*(u32 *)tile << 12) >> 28 < BLOCK_BACK_HALF)
                        continue;
                    if (blockBottom < 0 || blockBottom >= top || blockTop <= bottom ||
                        blockBottom >= prevZ + prevZOffset + tileBoxHeight || blockTop <= prevZ)
                        continue;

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

                            stopX = (inX + (ONE_CELL - inX - inY) / 2 + blockLeft + tileBoxWidth / 2) & ~0xFF;
                            stopY =
                                (inY + (ONE_CELL - inY - inX) / 2 + blockBack + (tileBoxDepth - ONE_PIXEL)) &
                                ~0xFF;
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

                            stopX = (inY + (inX - inY) / 2 + blockLeft - tileBoxWidth / 2) & ~0xFF;
                            stopY = (inX + (inY - inX) / 2 + blockBack + (tileBoxDepth - ONE_PIXEL)) & ~0xFF;
                            stopped = STOPPED_X | STOPPED_Y;
                            tileSides |= OBJ_SIDE_UP;
                        }
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;

                        switch ((*(u32 *)tile << 12) >> 28)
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

            case STEP_FRONT:
            {
                s32 i = prevLeft / ONE_CELL;
                s32 row = (prevFront - ONE_PIXEL) / ONE_CELL + pass;
                s32 last = (prevRight - ONE_PIXEL) / ONE_CELL;

                for (; i <= last; i++)
                {
                    s32 blockLeft;
                    s32 blockRight;
                    s32 blockBack;
                    s32 solid;
                    struct MapTile *tile = tile_heights(i, row, &floor, &blockBottom, &blockTop);

                    if (pass && (floor > prevZ && floor > bottom) && row * ONE_CELL < front)
                    {
                        stopY = row * ONE_CELL - ONE_PIXEL;
                        stopped |= STOPPED_Y;
                        tileSides |= OBJ_SIDE_DOWN;

                        break;
                    }

                    if (!pass && (*(u32 *)tile << 12) >> 28 < BLOCK_BACK_HALF)
                        continue;
                    if (blockBottom < 0 || blockBottom >= top || blockTop <= bottom ||
                        blockBottom >= prevZ + prevZOffset + tileBoxHeight || blockTop <= prevZ)
                        continue;

                    blockLeft = i * ONE_CELL;
                    blockRight = (i + 1) * ONE_CELL;
                    blockBack = row * ONE_CELL;

                    if (tile->blockShape == BLOCK_FRONT_LEFT && i == prevLeft / ONE_CELL)
                    {
                        if ((front - blockBack) - (left - blockLeft) > 0)
                        {
                            s32 inY = front - blockBack;
                            s32 inX = left - blockLeft;

                            stopX = (inY + (inX - inY) / 2 + blockLeft + tileBoxWidth / 2) & ~0xFF;
                            stopY = (inX + (inY - inX) / 2 + blockBack - ONE_PIXEL) & ~0xFF;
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

                            stopX = (inX + (ONE_CELL - inX - inY) / 2 + blockLeft - tileBoxWidth / 2) & ~0xFF;
                            stopY = (inY + (ONE_CELL - inY - inX) / 2 + blockBack - ONE_PIXEL) & ~0xFF;
                            stopped = STOPPED_X | STOPPED_Y;
                            tileSides |= OBJ_SIDE_DOWN;
                        }
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;

                        switch ((*(u32 *)tile << 12) >> 28)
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
                    struct MapTile *tile = tile_heights(col, i, &floor, &blockBottom, &blockTop);

                    if (pass && (floor > prevZ && floor > bottom) && (col + 1) * ONE_CELL > left)
                    {
                        stopX = (col + 1) * ONE_CELL + tileBoxWidth / 2;
                        stopped |= STOPPED_X;
                        tileSides |= OBJ_SIDE_LEFT;

                        break;
                    }

                    if (!pass && (*(u32 *)tile << 12) >> 28 < BLOCK_BACK_HALF)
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

                            stopX = (inX + (ONE_CELL - inX - inY) / 2 + tileBoxWidth / 2 + blockLeft) & ~0xFF;
                            stopY =
                                (inY + (ONE_CELL - inY - inX) / 2 + (tileBoxDepth - ONE_PIXEL) + blockBack) &
                                ~0xFF;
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

                            stopX = (inY + (inX - inY) / 2 + blockLeft + tileBoxWidth / 2) & ~0xFF;
                            stopY = (inX + (inY - inX) / 2 + blockBack - ONE_PIXEL) & ~0xFF;
                            stopped = STOPPED_X | STOPPED_Y;
                            tileSides |= OBJ_SIDE_LEFT;
                        }
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;

                        switch ((*(u32 *)tile << 12) >> 28)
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
                    struct MapTile *tile = tile_heights(col, i, &floor, &blockBottom, &blockTop);

                    if (pass && (floor > prevZ && floor > bottom) && col * ONE_CELL < right)
                    {
                        stopX = col * ONE_CELL - tileBoxWidth / 2;
                        stopped |= STOPPED_X;
                        tileSides |= OBJ_SIDE_RIGHT;

                        break;
                    }

                    if (!pass && (*(u32 *)tile << 12) >> 28 < BLOCK_BACK_HALF)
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

                            stopX = (inY + (inX - inY) / 2 + blockLeft - tileBoxWidth / 2) & ~0xFF;
                            stopY = (inX + (inY - inX) / 2 + blockBack + (tileBoxDepth - ONE_PIXEL)) & ~0xFF;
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

                            stopX = (inX + (ONE_CELL - inX - inY) / 2 + blockLeft - tileBoxWidth / 2) & ~0xFF;
                            stopY = (inY + (ONE_CELL - inY - inX) / 2 + blockBack - ONE_PIXEL) & ~0xFF;
                            stopped = STOPPED_X | STOPPED_Y;
                            tileSides |= OBJ_SIDE_RIGHT;
                        }
                    }
                    else if (tile->kind != TILE_KIND_SHOTS_PASS && tile->kind != TILE_KIND_LEDGE_SHOTS_PASS)
                    {
                        solid = pass;

                        switch ((*(u32 *)tile << 12) >> 28)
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

            case STEP_BACK_LEFT:
            {
                s32 prevCol = prevLeft / ONE_CELL;
                s32 col = prevCol - 1;
                s32 prevRow = prevBack / ONE_CELL;
                s32 row = prevRow - 1;

                if (prevCol * ONE_CELL > left && prevRow * ONE_CELL > back)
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

/*
 * Gives a shot that has moved its new ground: the top of the block below it (then it is on the upper floor)
 * or the floor of the cell.
 */
void WaterShot::settle_on_tiles()
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    s32 blockZ; /* the top of the block below the this */
    s32 ceilZ;
    s32 floorZ;
    s32 shotZ;
    s32 height;
    struct MapTile tile;
    u8 onBlock;

    if (posX == prevX && posY == prevY && posZ == prevZ && zOffset == prevZOffset)
    {
        return;
    }

    ceilZ = MAX_HEIGHT;
    blockZ = 0;
    shotZ = posZ + zOffset;
    tile = *map->map_tile_heights(posX, posY, &floor, &blockBottom, &blockTop, true, true);

    if (blockTop >= 0)
    {
        u32 shape = tile.blockShape;

        if (shape == TILE_RISES_BACK)
            shape = 0; /* not used */
    }

    floorZ = floor;
    if (blockZ < blockTop)
        blockZ = blockTop;

    map->map_tile_heights(posX + ((tileBoxWidth >> 1) - ONE_PIXEL), posY - (tileBoxDepth - ONE_PIXEL), &floor,
                          &blockBottom, &blockTop, false, true);
    if (blockBottom >= 0 && ceilZ > blockBottom)
        ceilZ = blockBottom;
    if (ceilZ == MAX_HEIGHT)
        ceilZ = 0;

    height = shotZ;
    onBlock = false;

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
        zOffset = height - blockZ;
        if (zOffset < 0)
            zOffset = 0;

        posZ = blockZ;
        onUpperFloor = 1;
    }
    else
    {
        zOffset = height - floorZ;
        if (zOffset < 0)
            zOffset = 0;

        posZ = floorZ;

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
struct MapTile *WaterShot::tile_heights(s32 x, s32 y, s32 *floor, s32 *blockBottom, s32 *blockTop)
{
    struct MapTile *tile = map->tile_at(x, y);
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
