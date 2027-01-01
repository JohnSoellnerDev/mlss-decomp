/* The bros on the map: steering the one in front, the other following his trail, their buttons, joining and
 * parting, and all they do together (high jump, spin jump, water, burying, barrel, mini Mario, dash, walking
 * in step, surfing). */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_task.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_contacts.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_tools.h"
#include "field/bros/bro_walls.h"
#include "field/bros/bros.h"
#include "field/bros/bros_barrel.h"
#include "field/bros/bros_burn.h"
#include "field/bros/bros_bury.h"
#include "field/bros/bros_dash.h"
#include "field/bros/bros_hand_no_effect.h"
#include "field/bros/bros_high_jump.h"
#include "field/bros/bros_mini.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_spin_jump.h"
#include "field/bros/bros_squash.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_surf.h"
#include "field/bros/bros_sync.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/bros/bros_water.h"
#include "field/enemies/enemy_class.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_floor.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room.h"
#include "field/room_build.h"
#include "field/room_camera.h"
#include "field/room_change.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "field/shot.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "menu/credits.h"
#include "menu/items.h"
#include "menu/menu_draw.h"
#include "minigame/minigame_start.h"
#include "script/script_vars.h"
#include "struct/battle_params.h"
#include "struct/bean_spot.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/credits.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "struct/water_shot.h"
#include "struct/wipe_task.h"
#include "system/dma_queue.h"
#include "system/gbplayer.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"
#include "text/text_system.h"

/* ==========================================================================
 * Speed and sprites of the bros
 * ========================================================================== */

static void bro_set_speed(Bro *sub, s32 speed)
{
    sub->savedMoveSpeed = speed;
    sub->moveSpeed = speed;
    sub->walkSpeed = speed;
}

#define WATER_FALL_SPEED -0x200

u8 gAngleDirTable[] = {
#include "data/field/bros/bros/gAngleDirTable.inc"
};

static void bro_set_swim_sprite(Bro *sub)
{
    u16 id;

    if (sub->index == 0)
    {
        if (sub->mini)
            id = BRO_SPRITE_MINI_MARIO_SWIM;
        else
            id = BRO_SPRITE_MARIO_SWIM;
    }
    else
    {
        id = BRO_SPRITE_LUIGI_SWIM;
    }

    sub->set_sprite(id);
}

#define HOP_STEPS 25

/* of the one below, frame by frame */
s8 gHopCurveHeights[HOP_STEPS] = {
#include "data/field/bros/bros/gHopCurveHeights.inc"
};

#define SPRAY_STEPS 8

#define GROW_FRAMES 17

/* of Mario while he grows, frame by frame, in 16ths */
s8 gGrowWidths[GROW_FRAMES] = {
#include "data/field/bros/bros/gGrowWidths.inc"
};

s8 gGrowHeights[] = {
#include "data/field/bros/bros/gGrowHeights.inc"
};

#define DASH_SPEED (4 * ONE_PIXEL)

/* How the dash goes on after a frame */
enum DashChange
{
    DASH_GOES_ON,
    DASH_SLOWS_DOWN,
    DASH_WALK_BACK, /* unused: ends it with the one behind walking up to the other */
    DASH_ENDS
};

/* How long the bros walk in step */
#define SYNC_FRAMES 240

/* How it goes on after a frame */
enum SyncChange
{
    SYNC_GOES_ON,
    SYNC_WALK_BACK, /* unused: ends it with the one behind walking up to the other */
    SYNC_ENDS
};

/* The size of the bro who has been hit, for each frame: the width in 16ths, the height in parts of his own */
struct SquashSize
{
    s8 width, height;
} __attribute__((packed));

/* nothing uses them */
SquashSize gUnusedSquashSizes[] = {
#include "data/field/bros/bros/gUnusedSquashSizes.inc"
};

SquashSize gSquashLuigiSizes[] = {
#include "data/field/bros/bros/gSquashLuigiSizes.inc"
};

SquashSize gSquashMarioSizes[] = {
#include "data/field/bros/bros/gSquashMarioSizes.inc"
};

#include "data/field/bros/bros/gBroActionLists_refs.inc"

s8 **gBroActionLists[] = {
#include "data/field/bros/bros/gBroActionLists.inc"
};

u8 gDpadHeadingTable[] = {
#include "data/field/bros/bros/gDpadHeadingTable.inc"
};

/* The same where only up and down lead on; nothing uses it */
u8 gUnusedDpadHeadings[] = {
#include "data/field/bros/bros/gUnusedDpadHeadings.inc"
};

u8 gButtonBlockMasks[] = {
#include "data/field/bros/bros/gButtonBlockMasks.inc"
};

u8 gDirSideMasks[] = {
#include "data/field/bros/bros/gDirSideMasks.inc"
};

u8 gButtonIconTiles[] = {
#include "data/field/bros/bros/gButtonIconTiles.inc"
};

u8 gButtonIconSizes[] = {
#include "data/field/bros/bros/gButtonIconSizes.inc"
};

#define SQUASH_FRAMES 0x30
#define MARIO_HEIGHT  32
#define LUIGI_HEIGHT  36

/* Speeds on the board, 8.8 pixels per frame */
#define SURF_START_SPEED 0x99

#define SURF_MAX_SPEED      (3 * ONE_PIXEL)
#define SURF_ACCEL          0x19
#define SURF_BRAKE          12   /* down to one pixel per frame */
#define SURF_MIN_TURN_SPEED 0x18 /* slower the board does not turn */
#define SURF_ASHORE_SPEED   (2 * ONE_PIXEL)

/* How far a turn has come (8.8 of a heading) when the board shows the next direction */
#define TURN_SHOWS_FIRST 0x1555

#define TURN_SHOWS_SECOND 0x3555

/* Where the whirlpool of a room leads */
struct WhirlpoolExit
{
    u16 room; /* the one the whirlpool is in */
    u16 filler2;
    RoomExit exit;
};

u8 gButtonScriptValues[] = {
#include "data/field/bros/bros/gButtonScriptValues.inc"
};

GlowStep gHandChargeSteps[] = {
#include "data/field/bros/bros/gHandChargeSteps.inc"
};

u16 gButtonSwitchFlags[] = {
#include "data/field/bros/bros/gButtonSwitchFlags.inc"
};

u16 gButtonActionFlags[] = {
#include "data/field/bros/bros/gButtonActionFlags.inc"
};

u8 gButtonActionSounds[] = {
#include "data/field/bros/bros/gButtonActionSounds.inc"
};

s8 gEnterRoomSpeeds[] = {
#include "data/field/bros/bros/gEnterRoomSpeeds.inc"
};

u16 gHammerColors[] = {
#include "data/field/bros/bros/gHammerColors.inc"
};

s16 gFrontBroCorners[] = {
#include "data/field/bros/bros/gFrontBroCorners.inc"
};

u16 gSpitHammerHeights[] = {
#include "data/field/bros/bros/gSpitHammerHeights.inc"
};

/* how high the one behind stands, and how wide Mario gets, for each step */
u16 gSpraySizes[] = {
#include "data/field/bros/bros/gSpraySizes.inc"
};

u16 gBuryHammerHeights[] = {
#include "data/field/bros/bros/gBuryHammerHeights.inc"
};

GlowStep gBarrelHandChargeSteps[] = {
#include "data/field/bros/bros/gBarrelHandChargeSteps.inc"
};

u16 gShrinkHammerHeights[] = {
#include "data/field/bros/bros/gShrinkHammerHeights.inc"
};

/* The object the bro touches */
u16 gGrowHammerHeights[] = {
#include "data/field/bros/bros/gGrowHammerHeights.inc"
};

ComboGlowStep gDashChargeSteps[] = {
#include "data/field/bros/bros/gDashChargeSteps.inc"
};

/* 3 for each direction: the pad may point there without slowing the bros down */
u16 gDashSteerKeys[] = {
#include "data/field/bros/bros/gDashSteerKeys.inc"
};

GlowStep gSyncChargeSteps[] = {
#include "data/field/bros/bros/gSyncChargeSteps.inc"
};

ComboGlowStep gBurnChargeSteps[] = {
#include "data/field/bros/bros/gBurnChargeSteps.inc"
};

ComboGlowStep gZapChargeSteps[] = {
#include "data/field/bros/bros/gZapChargeSteps.inc"
};

ComboGlowStep gIdleBurnChargeSteps[] = {
#include "data/field/bros/bros/gIdleBurnChargeSteps.inc"
};

ComboGlowStep gIdleHandChargeSteps[] = {
#include "data/field/bros/bros/gIdleHandChargeSteps.inc"
};

WhirlpoolExit gWhirlpoolExits[] = {
#include "data/field/bros/bros/gWhirlpoolExits.inc"
};

u16 gSurfTurnKeys[] = {
#include "data/field/bros/bros/gSurfTurnKeys.inc"
};

s8 gSurfTurnAngles[] = {
#include "data/field/bros/bros/gSurfTurnAngles.inc"
};

u16 gSurfBrakeKeys[] = {
#include "data/field/bros/bros/gSurfBrakeKeys.inc"
};

/* Gives each bro the jump on his button. */
void Room::init_buttons()
{
    gMemFill(0, buttons, sizeof buttons);

    for (s32 slot = 0; slot < 2; slot++)
    {
        buttons[slot].actionSet = ACTIONS_NORMAL;
        buttons[slot].actionLists[0] = gBroActionLists[slot * 2];
        buttons[slot].actionLists[1] = gBroActionLists[slot * 2 + 1];

        buttons[slot].listPos[0] = 0;
        buttons[slot].listPos[1] = 0;
        buttons[slot].savedPos[0] = -1;
        buttons[slot].savedPos[1] = -1;
        buttons[slot].savedPosB[0] = -1;
        buttons[slot].savedPosB[1] = -1;
        buttons[slot].action = BUTTON_JUMP;
        buttons[slot].blockReasons = 0;
    }
}

/* ==========================================================================
 * Pair moves: both bros take one state together
 * ========================================================================== */

/* Puts both bros into the state `mode` (enum PairMove): their sprites, speeds, buttons and what they can
 * pass. PAIR_MOVE_NONE ends all of it; with `unstick` the one behind is put onto the other if he is stuck
 * there. */
void Room::bros_set_pair_move(u32 mode, u32 unstick)
{
    Bro *mario;
    Bro *luigi;
    u16 slots;

    pairMove = mode;
    maySwitch = this->together ^ 1;
    inAction = 0;
    backApproaches = 0;
    front->drawnBelowAll = 0;

    /* the bro in front is Mario (index 0) or Luigi */
    if (front->index == 0)
    {
        mario = front;
        luigi = back;
    }
    else
    {
        luigi = front;
        mario = back;
    }

    /* no water shots and no hand sounds from the last state */
    waterShots = 0;
    bros_stop_hand_sounds();

    switch (mode)
    {
    case PAIR_MOVE_NONE:
        /* the one behind is stuck: he is put onto the other one */
        if (unstick && bro_is_stuck(back))
        {
            back->posX = front->posX;
            back->posY = front->posY;
            back->posZ = front->posZ;
            back->zOffset = front->zOffset;
            back->prev.posX = front->prev.posX;
            back->prev.posY = front->prev.posY;
            back->prev.posZ = front->prev.posZ;
            back->prev.zOffset = front->prev.zOffset;
        }

        /* the buttons go back to normal; talk and look wait until they are over */
        if (front->button->actionSet == ACTIONS_TALK || front->button->actionSet == ACTIONS_LOOK)
            front->button->nextActionSet = ACTIONS_NORMAL;
        else
            front->button->actionSet = ACTIONS_NORMAL;

        /* the front one walks at normal speed, on his own */
        front->walkSpeed = front->moveSpeed = front->savedMoveSpeed = walkSpeed;
        front->joined = 0;
        front->busy = 0;
        front->passesHardFloor = 1;
        front->passesLedges = 1;
        front->airborne = 0;
        front->followsFloor = 1;

        /* his own sprite, at normal size */
        front->set_sprite(front->index == 0 ? BRO_SPRITE_MARIO : BRO_SPRITE_LUIGI);
        front->sprite->scaleX = front->sprite->scaleY = 0x100;
        front->shadowOnGround = 0;
        front->spriteOfsY = 0;
        front->mini = 0;
        front->underground = 0;
        front->waterFilled = 0;
        front->inBarrel = 0;
        front->onlyMeetsBoards = 0;

        back->insideObj = 0;
        back->onTileCorners = 0;

        /* the button gets back its place in the list */
        if (front->button->savedPos[0] != -1)
        {
            front->button->listPos[0] = front->button->savedPos[0];
            front->button->savedPos[0] = -1;
        }

        /* the bros may switch again */
        maySwitch = 1;
        resumesPairMove = 0;

        /* the one behind: the same for his button */
        if (back->button->actionSet == ACTIONS_TALK || back->button->actionSet == ACTIONS_LOOK)
            back->button->nextActionSet = ACTIONS_NORMAL;
        else
            back->button->actionSet = ACTIONS_NORMAL;

        back->joined = 0;
        back->busy = 0;
        back->airborne = 0;
        back->followsFloor = 1;
        back->set_sprite(back->index == 0 ? BRO_SPRITE_MARIO : BRO_SPRITE_LUIGI);
        back->sprite->scaleX = back->sprite->scaleY = 0x100;
        back->shadowOnGround = 0;
        back->spriteOfsY = 0;
        back->onTileCorners = 0;

        /* his button place comes back; apart it is kept for later */
        if (this->together)
        {
            if (back->button->savedPos[0] != -1)
            {
                back->button->listPos[0] = back->button->savedPos[0];
                back->button->savedPos[0] = -1;
            }
        }
        else if (back->button->savedPos[0] != -1)
        {
            back->button->savedPosB[0] = back->button->savedPos[0];
            back->button->savedPos[0] = -1;
        }

        /* the one behind is normal size, not in water or a barrel */
        back->mini = 0;
        back->underground = 0;
        back->waterFilled = 0;
        back->inBarrel = 0;
        back->onlyMeetsBoards = 0;

        /* together, the one behind walks at normal speed */
        if (this->together)
            back->walkSpeed = back->moveSpeed = back->savedMoveSpeed = walkSpeed;

        break;

    case PAIR_MOVE_WATER:
        if (mario->exhausted)
            mario->end_exhausted();

        obj_palettes_load(0, PALETTES_WATER, 0, 0, 0, &slots, 12);

        if (mario->button->actionSet == ACTIONS_TALK || mario->button->actionSet == ACTIONS_LOOK)
            mario->button->nextActionSet = ACTIONS_WATER;
        else
            mario->button->actionSet = ACTIONS_WATER;

        /* Mario swims, full of water */
        bro_set_speed(mario, 0x100 >> underwater);
        mario->mini = 0;
        mario->waterFilled = 1;
        mario->set_sprite(BRO_SPRITE_MARIO_FULL);

        /* Mario holds three shots of water */
        if (waterShots == 0)
            waterShots = 3;
        if (!this->together && leftBro == NO_BRO_LEFT)
            bros_join(0);
        if (mario->button->savedPos[0] == -1)
            mario->button->savedPos[0] = mario->button->listPos[0];

        /* Mario's button starts at its first water action */
        mario->button->listPos[0] = 0;

        /* Luigi's button shows the water actions too */
        if (luigi->button->actionSet == ACTIONS_TALK || luigi->button->actionSet == ACTIONS_LOOK)
            luigi->button->nextActionSet = ACTIONS_WATER;
        else
            luigi->button->actionSet = ACTIONS_WATER;

        luigi->underground = 0;
        luigi->inBarrel = 0;
        luigi->onlyMeetsBoards = 0;
        if (this->together)
            bro_set_speed(luigi, 0x100 >> underwater);

        break;

    case PAIR_MOVE_MINI:
        if (mario->exhausted)
            mario->end_exhausted();

        /* Mario's button shows the mini actions */
        if (mario->button->actionSet == ACTIONS_TALK || mario->button->actionSet == ACTIONS_LOOK)
            mario->button->nextActionSet = ACTIONS_MINI;
        else
            mario->button->actionSet = ACTIONS_MINI;

        /* mini Mario, with the small sprite */
        bro_set_speed(mario, 0x200 >> underwater);
        mario->mini = 1;
        mario->waterFilled = 0;
        mario->set_sprite(BRO_SPRITE_MINI_MARIO);

        /* Luigi's button shows the mini actions too */
        if (luigi->button->actionSet == ACTIONS_TALK || luigi->button->actionSet == ACTIONS_LOOK)
            luigi->button->nextActionSet = ACTIONS_MINI;
        else
            luigi->button->actionSet = ACTIONS_MINI;

        luigi->underground = 0;
        luigi->inBarrel = 0;
        luigi->onlyMeetsBoards = 0;
        if (this->together)
            bro_set_speed(luigi, 0x200 >> underwater);

        break;

    case PAIR_MOVE_UNDERGROUND:
        if (luigi->exhausted)
            luigi->end_exhausted();

        /* Luigi's button shows the buried actions */
        if (luigi->button->actionSet == ACTIONS_TALK || luigi->button->actionSet == ACTIONS_LOOK)
            luigi->button->nextActionSet = ACTIONS_UNDERGROUND;
        else
            luigi->button->actionSet = ACTIONS_UNDERGROUND;

        /* Luigi is buried: his own sprite, and he passes the floor */
        bro_set_speed(luigi, 0x100 >> underwater);
        luigi->set_sprite(BRO_SPRITE_LUIGI_BURIED);
        luigi->underground = 1;
        luigi->inBarrel = 0;
        luigi->airborne = 1;
        luigi->passesHardFloor = 0;
        luigi->passesLedges = 0;
        luigi->drawnBelowAll = 1;
        luigi->onlyMeetsBoards = 0;

        /* the button place of Luigi is kept for later */
        if (this->together || luigi->leads)
        {
            if (luigi->button->savedPos[0] == -1)
                luigi->button->savedPos[0] = luigi->button->listPos[0];
        }
        else
        {
            if (luigi->button->savedPosB[0] != -1)
                luigi->button->savedPos[0] = luigi->button->savedPosB[0];

            luigi->button->savedPosB[0] = luigi->button->listPos[0];
        }

        luigi->button->listPos[0] = 0;

        /* Mario's button shows the buried actions too */
        if (mario->button->actionSet == ACTIONS_TALK || mario->button->actionSet == ACTIONS_LOOK)
            mario->button->nextActionSet = ACTIONS_UNDERGROUND;
        else
            mario->button->actionSet = ACTIONS_UNDERGROUND;

        /* Mario is normal size, not full of water */
        mario->mini = 0;
        mario->waterFilled = 0;
        if (this->together)
            bro_set_speed(mario, 0x100 >> underwater);

        break;

    case PAIR_MOVE_BARREL:
        if (luigi->exhausted)
            luigi->end_exhausted();

        if (luigi->button->actionSet == ACTIONS_TALK || luigi->button->actionSet == ACTIONS_LOOK)
            luigi->button->nextActionSet = ACTIONS_BARREL;
        else
            luigi->button->actionSet = ACTIONS_BARREL;

        /* Luigi gets into the barrel: his sprite, and only boards touch him */
        bro_set_speed(luigi, 0x100 >> underwater);
        luigi->underground = 0;
        luigi->inBarrel = 1;
        luigi->onlyMeetsBoards = 1;
        luigi->set_sprite(BRO_SPRITE_LUIGI_BARREL);

        if (this->together || luigi->leads)
        {
            if (luigi->button->savedPos[0] == -1)
                luigi->button->savedPos[0] = luigi->button->listPos[0];
        }
        else
        {
            if (luigi->button->savedPosB[0] != -1)
                luigi->button->savedPos[0] = luigi->button->savedPosB[0];

            luigi->button->savedPosB[0] = luigi->button->listPos[0];
        }

        luigi->button->listPos[0] = 0;

        /* Mario's button shows the barrel actions */
        if (mario->button->actionSet == ACTIONS_TALK || mario->button->actionSet == ACTIONS_LOOK)
            mario->button->nextActionSet = ACTIONS_BARREL;
        else
            mario->button->actionSet = ACTIONS_BARREL;

        mario->mini = 0;
        mario->waterFilled = 0;
        if (this->together)
            bro_set_speed(mario, 0x100 >> underwater);

        break;
    }

    /* the one in front stands and turns to walk */
    flying = 0;
    front->action = ACTION_STAND;
    front->state = OBJ_STATE_TURN_WALK;

    /* the one behind stands too, together or busy with his own action */
    if (this->together || back->action > BRO_HAND_FLAME)
    {
        back->action = ACTION_STAND;
        back->state = OBJ_STATE_TURN_WALK;
    }

    /* the things attached to them are removed; the buttons show the new actions */
    sprite_delist(front->attached);
    sprite_delist(back->attached);
    bro_update_button(front, 0, 0);
    bro_update_button(back, this->together, 0);
    bros_line_up(0);
}

/* Room::bros_set_pair_move for the scripts. */
void Room::bros_set_pair_move_unstuck(u32 mode)
{
    bros_set_pair_move(mode, 1);
}

/* ==========================================================================
 * Stairs: the slowdown of the bro behind
 * ========================================================================== */

/* How much the stairs slow the bro behind down, so that he keeps up with the one in front. */
void Room::back_bro_update_slowdown()
{
    u8 facing = back->heading >> 5;

    /* the stairs slow the one in front */
    if (front->slowdown != 0)
    {
        /* the one in front is on a slope that rises towards the back */
        if (front->slopeDir == SLOPE_RISES_BACK)
        {
            if (front->slowdown == 1)
            {
                /* the one behind is on such a slope too */
                if (back->slopeDir == SLOPE_RISES_BACK)
                {
                    /* not jumping: sideways on the stairs there is no slowdown */
                    if (front->jumpFrame == -1)
                    {
                        if (facing == DIR8_LEFT || facing == DIR8_RIGHT)
                            back->slowdown = 0;
                        else
                            back->slowdown = 1;
                    }
                    else if (facing == DIR8_LEFT || facing == DIR8_RIGHT)
                    {
                        back->slowdown = front->slowdown;
                    }
                    else
                    {
                        back->slowdown = front->slowdown + 1;
                    }
                }
                else
                {
                    back->slowdown = 0;
                }
            }
            else if (back->slopeDir == SLOPE_RISES_BACK)
            {
                if (facing == DIR8_LEFT || facing == DIR8_RIGHT)
                    back->slowdown = 1;
                else
                    back->slowdown = 2;
            }
            else
            {
                back->slowdown = 1;
            }
        }
        else
        {
            back->slowdown = front->slowdown;
        }
    }
    else if (back->slopeDir == SLOPE_RISES_BACK)
    {
        if (facing == DIR8_LEFT || facing == DIR8_RIGHT)
            back->slowdown = front->slowdown;
        else
            back->slowdown = front->slowdown + 1;
    }
    else
    {
        back->slowdown = 0;
    }
}

/* A bro with at most 1 HP bends over while he stands still. */
void Room::bros_update_exhausted()
{
    if (front->joined ||
        (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_ANY)) != (A_BUTTON | B_BUTTON | DPAD_ANY))
    {
        if (front->exhausted)
            front->end_exhausted();
        if (back->exhausted)
            back->end_exhausted();
    }
    else
    {
        if (!front->mini && !front->underground && !front->waterFilled && !front->inBarrel &&
            front->action == ACTION_STAND && gParty->bros[front->index].hp <= 1)
            front->start_exhausted();
        else if (front->exhausted)
            front->end_exhausted();

        if (!back->mini && !back->underground && !back->waterFilled && !back->inBarrel &&
            back->action == ACTION_STAND && gParty->bros[back->index].hp <= 1)
            back->start_exhausted();
        else if (back->exhausted)
            back->end_exhausted();
    }
}

/* ==========================================================================
 * Walking and following: one frame of the bros
 * ========================================================================== */

/* One frame of the bros while they do nothing together: buttons, walking, following and what they touch. */
void Room::bros_step_walking()
{
    /* the room can turn the buttons off with a flag */
    if (test_flag(gGameVars->roomFlags, NULL, FLAG_ACTIONS_OFF))
    {
        front->button->blockReasons |= BLOCK_ALL;
        back->button->blockReasons |= BLOCK_ALL;
    }
    else
    {
        front->button->blockReasons = 0;
        back->button->blockReasons = 0;
    }

    /* while they walk in, the trail does not grow */
    s32 locked = entering != 0;

    if (phase != ROOM_IDLE)
    {
        FieldObj **entries;
        s32 i;

        /* the walk into the room: the bros settle on the floor */
        if (entering)
        {
            bros_step_entering();
            if (!front->offMap)
                front->settle_on_floor(this->entries, false, !underwater);
            if (together && !back->offMap)
                back->settle_on_floor(this->entries, false, !underwater);
            if (back->prev.zOffset < 0 && back->zOffset == 0)
                back->zOffset = front->zOffset;
        }

        /* objects that stand on a platform are carried along */
        for (i = 2, entries = this->entries; i < entryCount; i++)
            this->entries[i]->ride_platform(this->entries);

        /* the objects move and touch the bros */
        step_contacts();
        step_entries();
        entries[0]->ride_platform(entries);
        entries[1]->ride_platform(entries);
    }

    /* underwater, the walk speed goes up and down step by step */
    if (underwater && !(front->moveMode || front->jumpRuns) && !(back->moveMode || back->jumpRuns))
    {
        if (front->action <= ACTION_WALK)
            front->maxZ = front->posZ + 30 * ONE_PIXEL;
        if (back->action <= ACTION_WALK)
            back->maxZ = back->posZ + 30 * ONE_PIXEL;

        if (front->action == BRO_SWIM && back->action == BRO_SWIM)
        {
            front->walkSpeed = 0x200;
            back->walkSpeed = 0x200;
        }
        else if (front->action <= ACTION_WALK || back->action <= ACTION_WALK)
        {
            front->walkSpeed = 0x100;
            back->walkSpeed = 0x100;
        }

        if (front->moveSpeed < front->walkSpeed)
        {
            front->moveSpeed += 0x10;
            if (front->moveSpeed > front->walkSpeed)
                front->moveSpeed = front->walkSpeed;
        }
        else if (front->moveSpeed > front->walkSpeed)
        {
            front->moveSpeed -= 8;
            if (front->moveSpeed < front->walkSpeed)
                front->moveSpeed = front->walkSpeed;
        }

        back->moveSpeed = front->moveSpeed;
    }

    /* the bros act only in these phases of the room */
    if ((phase >= ROOM_ENTER && phase <= ROOM_FILL_WATER) || phase == ROOM_BATTLE || phase == ROOM_MENU ||
        phase == ROOM_SAVE_MENU || phase == ROOM_MAP || phase == ROOM_SHOP)
    {
        switch (front->action)
        {
        /* The actions with a course of their own; Room::bro_step_action does them. */
        case BRO_HAMMER_SWING:
        case BRO_HAMMER_STOP_HIGH:
        case BRO_HAMMER_STOP_LOW:
        case BRO_HAMMER_HIT_HIGH:
        case BRO_HAMMER_HIT_LOW:
        case BRO_HAND_CHARGE:
        case BRO_HAND_THROW:
        case BRO_HAND_FLAME:
        case BRO_SPIT_ALL:
        case BRO_DIG_OUT:
        case BRO_DIG_OUT_JUMP:
        case BRO_BARREL_ENTER:
        case BRO_BARREL_ENTER_JUMP:
        case BRO_BARREL_BREAK:
            bro_step_action(front);
            break;

        default:
            /* the d-pad steers him, then he moves */
            front_bro_steer(keys);

            /* underwater, a falling bro sinks no faster than the water allows */
            if (front->action == ACTION_FALL || front->action == BRO_SWIM)
            {
                s32 slowest = underwater ? WATER_FALL_SPEED : 0;

                if (slowest != 0 && front->speedZ < slowest)
                    front->speedZ = slowest;
            }

            front->step_motion(this->entries);

            /* a swimmer ends his stroke, and stays below his limit */
            if (front->action == BRO_SWIM && !(front->moveMode || front->jumpRuns))
            {
                if (front->state == OBJ_STATE_TURN_PLAY && front->sprite->animDone && --front->counter == 0)
                {
                    front->state = OBJ_STATE_TURN_STILL;
                }

                if (front->posZ + front->zOffset > front->maxZ)
                    front->zOffset = front->maxZ - front->posZ;
            }

            break;
        }

        /* walls and objects stop the one in front, unless he walks in */
        if (!entering)
            bro_step_collisions(front);

        /* mini Mario finds a bean spot: a bean sign shows it */
        if (front->mini && front->action <= BRO_SWIM)
        {
            s32 hit = find_bean_spot(front);

            if (hit != -1)
            {
                if (front->attached->hidden || front->attached->spriteId != SPRITE_BEAN_SIGN)
                {
                    front->attach_bean_sign();
                    rumble_start(0, 30, 0);
                }

                if (hit & BEAN_SPOT_NEAR)
                {
                    front->attached->scaleX = 0x100 * 7 / 10;
                    front->attached->scaleY = 0x100 * 7 / 10;
                }
                else
                {
                    front->attached->scaleX = 0x100;
                    front->attached->scaleY = 0x100;
                }
            }
            else
            {
                if (!front->attached->hidden && front->attached->spriteId == SPRITE_BEAN_SIGN)
                {
                    sprite_delist(front->attached);
                    rumble_brake();
                }
            }
        }

        /* the spot he steps on is marked for the first time */
        mark_link(front);

        /* the trail and the stairs follow the walk */
        if (!entering)
        {
            if (!locked)
                bros_extend_trail();

            if (!entering && front->canTurn && front->jumpFrame == -1 && !front->moveMode)
            {
                front->update_slowdown();
            }
        }

        /* walking together, the one behind's animation follows his own walk */
        if (together)
        {
            if (!back->kindSaved0 && !back->kindSaved1)
            {
                back->animSpeed = back->sprite->animSpeed =
                    (back->action == ACTION_WALK) ? (back->moveSpeed / 32) : animSpeed;
            }
        }

        /* the one behind: a technique of his own, or walking on the trail */
        switch (back->action)
        {
        /* The actions with a course of their own; Room::bro_step_action does them. */
        case BRO_HAMMER_SWING:
        case BRO_HAMMER_STOP_HIGH:
        case BRO_HAMMER_STOP_LOW:
        case BRO_HAMMER_HIT_HIGH:
        case BRO_HAMMER_HIT_LOW:
        case BRO_HAND_CHARGE:
        case BRO_HAND_THROW:
        case BRO_HAND_FLAME:
        case BRO_SPIT_ALL:
        case BRO_DIG_OUT:
        case BRO_DIG_OUT_JUMP:
        case BRO_BARREL_ENTER:
        case BRO_BARREL_ENTER_JUMP:
        case BRO_BARREL_BREAK:
            bro_step_action(back);
            break;

        default:
            back_bro_follow_trail();

            if (back->action == ACTION_FALL || back->action == BRO_SWIM)
            {
                s32 slowest = underwater ? WATER_FALL_SPEED : 0;

                if (slowest != 0 && back->speedZ < slowest)
                    back->speedZ = slowest;
            }

            back->step_motion(this->entries);

            if (back->action == BRO_SWIM && !(back->moveMode || back->jumpRuns))
            {
                if (back->state == OBJ_STATE_TURN_PLAY && back->sprite->animDone && --back->counter == 0)
                {
                    back->state = OBJ_STATE_TURN_STILL;
                }

                if (back->posZ + back->zOffset > back->maxZ)
                    back->zOffset = back->maxZ - back->posZ;
            }

            break;
        }

        /* apart, each bro stops at walls and objects on his own */
        if (!together)
        {
            bro_step_collisions(back);
            if (!entering && back->canTurn)
                back->update_slowdown();

            bro_check_dig_out(front);
            bro_check_dig_out(back);
        }
        else if (!entering)
        {
            s32 first;

            /* together, the one behind is stopped by the one in front */
            if (back->solidToBros || back->stoppedByBros)
                back->resolve_contacts(&this->entries[leader], 1, 0);
            if (pairMove == PAIR_MOVE_UNDERGROUND && charStart != 0)
                back->resolve_contacts(&this->entries[charStart], charCount, 0);
            if (boardStart != 0)
                back->resolve_contacts(&this->entries[boardStart], boardCount, 0);

            /* Barrels, rocks and blocks are the last of the room's objects. */
            if (barrelStart != 0)
                first = barrelStart;
            else if (rockStart != 0)
                first = rockStart;
            else if (blockStart != 0)
                first = blockStart;
            else
                first = 0;

            if (first > 0)
                back->resolve_contacts(&this->entries[first], entryCount - first, 0);

            /* the one behind lands and takes the speed of the one in front */
            if (back->jumpRuns && back->jumpFrame == -1)
            {
                back->end_jump();
                back->moveSpeed = front->moveSpeed;
            }

            /* the tiles stop him, then the distance to the one in front is checked */
            back->stop_at_tiles();
            u8 fell = bros_limit_distance();
            back->settle_on_floor(this->entries, false, false);

            /* a slope ends: the one behind goes back to his last spot and they line up */
            if (!front->slopeDir && !back->slopeDir &&
                (front->prev.slopeDir == SLOPE_RISES_BACK || back->prev.slopeDir == SLOPE_RISES_BACK))
            {
                back->posX = back->prev.posX;
                back->posY = back->prev.posY;
                bros_line_up(0);
            }

            /* the stairs slow him down; a fall puts him on the floor */
            back_bro_update_slowdown();
            if (fell)
                back->zOffset = 0;

            /* the catch up ends when the one behind is at the height of the one in front */
            if (catchUp && ((back->prev.zOffset == 0 && back->zOffset > 0 &&
                             back->posZ + back->zOffset <= back->prev.posZ) ||
                            front->posZ == back->posZ))
            {
                catchUp = 0;
            }

            /* the one behind has to catch up when the one in front is lower */
            if (together && !front->queueing && back->jumpFrame == -1 &&
                front->posZ + front->zOffset < back->posZ + back->zOffset && front->compare_depth(back))
            {
                catchUp = 1;
            }

            bro_check_dig_out(front);
        }

        /* contacts: what each bro touches this frame */
        if (!suspended && !noContacts)
        {
            bro_update_contacts(front, changingPlaces != 0);
            bro_update_contacts(back, changingPlaces != 0);
        }

        if (phase == ROOM_PLAY && (joinsOnTouch && !together) && pairMove != PAIR_MOVE_UNDERGROUND &&
            !back->in_mini_passage() && (front->zOffset == 0 || front->standingOn != -1) &&
            (back->zOffset == 0 || back->standingOn != -1) &&
            (front->posZ + front->zOffset == back->posZ + back->zOffset ||
             (front->layers & back->layers) != 0))
        {
            s32 link = front->contactIndex;

            if (link == (leader ^ 1) && front->prevContactIndex == link && front->contactTool == -1)
            {
                front->restore_action_set();
                back->button->actionSet = front->button->actionSet;

                if (front->button->savedPosB[0] != -1)
                {
                    front->button->listPos[0] = front->button->savedPosB[0];
                    front->button->savedPosB[0] = -1;
                }

                if (back->button->savedPosB[0] != -1)
                {
                    back->button->listPos[0] = back->button->savedPosB[0];
                    back->button->savedPosB[0] = -1;
                }

                bros_stop(1, 1);
                bros_join(0);
            }
        }

        /* the one in front steps into an exit: the room is left */
        if (!changingPlaces && bro_check_exit(front, true, !underwater, false))
        {
            front->speedX = front->speedY = 0;
            back->speedX = back->speedY = 0;
        }
    }
    else
    {
        step_entries();
        front->restore_action_set();
        back->restore_action_set();
    }

    /* the actions of both bros go on */
    if (front->action <= BRO_SWIM)
        front->update_action(underwater);
    if (back->action <= BRO_SWIM)
        back->update_action(underwater);

    /* after swimming, the bros line up again when they walk */
    if (underwater && together && !(front->moveMode || front->jumpRuns) &&
        !(back->moveMode || back->jumpRuns) && front->action <= ACTION_WALK && back->action <= ACTION_WALK &&
        (front->prev.action == BRO_SWIM || back->prev.action == BRO_SWIM))
    {
        bros_line_up(0);
    }
}

/* Stops the bro at the objects and tiles of the room and puts him on the floor. */
void Room::bro_step_collisions(Bro *bro)
{
    /* a buried bro meets only his partner and the room's objects */
    if (bro->underground)
    {
        if (bro->partner != NULL)
            bro->resolve_contacts((FieldObj **)&bro->partner, 1, 0);

        bro->resolve_contacts(entries, entryCount, 1);
    }
    else
    {
        s32 first;

        /* the characters are checked, unless the bros are changing places */
        if (!changingPlaces && charStart != 0)
            bro->resolve_contacts(&entries[charStart], charCount, 0);
        if (boardStart != 0)
            bro->resolve_contacts(&entries[boardStart], boardCount, 0);

        if (enemyStart != 0 && bro->index == 1 && pairMove == PAIR_MOVE_BARREL)
            first = enemyStart;
        else if (barrelStart != 0)
            first = barrelStart;
        else if (rockStart != 0)
            first = rockStart;
        else if (blockStart != 0)
            first = blockStart;
        else
            first = 0;

        if (first > 0)
            bro->resolve_contacts(&entries[first], entryCount - first, 0);
    }

    /* after the objects: tiles stop him, and at a corner he slips around it */
    bro->check_move_end();
    bro->stop_at_tiles();
    bro->slip_around_corner();
    bro->settle_on_floor(entries, false, false);
}

/* ==========================================================================
 * What the bros touch: enemies, characters, blocks
 * ========================================================================== */

/* Looks for what a bro touches this frame: the first enemy (or its body), else the first character or sign,
 * else the first block. Something he can talk to or look at gives his button that action while he faces
 * it. */
void Room::bro_update_contacts(Bro *bro, u8 skipEntities)
{
    s32 broX, broY, touchedX, touchedY, halfWidths;
    u32 type, sides, trigger;

    /* only an active bro who can interact looks for what he touches */
    if (bro != NULL && bro->contactIndex == -1 && bro->active && !bro->disabled && bro->interacts)
    {
        /* the box around the bro, for the touches */
        bro->boxX = bro->posX - (bro->boxWidth >> 1);
        bro->boxY = bro->posY + bro->boxOfsY;
        bro->boxZ = (bro->zOffset > 0 || (bro->zOffset < 0 && bro->prev.zOffset < 0))
                        ? bro->posZ + bro->zOffset
                        : bro->posZ;

        /* apart, the bros bump into each other */
        if (!together && bro->stoppedByBros)
            bro->touches_obj(entries[bro->index ^ 1]);

        /* a bro above ground: enemies first, then characters, signs and blocks */
        if (bro->stoppedByObjs && !bro->underground)
        {
            /* an enemy or its body */
            if (bro->contactIndex == -1 && enemyStart != 0)
            {
                Enemy **enemy = &enemies[enemyStart];

                for (u32 left = enemyCount; left != 0; left--, enemy++)
                {
                    Enemy *other = *enemy;

                    if (bro->touches_obj(other))
                    {
                        bro->contactChild = 0;
                        break;
                    }

                    if (other->body != NULL && other->body->active && bro->touches_obj(other->body))
                    {
                        bro->contactChild = 1;
                        break;
                    }
                }
            }

            if (skipEntities == 0 && bro->contactIndex == -1)
            {
                s32 first;

                /* the characters and the signs, or only the signs */
                if ((!together || bro->leads || pairMove == PAIR_MOVE_UNDERGROUND ||
                     pairMove == PAIR_MOVE_SYNC) &&
                    charStart != 0)
                {
                    first = charStart;
                }
                else if (boardStart != 0)
                {
                    first = boardStart;
                }
                else
                {
                    first = 0;
                }

                if (first > 0)
                {
                    FieldObj **slot = &entries[first];

                    for (u32 left = charCount + boardCount - first + 2; left != 0; left--, slot++)
                    {
                        /* the first character or sign that touches him and that he can meet */
                        if (bro->touches_obj(*slot) && !bro->joined)
                        {
                            FieldObj *touched = entries[bro->contactIndex];

                            /* only what he can meet counts: characters, or boards */
                            if ((touched->type == FIELD_OBJ_CHAR && bro->meetsChars) ||
                                (touched->type == FIELD_OBJ_BOARD && bro->meetsBoards))
                            {
                                /* a character he stands against on the ground: talk or look */
                                if (touched->type == FIELD_OBJ_CHAR && touched->trigger > TRIGGER_TOUCHING &&
                                    bro->zOffset == 0)
                                {
                                    broX = bro->posX;
                                    broY = bro->posY + bro->boxOfsY;
                                    touchedX = touched->posX;
                                    touchedY = touched->posY + touched->boxOfsY;
                                    halfWidths = (bro->boxWidth + touched->boxWidth) >> 1;
                                    s32 against = 0;

                                    /* overlapping boxes: he stands against the character */
                                    if (broX - halfWidths < touchedX && broX + halfWidths > touchedX &&
                                        broY - bro->boxDepth < touchedY &&
                                        broY + touched->boxDepth > touchedY)
                                    {
                                        against = 1;
                                    }
                                    else
                                    {
                                        /* touched on the side he faces: does he overlap it along that
                                         * side? */
                                        if (gDirSideMasks[bro->heading >> 5] & (sides = bro->sides))
                                        {
                                            switch (sides)
                                            {
                                            case 1:
                                            case 4:
                                                if (broX + (bro->boxWidth >> 1) >
                                                        touchedX - (touched->boxWidth >> 1) &&
                                                    broX - (bro->boxWidth >> 1) <
                                                        touchedX + (touched->boxWidth >> 1))
                                                {
                                                    against = 1;
                                                }

                                                break;

                                            case 2:
                                            case 8:
                                                if (broY > touchedY - touched->boxDepth &&
                                                    broY - bro->boxDepth < touchedY)
                                                {
                                                    against = 1;
                                                }

                                                break;
                                            }
                                        }
                                    }

                                    /* against it: the bro takes the trigger of the character */
                                    if (against)
                                        bro->contactTrigger = touched->trigger;
                                }

                                break;
                            }
                        }
                    }
                }

                /* a block */
                if (bro->contactIndex == -1 && blockStart != 0)
                {
                    FieldObj **dSlot = &entries[blockStart];

                    for (u32 dLeft = blockCount; dLeft != 0; dLeft--, dSlot++)
                    {
                        if (bro->touches_obj(*dSlot))
                            break;
                    }
                }
            }
        }
    }

    /* in play, a character he touches gives the button talk or look */
    if (!changingPlaces && phase != ROOM_IDLE && phase <= ROOM_PLAY && (together || bro->leads))
    {
        trigger = bro->contactTrigger;

        /* talk: the button shows talk; look only for the leader */
        if (trigger == TRIGGER_TALK)
        {
            bro->set_action_set(ACTIONS_TALK);
            bro_update_button(bro, bro->leads ? 0 : together, 0);
        }
        else if (bro->leads && trigger == TRIGGER_LOOK)
        {
            bro->set_action_set(ACTIONS_LOOK);
            bro_update_button(bro, bro->leads ? 0 : together, 0);
        }
        else
        {
            /* the same trigger as the last frame: nothing changes */
            if (bro->prevContactTrigger == bro->contactTrigger)
                return;

            bro->restore_action_set();
            bro_update_button(bro, bro->leads ? 0 : together, 0);
        }

        return;
    }

    /* nothing touched: the normal actions come back */
    bro->restore_action_set();
}

/* A buried bro cannot come out where something stands above him: that blocks his button. */
void Room::bro_check_dig_out(Bro *bro)
{
    if (bro->underground)
    {
        bro->scan_objs_above(&entries[2], entryCount - 2);
        if (bro->in_low_passage() && bro->button->actionSet != ACTIONS_UNDERGROUND_TALK)
            bro->button->blockReasons |= BLOCK_JUMP;
    }
}

/* The one in front cannot walk further away than followDistance; he pulls the other along only by the trail.
 * Mini Mario and the buried Luigi part from the other when they push for 10 frames at a passage only they
 * fit through. Always returns 0. */
u32 Room::bros_limit_distance()
{
    u32 result;

    result = 0;

    /* only walking together has a distance limit */
    if (together)
    {
        /* the one in front moved: the distance is checked */
        if (front->posX != front->prev.posX || front->posY != front->prev.posY)
        {
            s32 dx = front->posX - back->posX;
            s32 dy = front->posY - back->posY;
            u32 wasHeld = atDistanceLimit != 0;

            atDistanceLimit = 0;

            /* the one in front is held at the distance, axis by axis */
            if (dx > followDistance)
            {
                front->posX = back->posX + followDistance;
                atDistanceLimit = 1;
            }

            if (dx < -followDistance)
            {
                front->posX = back->posX - followDistance;
                atDistanceLimit = 1;
            }

            if (dy > followDistance)
            {
                front->posY = back->posY + followDistance;
                atDistanceLimit = 1;
            }

            if (dy < -followDistance)
            {
                front->posY = back->posY - followDistance;
                atDistanceLimit = 1;
            }

            /* held at the limit: if he does not move, the pushes are counted */
            if (atDistanceLimit)
            {
                bros_line_up(0);

                if (front->posX == front->prev.posX && front->posY == front->prev.posY)
                {
                    if (front->posZ == front->prev.posZ && front->zOffset == 0 && back->zOffset == 0 &&
                        back->posZ + ONE_CELL >= front->posZ)
                    {
                        /* the pushes are counted; after 10 of them at a passage, they part */
                        pushFrames++;
                        u32 ok = 0;

                        if ((pairMove == PAIR_MOVE_MINI || pairMove == PAIR_MOVE_UNDERGROUND) &&
                            pushFrames == 10 && front_bro_at_passage(pairMove != PAIR_MOVE_MINI))
                        {
                            ok = 1;
                        }

                        if (ok)
                        {
                            /* they part: the one behind walks on his own, and both can touch */
                            bros_part(0, 1, 1);
                            back->moveSpeed = back->walkSpeed = walkSpeed;
                            back->sprite->animSpeed = back->animSpeed = animSpeed;
                            back->speedX = back->speedY = 0;

                            front->touchable = front->stoppedByBros = back->touchable = back->stoppedByBros =
                                1;
                        }
                    }
                    else
                    {
                        pushFrames = 0;
                    }
                }
                else
                {
                    pushFrames = 0;
                }
            }
            else
            {
                pushFrames = 0;

                if (wasHeld)
                {
                    back->posX = back->prev.posX;
                    back->posY = back->prev.posY;
                    bros_line_up(0);
                }
            }
        }
        else
        {
            pushFrames = 0;
        }

        /* the button of the one behind gets its place back */
        if (pushFrames == 0)
        {
            if (back->button->savedPosB[1] != -1)
            {
                back->button->listPos[1] = back->button->savedPosB[1];
                back->button->savedPosB[1] = -1;
            }
        }
    }

    return result;
}

/* The bro steps on a spot that shows something on layer 3 for the first time. */
void Room::mark_link(Bro *bro)
{
    s32 link = bro->link_on_floor();

    if (link >= 0)
    {
        s32 mask;

        if (!(linksReported & (mask = 1 << link)))
        {
            map->make_changes_by_id(link);
            linksReported |= mask;
            play_sound(SOUND_SECRET, -1);
        }
    }
}

/* Sends the bro in front off in direction dir (256 steps, 8 used) at his moveSpeed, halved for each step of
 * slowdown and rounded up to quarter pixels. */
void Room::front_bro_set_heading(u8 dir)
{
    /* the bro in front gets the new heading, and his speed is worked out from it */
    front->heading = dir;
    s16 *vec = &gDirVectors[(dir >> 5) << 1];
    s32 dx = (front->moveSpeed * vec[0]) / 256;
    u32 slowShift = front->slowdown;
    dx >>= slowShift;
    s32 dy = (front->moveSpeed * vec[1]) / 256;
    dy >>= slowShift;

    if (dx > 0)
    {
        dx = (dx + 63) & -64;
    }
    else if (dx < 0)
    {
        dx = -dx;
        dx = (dx + 63) & -64;
        dx = -dx;
    }

    if (dy > 0)
    {
        dy = (dy + 63) & -64;
    }
    else if (dy < 0)
    {
        dy = -dy;
        dy = (dy + 63) & -64;
        dy = -dy;
    }

    /* these rounded steps are his speed from now on */
    front->speedX = dx;
    front->speedY = dy;
}

/* ==========================================================================
 * Steering the bro in front
 * ========================================================================== */

/* Steers the bro in front with the d-pad. A swimming one goes on drifting for a while without it. */
void Room::front_bro_steer(KeyRecord *keys)
{
    /* nothing to steer while they walk in */
    if (entering)
        return;
    if (front->moveMode != 0)
        return;

    /* steering only in play, and when he is not busy */
    if (phase == ROOM_PLAY && !front->busy && keys != NULL)
    {
        u32 dpad = (keys->held & DPAD_ANY) >> 4;
        s32 dir = gDpadHeadingTable[dpad];

        /* a direction is held: he walks that way */
        if (dir != NO_HEADING)
        {
            front_bro_set_heading(dir);
            return;
        }

        /* no direction: a swimmer drifts on and slows down */
        if (front->action == BRO_SWIM)
        {
            front->speedX = front->prevSpeedX;
            front->speedY = front->prevSpeedY;

            /* the drift slows down step by step, on x and y */
            if (front->speedX > 0)
            {
                front->speedX -= 8;
                if (front->speedX < 0)
                    front->speedX = 0;
            }
            else if (front->speedX < 0)
            {
                front->speedX += 8;
                if (front->speedX > 0)
                    front->speedX = 0;
            }

            if (front->speedY > 0)
            {
                front->speedY -= 8;
                if (front->speedY < 0)
                    front->speedY = 0;
            }
            else if (front->speedY < 0)
            {
                front->speedY += 8;
                if (front->speedY > 0)
                    front->speedY = 0;
            }

            /* the walk speed goes down too */
            front->moveSpeed -= 8;
            if (front->moveSpeed < 0)
                front->moveSpeed = 0;

            back->moveSpeed = front->moveSpeed;
        }
        else
        {
            /* no direction on land: he stops */
            front->speedX = 0;
            front->speedY = 0;
        }

        return;
    }

    front->speedX = 0;
    front->speedY = 0;
}

/* Takes the bro behind to the next spot of the trail (Room.queue) and turns him the way he goes. */
void Room::back_bro_follow_trail()
{
    Bro *moving;
    Bro *partner;
    u32 dir;

    if (!backLeads)
    {
        moving = back;
        partner = front;
        dir = 0;
    }
    else
    {
        partner = back;
        moving = front;
        dir = 4; /* he walks backwards: half a turn */
    }

    if (moving->moveMode)
        return;

    if (!moving->busy && together && (partner->queueing || catchUp))
    {
        moving->queuePos += (moving->moveSpeed >> moving->slowdown) / 64;
        moving->speedX = queue[moving->queuePos].x - moving->posX;
        moving->speedY = queue[moving->queuePos].y - moving->posY;

        if (moving->speedX != 0 || moving->speedY != 0)
        {
            dir += gAngleDirTable[arc_tan2(-moving->speedY, moving->speedX) >> 12];
            dir &= 7;
            moving->heading = dir << 5;
            if (moving->state >= OBJ_STATE_TURN_WALK)
                moving->dir = dir;
        }
    }
    else
    {
        bros_stop(0, 1);
    }
}

/* Slides the button icons off the screen while the bros' buttons and left and right do nothing, and back;
 * iconsForce can show or hide them anyway. */
void Room::slide_buttons()
{
    if (iconsForce == ICONS_STAY_AWAY ||
        (iconsForce == ICONS_WITH_KEYS &&
         (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) == 0))
    {
        if (iconsY > ICONS_HIDDEN_Y)
            iconsY -= 8;
    }
    else if (iconsForce == ICONS_STAY ||
             (iconsForce == ICONS_WITH_KEYS &&
              (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) != 0))
    {
        if (iconsY < 0)
            iconsY += 8;
    }
}

/* For the scripts: puts the button of bro `idx` on action `count` and loads its icon. Lists without the spin
 * and high jump are one shorter. */
void Room::bro_select_button(u32 idx, s32 count)
{
    Bro *bro = bros[idx];
    BroButtonState *button = bro->button;

    if (bro->leads)
    {
        if (count > 0)
            count--;
    }
    else if (!together && count > 0)
    {
        count--;
    }
    else if (button->actionSet == ACTIONS_BARREL_RIDE)
    {
        count--;
    }

    button->listPos[!bro->leads] = count;
    UnpackJob *icons = gfx->tiles[4];
    const u8 *iconTiles = gButtonIconTiles;
    u32 icon = bro->button->action;
    dma_copy_or_queue(icons->dst + iconTiles[icon] * TILE_SIZE_4BPP, OBJ_TILES(110 + bro->index * 32),
                      gButtonIconSizes[icon] * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}

/* Stops the one in front and the one behind; the latter turns to the other one. */
void Room::bros_stop(u8 stopLead, u8 stopFollower)
{
    FieldObj *follower = back;
    FieldObj *lead = front;
    s32 dx = 0; /* also the 0 the offsets are cleared with */

    if (stopLead != 0)
    {
        lead->speedX = dx;
        lead->speedY = dx;
    }

    if (follower != NULL && stopFollower != 0)
    {
        follower->speedX = dx;
        follower->speedY = dx;

        if (together)
        {
            dx = lead->posX - follower->posX;
            s32 dy = lead->posY - follower->posY;
            if (dx != 0 || dy != 0)
            {
                u32 angle = arc_tan2(-dy, dx);

                /* the angle's top 4 bits (16 sectors) map to a direction 0-7 */
                u8 dir = gAngleDirTable[(angle << 16) >> 28];

                follower->heading = (dir & 7) << 5;
                if (follower->state >= OBJ_STATE_TURN_WALK)
                    follower->dir = dir;
            }
        }
    }
}

/* ==========================================================================
 * Buttons: what a bro does on his own
 * ========================================================================== */

/* Does what the bro's button shows, for a bro on his own. */
void Room::bro_press_button(Bro *sub)
{
    switch (sub->button->action)
    {
    case BUTTON_JUMP:
        /* underwater he swims up, instead of jumping */
        if ((pairMove == PAIR_MOVE_NONE || pairMove == PAIR_MOVE_MINI) && underwater)
        {
            sub->animSpeed = sub->sprite->animSpeed = animSpeed;
            sub->swim_up();
        }
        else
        {
            u32 sfxId;

            /* the jump at his own speed, with the jump sound */
            sub->animSpeed = sub->sprite->animSpeed = animSpeed;
            sub->jump_at_speed(sub->defaultJumpSpeed, sub->defaultGravity, -1);
            sub->action = ACTION_RISE;

            if (sub->index == 0)
                sfxId = sub->mini ? SOUND_MINI_JUMP : SOUND_BRO_JUMP;
            else
                sfxId = SOUND_BRO_JUMP;

            play_sound(sfxId, -1);
        }

        break;

    case BUTTON_HAMMER:
        sub->animSpeed = sub->sprite->animSpeed = animSpeed;
        sub->swing_hammer(underwater);
        break;

    case BUTTON_HAND:
        sub->animSpeed = sub->sprite->animSpeed = animSpeed;
        sub->charge_hand();
        break;

    case BUTTON_DIG_OUT:
        sub->animSpeed = sub->sprite->animSpeed = animSpeed;

        /* a barrel under him: he gets into it, else he digs out */
        if (sub->blockIndex != -1 && entries[sub->blockIndex]->type == FIELD_OBJ_BARREL)
            bro_enter_barrel(sub);
        else
            bro_dig_out(sub);

        break;

    case BUTTON_BREAK_BARREL:
        sub->animSpeed = sub->sprite->animSpeed = animSpeed;
        bro_break_barrel(sub);
        break;

    case BUTTON_NONE:
        play_buzzer();
        break;
    }
}

/* ==========================================================================
 * Actions of a bro on his own, frame by frame
 * ========================================================================== */

/* One frame of what a bro does on his own (BRO_HAMMER_SWING and on). */
void Room::bro_step_action(Bro *sub)
{
    switch (sub->action)
    {
    case BRO_SPIT_ALL:
        /* the spitting counts down; then the two bros stand up */
        if (--sub->counter != 0)
            break;

        /* the buttons are normal again, and both bros stand */
        sub->button->actionSet = sub->partner->button->actionSet = ACTIONS_NORMAL;
        sub->action = sub->partner->action = ACTION_STAND;
        sub->walkSpeed = sub->partner->walkSpeed = sub->moveSpeed = sub->partner->moveSpeed = walkSpeed;
        sub->partner->joined = 0;
        sub->joined = 0;
        sub->partner->busy = 0;
        sub->busy = 0;

        /* the pair move is over; the bros may switch again */
        pairMove = PAIR_MOVE_NONE;
        inAction = 0;
        maySwitch = 1;

        /* the sprite goes back to the normal one; the water shot ends */
        sub->state = OBJ_STATE_TURN_WALK;
        sub->set_sprite(BRO_SPRITE_MARIO);
        shots[0]->end();
        bros_line_up(0);
        break;

    case BRO_HAMMER_SWING:
    {
        u8 contact = 0;

        /* until it has struck, the hammer looks for what it hits */
        if (!sub->hasStruck)
            contact = sub->tool_hits_obj(0, entries, entryCount);

        /* a hit or a contact: the next action depends on the frame of the swing */
        if (sub->hasStruck || contact != 0 || sub->tool_hits_tile(0))
        {
            /* mini Mario: the hit depends on the frame of the swing */
            if (sub->mini)
            {
                if (sub->hasStruck)
                {
                    if (sub->sprite->frame == 4)
                        sub->action = BRO_HAMMER_HIT_LOW;
                }
                else if (contact != 0)
                {
                    /* The hammer meets the object the bro touches: a barrel breaks, a rock only if the hammer
                     * is good enough for it. */
                    FieldObj *entry = entries[sub->contactIndex];

                    if (entry->type == FIELD_OBJ_BARREL ||
                        (entry->type == FIELD_OBJ_ROCK && hammer_level() > (entry->defWord1.word & 3)))
                    {
                        sub->hasStruck = 1;

                        if (entry->type == FIELD_OBJ_ROCK)
                        {
                            rumble_start(0, 15, 0);
                            play_sound(SOUND_BARREL_BREAK, -1);
                        }
                    }
                    else
                    {
                        sub->action = (sub->sprite->frame == 3) ? BRO_HAMMER_HIT_HIGH : BRO_HAMMER_HIT_LOW;
                    }
                }
                else
                {
                    sub->action = (sub->sprite->frame == 3) ? BRO_HAMMER_STOP_HIGH : BRO_HAMMER_STOP_LOW;
                }
            }
            else if (sub->hasStruck)
            {
                if (sub->sprite->frame == 4)
                    sub->action = BRO_HAMMER_HIT_LOW;
            }
            else if (contact != 0)
            {
                FieldObj *entry = entries[sub->contactIndex];

                if (entry->type == FIELD_OBJ_BARREL ||
                    (entry->type == FIELD_OBJ_ROCK && hammer_level() > (entry->defWord1.word & 3)))
                {
                    sub->hasStruck = 1;

                    if (entry->type == FIELD_OBJ_ROCK)
                    {
                        rumble_start(0, 15, 0);
                        play_sound(SOUND_BARREL_BREAK, -1);
                    }
                }
                else
                {
                    sub->action = (sub->sprite->frame == 3) ? BRO_HAMMER_HIT_HIGH : BRO_HAMMER_HIT_LOW;
                }
            }
            else
            {
                sub->action = (sub->sprite->frame == 3) ? BRO_HAMMER_STOP_HIGH : BRO_HAMMER_STOP_LOW;
            }
        }

        /* the swing is over: the hammer goes down low */
        if (sub->sprite->animDone)
            sub->action = BRO_HAMMER_STOP_LOW;
        if (sub->action == BRO_HAMMER_SWING)
            break;

        /* the next frame of the swing; high or low */
        u32 record = sub->sprite->anim;

        if (sub->mini)
            record += (sub->sprite->frame == 3) ? 10 : 5;
        else
            record += (sub->sprite->frame == 3) ? 10 : 5;

        sprite_set_anim(sub->sprite, record, 0, NULL, 0);
        sub->counter = 20;
        break;
    }

    case BRO_HAMMER_STOP_HIGH:
    case BRO_HAMMER_STOP_LOW:
    case BRO_HAMMER_HIT_HIGH:
    case BRO_HAMMER_HIT_LOW:
        /* a hit goes back to the stop at the same height */
        if (sub->action > BRO_HAMMER_STOP_LOW)
            sub->action -= 2;

        /* the hammer is put away when its time is over */
        if (sub->counter != 0 && --sub->counter == 0)
        {
            sub->end_hammer();
            sub->partner->busy = 0;
        }

        break;

    case BRO_HAND_CHARGE:
        /* the glow grows for the charge frames */
        if (sub->counter < HAND_CHARGE_FRAMES)
        {
            const GlowStep *rec;
            u32 i;

            sub->counter++;

            /* the glow steps change its animation at their frames */
            for (rec = gHandChargeSteps, i = 0; i < 4; i++, rec++)
            {
                if (rec->frame == sub->counter)
                {
                    sprite_set_anim(sub->attached, rec->anim, 0, NULL, 0);

                    /* the charge is full: the charge sound stops, the ready sound plays */
                    if (sub->counter == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(sub->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE);
                        play_sound(sub->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY, -1);
                    }
                }
            }
        }

        /* he still jumps; the charge goes on while the button is held */
        sub->step_jump();
        sub->settle_on_floor(entries, false, false);
        if ((keys->held & sub->button->key) && sub->jumpFrame == -1)
            break;

        /* let go too early, or in the air: the hand goes away */
        if (sub->jumpFrame != -1 || sub->counter < HAND_CHARGE_FRAMES)
        {
            sub->end_hand();
            sub->partner->busy = 0;
            break;
        }

        /* fully charged and button let go: the hand throws */
        sound_stop_song(sub->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY);
        sub->action = BRO_HAND_THROW;
        sub->sync_facing(1);
        sub->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(sub->index == 0 ? SOUND_FIRE_THROW : SOUND_THUNDER_THROW, -1);
        break;

    case BRO_HAND_THROW:
        if (!sub->sprite->animDone)
            break;

        /* the flame stays 5 frames after a hit, else 40 */
        if (sub->tool_hits_obj(1, entries, entryCount) || sub->tool_hits_tile(1))
            sub->counter = 5;
        else
            sub->counter = 40;

        sub->state = OBJ_STATE_STILL;
        sub->action = BRO_HAND_FLAME;
        sprite_set_anim(sub->attached, GLOW_THROWN, 0, NULL, 0);
        sub->attached->endMode = ANIM_HOLD_LAST;
        break;

    case BRO_HAND_FLAME:
        /* the flame fades out after the throw */
        if (sub->attached->anim == GLOW_THROWN && sub->attached->animDone)
            sprite_set_anim(sub->attached, GLOW_OUT, 0, NULL, 0);

        if (sub->counter != 0 && --sub->counter == 0)
        {
            sub->end_hand();
            sub->partner->busy = 0;
        }

        break;

    case BRO_DIG_OUT:
        if (!sub->sprite->animDone)
            break;

        /* he jumps out of the ground */
        sub->state = OBJ_STATE_WALK;
        sub->dir = DIR8_DOWN_LEFT;
        sub->jump_to_height(12, 117 >> underwater, -1);
        sub->set_sprite(BRO_SPRITE_LUIGI);
        sub->airborne = 0;
        sub->counter = 0;
        sub->action = BRO_DIG_OUT_JUMP;
        break;

    case BRO_DIG_OUT_JUMP:
        sub->counter++;
        if (sub->counter & ((2 << underwater) >> fastMoves))
            sub->dir++;

        sub->step_jump();
        if (fastMoves)
            sub->step_jump();

        sub->settle_on_floor(entries, false, false);
        if (sub->jumpFrame != -1)
            break;

        /* landed: both bros stand; the buttons are normal again */
        bros_stop(1, 1);
        sub->state = OBJ_STATE_TURN_WALK;
        inAction = 0;
        maySwitch = 1;
        pairMove = PAIR_MOVE_NONE;

        sub->button->actionSet = ACTIONS_NORMAL;
        sub->action = ACTION_STAND;
        sub->busy = 0;
        sub->walkSpeed = sub->moveSpeed = walkSpeed;

        /* the partner's button gets its normal actions back */
        if (sub->partner->button->actionSet == ACTIONS_TALK ||
            sub->partner->button->actionSet == ACTIONS_LOOK)
        {
            sub->partner->button->nextActionSet = ACTIONS_NORMAL;
        }
        else
        {
            sub->partner->button->actionSet = ACTIONS_NORMAL;
        }

        sub->partner->busy = 0;
        if (together)
            sub->partner->action = ACTION_STAND;

        sub->partner->walkSpeed = sub->partner->moveSpeed = walkSpeed;
        if (sub->partner->jumpFrame != -1)
            sub->partner->savedMoveSpeed = walkSpeed;
        if (together)
            bros_line_up(0);

        /* he faces his heading again; his button place comes back */
        sub->dir = sub->heading >> 5;
        resumesPairMove = 0;
        sub->button->listPos[0] = sub->button->savedPos[0];
        sub->button->savedPos[0] = -1;
        bro_update_button(sub, 0, 0);

        /* apart, the one who does not lead keeps his button place */
        if (!together && !sub->leads)
        {
            sub->button->savedPosB[0] = sub->button->listPos[0];
            sub->button->listPos[0] = 0;
            bro_update_button(sub, 0, 0);
        }

        break;

    case BRO_BARREL_ENTER:
        /* the one who enters the barrel waits for his counter */
        if (--sub->counter != 0)
            break;

        /* he jumps into the barrel with the barrel sprite */
        sub->set_sprite(BRO_SPRITE_LUIGI_BARREL);
        sub->jump_to_height(16, 100, walkSpeed);
        sub->action = BRO_BARREL_ENTER_JUMP;
        break;

    case BRO_BARREL_ENTER_JUMP:
        /* the jump into the barrel goes on until he lands */
        sub->step_jump();
        sub->settle_on_floor(entries, false, false);
        if (sub->jumpFrame != -1)
            break;

        /* landed in the barrel: he stands, and the partner too */
        sub->action = ACTION_STAND;
        sub->busy = 0;
        sub->walkSpeed = sub->moveSpeed = 0x100 >> underwater;
        sub->partner->action = ACTION_STAND;
        sub->partner->busy = 0;
        inAction = 0;

        if (!together)
            break;

        /* together, the partner walks at barrel speed and they line up */
        sub->partner->walkSpeed = sub->partner->moveSpeed = 0x100 >> underwater;
        bros_line_up(0);
        break;

    case BRO_BARREL_BREAK:
        /* the barrel breaks: he jumps out of it */
        sub->step_jump();
        if (fastMoves)
            sub->step_jump();

        sub->settle_on_floor(entries, false, false);

        /* the leader is more than 16 pixels away from the partner: the trail is forced */
        if (together && sub->leads)
        {
            s32 dx = sub->posX - sub->partner->posX;
            s32 dy = sub->posY - sub->partner->posY;

            if (gSqrt(dx * dx + dy * dy) > 16 * ONE_PIXEL)
                forceQueue = 1;
        }

        /* landed: when the partner is on the ground too, he leaves the barrel */
        if (sub->jumpFrame == -1)
        {
            sub->sync_facing(1);

            if (sub->partner->jumpFrame == -1)
            {
                bro_end_barrel(sub);
                resumesPairMove = 0;
            }
        }

        break;
    }
}

/* The bro is out of his barrel: both walk normally again. */
void Room::bro_end_barrel(Bro *sub)
{
    sprite_delist(sub->attached);
    inAction = 0;
    maySwitch = 1;
    pairMove = PAIR_MOVE_NONE;

    sub->onlyMeetsBoards = 0;
    sub->button->actionSet = ACTIONS_NORMAL;
    sub->action = ACTION_STAND;
    sub->busy = 0;

    /* if the partner is talking or looking, his button changes only when that ends */
    if (sub->partner->button->actionSet == ACTIONS_TALK || sub->partner->button->actionSet == ACTIONS_LOOK)
    {
        sub->partner->button->nextActionSet = ACTIONS_NORMAL;
    }
    else
    {
        sub->partner->button->actionSet = ACTIONS_NORMAL;
    }

    /* the bro is no longer in the barrel: he walks at the normal speed again */
    sub->inBarrel = 0;
    sub->walkSpeed = sub->moveSpeed = walkSpeed;
    sub->button->listPos[0] = sub->button->savedPos[0];
    sub->button->savedPos[0] = -1;
    bro_update_button(sub, 0, 0);

    if (!together && !sub->leads)
    {
        sub->button->savedPosB[0] = sub->button->listPos[0];
        sub->button->listPos[0] = 0;
        bro_update_button(sub, 0, 0);
    }

    sub->partner->busy = 0;

    /* when they are together, the partner stands and the bros line up */
    if (together)
    {
        sub->partner->action = ACTION_STAND;
        bro_update_button(sub->partner, sub->leads, 0);
        sub->partner->walkSpeed = sub->partner->moveSpeed = walkSpeed;
        bros_line_up(0);
    }
}

/* Loads the icon of the bro's button into VRAM. */
void Room::bro_load_button_icon(Bro *bro)
{
    UnpackJob *tiles = gfx->tiles[4];
    const u8 *firstTiles = gButtonIconTiles;
    u32 action = bro->button->action;

    dma_copy_or_queue(tiles->dst + firstTiles[action] * 32, OBJ_TILES(110 + bro->index * 32),
                      gButtonIconSizes[action] << 5, 32, DMA_NEXT_VBLANK);
}

/* Reads the button of the bro in front; he has to stand, walk or swim for it. */
void Room::front_bro_check_button(u32 animFlag)
{
    if (!entering && !inTransition)
    {
        if (!front->jumpRuns && animFlag != 0 && back->action <= BRO_SWIM)
        {
            if ((underwater && front->button->action == BUTTON_JUMP && front->action <= BRO_SWIM) ||
                front->action <= ACTION_WALK)
            {
                if (test_keys(KEYS_FRONT_BUTTON))
                {
                    if (!front->button->blocked)
                        bro_press_button(front);
                    else
                        play_buzzer();
                }
            }
        }
    }

    bro_update_button(front, 0, animFlag);
}

/* ==========================================================================
 * The bro behind: his button and techniques
 * ========================================================================== */

/* The same for the bro behind. While they walk together his jump, hammer and hand start a technique if one
 * is chosen. */
void Room::back_bro_check_button(u32 active)
{
    /* the one behind presses his button: not while walking in or in a transition */
    if (!entering && !inTransition && !back->jumpRuns && active != 0 &&
        ((underwater && back->button->action == BUTTON_JUMP && back->action <= BRO_SWIM) ||
         back->action <= ACTION_WALK) &&
        test_keys(KEYS_BACK_BUTTON))
    {
        if (!together)
        {
            /* START presses his button, if he is active and it is not blocked */
            if ((gSys.keyMask & START_BUTTON) && back->active && !back->button->blocked)
                bro_press_button(back);
            else
                play_buzzer();
        }
        else
        {
            /* blocked, or a jump: he jumps, or swims up under water */
            if (back->button->blocked || back->button->action == BUTTON_JUMP)
            {
                if ((pairMove == PAIR_MOVE_NONE || pairMove == PAIR_MOVE_MINI ||
                     pairMove == PAIR_MOVE_UNDERGROUND || pairMove == PAIR_MOVE_BARREL) &&
                    underwater)
                {
                    back->animSpeed = back->sprite->animSpeed = animSpeed;
                    back->swim_up();
                }
                else
                {
                    u32 spriteId;

                    back->animSpeed = back->sprite->animSpeed = animSpeed;
                    back->jump_at_speed(back->defaultJumpSpeed, back->defaultGravity, back->moveSpeed);
                    back->action = ACTION_RISE;

                    if (back->index == 0)
                        spriteId = back->mini ? SOUND_MINI_JUMP : SOUND_BRO_JUMP;
                    else
                        spriteId = SOUND_BRO_JUMP;

                    play_sound(spriteId, -1);
                }
            }
            else if (front->action == ACTION_STAND || front->action == ACTION_WALK)
            {
                switch (back->button->action)
                {
                case BUTTON_JUMP:
                    break;

                case BUTTON_HAMMER:
                    back->animSpeed = back->sprite->animSpeed = animSpeed;

                    /* the hammer: buried, he swings it here; else the bros walk up first */
                    if (pairMove == PAIR_MOVE_UNDERGROUND)
                    {
                        back->swing_hammer(underwater);
                        front->busy = 1;
                    }
                    else
                    {
                        bros_approach();
                    }

                    break;

                case BUTTON_HAND:
                    back->animSpeed = back->sprite->animSpeed = animSpeed;

                    /* the hand: buried, he charges it here; else the bros walk up first */
                    if (pairMove == PAIR_MOVE_UNDERGROUND)
                    {
                        back->charge_hand();
                        front->busy = 1;
                    }
                    else
                    {
                        bros_approach();
                    }

                    break;

                case BUTTON_HIGH_JUMP:
                    back->animSpeed = back->sprite->animSpeed = animSpeed;

                    /* a high jump: spray in water, mini jump when mini, else the high jump */
                    if (pairMove == PAIR_MOVE_WATER)
                        bros_start_spray();
                    else if (pairMove == PAIR_MOVE_MINI)
                        bros_start_mini_jump();
                    else
                        bros_start_high_jump();

                    break;

                case BUTTON_SPIN_JUMP:
                    back->animSpeed = back->sprite->animSpeed = animSpeed;

                    /* buried: the buried jump; else the spin jump */
                    if (pairMove == PAIR_MOVE_UNDERGROUND)
                        bros_start_buried_jump();
                    else
                        bros_start_spin_jump();

                    break;

                case BUTTON_MOUNT_BARREL:
                    back->animSpeed = back->sprite->animSpeed = animSpeed;
                    bros_start_barrel_mount();
                    break;
                }
            }
        }
    }

    /* the button shows its action; it switches only when they walk together */
    bro_update_button(back, together, together ? active : 0);
    if (!together && test_keys(KEYS_BACK_SWITCH))
        play_buzzer();
}

/* The one behind walks up to the other for a technique with hammer or hand. (The speeds are worked out and
 * not used.) */
void Room::bros_approach()
{
    if (!noCombos && back->button->action == BUTTON_HAMMER)
    {
        /* the direction behind the one in front */
        u8 angle = (front->dir ^ 4) << 5;

        returnX = back->posX / ONE_PIXEL;
        returnY = back->posY / ONE_PIXEL;
        s32 speed = followDistance;
        s32 vx = gSineTable[angle] * speed;
        vx = abs(vx);
        s32 vy = gCosineTable[angle] * speed;
        vy = abs(vy);
    }

    inAction = 1;
    backApproaches = 1;
    back->joined = front->joined = 1;
    back->action = front->action = BRO_APPROACH;
}

/* Once the one behind is there, starts the technique for his hammer or hand: which one depends on who he is,
 * on what they are doing and on the techniques they have learnt. */
void Room::bros_start_tool_technique()
{
    /* the one behind walks up to the other first */
    if (back->action == BRO_APPROACH)
    {
        back->step_move(entries);
        if (!back->move_running())
            backApproaches = 0;

        back->check_move_end();
        back->settle_on_floor(entries, false, false);
        if (back->posZ + back->zOffset != front->posZ + front->zOffset)
            back->zOffset = front->posZ + front->zOffset - back->posZ;
    }

    /* he is still walking up: nothing starts yet */
    if (backApproaches)
        return;

    switch (back->button->action)
    {
    case BUTTON_HAMMER:
        /* the hammer alone: a bury, a resize or a squash, by the flags */
        if (pairMove == PAIR_MOVE_NONE || pairMove == PAIR_MOVE_MINI)
        {
            if (back->index == 0)
            {
                /* Mario may bury Luigi, if the room allows it */
                if (test_flag(gGameVars->roomFlags, NULL, FLAG_BURY))
                {
                    bros_start_bury();
                    break;
                }
            }
            else if (test_flag(gGameVars->roomFlags, NULL, FLAG_RESIZE))
            {
                bros_start_resize();
                break;
            }

            /* otherwise the hammer squashes the other one */
            bros_start_squash();
        }
        else if (pairMove == PAIR_MOVE_WATER)
        {
            bros_start_spit();
        }
        else if (pairMove == PAIR_MOVE_BARREL)
        {
            bros_start_barrel_hammer();
        }
        else
        {
            /* no technique: the hammer is only swung */
            back->swing_hammer(underwater);
        }

        break;

    case BUTTON_HAND:
        /* the hand alone: Mario dashes or burns, Luigi syncs or zaps, by the flags */
        if (pairMove == PAIR_MOVE_NONE)
        {
            if (back->index == 0)
            {
                /* Mario dashes if he has learnt it, else he burns */
                if (test_flag(gGameVars->roomFlags, NULL, FLAG_DASH))
                    bros_start_dash();
                else
                    bros_start_burn();
            }
            else if (test_flag(gGameVars->roomFlags, NULL, FLAG_SYNC))
            {
                bros_start_sync();
            }
            else
            {
                bros_start_zap();
            }
        }
        else if (pairMove == PAIR_MOVE_MINI)
        {
            bros_start_hand_no_effect();
        }
        else if (pairMove == PAIR_MOVE_WATER)
        {
            bros_start_spit_out();
        }
        else if (pairMove == PAIR_MOVE_BARREL)
        {
            bros_start_hand_no_effect();
        }
        else
        {
            back->charge_hand();
        }

        break;

    default:
        return;
    }

    /* the one in front waits while the technique goes on */
    front->busy = 1;
}

/* Is there no room for the bro where he stands? */
bool Room::bro_is_stuck(Bro *sub)
{
    FieldObj **entry;
    s32 startB;

    /* stuck if a tile is in the way, or a board, barrel or rock he overlaps */
    if (sub->hits_tile())
        return true;

    if (boardStart != 0)
    {
        entry = &entries[boardStart];
        for (s32 countA = boardCount; countA != 0; countA--, entry++)
        {
            if (sub->overlaps_obj(*entry))
                return true;
        }
    }

    /* barrels and rocks count too */
    if (barrelStart != 0)
        startB = barrelStart;
    else if (rockStart != 0)
        startB = rockStart;
    else
        startB = 0;

    if (startB > 0)
    {
        entry = &entries[startB];
        for (s32 countB = barrelCount + rockCount; countB != 0; countB--, entry++)
        {
            if (sub->overlaps_obj(*entry))
                return true;
        }
    }

    return false;
}

/* Shows the action of the bro's button. With `switchable` his switch button takes the next action he has
 * learnt; the buzzer sounds if there is no other. */
void Room::bro_update_button(Bro *bro, u32 list, u32 switchable)
{
    BroButtonState *button = bro->button;
    s8 *actions = button->actionLists[list][button->actionSet];

    /* no actions for this list: nothing to show */
    if (actions[0] == -1)
        return;

    s8 prevAction = button->action;
    u8 advanced = false;

    /* the switch button moves to the next action he has learnt */
    if (!bro->moveMode && !bro->jumpRuns && switchable && test_keys(KEYS_FRONT_SWITCH + (bro->leads ^ 1)) &&
        test_flag(gGameVars->roomFlags, NULL, gButtonSwitchFlags[bro->index * 2 + list]))
    {
        u16 learntFlag;

        do
        {
            /* the next action in the list; the ones not learnt are skipped */
            button->listPos[list]++;

            s8 action = actions[button->listPos[list]];
            if (action == -1)
            {
                button->listPos[list] = 0;
                action = actions[0];
            }

            learntFlag = gButtonActionFlags[bro->index * 28 + list * 14 + action];
        } while (learntFlag != 0 && !test_flag(gGameVars->roomFlags, NULL, learntFlag));

        advanced = true;
    }

    /* the action shown now */
    button->action = actions[button->listPos[list]];

    /* a new action loads its icon; a switch plays its sound */
    if (button->action != prevAction)
    {
        bro_load_button_icon(bro);

        if (advanced)
        {
            u8 sound = gButtonActionSounds[bro->index * 28 + list * 14 + button->action];

            if (sound != 0)
                play_sound(sound, -1);
        }
    }
    else if (advanced)
    {
        play_buzzer();
    }
}

/* ==========================================================================
 * The trail between the bros
 * ========================================================================== */

/* Starts a new trail: the straight line between the bros. With backLeads the one in front has to follow
 * the other. */
void Room::bros_line_up(u32 backLeads)
{
    Bro *follower;
    Bro *leader;

    /* there is no trail while they are apart */
    if (!together)
        return;

    /* the distance: 20 pixels in a barrel, else one cell */
    followDistance = pairMove == PAIR_MOVE_BARREL ? 20 * ONE_PIXEL : ONE_CELL;
    this->backLeads = backLeads;

    /* the one behind follows, or the one in front does if the one behind leads */
    if (backLeads == 0)
    {
        follower = back;
        leader = front;
    }
    else
    {
        leader = back;
        follower = front;
    }

    s32 dx = leader->posX - follower->posX;
    s32 dy = leader->posY - follower->posY;

    /* the follower turns to face the leader */
    if (dx != 0 || dy != 0)
    {
        s32 facing = gAngleDirTable[arc_tan2(-dy, dx) >> 12];

        follower->heading = facing << 5;
        if (follower->state >= OBJ_STATE_TURN_WALK)
            follower->dir = facing;
    }

    /* the trail is restarted from the leader */
    follower->queuePos = 255;
    follower->queueing = 0;
    leader->queuePos = 0;
    leader->queueing = 0;

    /* the points run from the leader back towards the follower, 64 units apart */
    s32 x = leader->posX;
    s32 y = leader->posY;
    s32 stepX = gDirVectors[(follower->heading >> 5) * 2] / 4;
    s32 stepY = gDirVectors[(follower->heading >> 5) * 2 + 1] / 4;
    s32 dist = gSqrt(dx * dx + dy * dy);

    /* the trail stops at the distance between them */
    s32 covered = 0;
    s32 count = DIV(followDistance, 64);
    s32 shift = 0;

    /* on stairs the trail is half as long while the leader is slowed */
    if (leader->slopeDir == SLOPE_RISES_BACK && follower->slopeDir == SLOPE_RISES_BACK)
        shift = leader->slowdown != 0;
    leader->queuePos = count >> shift;

    /* each point: the leader's place, then one step back */
    for (s32 i = leader->queuePos - 1; i >= 0; i--)
    {
        queue[i].x = x;
        queue[i].y = y;

        /* each point steps back along the follower's heading */
        if (stepX != 0 || stepY != 0)
        {
            covered += 64;
            if (covered > dist)
                stepX = stepY = 0;
            x -= stepX;
            y -= stepY;
        }
    }
}

/* Adds the way the leading bro has walked this frame to the trail, in quarter pixels. */
void Room::bros_extend_trail()
{
    Bro *mover;
    FieldObj *other;

    /* only walking together has a trail */
    if (!together)
        return;

    /* the one who moves is the front one, or the back one when he leads */
    if (!backLeads)
    {
        other = back;
        mover = front;
    }
    else
    {
        mover = back;
        other = front;
    }

    if (other->moveMode)
        return;

    /* the leader moved, or the trail is forced: the trail grows */
    if (forceQueue || mover->posX != mover->prev.posX || mover->posY != mover->prev.posY ||
        mover->compare_depth(other) < 0)
    {
        s32 stepY;
        s32 stepX;
        s32 dx = mover->posX - mover->prev.posX;
        s32 dy = mover->posY - mover->prev.posY;

        /* the steps per axis, from the last frame's walk */
        if (dx <= 0)
        {
            stepX = 0;
            if (dx < 0)
                stepX = -0x40;
        }
        else
        {
            stepX = 0x40;
        }

        if (dy <= 0)
        {
            stepY = 0;
            if (dy < 0)
                stepY = -0x40;
        }
        else
        {
            stepY = 0x40;
        }

        /* the points start where the mover was last frame */
        s32 x = mover->prev.posX;
        s32 y = mover->prev.posY;

        /* one point per 64 units of the walk; stairs give fewer */
        for (s32 count = (mover->moveSpeed >> mover->slowdown) / 64; count != 0; count--)
        {
            x += stepX;
            y += stepY;

            /* the steps stop at the new position on each axis */
            if (stepX > 0)
            {
                if (x >= mover->posX)
                    stepX = 0;
            }
            else if (stepX < 0)
            {
                if (x <= mover->posX)
                    stepX = 0;
            }

            if (stepY > 0)
            {
                if (y >= mover->posY)
                    stepY = 0;
            }
            else if (stepY < 0)
            {
                if (y <= mover->posY)
                    stepY = 0;
            }

            /* the end of the trail */
            queue[mover->queuePos].x = x;
            queue[mover->queuePos].y = y;
            mover->queuePos++;
        }

        /* the mover queues: the other one follows the trail */
        mover->queueing = 1;
        forceQueue = 0;
    }
    else
    {
        mover->queueing = 0;
    }
}

/* ==========================================================================
 * Walking together again, or apart
 * ========================================================================== */

/* The bros walk together again. If the one behind is not at his place, he first walks there, or stands there
 * at once with atOnce. */
void Room::bros_join(u32 atOnce)
{
    /* they walk together already: nothing to do */
    if (together)
        return;

    /* while they join, the two do not bump into each other */
    FieldObj *follower = back;
    Bro *anchor = front;
    anchor->solidToBros = 0;
    anchor->touchable = 0;
    anchor->stoppedByBros = 0;

    follower->solidToBros = 0;
    follower->touchable = 0;
    follower->stoppedByBros = 0;

    /* the spot for the one behind: a distance behind the one in front */
    s32 spotX = anchor->posX;
    s32 spotY = anchor->posY;
    u8 spotAngle = (anchor->dir ^ 4) << 5;
    s32 spacing = followDistance;
    spotX += gSineTable[spotAngle] * spacing / SINE_ONE;
    spotY -= gCosineTable[spotAngle] * spacing / SINE_ONE;

    /* the pair move blocks switching, unless none is on */
    if (pairMove == PAIR_MOVE_NONE)
        maySwitch = 1;
    else
        maySwitch = 0;

    /* not at once, and not on the spot: the one behind walks there first */
    if (atOnce == 0 && (spotX >= follower->posX + ONE_PIXEL || spotX <= follower->posX - ONE_PIXEL ||
                        spotY >= follower->posY + ONE_PIXEL || spotY <= follower->posY - ONE_PIXEL))
    {
        follower->start_straight_move(MOVE_BY_SPEED, 0, spotX / 256, spotY / 256, 0, follower->moveSpeed);
        follower->moveStopsAtTiles = 1;
        follower->moveStopsAtObjs = 1;
        anchor->busy = 1;
        phase = ROOM_BROS_JOIN;
    }
    else
    {
        /* at once, or already there: he is put on the spot */
        follower->posX = follower->prev.posX = spotX;
        follower->posY = follower->prev.posY = spotY;
        follower->posZ = follower->prev.posZ = anchor->posZ;
        follower->zOffset = follower->prev.zOffset = anchor->zOffset;

        /* the one in front stops; they walk together from now on */
        anchor->speedX = 0;
        anchor->speedY = 0;
        together = 1;
        bros_line_up(0);
    }
}

/* Is the tile behind the one in front a passage that only mini Mario (underground 0) or the buried Luigi (1)
 * fits through? */
bool Room::front_bro_at_passage(u32 underground)
{
    FieldObj *front = this->front;
    s32 facing = front->heading >> 5;
    bool straight = !(facing & 1);

    /* only a bro walking straight along an axis can enter a passage */
    if (!straight)
        return false;

    s32 x = front->prev.posX;
    s32 y = front->prev.posY;

    /* the point to check is just ahead of the bro's front edge */
    switch (facing)
    {
    case DIR8_UP:
        y += ONE_PIXEL;
        break;
    case DIR8_RIGHT:
        x -= front->tileBoxWidth >> 1;
        break;
    case DIR8_DOWN:
        y -= front->tileBoxDepth;
        break;
    case DIR8_LEFT:
        x += (front->tileBoxWidth >> 1) - ONE_PIXEL;
        break;
    }

    MapTile *tile = map->tile_at(x / ONE_CELL, y / ONE_CELL);

    /* mini Mario needs a mini passage; buried Luigi can pass a ledge */
    if (underground == 0)
    {
        if (tile->kind == TILE_KIND_MINI_PASSAGE)
            return true;
    }
    else if (tile->kind == TILE_KIND_LEDGE || tile->kind == TILE_KIND_LEDGE_SHOTS_PASS)
    {
        return true;
    }

    return false;
}

/* The bros walk on their own from now on. */
void Room::bros_part(u8 switching, u8 shrinksOtherButton, u8 joinsOnLeave)
{
    if (together)
    {
        if (pairMove == PAIR_MOVE_DASH || pairMove == PAIR_MOVE_SYNC || pairMove == PAIR_MOVE_SURF)
        {
            bros_set_pair_move(PAIR_MOVE_NONE, 0);
        }

        together = 0;
        this->switching = switching;
        this->joinsOnLeave = joinsOnLeave;
        maySwitch = 1;
        this->shrinksOtherButton = shrinksOtherButton;

        front->stoppedByBros = front->touchable = front->solidToBros = 0;
        back->stoppedByBros = back->touchable = back->solidToBros = 0;
        back->sprite->animSpeed = 16;
        back->button->savedPosB[0] = back->button->listPos[0];
        back->button->listPos[0] = 0;
        bro_update_button(back, 0, 0);
    }
}

/* Puts the buttons of the bros back to the jump (bits as above). */
void Room::bros_reset_buttons(u32 which)
{
    if ((which & 1) != 0)
    {
        front->button->listPos[0] = 0;
        bro_update_button(front, 0, 0);
    }

    if ((which & 2) != 0)
    {
        back->button->listPos[1] = 0;
        bro_update_button(back, together, 0);
    }
}

/* Shows the buttons of the bros again (bit 0 the one in front, bit 1 the one behind). */
void Room::bros_refresh_buttons(u32 which)
{
    if ((which & 1) != 0)
    {
        front->restore_action_set();
        bro_update_button(front, 0, 0);
    }

    if ((which & 2) != 0)
    {
        back->restore_action_set();
        bro_update_button(back, together, 0);
    }
}

/* The bros change places: they walk past each other, or are put there at once. */
void Room::bros_change_places(s32 mode)
{
    bros_refresh_buttons(1);
    front->busy = 1;
    back->busy = 1;
    front->followsFloor = back->followsFloor = 1;

    if (mode == 0)
    {
        /* both walk to the other's place, and stop at objects and tiles */
        front->state = OBJ_STATE_WALK;
        back->state = OBJ_STATE_WALK;
        front->start_straight_move(MOVE_BY_SPEED, 0, back->posX / ONE_PIXEL, back->posY / ONE_PIXEL, 0,
                                   0x200 >> underwater);
        front->moveStopsAtObjs = 1;
        front->moveStopsAtTiles = 1;

        back->start_straight_move(MOVE_BY_SPEED, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL, 0,
                                  0x200 >> underwater);
        back->moveStopsAtObjs = 1;
        back->moveStopsAtTiles = 1;
        iconSwap = 1;
    }
    else
    {
        /* otherwise they swap places at once, with no walk */
        s32 x = front->posX;
        s32 y = front->posY;
        s32 z = front->posZ;

        front->place(back->posX, back->posY, back->posZ, 1, 0);
        back->place(x, y, z, 1, 0);
    }

    /* the camera is saved; if it followed the leader, it follows the other bro */
    savedCameraFollows = cameraFollows;

    if (cameraFollows && cameraTarget == leader)
    {
        cameraFollows = 0;
        cameraTarget ^= 1;
    }

    together = 0;
    switching = 1;
    changingPlaces = 1;
}

/* Makes the bro who was behind the leader. */
void Room::bros_switch_leader()
{
    leader ^= 1;
    changingPlaces = 0;
    together = 1;
    switching = 0;
    cameraFollows = savedCameraFollows != 0;

    gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16] = leader;
    gFieldScript->vars[FIELD_VAR_CAMERA_TARGET - 16] = cameraTarget;
    front = bros[leader];
    back = bros[leader ^ 1];

    /* the leader uses A, and R to switch; the bro behind uses B, and L */
    front->button->key = A_BUTTON;
    front->button->switchKey = R_BUTTON;
    back->button->key = B_BUTTON;
    back->button->switchKey = L_BUTTON;

    /* their queue positions are swapped */
    u32 savedMid8 = front->queuePos;
    front->queuePos = back->queuePos;
    back->queuePos = savedMid8;
    front->leads = 1;

    back->leads = 0;
    front->moveStopsAtObjs = front->moveStopsAtTiles = back->moveStopsAtObjs = back->moveStopsAtTiles = 0;
    front->state = OBJ_STATE_TURN_WALK;
    back->state = OBJ_STATE_TURN_WALK;

    front->prev.posX = front->posX;
    front->prev.posY = front->posY;
    back->prev.posX = back->posX;
    back->prev.posY = back->posY;

    /* both bros are free, and their buttons are updated */
    front->busy = 0;
    back->busy = 0;
    bro_update_button(front, 0, 0);
    bro_update_button(back, 1, 0);
    zones[0] = zones[1] = NULL;
}

/* While the bros are apart: the player takes over the other bro. If he is in this room the camera pans to
 * him, otherwise his room is loaded. */
void Room::switch_bro(s32 mode)
{
    /* both bros are busy while the switch runs */
    bros_refresh_buttons(1);
    front->busy = 1;
    back->busy = 1;

    /* the other bro is still in this room: the camera goes to him */
    if (leftBro == NO_BRO_LEFT)
    {
        /* mode 0 pans the camera to the other bro; else it jumps there */
        if (mode == 0)
        {
            s32 floor;
            u8 *margin;

            /* the floor is the one of the object he stands on, else his height */
            if (back->linkIndex != -1)
            {
                FieldObj *standOn = entries[back->linkIndex];

                floor = standOn->posZ + standOn->zOffset;
            }
            else
            {
                floor = back->posZ;
            }

            /* the camera aims at his position */
            s32 camX = back->posX / ONE_PIXEL - SCREEN_WIDTH / 2;
            s32 camY = (back->posY - floor) / 256;

            /* the camera margin is different while he jumps */
            if (back->jumpFrame != -1)
                margin = &followBottom;
            else
                margin = &jumpFollowBottom;

            start_scroll(1, 0, camX, camY - *margin, 0xC00);
        }
        else
        {
            camera_jump_to_entry(cameraTarget ^ 1, 0);
        }

        phase = ROOM_SWITCH_LEADER;
    }
    else
    {
        /* the other room: the screen fades out, quicker for mode 0 */
        u32 step = 1;

        if (mode == 0)
            step = 16;

        start_fade(FADE_OUT, step, RGB_BLACK, ALL_PALETTES, ALL_PALETTES);
        front->stoppedByTiles = 0;
        front->followsFloor = 0;
        noContacts = 1;
        phase = ROOM_SWITCH_ROOM;
    }
}

/* Leaves the room when the bro steps into an exit (and has not just come out of it). Returns true if so. */
bool Room::bro_check_exit(Bro *bro, bool engage, bool grounded, bool useDir)
{
    if (phase >= ROOM_ENTER && phase <= ROOM_PLAY && (!suspended && !noContacts) && bro->moveMode == 0)
    {
        exit = bro->find_exit(exits, &exitOffsetX, &exitOffsetY, grounded, useDir);
        if (exit != NULL)
        {
            bro->inZone = 1;

            if (!bro->wasInZone && engage && phase == ROOM_PLAY)
            {
                front->restore_action_set();
                back->restore_action_set();

                if (together && bro->compare_depth(bro->partner) != 0)
                {
                    backWaits = 1;
                    timer = 60;
                }

                start_fade(FADE_OUT, 16, RGB_BLACK, ALL_PALETTES, ALL_PALETTES);
                front->busy = 1;
                back->busy = 1;
                phase = ROOM_CHANGE_ROOM;
                return true;
            }
        }
    }

    return false;
}

/* What the button of the bro shows, for the scripts. */
u8 Room::bro_button_value(u32 broIndex)
{
    BroButtonState *button = bros[broIndex]->button;
    u32 list = !bros[broIndex]->leads;
    u8 value = button->listPos[list];

    if (bros[broIndex]->leads || !together || button->actionSet == ACTIONS_BARREL_RIDE)
        value = gButtonScriptValues[value];
    return value;
}

/* ==========================================================================
 * Entering a room: the bros walk in
 * ========================================================================== */

/* Puts the bros one step outside the exit they came through and lets them walk in, at the speed of what they
 * are doing. The dash slows down by itself. */
void Room::bros_enter_room()
{
    s32 speed;
    s32 moveX, moveY;

    if (pairMove == PAIR_MOVE_SURF && turned)
        return;

    s32 moveZ = 0;
    back->hasShadow = front->hasShadow = 0;

    /* the dash: the speed adds up over 16 frames and slows down */
    if (pairMove == PAIR_MOVE_DASH)
    {
        s32 step = 0x400 >> underwater;

        speed = 0;
        s32 count = 0;

        for (s32 i = 0; i < 16; i++)
        {
            speed += step;

            if ((++count) == 4)
            {
                if (step > 0)
                    step -= 0x100 >> underwater;

                count = 0;
            }
        }

        speed /= 256;
        dashesIn = 1;
        back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = 0x400 >> underwater;
    }
    else
    {
        /* the speed depends on what they are: mini, water, underground or barrel */
        if (front->mini)
            speed = 0x20;
        else if (front->waterFilled)
            speed = 0x10;
        else if (front->underground)
            speed = 0x10;
        else if (front->inBarrel)
            speed = 0x10;
        else
            speed = gEnterRoomSpeeds[pairMove];

        /* under water the speed is halved, and never above 0x20 */
        if (underwater)
            speed /= 2;
        if (speed > 0x20)
            speed = 0x20;
    }

    /* the step goes in the direction of the exit they came through */
    s8 dir = enterDir;
    switch (dir)
    {
    case DIR8_UP:
        moveX = 0;
        moveY = -speed;
        if (front->slopeDir == SLOPE_RISES_BACK)
            moveZ = moveY;

        break;

    case DIR8_DOWN:
        moveX = 0;
        moveY = speed;
        if (front->slopeDir == SLOPE_RISES_BACK)
            moveZ = moveY;

        break;

    case DIR8_RIGHT:
        moveX = speed;
        moveY = 0;

        if (front->slopeDir == SLOPE_RISES_RIGHT)
            moveZ = moveX;
        else if (front->slopeDir == SLOPE_RISES_LEFT)
            moveZ = -moveX;

        break;

    case DIR8_LEFT:
        moveX = -speed;
        moveY = 0;

        if (front->slopeDir == SLOPE_RISES_RIGHT)
            moveZ = moveX;
        else if (front->slopeDir == SLOPE_RISES_LEFT)
            moveZ = -moveX;

        break;
    }

    /* the one in front steps one step outside the exit */
    front->posX -= moveX * 256;
    front->posY -= moveY * 256;
    front->posZ -= moveZ * 256;
    if (pairMove != PAIR_MOVE_SURF)
        front->land_on_tiles(true, false);

    /* the last positions are the same: no jump in the trail */
    front->prev.posX = front->posX;
    front->prev.posY = front->posY;
    front->prev.posZ = front->posZ;
    front->prev.zOffset = front->zOffset;
    front->slopeDir = front->layers = front->prev.slopeDir = front->prev.layers = 0;

    /* a dash: the timer and the action start; otherwise he walks in */
    if (pairMove == PAIR_MOVE_DASH)
    {
        timer = 4;
        back->action = front->action = BRO_DASH_SLOW_DOWN;
    }
    else
    {
        front->followsFloor = 0;
        front->start_straight_move(MOVE_BY_FRAMES, 1, moveX, moveY, moveZ, 16);
    }

    /* the one behind is moved the same way when they walk together */
    if (pairMove != PAIR_MOVE_SURF)
    {
        if (together)
        {
            back->posX -= moveX * 256;
            back->posY -= moveY * 256;
            back->posZ -= moveZ * 256;
            back->land_on_tiles(true, false);
            back->prev.posX = back->posX;
            back->prev.posY = back->posY;
            back->prev.posZ = back->posZ;
            back->prev.zOffset = back->zOffset;
            back->slopeDir = back->layers = back->prev.slopeDir = back->prev.layers = 0;

            if (pairMove <= PAIR_MOVE_BARREL)
            {
                back->followsFloor = 0;
                back->start_straight_move(MOVE_BY_FRAMES, 1, moveX, moveY, moveZ, 16);
            }
        }

        bros_line_up(0);
    }

    /* underwater: a bro just above the floor is set on it; higher up he swims */
    if (pairMove == PAIR_MOVE_NONE && underwater && front->zOffset > 0)
    {
        if (front->zOffset < ONE_PIXEL)
        {
            if (front->active)
                front->zOffset = 0;
            if (together && back->active)
                back->zOffset = 0;
        }
        else
        {
            if (front->active)
            {
                bro_set_swim_sprite(front);
                front->state = OBJ_STATE_TURN_STILL;
            }

            if (together && back->active)
            {
                bro_set_swim_sprite(back);
                back->state = OBJ_STATE_TURN_STILL;
            }
        }
    }

    /* the one behind waits outside; the buttons say stay away */
    if (backWaits)
        iconsForce = ICONS_STAY_AWAY;
}

/* One frame of the walk into the room. The one behind can start later (Room.backWaits). */
void Room::bros_step_entering()
{
    if (!entering)
        return;

    /* the one in front walks in; tiles do not stop him */
    front->stoppedByTiles = 0;
    front->step_move(entries);
    front->check_move_end();

    /* the one behind walks in too, unless he waits */
    if (!backWaits && together)
    {
        back->stoppedByTiles = 0;
        back->step_move(entries);
        back->check_move_end();
    }

    /* together: the walk in ends when the one behind arrives */
    if (together)
    {
        entering = back->move_running();

        /* the one behind waits for his timer first */
        if (backWaits)
        {
            timer--;
            if (timer == 0)
                backWaits = 0;
        }
    }
    else
    {
        entering = front->move_running();
    }

    /* both arrived: they stand on the floor */
    if (!entering)
    {
        if (!underwater)
        {
            front->posZ += front->zOffset;
            front->zOffset = 0;
            front->prev.posZ += front->prev.zOffset;
            front->prev.zOffset = 0;
        }

        /* they are on the map again, and tiles stop them */
        front->offMap = 0;
        front->stoppedByTiles = 1;
        front->followsFloor = 1;

        if (together)
        {
            if (!underwater)
            {
                back->posZ += back->zOffset;
                back->zOffset = 0;
                back->prev.posZ += back->prev.zOffset;
                back->prev.zOffset = 0;
            }

            back->offMap = 0;
            back->stoppedByTiles = 1;
            back->followsFloor = 1;
            bros_line_up(0);
        }

        /* the shadows come back; the icons show the keys */
        back->hasShadow = front->hasShadow = 1;
        iconsForce = ICONS_WITH_KEYS;
    }
    else
    {
        bros_check_on_map();
    }
}

/* Are the bros still outside the map? There is no floor there. */
void Room::bros_check_on_map()
{
    FieldObj *bro = front;
    s32 pixelX = bro->posX / ONE_PIXEL;
    s32 pixelY = (bro->posY - bro->posZ - bro->zOffset) / ONE_PIXEL;

    if (pixelX < 0 || pixelY < 0 || pixelX >= mapWidth || pixelY >= mapHeight)
    {
        front->offMap = 1;
    }
    else
    {
        bro->followsFloor = underwater ^ 1;
        front->offMap = 0;
    }

    if (together)
    {
        bro = back;
        pixelX = bro->posX / ONE_PIXEL;

        /* BUG: the zOffset of the other bro */
        pixelY = (bro->posY - bro->posZ - front->zOffset) / ONE_PIXEL;
        if (pixelX < 0 || pixelY < 0 || pixelX >= mapWidth || pixelY >= mapHeight)
        {
            back->offMap = 1;
        }
        else
        {
            bro->followsFloor = underwater ^ 1;
            back->offMap = 0;
        }
    }
}

/* The bro in front puts away the hammer or the hand he is using. */
void Room::front_bro_end_tool()
{
    if (front->action >= BRO_HAMMER_SWING && front->action <= BRO_HAMMER_HIT_LOW)
    {
        front->end_hammer();
    }
    else if (front->action >= BRO_HAND_CHARGE && front->action <= BRO_HAND_FLAME)
    {
        front->end_hand();
    }
}

/* Stops the sounds of the glowing hands. */
void Room::bros_stop_hand_sounds()
{
    /* The sounds of the glowing hands and of what both do with them (the last one is stopped twice) */
    sound_stop_song(SOUND_FIRE_CHARGE);
    sound_stop_song(SOUND_THUNDER_CHARGE);
    sound_stop_song(SOUND_DASH);
    sound_stop_song(SOUND_SYNC);
    sound_stop_song(SOUND_SYNC);
}

/* Unused: whether bros who are apart walk together again when they touch. */
void Room::set_joins_on_touch(u32 value)
{
    joinsOnTouch = value;
}

/* The bros walk past each other to change places; when both have arrived the other one leads. */
void Room::bros_step_change_places()
{
    front->step_move(entries);
    back->step_move(entries);

    if (front->move_running() == 0 && back->move_running() == 0)
    {
        bros_switch_leader();
        bros_line_up(0);
    }
}

u32 Room::hammer_level()
{
    u32 level;

    /* The hammers the bros have: 0 none, 1 normal, 2 super, 3 ultra. */
    if (!test_flag(gGameVars->roomFlags, NULL, FLAG_ULTRA_HAMMERS))
    {
        if (!test_flag(gGameVars->roomFlags, NULL, FLAG_SUPER_HAMMERS))
            level = test_flag(gGameVars->roomFlags, NULL, FLAG_HAMMERS) != 0;
        else
            level = 2;
    }
    else
    {
        level = 3;
    }

    return level;
}

/* Colours the hammers of both bros after the best one they have. */
void Room::set_hammer_color()
{
    s32 index = hammer_level();

    if (index > 0)
    {
        index--;

        ObjListHead *ctx = gActiveObjList;
        u16 entry = ctx->palSlots[0];
        if ((entry & 0x1FF) == 1 && ((entry >> 9) & 0xF) == 0)
        {
            OBJ_PALETTE(0)[1] = gHammerColors[(gSys.gbPlayer * 3) + index];
            gSys.objPalDirty = 1 | gSys.objPalDirty;
        }

        entry = ctx->palSlots[1];
        if ((entry & 0x1FF) == 2 && ((entry >> 9) & 0xF) == 0)
        {
            OBJ_PALETTE(1)[1] = gHammerColors[(gSys.gbPlayer * 3) + index];
            gSys.objPalDirty = 2 | gSys.objPalDirty;
        }
    }
}

/* ==========================================================================
 * Pair moves: one frame, and how they end
 * ========================================================================== */

/* One frame of the bros while they do something together: the step of what they do, then what they touch,
 * stand on and look like. */
void Room::bros_update()
{
    /* the bros act unless the room is idle */
    if (phase != ROOM_IDLE)
    {
        /* objects on platforms are carried along; then the objects move */
        for (s32 i = 2; i < entryCount; i++)
            entries[i]->ride_platform(entries);

        step_contacts();
        step_entries();
        for (s32 i = 0; i < 2; i++)
            entries[i]->ride_platform(entries);

        /* the one behind walks up first; then the technique starts */
        if (backApproaches)
        {
            bros_start_tool_technique();
        }
        else
        {
            /* the button of the one in front says which technique goes on */
            switch (front->button->actionSet)
            {
            case ACTIONS_HIGH_JUMP:
                bros_step_high_jump();
                break;

            case ACTIONS_SPIN_JUMP:
                bros_step_spin_jump();
                break;

            case ACTIONS_WATER:
                bros_step_water();
                break;

            case ACTIONS_UNDERGROUND:
            case ACTIONS_UNDERGROUND_TALK:
                bros_step_bury();
                break;

            case ACTIONS_BARREL:
                bros_step_barrel();
                break;

            case ACTIONS_BARREL_RIDE:
                bros_step_barrel_ride();
                break;

            case ACTIONS_MINI:
                bros_step_mini();
                break;

            case ACTIONS_DASH:
                bros_step_dash();
                break;

            case ACTIONS_SYNC:
                bros_step_sync();
                break;

            case ACTIONS_SQUASH_LUIGI:
            case ACTIONS_SQUASH_MARIO:
                bros_step_squash();
                break;

            case ACTIONS_BURN_LUIGI:
            case ACTIONS_ZAP_MARIO:
                bros_step_burn();
                break;

            case ACTIONS_SURF_READY:
            case ACTIONS_SURF:
                bros_step_surf();
                break;
            }
        }

        /* in play, bros touch and are touched; else the actions go back to normal */
        if (phase <= ROOM_PLAY && (!suspended && !noContacts))
        {
            bro_update_contacts(front, 0);
            bro_update_contacts(back, 0);
        }
        else
        {
            front->restore_action_set();
            back->restore_action_set();
        }
    }
}

/* Ends what the bros do together and has them stand up normally: mini Mario grows again with `miniOnly` 1,
 * every other technique ends with 0. */
void Room::bros_end_pair_move(u32 miniOnly, u32 unstick)
{
    /* mini Mario ends: he grows again with a resize */
    if (miniOnly == 1)
    {
        if (pairMove != PAIR_MOVE_MINI)
            return;

        /* the technique ends quickly from now on */
        fastMoves = 1;
        front->busy = 1;
        back->busy = 1;
        if (back->action > BRO_MINI_HAND_BACK)
            return;

        /* the one behind is stuck: he is put onto the other one */
        if (unstick && bro_is_stuck(back))
        {
            back->posX = front->posX;
            back->posY = front->posY;
            back->posZ = front->posZ;
            back->zOffset = front->zOffset;
            back->prev.posX = front->prev.posX;
            back->prev.posY = front->prev.posY;
            back->prev.posZ = front->prev.posZ;
            back->prev.zOffset = front->prev.zOffset;
        }

        /* mini Mario grows again, by a resize */
        bros_start_resize();
        return;
    }

    /* mini Mario stays mini here */
    if (pairMove == PAIR_MOVE_MINI)
        return;
    if (front->button->actionSet <= ACTIONS_LOOK)
        return;

    fastMoves = 1;
    front->busy = 1;
    back->busy = 1;

    switch (pairMove)
    {
    case PAIR_MOVE_NONE:
    case PAIR_MOVE_MINI:
        break;

    case PAIR_MOVE_WATER:
        /* Mario has not joined: he spits the water out */
        if (!front->joined)
            bro_start_spit_out(front);

        break;

    case PAIR_MOVE_UNDERGROUND:
        /* the buried one is stuck: he is put onto the other one */
        if (unstick && bro_is_stuck(back))
        {
            back->posX = front->posX;
            back->posY = front->posY;
            back->posZ = front->posZ;
            back->zOffset = front->zOffset;
            back->prev.posX = front->prev.posX;
            back->prev.posY = front->prev.posY;
            back->prev.posZ = front->prev.posZ;
            back->prev.zOffset = front->prev.zOffset;
        }

        /* Luigi comes out of the ground, unless he is already jumping or burying */
        if (!((entries[1]->action >= BRO_BURIED_JUMP_ON_UP &&
               entries[1]->action <= BRO_BURIED_JUMP_OFF_DOWN) ||
              (entries[1]->action >= BRO_BURY_SWING && entries[1]->action <= BRO_BURY_BACK)))
        {
            bro_dig_out(bros[1]);
        }

        /* Mario puts away the hammer or hand he uses */
        if (entries[0]->active)
        {
            if (entries[0]->action >= BRO_HAMMER_SWING && entries[0]->action <= BRO_HAMMER_HIT_LOW)
            {
                bros[0]->end_hammer();
            }
            else if (entries[0]->action >= BRO_HAND_CHARGE && entries[0]->action <= BRO_HAND_FLAME)
            {
                bros[0]->end_hand();
            }
        }

        break;

    case PAIR_MOVE_BARREL:
        /* not on the barrel any more: he jumps off, or the barrel breaks */
        if (front->action < BRO_BARREL_SWING || front->action > BRO_BARREL_BACK)
        {
            if (front->button->actionSet == ACTIONS_BARREL_RIDE)
                bros_start_barrel_dismount();
            else
                bro_break_barrel(bros[1]);
        }

        break;

    case PAIR_MOVE_DASH:
    case PAIR_MOVE_SYNC:
        /* The sounds of the glowing hands and of what both do with them (the last one is stopped twice) */
        bros_stop_hand_sounds();
        break;
    }
}

void Room::bros_end_pair_move_unstuck(u32 miniOnly)
{
    bros_end_pair_move(miniOnly, 1);
}

/* ==========================================================================
 * Which buttons the bros may press
 * ========================================================================== */

/* Works out what the bros cannot do now, from where the one behind stands and from the tiles there, and
 * blocks the buttons for it. A button that has just been blocked or freed gets its icon redrawn. */
void Room::bros_check_buttons()
{
    if (front->joined)
        return;

    /* at different depths, or on slopes, the hammer and hand combos are blocked */
    if (front->compare_depth(back) != 0 || front->slopeDir || back->slopeDir)
        (back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
    if (front->compare_depth(back) != 0 && front->posZ + front->zOffset != back->posZ + back->zOffset)
        (back->button->blockReasons |= BLOCK_JUMP_COMBO);
    if (front->index == 1 && front->standingOn != -1)
        (back->button->blockReasons |= BLOCK_HAMMER_COMBO);
    if (front->in_mini_passage())
        (back->button->blockReasons |= BLOCK_HAMMER_COMBO);

    /* only above ground the hammer and hand combos depend on the place */
    if (!front->underground)
    {
        if (front->dir != back->dir)
        {
            back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
        }
        else
        {
            /* the hammer and the hand only reach him right in front */
            switch (front->dir)
            {
            case DIR8_UP:
                if ((front->posX & ~0xFF) != (back->posX & ~0xFF) ||
                    (front->posY & ~0xFF) + ONE_CELL > (back->posY & ~0xFF))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }

                break;

            case DIR8_UP_RIGHT:
                if ((front->posX & ~0xFF) - 12 * ONE_PIXEL < (back->posX & ~0xFF) ||
                    (front->posY & ~0xFF) + 12 * ONE_PIXEL > (back->posY & ~0xFF))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }

                break;

            case DIR8_RIGHT:
                if ((front->posY & ~0xFF) != (back->posY & ~0xFF) ||
                    (front->posX & ~0xFF) - ONE_CELL < (back->posX & ~0xFF))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }

                break;

            case DIR8_DOWN_RIGHT:
                if ((front->posX & ~0xFF) - 12 * ONE_PIXEL < (back->posX & ~0xFF) ||
                    (front->posY & ~0xFF) - 12 * ONE_PIXEL < (back->posY & ~0xFF))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }

                break;

            case DIR8_DOWN:
                if ((front->posX & ~0xFF) != (back->posX & ~0xFF) ||
                    (front->posY & ~0xFF) - ONE_CELL < (back->posY & ~0xFF))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }

                break;

            case DIR8_DOWN_LEFT:
                if ((front->posX & ~0xFF) + 12 * ONE_PIXEL > (back->posX & ~0xFF) ||
                    (front->posY & ~0xFF) - 12 * ONE_PIXEL < (back->posY & ~0xFF))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }

                break;

            case DIR8_LEFT:
                if ((front->posY & ~0xFF) != (back->posY & ~0xFF) ||
                    (front->posX & ~0xFF) + ONE_CELL > (back->posX & ~0xFF))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }

                break;

            case DIR8_UP_LEFT:
                if ((front->posX & ~0xFF) + 12 * ONE_PIXEL > (back->posX & ~0xFF) ||
                    (front->posY & ~0xFF) + 12 * ONE_PIXEL > (back->posY & ~0xFF))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }

                break;
            }
        }
    }

    /* not on slopes; and Mario cannot be driven into anything but plain ground */
    for (u32 corner = 0; corner < 4; corner++)
    {
        s32 blockTop, blockBottom;
        s32 floor;
        MapTile *tile = map->map_tile_heights(front->posX + gFrontBroCorners[corner * 2],
                                              front->posY + gFrontBroCorners[corner * 2 + 1], &floor,
                                              &blockBottom, &blockTop, false, front->stoppedByTiles != 0);

        /* a corner on the floor, a slope blocks both combos */
        if (front->posZ == floor)
        {
            if (tile->floorSlope >= TILE_RISES_RIGHT)
                (back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);

            if (pairMove == PAIR_MOVE_NONE && front->index == 1 && tile->floorSlope == TILE_HARD &&
                tile->kind == TILE_KIND_HARD)
            {
                back->button->blockReasons |= BLOCK_HAMMER_COMBO;
            }
        }
        else if (front->posZ == blockTop)
        {
            if (tile->blockShape >= TILE_RISES_RIGHT && tile->blockShape <= TILE_RISES_BACK)
            {
                back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
            }

            if (pairMove == PAIR_MOVE_NONE && front->index == 1 && tile->kind == TILE_KIND_HARD &&
                tile->blockShape == TILE_HARD)
            {
                back->button->blockReasons |= BLOCK_HAMMER_COMBO;
            }
        }
        else if (pairMove == PAIR_MOVE_NONE && front->index == 1)
        {
            back->button->blockReasons |= BLOCK_HAMMER_COMBO;
        }
    }

    /* while they walk in, no button is blocked */
    if (entering)
    {
        front->button->blocked = 0;
        back->button->blocked = 0;
    }
    else
    {
        /* The button of a bro is blocked if one of the reasons counts for its action; it then gets the
         * cross. */
        u8 blockedBy = gButtonBlockMasks[front->button->action * 2];

        front->button->blocked = 0;

        if (blockedBy & front->button->blockReasons)
        {
            /* the cross is copied to the button's tile only when it gets blocked */
            if (!front->button->prevBlocked)
            {
                dma_copy_or_queue(gfx->tiles[4]->dst + 136 * TILE_SIZE_4BPP,
                                  OBJ_TILES(126 + front->index * 32), 4 * TILE_SIZE_4BPP, 32,
                                  DMA_NEXT_VBLANK);
            }

            front->button->blocked = 1;
        }

        /* the same check for the one behind */
        blockedBy = gButtonBlockMasks[back->button->action * 2 + together];
        back->button->blocked = 0;

        if (blockedBy & back->button->blockReasons)
        {
            if (!back->button->prevBlocked)
            {
                dma_copy_or_queue(gfx->tiles[4]->dst + 136 * TILE_SIZE_4BPP,
                                  OBJ_TILES(126 + back->index * 32), 4 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
            }

            back->button->blocked = 1;
        }
    }
}

/* Is one of the bros doing something other than walking, jumping and using his own tool? */
bool Room::bros_in_technique()
{
    if (front->action > BRO_HAND_FLAME)
        return true;
    if (back->action > BRO_HAND_FLAME)
        return true;

    return false;
}

/* Is the high jump or the spin jump under way? */
bool Room::bros_pair_jumping()
{
    if (front->action >= BRO_HIGH_JUMP_ON_UP && front->action <= BRO_HIGH_JUMP_HOP_DOWN)
        return true;
    if (front->action < BRO_SPIN_ON_UP || front->action > BRO_SPIN_READY)
        return false;

    return true;
}

/* 1 while the bros turn on a peg. */
bool Room::bros_on_peg()
{
    if (front->action >= BRO_SPIN_TO_PEG && front->action <= BRO_SPIN_ON_PEG)
        return true;

    iconsForce = ICONS_WITH_KEYS;
    return false;
}

/* 1 while a whirlwind carries the bros. After that the icons show as usual. */
bool Room::bros_in_whirl()
{
    if (front->action >= BRO_SPIN_TO_WHIRL && front->action <= BRO_SPIN_WHIRL_UP)
        return true;

    iconsForce = ICONS_WITH_KEYS;
    return false;
}

/* For the scripts: are the bros dashing? */
bool Room::bros_dashing()
{
    bool dashing = false;
    s8 doing = front->doing;

    if (doing == DOING_DASH_SPEED_UP || doing == DOING_DASH)
        dashing = true;
    return dashing;
}

void Room::bros_stop_surf()
{
    back->action = front->action = BRO_SURF_STOP;
}

/* Lets a bro run into the characters and blocks of the room: the entries from charStart (only the leading
 * one) and those from boardStart on. */
void Room::bro_resolve_room_contacts(Bro *bro)
{
    s32 start;

    if (charStart != 0 && bro->leads)
        start = charStart;
    else if (boardStart != 0)
        start = boardStart;
    else
        start = 0;

    if (start > 0)
        bro->resolve_contacts(&entries[start], entryCount - start, 0);

    if (barrelStart != 0)
        start = barrelStart;
    else if (rockStart != 0)
        start = rockStart;
    else if (blockStart != 0)
        start = blockStart;
    else
        start = 0;

    if (start > 0)
        bro->resolve_contacts(&entries[start], entryCount - start, 0);
}

/* The start of a technique: both stand still, the one behind turns to the other. */
static void bros_halt(Room *room)
{
    room->bros_stop(1, 1);
    room->front->restore_action_set();
    room->bro_update_button(room->front, 0, 0);
}

/* ==========================================================================
 * High jump: Mario jumps onto Luigi, who throws him up
 * ========================================================================== */

/* High jump: Mario jumps onto Luigi, who throws him up. */
void Room::bros_start_high_jump()
{
    bros_halt(this);
    orderSwitched = 0;
    returnX = back->posX / ONE_PIXEL;
    returnY = back->posY / ONE_PIXEL;

    /* From less than 4 pixels away he jumps straight up. */
    back->posX &= ~0xFF;
    back->posY &= ~0xFF;
    back->prev.posX = back->posX;
    back->prev.posY = back->posY;

    if (back->posX >= front->posX - 4 * ONE_PIXEL && back->posX <= front->posX + 4 * ONE_PIXEL &&
        back->posY >= front->posY - 4 * ONE_PIXEL && back->posY <= front->posY + 4 * ONE_PIXEL)
    {
        back->posX = front->posX;
        back->posY = front->posY;
    }

    back->button->actionSet = front->button->actionSet = ACTIONS_HIGH_JUMP;
    back->action = front->action = BRO_HIGH_JUMP_ON_UP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    /* 32 pixels higher than the other stands */
    s32 maxHeight = 32;
    if (front->posZ > back->posZ && front->layers & back->layers)
        maxHeight = front->posZ - back->posZ + 32;

    s32 jumpHeight = ((front->posZ + front->zOffset) - (back->posZ + back->zOffset)) / ONE_PIXEL + 32;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    back->jump_to_height(jumpHeight, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL, 0,
                              underwater ? 14 : 8);
    inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* One frame of the high jump. */
void Room::bros_step_high_jump()
{
    s32 x, y;
    s32 dy;
    u32 dir;

    switch (back->action)
    {
    case BRO_HIGH_JUMP_ON_UP:
    case BRO_HIGH_JUMP_ON_DOWN:
    case BRO_HIGH_JUMP_BLOCKED_UP:
    case BRO_HIGH_JUMP_BLOCKED_DOWN:
    case BRO_HIGH_JUMP_HOP_UP:
    case BRO_HIGH_JUMP_HOP_DOWN:
    case BRO_HIGH_JUMP_OFF_UP:
    case BRO_HIGH_JUMP_OFF_DOWN:
        /* The one behind jumps; twice as fast while the techniques are to end quickly. */
        back->step_jump();
        back->step_move(entries);

        if (fastMoves)
        {
            back->step_jump();
            back->step_move(entries);
        }

        break;

    case BRO_HIGH_JUMP_SPRING:
    case BRO_HIGH_JUMP_MISSED:
    case BRO_HIGH_JUMP_LEAVE:
    { /* the one below goes down and up like a spring */
        s32 height = gHopCurveHeights[curveStep] * ONE_PIXEL;
        back->posZ = front->posZ;
        back->zOffset = front->zOffset + height - 4 * ONE_PIXEL;

        front->sprite->scaleY = height / 32;
        break;
    }

    case BRO_HIGH_JUMP_FLY_UP:
    case BRO_HIGH_JUMP_FLY_DOWN:
        front_bro_steer(keys);
        front->step_motion(entries);
        break;
    }

    bro_resolve_room_contacts(front);
    front->check_move_end();
    front->stop_at_tiles();
    front->settle_on_floor(entries, false, false);

    if (back->action >= BRO_HIGH_JUMP_FLY_UP && back->action <= BRO_HIGH_JUMP_FLY_DOWN)
    {
        back->onUpperFloor = front->onUpperFloor;
        back->heading = front->heading;
        back->posX = front->posX;
        back->posY = front->posY;
        back->posZ = front->posZ;
        back->zOffset = front->zOffset + CARRY_HEIGHT;
        back->cellX = front->cellX;
        back->cellY = front->cellY;
    }
    else
    {
        bro_resolve_room_contacts(back);
        back->check_move_end();
        back->stop_at_tiles();
        back->settle_on_floor(entries, false, false);
    }

    switch (back->action)
    {
    case BRO_HIGH_JUMP_ON_UP:
        if (back->speedZ < 0)
        {
            if ((back->objContact & OBJ_ABOVE) || (back->tileContact & TILE_ABOVE))
            {
                back->action = front->action = BRO_HIGH_JUMP_BLOCKED_DOWN;

                /* The one behind has hit his head: he falls back to where he came from, in the time he was on
                 * the way. */
                u16 frames = back->moveTime;

                back->end_move();
                back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, frames);
                back->state = OBJ_STATE_WALK;
            }
            else
            {
                back->action = front->action = BRO_HIGH_JUMP_ON_DOWN;
            }
        }

        if (back->action != BRO_HIGH_JUMP_BLOCKED_DOWN && (back->objSides || back->tileSides))
        {
            back->action = front->action = BRO_HIGH_JUMP_BLOCKED_UP;
            back->end_move();
        }

        break;

    case BRO_HIGH_JUMP_ON_DOWN:
        if (back->move_running())
            break;

        if (!back->hits_tile())
        {
            back->action = front->action = BRO_HIGH_JUMP_SPRING;
        }
        else
        {
            back->action = front->action = BRO_HIGH_JUMP_LEAVE;
        }

        front->spriteOfsY = -1;
        back->shadowKind = SHADOW_NONE;
        curveStep = 0;

        back->heading = front->heading;
        back->dir = front->dir;
        back->onUpperFloor = front->onUpperFloor;
        back->posX = front->posX;
        back->posY = front->posY;
        break;

    case BRO_HIGH_JUMP_SPRING:
        if (fastMoves || test_keys(KEYS_FRONT_BUTTON) ||
            ((back->objContact & OBJ_ABOVE) || (back->tileContact & TILE_ABOVE)))
        {
            back->action = front->action = BRO_HIGH_JUMP_LEAVE;
        }
        else if (test_keys(KEYS_BACK_BUTTON))
        {
            /* not in the first and last 4 steps */
            if (curveStep >= 4 && curveStep <= HOP_STEPS - 4)
            {
                back->zOffset = front->zOffset + CARRY_HEIGHT;
                front->sprite->scaleY = 0x100;
                front->spriteOfsY = 0;
                back->busy = front->busy = 0;

                front->posX &= ~0xFF;
                front->posY &= ~0xFF;
                front->prev.posX = front->posX;
                front->prev.posY = front->posY;

                if (underwater)
                {
                    front->jump_at_speed(0x3E8, 0x20, -1);
                    front->moveSpeed = 0x80;
                }
                else
                {
                    front->jump_at_speed(0x75E, DEFAULT_GRAVITY, -1);
                    front->moveSpeed = 0x100;
                }

                /* While the one in front carries the other, both move as one body. */
                front->boxHeight = front->boxHeight + back->boxHeight - 8 * ONE_PIXEL;
                front->tileBoxHeight = front->tileBoxHeight + back->tileBoxHeight - 8 * ONE_PIXEL;
                front->sprite->scaleX = 0x100;
                back->action = front->action = BRO_HIGH_JUMP_FLY_UP;
                play_sound(SOUND_HIGH_JUMP, -1);
            }
            else
            {
                back->action = front->action = BRO_HIGH_JUMP_MISSED;
            }
        }

    /* fall through */
    case BRO_HIGH_JUMP_MISSED:
    case BRO_HIGH_JUMP_LEAVE:
        if (++curveStep != sizeof(gHopCurveHeights))
            break;

        if (back->action == BRO_HIGH_JUMP_LEAVE)
        {
            back->jump_to_height(4, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
            back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, underwater ? 16 : 10);
            front->spriteOfsY = 0;

            back->shadowKind = SHADOW_SMALL;
            back->state = OBJ_STATE_WALK;
            back->action = front->action = BRO_HIGH_JUMP_OFF_UP;
            play_sound(SOUND_BRO_JUMP, -1);
        }
        else
        {
            if (underwater)
                back->jump_at_speed(0x387, 0x35, -1);
            else
                back->jump_at_speed(DEFAULT_JUMP_SPEED, DEFAULT_GRAVITY, -1);

            back->action = front->action = BRO_HIGH_JUMP_HOP_UP;
            play_sound(SOUND_BRO_JUMP, -1);
        }

        break;

    case BRO_HIGH_JUMP_HOP_UP:
        if (back->speedZ > 0)
            break;

        back->action = front->action = BRO_HIGH_JUMP_HOP_DOWN;
        break;

    case BRO_HIGH_JUMP_HOP_DOWN:
        if (back->zOffset > front->zOffset + CARRY_HEIGHT)
            break;

        back->action = front->action = BRO_HIGH_JUMP_SPRING;
        curveStep = 0;
        break;

    case BRO_HIGH_JUMP_FLY_UP: /* he above hits his head: both fall */
        if ((back->objContact & OBJ_ABOVE) || (back->tileContact & TILE_ABOVE))
        {
            front->zOffset = back->zOffset - CARRY_HEIGHT;
            front->speedZ = -front->speedZ;
        }

        if (front->speedZ < 0)
        {
            back->action = front->action = BRO_HIGH_JUMP_FLY_DOWN;
        }

    /* fall through */
    case BRO_HIGH_JUMP_FLY_DOWN:
        if (front->jumpFrame != -1)
            break;
        if (front->standingOn != -1 && entries[front->standingOn]->type == FIELD_OBJ_ENEMY)
            break;

        front->posX &= ~0xFF;
        front->posY &= ~0xFF;
        back->posX &= ~0xFF;
        back->posY &= ~0xFF;

        /* the one behind jumps down behind the other */
        x = back->posX / ONE_PIXEL + gDirVectors[(dir = back->dir, dir ^= 4) * 2] / 16;
        dy = gDirVectors[dir * 2 + 1];
        y = back->posY / ONE_PIXEL + (front->slowdown ? dy / 32 : dy / 16);

        back->busy = front->busy = 1;
        back->speedX = back->speedY = 0;
        front->speedX = front->speedY = 0;
        front->moveSpeed = walkSpeed;

        back->jump_to_height(4, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
        back->start_straight_move(MOVE_BY_FRAMES, 0, x, y, 0, underwater ? 14 : 8);
        back->shadowKind = SHADOW_SMALL;
        back->state = OBJ_STATE_WALK;
        front->boxHeight = front->boxHeight - back->boxHeight + 8 * ONE_PIXEL;
        front->tileBoxHeight = front->tileBoxHeight - back->tileBoxHeight + 8 * ONE_PIXEL;

        back->linkIndex = front->linkIndex;
        back->action = front->action = BRO_HIGH_JUMP_OFF_UP;
        play_sound(SOUND_BRO_JUMP, -1);
        break;

    case BRO_HIGH_JUMP_BLOCKED_UP:
        /* From the highest point of a jump that was blocked on he goes back to where he came from. */
        if (back->speedZ < 0)
        {
            back->end_move();
            back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, underwater ? 14 : 8);
            back->state = OBJ_STATE_WALK;
        }

        /* fall through */

    case BRO_HIGH_JUMP_OFF_UP:
        if (back->speedZ < 0)
        {
            back->action++, front->action++;
        }

        /* fall through */

    case BRO_HIGH_JUMP_BLOCKED_DOWN:
    case BRO_HIGH_JUMP_OFF_DOWN:
        if (!orderSwitched && back->compare_depth(front))
        {
            back->posX = back->prev.posX & ~0xFF;
            back->posY = back->prev.posY & ~0xFF;
            back->zOffset += back->posZ;
            back->posZ = back->prev.posZ;
            back->zOffset -= back->posZ;
            back->end_move();
            back->linkIndex = back->prevLinkIndex;
            orderSwitched = 1;
        }

        if (back->jumpFrame != -1)
            break;

        u32 cameDown = back->action == BRO_HIGH_JUMP_OFF_DOWN;
        back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;

        /* He has jumped down from the other: both stand and are free. */
        back->action = front->action = ACTION_STAND;
        back->joined = front->joined = 0;
        back->busy = front->busy = 0;
        back->state = OBJ_STATE_TURN_WALK;
        back->end_move();
        back->heading = back->dir << 5;
        inAction = 0;

        if (cameDown)
            bros_line_up(0);

        break;
    }
}

/* ==========================================================================
 * Water: spray, spit and drinking
 * ========================================================================== */

/* Luigi jumps onto Mario to press the water out of him. */
void Room::bros_start_spray()
{
    bros_halt(this);
    orderSwitched = 0;
    returnX = back->posX / ONE_PIXEL;
    returnY = back->posY / ONE_PIXEL;

    back->action = front->action = BRO_SPRAY_ON_UP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;
    back->jump_to_height((front->posZ - back->posZ) / ONE_PIXEL + 32, BRO_JUMP_GRAVITY >> underwater,
                         walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL, 0,
                              underwater ? 16 : 10);

    front->animSpeed = front->sprite->animSpeed = back->animSpeed = back->sprite->animSpeed = animSpeed;
    inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* Luigi hits Mario with the hammer so that he spits the water out. */
void Room::bros_start_spit()
{
    bros_halt(this);
    back->shadowOnGround = 1;
    back->action = front->action = BRO_SPIT_SWING;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    back->airborne = 1;
    back->onTileCorners = 0;
    back->state = OBJ_STATE_TURN_PLAY;
    back->set_sprite(BRO_SPRITE_LUIGI_HAMMER);
    back->jump_to_height(16, BRO_JUMP_GRAVITY >> underwater, walkSpeed);

    front->animSpeed = front->sprite->animSpeed = back->animSpeed = back->sprite->animSpeed = animSpeed;
    back->sprite->endMode = ANIM_HOLD_LAST;
    inAction = 1;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* Mario spits everything out because he has had enough, or because something else begins. */
void Room::bros_start_spit_out()
{
    bros_halt(this);
    back->action = front->action = BRO_SPIT_ALL;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;
    back->state = OBJ_STATE_TURN_PLAY;
    back->set_sprite(BRO_SPRITE_LUIGI_WAITS_FOR_WATER);

    front->state = OBJ_STATE_TURN_PLAY;
    front->set_sprite(BRO_SPRITE_MARIO_SPIT);
    front->animSpeed = front->sprite->animSpeed = back->animSpeed = back->sprite->animSpeed = animSpeed;

    shots[0]->start(TOOL_SPIT_ALL, front, 0);
    timer = 70;
    inAction = 1;
    play_sound(SOUND_SPRAY, -1);
}

/* The same for one bro on his own. */
void Room::bro_start_spit_out(Bro *bro)
{
    bros_stop(1, 1);
    bro->action = BRO_SPIT_ALL;
    bro->busy = 1;
    bro->spriteOfsY = 0;
    bro->state = OBJ_STATE_TURN_PLAY;
    bro->set_sprite(BRO_SPRITE_MARIO_SPIT);
    bro->animSpeed = bro->sprite->animSpeed = animSpeed;

    shots[0]->start(TOOL_SPIT_ALL, front, 0);
    bro->counter = 70;
    inAction = 1;
    play_sound(SOUND_SPRAY, -1);
}

/* For the scripts: what comes out of the bros' shot now. The first shot that flies counts. */
u32 Room::bros_shot_state()
{
    for (s32 slot = 0; slot < ROOM_SHOTS; slot++)
    {
        if (shots[slot]->active)
        {
            return shots[slot]->kind == TOOL_SPRAY  ? TOOL_SPRAY
                   : shots[slot]->kind == TOOL_SPIT ? TOOL_SPIT
                                                    : TOOL_SPIT_ALL;
        }
    }

    return pairMove == PAIR_MOVE_WATER;
}

/* One frame of drinking, spraying and spitting. */
void Room::bros_step_water()
{
    s32 height;
    u32 cameDown;

    /* everything is spat out: the bros stand up again when the timer ends */
    if (back->action == BRO_SPIT_ALL)
    {
        if (--timer != 0)
            return;

        /* the buttons and actions go back to normal; Mario is on his own */
        back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;
        back->action = front->action = ACTION_STAND;
        back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;
        back->joined = front->joined = 0;
        back->busy = front->busy = 0;

        front->waterFilled = 0;
        pairMove = PAIR_MOVE_NONE;
        maySwitch = 1;
        inAction = 0;
        back->state = OBJ_STATE_TURN_WALK;
        back->set_sprite(BRO_SPRITE_LUIGI);

        front->state = OBJ_STATE_TURN_WALK;
        front->set_sprite(BRO_SPRITE_MARIO);
        front->button->listPos[0] = front->button->savedPos[0];
        front->button->savedPos[0] = -1;
        bro_update_button(front, 0, 0);

        shots[0]->end();
        bros_line_up(0);
        return;
    }

    /* spitting: Luigi hits, the water comes out, and he walks back */
    if (back->action >= BRO_SPIT_SWING && back->action <= BRO_SPIT_BACK)
    {
        front->check_move_end();

        switch (back->action)
        {
        case BRO_SPIT_SWING:
            back->step_jump();
            if (fastMoves)
                back->step_jump();

            /* He who swings the hammer does not fall lower than the other one stands. */
            if (!noCombos && back->posZ + back->zOffset < front->posZ + front->zOffset)
                back->zOffset = front->posZ + front->zOffset - back->posZ;

            /* a new frame of the hammer; with frame 4 it hits */
            if (back->sprite->frameTime <= animSpeed)
            {
                front->sprite->scaleY = gSpitHammerHeights[back->sprite->frame];

                if (back->sprite->frame == 4)
                {
                    waterShots--;
                    shots[waterShots]->start(TOOL_SPIT, front, 0);
                    play_sound(SOUND_SPLASH, -1);
                }
            }

            /* the swing is over: the pause starts */
            if (!back->sprite->animDone)
                return;

            timer = 20;
            sprite_set_anim(back->sprite, back->sprite->anim + 5, 0, NULL, 0);
            back->action = front->action = BRO_SPIT_PAUSE;
            return;

        case BRO_SPIT_PAUSE:
            /* the pause: the timer runs faster when the moves are fast */
            timer -= 1 << fastMoves;
            if (timer > 0)
                return;

            timer = 0;

            /* Mario is normal height again; Luigi walks back to him */
            front->sprite->scaleY = 0x100;
            back->state = OBJ_STATE_TURN_WALK;
            back->set_sprite(BRO_SPRITE_LUIGI);

            /* Luigi walks back to Mario, unless combos are off */
            if (!noCombos)
                back->start_straight_move(MOVE_BY_SPEED, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL,
                                          front->posZ / ONE_PIXEL, walkSpeed);

            back->action = front->action = BRO_SPIT_BACK;
            back->shadowOnGround = 0;
            if (waterShots != 0)
                return;

            /* no water shots left: Mario is on his own again */
            front->set_sprite(BRO_SPRITE_MARIO);
            front->sprite->scaleY = 0x100;
            return;

        case BRO_SPIT_BACK:
            /* Luigi is on the floor, or not walking: the bros stand again */
            if ((!bro_is_stuck(back) && back->zOffset == 0) || back->move_running() == 0)
            {
                if (back->move_running() == 1)
                {
                    back->posX &= ~0xFF;
                    back->posY &= ~0xFF;
                }

                /* the walk ends, and both stand */
                back->end_move();
                back->action = front->action = ACTION_STAND;
                back->joined = front->joined = 0;
                back->busy = front->busy = 0;
                back->airborne = 0;
                back->followsFloor = 1;
                back->onTileCorners = 0;

                bros_line_up(0);
                inAction = 0;

                /* no water shots left: the buttons go back to normal */
                if (waterShots == 0)
                {
                    back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;
                    back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed =
                        back->savedMoveSpeed = front->savedMoveSpeed = walkSpeed;

                    /* Mario has no water left. */
                    front->waterFilled = 0;
                    front->button->listPos[0] = front->button->savedPos[0];
                    front->button->savedPos[0] = -1;
                    bro_update_button(front, 0, 0);
                    maySwitch = 1;
                    pairMove = PAIR_MOVE_NONE;
                }
                else if (fastMoves)
                {
                    bro_start_spit_out(front);
                }
            }
            else
            {
                /* Luigi walks back to Mario step by step */
                back->step_move(entries);
                back->check_move_end();
                back->settle_on_floor(entries, false, false);
            }

            return;
        }

        return;
    }

    switch (back->action)
    {
    case BRO_SPRAY_ON_UP:
    case BRO_SPRAY_ON_DOWN:
    case BRO_SPRAY_BLOCKED_UP:
    case BRO_SPRAY_BLOCKED_DOWN:
    case BRO_SPRAY_OFF_UP:
    case BRO_SPRAY_OFF_DOWN:
        /* The one behind jumps; twice as fast while the techniques are to end quickly. */
        back->step_jump();
        back->step_move(entries);

        if (fastMoves)
        {
            back->step_jump();
            back->step_move(entries);
        }

        break;

    case BRO_SPRAY_PRESS:
        /* Luigi presses Mario down, step by step */
        curveStep--;
        timer--;

        if (curveStep >= 0)
        {
            /* Mario gets lower and wider the more the one behind presses him down. */
            height = gSpraySizes[(SPRAY_STEPS - curveStep) * 2] * ONE_PIXEL;
            back->zOffset = height - 4 * ONE_PIXEL;
            front->sprite->scaleY = height / 32;
            front->sprite->scaleX = gSpraySizes[(SPRAY_STEPS - curveStep) * 2 + 1];
        }

        break;

    case BRO_SPRAY_OUT:
        timer--;
        break;

    case BRO_SPRAY_STRETCH:
        /* the press is let go: Mario gets back to his height */
        curveStep++;

        /* Mario gets lower and wider the more the one behind presses him down. */
        height = gSpraySizes[(SPRAY_STEPS - curveStep) * 2] * ONE_PIXEL;
        back->zOffset = height - 4 * ONE_PIXEL;

        front->sprite->scaleY = height / 32;
        front->sprite->scaleX = gSpraySizes[(SPRAY_STEPS - curveStep) * 2 + 1];
        break;
    }

    /* the room's objects and tiles stop both bros */
    bro_resolve_room_contacts(front);
    front->check_move_end();
    front->stop_at_tiles();
    front->settle_on_floor(entries, false, false);

    bro_resolve_room_contacts(back);
    back->check_move_end();
    back->stop_at_tiles();
    back->settle_on_floor(entries, false, false);

    switch (back->action)
    {
    case BRO_SPRAY_ON_UP:
        /* Luigi is on his way down from the jump */
        if (back->speedZ < 0)
        {
            if ((back->objContact & OBJ_ABOVE) || (back->tileContact & TILE_ABOVE))
            {
                back->action = front->action = BRO_SPRAY_BLOCKED_DOWN;

                /* The one behind has hit his head: he falls back to where he came from, in the time he was on
                 * the way. */
                u16 frames = back->moveTime;

                back->end_move();
                back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, frames);
                back->state = OBJ_STATE_WALK;
            }
            else
            {
                back->action = front->action = BRO_SPRAY_ON_DOWN;
            }
        }

        /* a wall to the side blocks him */
        if (back->action != BRO_SPRAY_BLOCKED_DOWN && (back->objSides || back->tileSides))
        {
            back->action = front->action = BRO_SPRAY_BLOCKED_UP;
            back->end_move();
        }

        break;

    case BRO_SPRAY_ON_DOWN:
        /* still on his way down: the press starts when he stands */
        if (back->move_running())
            break;

        /* the press starts; the curve has SPRAY_STEPS steps */
        back->action = front->action = BRO_SPRAY_PRESS;
        curveStep = SPRAY_STEPS;
        back->heading = front->heading;
        back->dir = front->dir;
        soundTimer = 4;
        break;

    case BRO_SPRAY_PRESS:
        /* the spray sound plays every few frames */
        if (--soundTimer == 0)
            play_sound(SOUND_SPRAY, -1);
        if (curveStep >= 0)
            break;

        /* the press is over: the spray comes out of Mario for a while */
        back->action = front->action = BRO_SPRAY_OUT;
        waterShots = 0;
        timer = 60;
        break;

    case BRO_SPRAY_OUT:
        /* the spray is over: Mario is back to his own sprite and height */
        if (timer < 0)
        {
            maySwitch = 1;
            front->set_sprite(BRO_SPRITE_MARIO);
            front->spriteKind = BRO_SPRITE_MARIO;
            front->kindSaved0 = 0;
            front->stateChanged = 0;

            back->action = front->action = BRO_SPRAY_STRETCH;
            break;
        }

        /* a shot of spray; it reaches less far as the timer runs out */
        shots[waterShots]->start(TOOL_SPRAY, front, timer / 4);
        waterShots++;
        break;

    case BRO_SPRAY_STRETCH:
        /* the stretch waits until the curve is back at its start */
        if (curveStep != SPRAY_STEPS)
            break;

        /* Luigi jumps off Mario, back to where he came from */
        back->jump_to_height(4, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
        back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, underwater ? 16 : 10);
        back->state = OBJ_STATE_WALK;
        back->action = front->action = BRO_SPRAY_OFF_UP;
        break;

    case BRO_SPRAY_BLOCKED_UP:
        /* From the highest point of a jump that was blocked on he goes back to where he came from. */
        if (back->speedZ < 0)
        {
            back->end_move();
            back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, underwater ? 14 : 8);
            back->state = OBJ_STATE_WALK;
        }

        /* fall through */

    case BRO_SPRAY_OFF_UP:
        if (back->speedZ < 0)
        {
            back->action++, front->action++;
        }

        /* fall through */

    case BRO_SPRAY_BLOCKED_DOWN:
    case BRO_SPRAY_OFF_DOWN:
        if (!orderSwitched && back->compare_depth(front))
        {
            /* Back to where he was a frame ago */
            back->posX = back->prev.posX;
            back->posY = back->prev.posY;
            back->posZ = back->prev.posZ;
            back->zOffset = back->prev.zOffset;
            back->end_move();
            orderSwitched = 1;
        }

        /* Luigi has not landed yet */
        if (back->jumpFrame != -1)
            break;

        /* the spray is over: the buttons are normal and no water is left */
        if (back->action == BRO_SPRAY_OFF_DOWN)
        {
            back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;
            back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;

            /* Mario has no water left. */
            front->waterFilled = 0;
            front->button->listPos[0] = front->button->savedPos[0];
            front->button->savedPos[0] = -1;
            bro_update_button(front, 0, 0);

            waterShots = 0;
            pairMove = PAIR_MOVE_NONE;
            cameDown = 1;
        }
        else
        {
            cameDown = 0;
        }

        /* He has jumped down from the other: both stand and are free. */
        back->action = front->action = ACTION_STAND;
        back->joined = front->joined = 0;
        back->busy = front->busy = 0;
        back->state = OBJ_STATE_TURN_WALK;
        back->end_move();
        back->heading = back->dir << 5;
        inAction = 0;

        if (cameDown)
            bros_line_up(0);
        if (fastMoves)
            bro_start_spit_out(front);

        break;
    }
}

/* ==========================================================================
 * Spin jump: Luigi whirls Mario around
 * ========================================================================== */

/* Spin jump: Luigi jumps over to Mario and whirls him around. */
void Room::bros_start_spin_jump()
{
    bros_stop(1, 1);
    bros_refresh_buttons(1);
    orderSwitched = 0;
    returnX = back->posX / ONE_PIXEL;
    returnY = back->posY / ONE_PIXEL;

    back->button->actionSet = front->button->actionSet = ACTIONS_SPIN_JUMP;
    back->action = front->action = BRO_SPIN_ON_UP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;
    spinPad = 0;
    savedDir = front->dir;

    /* 36 pixels higher than the other stands */
    s32 maxHeight = 36;

    if (front->posZ + front->zOffset > back->posZ + back->zOffset)
    {
        if (front->layers & back->layers)
            maxHeight = front->posZ - back->posZ + 36;
    }

    s32 jumpHeight = ((front->posZ + front->zOffset) - (back->posZ + back->zOffset)) / ONE_PIXEL + 36;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    back->jump_to_height(jumpHeight, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL, 0,
                              underwater ? 14 : 8);
    inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* While the bros spin low enough over the peg they touch they go on turning on it. */
void Room::bros_spin_onto_peg()
{
    if (front->action != BRO_SPIN_FLY && front->action != BRO_SPIN_FROM_PEG)
        return;

    s32 brosZ = (front->posZ + front->zOffset) / ONE_PIXEL;
    s32 pegZ = (entries[front->contactIndex]->posZ + entries[front->contactIndex]->zOffset) / ONE_PIXEL;
    if (brosZ + 8 < pegZ)
        return;
    if (brosZ - 8 > pegZ)
        return;

    back->action = front->action = BRO_SPIN_TO_PEG;
    back->busy = front->busy = 1;
    front->start_straight_move(MOVE_BY_SPEED, 0, entries[front->contactIndex]->posX / ONE_PIXEL,
                               entries[front->contactIndex]->posY / ONE_PIXEL,
                               (front->posZ + front->zOffset) / ONE_PIXEL, 0);

    iconsForce = ICONS_STAY;
    front->stoppedByObjs = 1;
    front->autoPriority = 0;

    /* the peg is drawn between the two */
    front->sprite->prio0 = front->sprite->prio1 = entries[front->contactIndex]->sprite->prio1;
    back->autoPriority = 0;
    back->sprite->prio0 = back->sprite->prio1 = entries[front->contactIndex]->sprite->prio0;
    sound_stop_song(SOUND_SPIN);
    play_sound(SOUND_PEG, -1);
}

/* A whirlwind takes the spinning bros up; it carries them 96 pixels high. */
void Room::bros_spin_into_whirl()
{
    if ((front->action < BRO_SPIN_READY || front->action > BRO_SPIN_FALL) &&
        front->action != BRO_SPIN_WHIRL_GLIDE)
    {
        return;
    }

    FieldObj *whirlwind = entries[front->contactIndex];
    spinEntry = front->contactIndex;
    spinZ = whirlwind->posZ + whirlwind->zOffset + 96 * ONE_PIXEL;

    back->action = front->action = BRO_SPIN_TO_WHIRL;
    back->busy = front->busy = 1;
    front->start_straight_move(MOVE_BY_SPEED, 0, whirlwind->posX / ONE_PIXEL, whirlwind->posY / ONE_PIXEL,
                               (front->posZ + front->zOffset) / ONE_PIXEL, 0);

    iconsForce = ICONS_STAY;
    spinTimer = 2;
    front->stoppedByObjs = 1;
    front->autoPriority = 0;
    front->sprite->prio0 = front->sprite->prio1 = whirlwind->sprite->prio1;

    back->autoPriority = 0;
    back->sprite->prio0 = back->sprite->prio1 = whirlwind->sprite->prio1;

    /* the whirlwind is drawn behind them */
    whirlwind->sprite->prio0 = whirlwind->sprite->prio1 - 1;
    whirlwind->autoPriority = 0;
    front->followsFloor = 0;
    back->state = front->state = OBJ_STATE_WALK;
}

/* One frame of the spin jump, also on a peg and in a whirlwind. */
void Room::bros_step_spin_jump()
{
    u32 pad;

    switch (back->action)
    {
    case BRO_SPIN_ON_UP:
    case BRO_SPIN_ON_DOWN:
    case BRO_SPIN_BLOCKED_UP:
    case BRO_SPIN_BLOCKED_DOWN:
    case BRO_SPIN_OFF_UP:
    case BRO_SPIN_OFF_DOWN:
        /* The one behind jumps; twice as fast while the techniques are to end quickly. */
        back->step_jump();
        back->step_move(entries);

        if (fastMoves)
        {
            back->step_jump();
            back->step_move(entries);
        }

        break;

    case BRO_SPIN_READY:
    {
        u8 heading; /* the pad says where they will fly */

        /* the d-pad chooses the direction; with no direction the old one stays */
        pad = (keys->held & DPAD_ANY) >> 4;
        heading = gDpadHeadingTable[pad];
        if (heading == NO_HEADING)
            break;

        front->heading = heading;
        savedDir = heading >> 5;
        break;
    }

    case BRO_SPIN_LIFT:
        /* the lift: the front one rises, 2 pixels a frame */
        front->zOffset += 2 * ONE_PIXEL;
        break;

    case BRO_SPIN_FLY:
        /* in flight: the pad steers, and the flight time runs out */
        flightTime--;
        front_bro_steer(keys);
        front->step_motion(entries);
        if (front->speedX != 0 || front->speedY != 0)
            savedDir = front->heading >> 5;

        break;

    case BRO_SPIN_FALL:
        /* the fall after the spin: the front one jumps */
        front->step_jump();
        break;

    case BRO_SPIN_TO_PEG:
        /* the front one flies to the peg */
        front->step_move(entries);
        break;

    case BRO_SPIN_FROM_PEG:
        flightTime--;

    case BRO_SPIN_ON_PEG:
        /* on the peg: a direction the peg allows sets the spin direction */
        pad = (keys->held & DPAD_ANY) >> 4;
        if (gTileCodeOffsets[pad * 2] || gTileCodeOffsets[pad * 2 + 1])
        {
            spinPad = pad;
            back->busy = front->busy = 0;
        }

        /* leaving the peg: the front one moves in the spin direction */
        if (back->action == BRO_SPIN_FROM_PEG)
        {
            front->speedX = front->moveSpeed * gTileCodeOffsets[spinPad * 2] / 256;
            front->speedY = front->moveSpeed * gTileCodeOffsets[spinPad * 2 + 1] / 256;
            front->step_motion(entries);
        }

        break;

    case BRO_SPIN_TO_WHIRL:
        front->step_move(entries);
        break;

    /* in the whirlwind the pad steers, as in flight */
    case BRO_SPIN_WHIRL_GLIDE:
        front_bro_steer(keys);
        front->step_motion(entries);
        if (front->speedX != 0 || front->speedY != 0)
            savedDir = front->heading >> 5;

        break;
    }

    /* the room's objects and tiles stop the front one */
    bro_resolve_room_contacts(front);
    front->check_move_end();
    front->stop_at_tiles();
    if (front->action != BRO_SPIN_LIFT)
        front->settle_on_floor(entries, false, false);

    /* in these actions the one behind is carried by the front one */
    if ((back->action >= BRO_SPIN_READY && back->action <= BRO_SPIN_FALL) ||
        (back->action >= BRO_SPIN_TO_PEG && back->action <= BRO_SPIN_FROM_PEG) ||
        (back->action >= BRO_SPIN_TO_WHIRL && back->action <= BRO_SPIN_WHIRL_GLIDE))
    {
        /* they whirl around: every two frames another direction, on the peg every frame */
        if (back->action > BRO_SPIN_READY && --spinTimer == 0)
        {
            front->dir++;

            if (back->action > BRO_SPIN_FROM_PEG)
            {
                spinTimer = 2;
            }
            else
            {
                spinTimer = front->action > BRO_SPIN_TO_PEG ? 1 : 2;
                spinTimer <<= underwater;
            }
        }

        back->onUpperFloor = front->onUpperFloor;
        back->heading = front->heading;
        back->dir = front->dir;
        back->posX = front->posX;
        back->posY = front->posY;
        back->posZ = front->posZ;
        back->zOffset = front->zOffset + 32 * ONE_PIXEL;
        back->cellX = front->cellX;
        back->cellY = front->cellY;
    }
    else
    {
        bro_resolve_room_contacts(back);
        back->check_move_end();
        back->stop_at_tiles();
        back->settle_on_floor(entries, false, false);
    }

    switch (back->action)
    {
    case BRO_SPIN_ON_UP:
        if (back->speedZ < 0)
        {
            if ((back->objContact & OBJ_ABOVE) || (back->tileContact & TILE_ABOVE))
            {
                back->action = front->action = BRO_SPIN_BLOCKED_DOWN;

                /* The one behind has hit his head: he falls back to where he came from, in the time he was on
                 * the way. */
                u16 frames = back->moveTime;

                back->end_move();
                back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, frames);
                back->state = OBJ_STATE_WALK;
            }
            else
            {
                back->action = front->action = BRO_SPIN_ON_DOWN;
            }
        }

        if (back->action != BRO_SPIN_BLOCKED_DOWN && (back->objSides || back->tileSides))
        {
            back->action = front->action = BRO_SPIN_BLOCKED_UP;
            back->end_move();
        }

        break;

    case BRO_SPIN_ON_DOWN:
        if (back->move_running())
            break;

        back->shadowKind = SHADOW_NONE;
        back->action = front->action = BRO_SPIN_READY;
        break;

    case BRO_SPIN_READY:
        /* the front button sends the one behind off in a jump */
        if (fastMoves || test_keys(KEYS_FRONT_BUTTON))
        {
            back->jump_to_height(4, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
            back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, underwater ? 14 : 8);
            back->shadowKind = SHADOW_SMALL;
            back->state = OBJ_STATE_WALK;

            front->heading = front->dir << 5;
            front->state = OBJ_STATE_TURN_WALK;
            back->linkIndex = front->linkIndex;
            back->action = front->action = BRO_SPIN_OFF_UP;
            play_sound(SOUND_BRO_JUMP, -1);
        }
        else if (test_keys(KEYS_BACK_BUTTON))
        {
            spinTimer = 2 << underwater;
            spinZ = front->posZ + front->zOffset + 12 * ONE_PIXEL;
            front->followsFloor = 0;

            back->canTurn = front->canTurn = 0;
            back->slowdown = front->slowdown = 0;
            back->state = front->state = OBJ_STATE_WALK;
            back->action = front->action = BRO_SPIN_LIFT;
            play_sound(SOUND_SPIN, -1);
        }

        break;

    case BRO_SPIN_LIFT:
        /* the front one rises until the height of the spin is reached */
        if (front->posZ + front->zOffset < spinZ)
            break;

        /* the spin height is reached: the flight starts */
        front->zOffset = spinZ - front->posZ;
        flightTime = 48 << underwater;
        back->busy = front->busy = 0;

        front->jumpStartZ = front->posZ;
        front->jumpStartOffset = front->zOffset;
        front->moveSpeed = (2 * ONE_PIXEL) >> underwater;

        /* While the one in front carries the other, both move as one body. */
        front->boxHeight = front->boxHeight + back->boxHeight - 8 * ONE_PIXEL;
        front->tileBoxHeight = front->tileBoxHeight + back->tileBoxHeight - 8 * ONE_PIXEL;
        back->action = front->action = BRO_SPIN_FLY;
        break;

    case BRO_SPIN_FROM_PEG:
        if (front->contactIndex == -1)
        {
            back->autoPriority = 1;
            front->autoPriority = 1;
        }

    case BRO_SPIN_FLY:
        /* the flight ends when its time runs out, or with fast moves */
        if (!fastMoves && flightTime != 0)
            break;

        /* the flight is over: they fall */
        front->followsFloor = 1;
        front->moveSpeed = walkSpeed;
        back->busy = front->busy = 1;
        back->action = front->action = BRO_SPIN_FALL;
        break;

    case BRO_SPIN_FALL:
    case BRO_SPIN_WHIRL_GLIDE:
    {
        s32 x;
        u32 dir;

        /* the jump down waits until the front one lands, and not on an enemy */
        if (front->jumpFrame != -1)
            break;
        if (front->standingOn != -1 && entries[front->standingOn]->type == FIELD_OBJ_ENEMY)
            break;

        /* they face the direction the spin had last */
        back->dir = front->dir = savedDir;
        back->heading = front->heading = savedDir << 5;
        front->update_slowdown(); /* the one behind jumps down behind the other */
        x = back->posX / ONE_PIXEL + gDirVectors[(dir = back->dir, dir ^= 4) * 2] / 16;
        s32 dy = gDirVectors[dir * 2 + 1];
        s32 y = back->posY / ONE_PIXEL + (front->slowdown ? dy / 32 : dy / 16);

        /* the one behind jumps down, in the direction behind the other */
        back->jump_to_height(4, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
        back->start_straight_move(MOVE_BY_FRAMES, 0, x, y, 0, underwater ? 14 : 8);
        back->shadowKind = SHADOW_SMALL;
        back->canTurn = front->canTurn = 1;
        back->speedX = back->speedY = 0;

        /* both stop moving; the front one gets his own box height back */
        front->speedX = front->speedY = 0;
        front->boxHeight = front->boxHeight - back->boxHeight + 8 * ONE_PIXEL;
        front->tileBoxHeight = front->tileBoxHeight - back->tileBoxHeight + 8 * ONE_PIXEL;
        front->heading = front->dir << 5;
        front->state = OBJ_STATE_TURN_WALK;

        back->linkIndex = front->linkIndex;
        back->action = front->action = BRO_SPIN_OFF_UP;
        play_sound(SOUND_BRO_JUMP, -1);
        break;
    }

    case BRO_SPIN_BLOCKED_UP:
        /* From the highest point of a jump that was blocked on he goes back to where he came from. */
        if (back->speedZ < 0)
        {
            back->end_move();
            back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, underwater ? 14 : 8);
            back->state = OBJ_STATE_WALK;
        }

    case BRO_SPIN_OFF_UP:
        if (back->speedZ < 0)
        {
            back->action++, front->action++;
        }

    case BRO_SPIN_BLOCKED_DOWN:
    case BRO_SPIN_OFF_DOWN:
    {
        /* once, the one behind goes back to the spot of the last frame */
        if (!orderSwitched && back->compare_depth(front))
        {
            back->posX = back->prev.posX & ~0xFF;
            back->posY = back->prev.posY & ~0xFF;
            back->zOffset += back->posZ;
            back->posZ = back->prev.posZ;
            back->zOffset -= back->posZ;
            back->end_move();
            back->linkIndex = back->prevLinkIndex;
            orderSwitched = 1;
        }

        /* he has not landed yet */
        if (back->jumpFrame != -1)
            break;

        u8 cameDown = back->action == BRO_SPIN_OFF_DOWN;
        back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;

        /* He has jumped down from the other: both stand and are free. */
        back->action = front->action = ACTION_STAND;
        back->joined = front->joined = 0;
        back->busy = front->busy = 0;
        back->state = OBJ_STATE_TURN_WALK;
        back->end_move();
        back->heading = back->dir << 5;
        inAction = 0;

        if (cameDown)
            bros_line_up(0);

        break;
    }

    case BRO_SPIN_TO_PEG:
        if (front->move_running())
            break;

        /* at the peg they can now turn on it */
        back->action = front->action = BRO_SPIN_ON_PEG;
        flightTime = 20;
        spinTimer = 1;
        break;

    case BRO_SPIN_ON_PEG:
        /* a press on the pad sends them off the peg */
        if (!(gSys.keys[0].pressed & DPAD_ANY))
            break;

        back->action = front->action = BRO_SPIN_FROM_PEG;
        front->moveSpeed = (3 * ONE_PIXEL) >> underwater;

        flightTime = 64;
        sound_stop_song(SOUND_PEG);
        play_sound(SOUND_SPIN, -1);
        break;

    case BRO_SPIN_TO_WHIRL:
        if (front->move_running())
            break;

        /* the whirlwind starts to lift them */
        back->action = front->action = BRO_SPIN_WHIRL_UP;
        timer = 8;
        whirlSpeed = 0x80;
        break;

    case BRO_SPIN_WHIRL_UP:
        /* the whirlwind lifts them, twice as fast every 8 frames */
        front->zOffset += whirlSpeed;

        if (front->posZ + front->zOffset >= spinZ)
        {
            back->action = front->action = BRO_SPIN_WHIRL_GLIDE;
            front->followsFloor = 1;
            entries[spinEntry]->autoPriority = 1;
            entries[spinEntry]->updateLevels = 1;
            back->autoPriority = 1;

            front->autoPriority = 1;
            front->jump_at_speed(282, 10, -1);
            back->busy = front->busy = 0;
            break;
        }

        if (whirlSpeed >= 512)
            break;
        if (--timer != 0)
            break;

        switch (whirlSpeed)
        {
        case 0x80:
            whirlSpeed = 0x100;
            break;
        case 0x100:
            whirlSpeed = 0x200;
            break;
        }

        timer = 8;
        break;
    }
}

/* Mario hits Luigi into the ground with the hammer. */
void Room::bros_start_bury()
{
    bros_stop(1, 1);
    bros_refresh_buttons(1);
    back->button->actionSet = front->button->actionSet = ACTIONS_UNDERGROUND;
    back->action = front->action = BRO_BURY_SWING;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    front->underground = 1;
    front->airborne = 1;
    front->passesHardFloor = 0;
    front->passesLedges = 0;

    back->shadowOnGround = 1;
    back->airborne = 1;
    back->onTileCorners = 1;
    maySwitch = 0;
    inAction = 1;

    back->state = OBJ_STATE_TURN_PLAY;
    back->set_sprite(BRO_SPRITE_MARIO_HAMMER);
    back->jump_to_height(16, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    back->sprite->endMode = ANIM_HOLD_LAST;

    /* The button of the one in front goes back to the jump until the technique is over; then it does again
     * what it did before. */
    front->button->savedPos[0] = front->button->listPos[0];
    front->button->listPos[0] = 0;

    pairMove = PAIR_MOVE_UNDERGROUND;
    play_sound(SOUND_HAMMER_SWING, -1);
    soundTimer = !underwater ? 10 : 20;
}

/* ==========================================================================
 * Burying: Luigi in the ground
 * ========================================================================== */

/* The buried bro jumps out of the ground. A bean hidden right there is dug up: its spot is marked as emptied
 * in the save, and it is given to him. */
void Room::bro_dig_out(Bro *bro)
{
    /* both stop, and the bro is no longer underground */
    bros_stop(1, 1);
    bro->underground = 0;
    bro->passesHardFloor = 1;
    bro->passesLedges = 1;
    bro->action = BRO_DIG_OUT;
    bro->busy = 1;

    /* together, the partner waits; the leader's buttons show again */
    if (together)
    {
        if (bro->leads)
            bros_refresh_buttons(2);

        bro->partner->busy = 1;
    }

    /* he is drawn above the floor again */
    bro->drawnBelowAll = 0;
    bro->state = OBJ_STATE_TURN_PLAY;
    bro->set_sprite(BRO_SPRITE_LUIGI_DIG_OUT);
    bro->sprite->endMode = ANIM_HOLD_LAST;
    bro->sprite->animSpeed = animSpeed << fastMoves;

    /* the sound of digging; with fast moves no bean is dug up */
    inAction = 1;
    play_sound(SOUND_DIG, -1);
    if (fastMoves)
        return;

    /* a bean hidden right here is dug up, not one that is only near */
    u32 spotIndex = find_bean_spot(bro);
    if (spotIndex != -1 && !(spotIndex & BEAN_SPOT_NEAR))
    {
        BeanSpot *spot = &beanSpots[spotIndex];

        spot->dug = 1;
        u32 tableHigh = spot->def->drops[1] << 8;
        u32 drop = drop_roll(spot->def->drops[0] | tableHigh, spot->def->kind, bro->index);
        u16 item = drop & 0xF;
        u8 given = (drop >> 4) & 1;
        u32 count = (drop >> 5) & 0x7F;

        /* the item pops up with its message */
        show_popup(spot->tileX * ONE_CELL + 8 * ONE_PIXEL, spot->tileY * ONE_CELL - 8 * ONE_PIXEL,
                   spot->tileZ << 11, 12 * ONE_PIXEL, item, given, true);
        build_item_message(1, item, count, bro->sprite->y < 64);

        if (given)
        {
            /* the flag of the spot is set, once the item is given */
            set_flag(gGameVars->roomFlags, NULL, spot->flagId + 0x1360, true);

            if (!spot->hidden)
            {
                MapTile *tile = map->tile_at(spot->tileX, spot->tileY);

                map->make_change_group(tile->layers);
            }
        }
    }

    /* what stands on him is thrown up */
    if (bro->blockIndex != -1)
    {
        Enemy *above = enemies[bro->blockIndex];

        if (above->type == FIELD_OBJ_ENEMY)
        {
            above->start_toss();
            bro->attach_hit_star();
        }
        else
        {
            above->jump_to_height(48, -1, walkSpeed);
        }
    }
}

/* Mario jumps onto the buried Luigi, who comes out of the ground. */
void Room::bros_start_buried_jump()
{
    bros_stop(1, 1);
    returnX = back->posX / ONE_PIXEL;
    returnY = back->posY / ONE_PIXEL;

    back->action = front->action = BRO_BURIED_JUMP_ON_UP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;
    back->jump_to_height((front->posZ - back->posZ) / ONE_PIXEL + 20, BRO_JUMP_GRAVITY >> underwater,
                         walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL, 0,
                              underwater ? 18 : 12);

    inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* One frame with Luigi in the ground: the blow, the walk of the one above ground, and coming out again. */
void Room::bros_step_bury()
{
    switch (this->front->action)
    {
    case BRO_BURY_SWING:
        /* Mario's hammer blow: he jumps as he swings */
        this->back->step_jump();

        /* He who swings the hammer does not fall lower than the other one stands. */
        if (!noCombos && this->back->posZ + this->back->zOffset < this->front->posZ + this->front->zOffset)
            this->back->zOffset = this->front->posZ + this->front->zOffset - this->back->posZ;

        /* he sinks in with the blows of the hammer */
        if (this->back->sprite->frameTime == animSpeed)
        {
            if (this->back->sprite->frame == 3)
            {
                this->front->state = OBJ_STATE_TURN_PLAY;
                this->front->set_sprite(BRO_SPRITE_LUIGI_HAMMERED_IN);
            }

            if (this->back->sprite->frame == 6)
            {
                this->front->state = OBJ_STATE_TURN_WALK;
                this->front->set_sprite(BRO_SPRITE_LUIGI_BURIED);
                this->front->drawnBelowAll = 1;
            }

            this->front->sprite->scaleY = gBuryHammerHeights[this->back->sprite->frame];
        }

        /* the swing is over: the pause starts */
        if (!this->back->sprite->animDone)
            break;

        /* a pause of 20 frames */
        timer = 20;
        sprite_set_anim(this->back->sprite, this->back->sprite->anim + 5, 0, NULL, 0);
        this->back->action = this->front->action = BRO_BURY_PAUSE;
        break;

    case BRO_BURY_PAUSE:
        /* the pause is over: Mario walks back to the buried Luigi */
        if (--timer != 0)
            break;

        this->back->state = OBJ_STATE_TURN_WALK;
        this->back->set_sprite(BRO_SPRITE_MARIO);
        this->back->walkSpeed = this->front->walkSpeed = this->back->moveSpeed = this->front->moveSpeed =
            walkSpeed >> underwater;
        this->back->shadowOnGround = 0;
        this->front->sprite->scaleY = 0x100;
        this->back->followsFloor = 0;

        /* he walks to the spot of Luigi, unless combos are off */
        if (!noCombos)
            this->back->start_straight_move(MOVE_BY_SPEED, 0, this->front->posX / ONE_PIXEL,
                                            this->front->posY / ONE_PIXEL, this->front->posZ / ONE_PIXEL,
                                            walkSpeed);

        this->back->action = this->front->action = BRO_BURY_BACK;
        break;

    case BRO_BURY_BACK:
        /* Mario is back on the floor, or not walking: both stand */
        if ((!bro_is_stuck(this->back) && this->back->zOffset == 0) || this->back->move_running() == 0)
        {
            if (this->back->move_running() == 1)
            {
                this->back->posX &= ~0xFF;
                this->back->posY &= ~0xFF;
            }

            this->back->end_move();
            this->back->action = this->front->action = ACTION_STAND;
            this->back->joined = this->front->joined = 0;
            this->back->busy = this->front->busy = 0;
            this->back->airborne = 0;
            this->back->followsFloor = 1;
            this->back->onTileCorners = 0;

            /* both walk at normal speed, and the trail starts again */
            flying = 0;
            inAction = 0;
            this->back->walkSpeed = this->front->walkSpeed = this->back->moveSpeed = this->front->moveSpeed =
                0x100 >> underwater;
            bros_line_up(0);

            if (fastMoves)
                bro_dig_out(this->front);
        }
        else
        {
            this->back->step_move(entries);
            this->back->check_move_end();
            this->back->settle_on_floor(entries, false, false);
        }

        break;

    case BRO_BURIED_JUMP_ON_UP:
    case BRO_BURIED_JUMP_ON_DOWN:
    case BRO_BURIED_JUMP_BLOCKED_UP:
    case BRO_BURIED_JUMP_BLOCKED_DOWN:
    case BRO_BURIED_JUMP_OFF_UP:
    case BRO_BURIED_JUMP_OFF_DOWN:
        /* the jump goes on; the buried Luigi checks whether he can come out */
        bro_check_dig_out(this->front);
        this->back->step_jump();
        this->back->step_move(entries);

        if (fastMoves)
        {
            this->back->step_jump();
            this->back->step_move(entries);
        }

        /* the room's objects and tiles stop Mario */
        bro_resolve_room_contacts(this->back);
        this->back->check_move_end();
        this->back->stop_at_tiles();
        this->back->settle_on_floor(entries, false, false);

        switch (this->back->action)
        {
        case BRO_BURIED_JUMP_ON_UP:
            /* Mario is coming down */
            if (this->back->speedZ < 0)
            {
                this->back->action = this->front->action = BRO_BURIED_JUMP_ON_DOWN;
            }

            /* something above him: he falls back the way he came */
            if ((this->back->objContact & OBJ_ABOVE) || (this->back->tileContact & TILE_ABOVE))
            {
                this->back->action = this->front->action = BRO_BURIED_JUMP_BLOCKED_DOWN;
                this->back->end_move();
            }
            else if (this->back->objSides || this->back->tileSides)
            {
                this->back->action = this->front->action = BRO_BURIED_JUMP_BLOCKED_UP;
                this->back->end_move();
            }

            break;

        case BRO_BURIED_JUMP_ON_DOWN:
            /* the jump back starts once the walk has ended */
            if (this->back->move_running() != 0)
                break;

            /* he jumps back to where he came from */
            this->back->jump_to_height(20, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
            this->back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, underwater ? 18 : 12);
            this->front->spriteOfsY = 0;
            this->back->shadowKind = SHADOW_SMALL;
            this->back->state = OBJ_STATE_WALK;
            this->back->action = this->front->action = BRO_BURIED_JUMP_OFF_UP;
            break;

        case BRO_BURIED_JUMP_BLOCKED_UP:
        case BRO_BURIED_JUMP_OFF_UP:
            if (this->back->speedZ < 0)
            {
                this->back->action++, this->front->action++;
            }

        case BRO_BURIED_JUMP_BLOCKED_DOWN:
        case BRO_BURIED_JUMP_OFF_DOWN:
        {
            /* still above the floor: the jump goes on */
            if (this->back->zOffset > 0 && this->back->prev.standingOn == -1)
                break;

            /* he is on the floor: both stand and are free */
            this->back->action = this->front->action = ACTION_STAND;
            this->back->joined = this->front->joined = 0;
            this->back->busy = this->front->busy = 0;
            this->back->state = OBJ_STATE_TURN_WALK;
            this->back->end_move();

            /* both walk again at their speed, and the trail starts */
            FieldObj *back = this->back;
            FieldObj *front = this->front;
            s32 speed = 0x100 >> underwater;
            back->moveSpeed = front->moveSpeed = speed;
            back->walkSpeed = front->walkSpeed = speed;

            inAction = 0;
            bros_line_up(0);
            if (fastMoves)
                bro_dig_out(this->front);

            break;
        }
        }

        break;
    }

    /* the digging sound while the hammer blows go on */
    if (this->front->action >= BRO_BURY_SWING && this->front->action <= BRO_BURY_PAUSE && --soundTimer == 0)
    {
        play_sound(SOUND_DIG, -1);
    }
}

/* ==========================================================================
 * Barrels: entering, breaking and riding
 * ========================================================================== */

/* The bro gets into the barrel he touches; it disappears and he shows it instead. */
void Room::bro_enter_barrel(Bro *bro)
{
    entries[bro->blockIndex]->set_active(0);
    entries[bro->blockIndex]->set_visible(0);
    barrelIndex = bro->blockIndex;
    bros_stop(1, 1);
    bro->button->actionSet = ACTIONS_BARREL;
    bro->action = BRO_BARREL_ENTER;
    bro->busy = 1;

    /* the partner goes into the barrel too, when they are together */
    if (together)
    {
        bro->partner->button->actionSet = ACTIONS_BARREL;
        bro->partner->busy = 1;
    }

    /* he is above ground, passes hard floors and ledges, and meets only boards */
    bro->underground = 0;
    bro->inBarrel = 1;
    bro->airborne = 0;
    bro->passesHardFloor = 1;
    bro->passesLedges = 1;
    bro->onlyMeetsBoards = 1;
    inAction = 1;

    /* he is moved to the barrel's place and shows its picture */
    bro->drawnBelowAll = 0;
    bro->posX = entries[bro->blockIndex]->posX;
    bro->posY = entries[bro->blockIndex]->posY;
    bro->counter = 4;
    bro->set_sprite(BRO_SPRITE_BARREL);

    pairMove = PAIR_MOVE_BARREL;
    bros_line_up(0);
    play_sound(SOUND_DIG, -1);
}

/* The bro jumps out of his barrel, which breaks. */
void Room::bro_break_barrel(Bro *bro)
{
    bros_stop(1, 1);
    bro->action = BRO_BARREL_BREAK;
    bro->busy = 1;

    if (together)
    {
        if (bro->leads)
            bros_refresh_buttons(2);

        bro->partner->busy = 1;
    }

    bro->set_sprite(BRO_SPRITE_LUIGI);
    bro->jump_to_height(24, DEFAULT_GRAVITY, walkSpeed);
    bro->attach_barrel_debris();
    bro->attached->animSpeed = animSpeed << fastMoves;
    inAction = 1;
    play_sound(SOUND_BARREL_BREAK, -1);
}

/* The one behind breaks the barrel of the other with the hammer. */
void Room::bros_start_barrel_hammer()
{
    bros_stop(1, 1);
    back->action = front->action = BRO_BARREL_SWING;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;
    back->airborne = 1;
    back->state = OBJ_STATE_TURN_PLAY;

    back->set_sprite(BRO_SPRITE_MARIO_HAMMER);
    back->sprite->endMode = ANIM_HOLD_LAST;
    back->shadowOnGround = 1;
    back->sprite->animSpeed = animSpeed << fastMoves;
    inAction = 1;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* The one behind jumps onto the barrel of the other. */
void Room::bros_start_barrel_mount()
{
    bros_stop(1, 1);
    front->set_sprite(BRO_SPRITE_BARREL);
    orderSwitched = 0;
    returnX = back->posX / ONE_PIXEL;
    returnY = back->posY / ONE_PIXEL;

    mountX = returnX - front->posX / ONE_PIXEL;
    mountY = returnY - front->posY / ONE_PIXEL;
    back->button->actionSet = front->button->actionSet = ACTIONS_BARREL_RIDE;
    back->action = front->action = BRO_BARREL_MOUNT_UP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    back->jump_to_height((front->posZ - back->posZ) / ONE_PIXEL + 26, BRO_JUMP_GRAVITY >> underwater,
                         walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL, 0,
                              underwater ? 16 : 10);
    inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* One frame of breaking the barrel with the hammer. */
void Room::bros_step_barrel()
{
    switch (front->action)
    {
    case BRO_BARREL_SWING:
        /* the one behind jumps as he swings */
        back->step_jump();
        if (fastMoves)
            back->step_jump();

        /* He who swings the hammer does not fall lower than the other one stands. */
        if (!noCombos && back->posZ + back->zOffset < front->posZ + front->zOffset)
            back->zOffset = front->posZ + front->zOffset - back->posZ;

        /* the hammer hits at frame 3 of the swing */
        if (back->sprite->frame != 3)
            break;
        if (back->sprite->frameTime > animSpeed)
            break;

        /* the barrel breaks: the debris flies, then a pause */
        timer = 20;
        sprite_set_anim(back->sprite, back->sprite->anim + 10, 0, NULL, 0);
        front->set_sprite(BRO_SPRITE_LUIGI);
        front->attach_barrel_debris();
        back->action = front->action = BRO_BARREL_PAUSE;
        break;

    case BRO_BARREL_PAUSE:
        /* the pause counts down, twice as fast with fast moves */
        timer--;
        if (fastMoves)
            timer--;
        if (timer > 0)
            break;

        /* the pause is over: the one behind walks back to the other */
        back->state = OBJ_STATE_TURN_WALK;
        back->set_sprite(BRO_SPRITE_MARIO);
        back->shadowOnGround = 0;

        front->state = OBJ_STATE_TURN_WALK;
        sprite_delist(front->attached);
        front->onlyMeetsBoards = 0;
        back->followsFloor = 0;
        back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;

        if (!noCombos)
            back->start_straight_move(MOVE_BY_SPEED, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL,
                                      front->posZ / ONE_PIXEL, walkSpeed);

        back->action = front->action = BRO_BARREL_BACK;
        break;

    case BRO_BARREL_BACK:
        /* he is back on the floor, or not walking: both stand */
        if ((!bro_is_stuck(back) && back->zOffset == 0) || back->move_running() == 0)
        {
            if (back->move_running() == 1)
            {
                back->posX &= ~0xFF;
                back->posY &= ~0xFF;
            }

            back->end_move();
            maySwitch = 1;
            pairMove = PAIR_MOVE_NONE;

            back->airborne = 0;
            back->followsFloor = 1;
            back->onTileCorners = 0;
            inAction = 0;
            bros_line_up(0);

            back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;
            back->action = front->action = ACTION_STAND;
            back->joined = front->joined = 0;
            back->busy = front->busy = 0;

            front->inBarrel = 0;
            front->button->listPos[0] = front->button->savedPos[0];
            front->button->savedPos[0] = -1;
            bro_update_button(front, 0, 0);
        }
        else
        {
            back->step_move(entries);
            back->check_move_end();
            back->settle_on_floor(entries, false, false);
        }

        break;

    case BRO_BARREL_HAND_CHARGE:
    case BRO_BARREL_HAND_THROW:
    case BRO_BARREL_HAND_FLAME:
    case BRO_BARREL_HAND_BACK:
        bros_step_hand_no_effect();
        break;
    }
}

/* The one on the barrel jumps back to where he stood before. */
void Room::bros_start_barrel_dismount()
{
    back->jump_to_height(4, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 1, mountX, mountY, 0, underwater ? 16 : 10);
    front->spriteOfsY = 0;
    back->hasShadow = 1;
    back->action = front->action = BRO_BARREL_DISMOUNT_UP;

    drawnInFront = 0;
    inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* One frame of getting onto the barrel, rolling it and getting off. */
void Room::bros_step_barrel_ride()
{
    switch (back->action)
    {
    case BRO_BARREL_MOUNT_UP:
    case BRO_BARREL_MOUNT_DOWN:
    case BRO_BARREL_BLOCKED_UP:
    case BRO_BARREL_BLOCKED_DOWN:
    case BRO_BARREL_DISMOUNT_UP:
    case BRO_BARREL_DISMOUNT_DOWN:
        /* the jump on to the barrel or off it */
        back->step_jump();
        back->step_move(entries);
        break;

    case BRO_BARREL_RIDE:
    {
        /* the d-pad turns the bro on the barrel */
        u32 pad = (keys->held & DPAD_ANY) >> 4;
        u8 heading = gDpadHeadingTable[pad];

        if (heading != NO_HEADING)
            back->heading = heading;

        break;
    }
    }

    /* the room's objects and tiles stop the one in front */
    bro_resolve_room_contacts(front);
    front->check_move_end();
    front->stop_at_tiles();
    front->settle_on_floor(entries, false, false);

    switch (back->action)
    {
    case BRO_HAMMER_SWING:
    {
        /* what the hammer hits: an object makes a hit, a tile a stop */
        if (!back->tool_hits_obj(TOOL_HAMMER, entries, entryCount))
        {
            if (back->tool_hits_tile(TOOL_HAMMER))
            {
                back->action = (back->sprite->frame == 3) ? BRO_HAMMER_STOP_HIGH : BRO_HAMMER_STOP_LOW;
            }
        }
        else
        {
            back->action = (back->sprite->frame == 3) ? BRO_HAMMER_HIT_HIGH : BRO_HAMMER_HIT_LOW;
        }

        /* the swing is over: the hammer goes down low */
        if (back->sprite->animDone)
            back->action = BRO_HAMMER_STOP_LOW;
        if (back->action == BRO_HAMMER_SWING)
            break;

        /* the hammer comes back from where it is: high up in frame 3, else on the ground */
        u32 anim = back->sprite->anim;
        u32 frame = back->sprite->frame;
        u32 stopAnim = anim + 5;

        if (frame == 3)
            stopAnim += 5;
        sprite_set_anim(back->sprite, stopAnim, 0, NULL, 0);
        back->counter = 20;
        break;
    }

    case BRO_HAMMER_STOP_HIGH:
    case BRO_HAMMER_STOP_LOW:
    case BRO_HAMMER_HIT_HIGH:
    case BRO_HAMMER_HIT_LOW: /* what has been hit counts for one frame */
        if (back->action > BRO_HAMMER_STOP_LOW)
            back->action -= 2;
        if (back->counter == 0)
            break;
        if (--back->counter != 0)
            break;

        back->end_hammer();
        back->action = BRO_BARREL_RIDE;
        front->busy = 0;
        break;

    case BRO_HAND_CHARGE:
        /* the glow steps on while the charge runs */
        if (back->counter < HAND_CHARGE_FRAMES)
        {
            back->counter++;

            const GlowStep *step = gBarrelHandChargeSteps;
            for (u32 i = 0; i < 4; i++, step++)
            {
                if (step->frame == back->counter)
                {
                    sprite_set_anim(back->attached, step->anim, 0, NULL, 0);

                    if (back->counter == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(back->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE);
                        play_sound(back->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY, -1);
                    }
                }
            }
        }

        /* while the button is held the charge goes on */
        if (keys->held & back->button->key)
            break;

        /* let go before the full charge: the hand goes away */
        if (back->counter < HAND_CHARGE_FRAMES)
        {
            back->end_hand();
            back->action = BRO_BARREL_RIDE;
            front->busy = 0;
            break;
        }

        /* fully charged: the hand throws */
        sound_stop_song(back->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY);
        back->action = BRO_HAND_THROW;
        back->sync_facing(1);
        back->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(back->index == 0 ? SOUND_FIRE_THROW : SOUND_THUNDER_THROW, -1);
        break;

    case BRO_HAND_THROW:
        if (!back->sprite->animDone)
            break;

        /* the flame stays 5 frames after a hit, 40 else */
        if (back->tool_hits_obj(TOOL_HAND, entries, entryCount) || back->tool_hits_tile(TOOL_HAND))
        {
            back->counter = 5;
        }
        else
        {
            back->counter = 40;
        }

        back->state = OBJ_STATE_STILL;
        back->action = BRO_HAND_FLAME;
        sprite_set_anim(back->attached, GLOW_THROWN, 0, NULL, 0);
        back->attached->endMode = ANIM_HOLD_LAST;
        break;

    case BRO_HAND_FLAME:
        /* the flame fades out after the throw */
        if (back->attached->anim == GLOW_THROWN && back->attached->animDone)
            sprite_set_anim(back->attached, GLOW_OUT, 0, NULL, 0);
        if (back->counter == 0)
            break;
        if (--back->counter != 0)
            break;

        back->end_hand();
        back->action = BRO_BARREL_RIDE;
        front->busy = 0;
        break;
    }

    /* the room's objects and tiles stop the one on the barrel */
    bro_resolve_room_contacts(back);
    back->check_move_end();
    back->stop_at_tiles();
    back->settle_on_floor(entries, false, false);

    switch (back->action)
    {
    case BRO_BARREL_MOUNT_UP:
        /* the jump onto the barrel comes down */
        if (back->speedZ < 0)
        {
            back->action = front->action = BRO_BARREL_MOUNT_DOWN;
        }

        /* something above: the mount is blocked */
        if ((back->objContact & OBJ_ABOVE) || (back->tileContact & TILE_ABOVE))
        {
            back->action = front->action = BRO_BARREL_BLOCKED_DOWN;
            back->end_move();
        }
        else if (back->objSides || back->tileSides)
        {
            back->action = front->action = BRO_BARREL_BLOCKED_UP;
            back->end_move();
        }

        break;

    case BRO_BARREL_MOUNT_DOWN:
        /* he settles on top of the barrel, 22 pixels up */
        if (back->posZ + back->zOffset <= front->posZ + front->zOffset + 22 * ONE_PIXEL)
            back->zOffset = front->posZ + front->zOffset + 22 * ONE_PIXEL - back->posZ;
        if (back->move_running() != 0)
            break;

        /* the mount is done: he rides on the barrel */
        back->reset_jump();
        back->zOffset = front->zOffset + 23 * ONE_PIXEL;
        inAction = 0;
        back->hasShadow = 0;

        drawnInFront = 2;
        back->action = front->action = BRO_BARREL_RIDE;
        break;

    case BRO_BARREL_RIDE:
        /* the rider moves along with the barrel */
        back->posX += front->posX - front->prev.posX;
        back->posY += front->posY - front->prev.posY;
        back->posZ += front->posZ - front->prev.posZ;
        back->zOffset += front->zOffset - front->prev.zOffset;

        /* the buttons only work in play */
        if (phase != ROOM_PLAY)
            break;

        /* the front button only buzzes on the barrel */
        if (test_keys(KEYS_FRONT_BUTTON))
            play_buzzer();
        if (!test_keys(KEYS_BACK_BUTTON))
            break;

        switch (back->button->action)
        {
        case BUTTON_HAMMER:
            back->swing_hammer(underwater);
            front->busy = 1;
            break;

        case BUTTON_HAND:
            back->charge_hand();
            front->busy = 1;
            break;

        case BUTTON_DISMOUNT_BARREL:
            bros_start_barrel_dismount();
            break;
        }

        break;

    case BRO_BARREL_BLOCKED_UP:
    case BRO_BARREL_DISMOUNT_UP:
        if (back->speedZ < 0)
        {
            back->action++, front->action++;
        }

    case BRO_BARREL_BLOCKED_DOWN:
    case BRO_BARREL_DISMOUNT_DOWN:
        if (!orderSwitched && back->compare_depth(front) != 0)
        {
            /* Back to where he was a frame ago */
            back->posX = back->prev.posX;
            back->posY = back->prev.posY;
            back->posZ = back->prev.posZ;
            back->zOffset = back->prev.zOffset;
            back->end_move();
            orderSwitched = 1;
        }

        /* not on the floor yet: wait */
        if (back->zOffset > 0 && back->prev.standingOn == -1)
            break;

        /* he is down: the barrel stays, and he walks again */
        back->end_move();
        back->reset_jump();
        back->button->actionSet = front->button->actionSet = ACTIONS_BARREL;
        back->action = front->action = ACTION_STAND;
        back->joined = front->joined = 0;
        back->busy = front->busy = 0;
        back->state = OBJ_STATE_TURN_WALK;

        front->set_sprite(BRO_SPRITE_LUIGI_BARREL);
        inAction = 0;
        bros_line_up(0);

        /* fast moves: the barrel breaks; else the button shows its action */
        if (fastMoves)
            bro_break_barrel(front);
        else
            bro_update_button(back, 1, 0);

        break;
    }
}

/* ==========================================================================
 * Shrinking: Luigi and the mini Mario
 * ========================================================================== */

/* Luigi shrinks Mario with the hammer, or a mini Mario grows again. */
void Room::bros_start_resize()
{
    Bro *mario;
    Bro *luigi;

    /* Mario in front: the bros halt first, then Luigi swings */
    if (front->index == 0)
    {
        mario = front;
        luigi = back;
        bros_halt(this);
    }
    else
    {
        mario = back;
        luigi = front;
    }

    /* mini Mario grows again, else Mario shrinks */
    if (pairMove == PAIR_MOVE_MINI)
    {
        luigi->action = mario->action = BRO_GROW_SWING;

        /* the sign that shows him a hidden bean */
        if (!mario->attached->hidden && mario->attached->spriteId == SPRITE_BEAN_SIGN)
            sprite_delist(mario->attached);

        soundTimer = !underwater ? 30 : 20;
    }
    else
    {
        luigi->action = mario->action = BRO_SHRINK_SWING;
        soundTimer = !underwater ? 10 : 20;
    }

    /* both buttons show the mini actions */
    luigi->button->actionSet = mario->button->actionSet = ACTIONS_MINI;
    luigi->busy = mario->busy = 1;
    luigi->joined = mario->joined = 1;
    luigi->airborne = 1;
    luigi->onTileCorners = 1;
    luigi->shadowOnGround = 1;

    /* no switching during the resize */
    maySwitch = 0;
    inAction = 1;
    luigi->state = OBJ_STATE_PLAY;
    if (front->index == 1)
        luigi->dir += 4;

    /* Luigi swings the hammer, and jumps */
    luigi->set_sprite(BRO_SPRITE_LUIGI_HAMMER);
    luigi->jump_to_height(16, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    luigi->sprite->endMode = ANIM_HOLD_LAST;
    luigi->sprite->animSpeed = animSpeed << fastMoves;
    pairMove = PAIR_MOVE_MINI;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* Luigi jumps to mini Mario to pick him up. */
void Room::bros_start_mini_jump()
{
    bros_halt(this);
    orderSwitched = 0;
    returnX = back->posX / ONE_PIXEL;
    returnY = back->posY / ONE_PIXEL;

    /* From less than 4 pixels away he jumps straight up. */
    back->posX &= ~0xFF;
    back->posY &= ~0xFF;
    back->prev.posX = back->posX;
    back->prev.posY = back->posY;

    if (back->posX >= front->posX - 4 * ONE_PIXEL && back->posX <= front->posX + 4 * ONE_PIXEL &&
        back->posY >= front->posY - 4 * ONE_PIXEL && back->posY <= front->posY + 4 * ONE_PIXEL)
    {
        back->posX = front->posX;
        back->posY = front->posY;
    }

    back->action = front->action = BRO_MINI_JUMP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    /* 48 pixels higher than the other stands */
    s32 maxHeight = 48;
    s32 frontZ = front->posZ + front->zOffset;
    s32 backZ = back->posZ + back->zOffset;
    if (frontZ > backZ && (front->layers & back->layers) != 0)
        maxHeight = frontZ - backZ + 48;

    s32 jumpHeight = ((front->posZ + front->zOffset) - (back->posZ + back->zOffset)) / ONE_PIXEL + 48;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    back->jump_to_height(jumpHeight, underwater ? 53 : 107, walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL, 0,
                              underwater ? 16 : 10);
    inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* ==========================================================================
 * Mini Mario: the jump, shrinking and growing
 * ========================================================================== */

/* One frame of shrinking, growing and the jump to mini Mario. */
void Room::bros_step_mini()
{
    /* the jump to mini Mario and what follows it */
    if (back->action > BRO_MINI_HAND_BACK)
    {
        switch (back->action)
        {
        case BRO_MINI_JUMP:
        case BRO_MINI_JUMP_BLOCKED_UP:
        case BRO_MINI_JUMP_BLOCKED_DOWN:
        case BRO_MINI_JUMP_OFF_UP:
        case BRO_MINI_JUMP_OFF_DOWN:
            /* Luigi and mini Mario both jump */
            back->step_jump();
            back->step_move(entries);
            front->step_jump();

            if (fastMoves)
            {
                back->step_jump();
                back->step_move(entries);
                front->step_jump();
            }

            break;
        }

        /* the room's objects and tiles stop both */
        bro_resolve_room_contacts(front);
        front->check_move_end();
        front->stop_at_tiles();
        front->settle_on_floor(entries, false, false);

        back->check_move_end();
        bro_resolve_room_contacts(back);
        back->stop_at_tiles();
        back->settle_on_floor(entries, false, false);

        switch (back->action)
        {
        case BRO_MINI_JUMP:
            /* Luigi comes down and hits something above him: he falls back */
            if (back->speedZ < 0 && ((back->objContact & OBJ_ABOVE) || (back->tileContact & TILE_ABOVE)))
            {
                back->action = front->action = BRO_MINI_JUMP_BLOCKED_DOWN;
                u16 frames = back->moveTime;
                back->end_move();
                back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, frames);
                back->set_sprite(BRO_SPRITE_LUIGI);
                back->state = OBJ_STATE_WALK;
            }

            if (back->action != BRO_MINI_JUMP_BLOCKED_DOWN && (back->objSides || back->tileSides))
            {
                back->action = front->action = BRO_MINI_JUMP_BLOCKED_UP;
                back->end_move();
                back->set_sprite(BRO_SPRITE_LUIGI);
            }

            /* mini Mario can jump up to meet him */
            if (!fastMoves)
            {
                if (front->jumpFrame == -1 && test_keys(KEYS_FRONT_BUTTON))
                {
                    front->jump_to_height(32, DEFAULT_GRAVITY, walkSpeed);
                    play_sound(SOUND_MINI_JUMP, -1);
                }
            }

            if (back->action != BRO_MINI_JUMP)
                break;

            /* they meet in the air: Luigi bounces off him, up to 64 pixels above where Mario began,
             * and a coin comes out for a hit point */
            if (front->jumpFrame != -1 && back->jumpFrame != -1 &&
                back->posZ + back->zOffset <= front->posZ + front->zOffset)
            {
                s32 height = 64 - (back->zOffset - front->jumpStartOffset) / ONE_PIXEL;

                back->dir = front->dir;
                back->heading = front->heading;
                back->set_sprite(BRO_SPRITE_LUIGI_BOUNCE);
                back->jump_to_height(height, underwater ? 48 : 97, walkSpeed);
                front->speedZ = 0;

                if (gParty->bros[PARTY_LUIGI].hp > 1)
                {
                    if (gParty->coins < MAX_COINS)
                        gParty->coins++;

                    gParty->bros[PARTY_LUIGI].hp--;
                    show_popup_above(front, DROP_COIN, true, 0, false);
                    play_sound(SOUND_BOUNCE_COIN, -1);
                }
                else
                {
                    play_sound(SOUND_BOUNCE_NO_COIN, -1);
                }
            }

            front->sync_facing(1);
            if (front->jumpFrame != -1)
                break;
            if (back->speedZ >= 0)
                break;
            if (back->posZ + back->zOffset > front->posZ + front->zOffset + front->boxHeight)
                break;

            /* Luigi lands on top of mini Mario */
            back->set_sprite(BRO_SPRITE_LUIGI);
            back->zOffset = front->posZ + front->zOffset + front->boxHeight - back->posZ;
            back->busy = front->busy = 1;
            back->action = front->action = BRO_MINI_JUMP_LAND;
            break;

        case BRO_MINI_JUMP_LAND:
            /* Luigi jumps off mini Mario, back to where he came from */
            back->jump_to_height(4, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
            back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, underwater ? 16 : 10);
            back->shadowKind = SHADOW_SMALL;
            back->state = OBJ_STATE_WALK;
            back->action = front->action = BRO_MINI_JUMP_OFF_UP;
            break;

        case BRO_MINI_JUMP_BLOCKED_UP:
        case BRO_MINI_JUMP_OFF_UP:
            if (back->speedZ < 0)
            {
                back->action++, front->action++;
            }

        case BRO_MINI_JUMP_BLOCKED_DOWN:
        case BRO_MINI_JUMP_OFF_DOWN:
            if (!orderSwitched && back->compare_depth(front) != 0)
            {
                /* Back to where he was a frame ago */
                back->posX = back->prev.posX;
                back->posY = back->prev.posY;
                back->posZ = back->prev.posZ;
                back->zOffset = back->prev.zOffset;
                back->end_move();
                orderSwitched = 1;
            }

            /* not on the floor yet: wait */
            if (back->zOffset > 0 && back->prev.standingOn == -1)
                break;

            /* both stand and are free again */
            back->action = front->action = ACTION_STAND;
            back->joined = front->joined = 0;
            back->busy = front->busy = 0;
            back->state = OBJ_STATE_TURN_WALK;
            back->end_move();
            back->heading = back->dir << 5;

            /* the trail starts again; with fast moves mini Mario grows */
            bros_line_up(0);
            inAction = 0;
            if (fastMoves)
                bros_start_resize();

            break;
        }
    }
    else
    {
        Bro *mario;
        Bro *luigi;

        if (front->index == 0)
        {
            mario = front;
            luigi = back;
        }
        else
        {
            mario = back;
            luigi = front;
        }

        /* the room's objects and tiles stop Mario */
        bro_resolve_room_contacts(mario);

        /* in the stretch, Luigi rises 4 pixels a frame */
        if (luigi->action == BRO_GROW_STRETCH)
        {
            luigi->zOffset += (4 * ONE_PIXEL) << fastMoves;
        }
        else if (luigi->action == BRO_SHRINK_SWING || luigi->action == BRO_GROW_SWING ||
                 (luigi->action == BRO_GROW_SETTLE && luigi->state == OBJ_STATE_STILL))
        {
            /* Luigi jumps while he swings or settles */
            luigi->step_jump();
            if (fastMoves)
                luigi->step_jump();
            if (!noCombos && luigi->posZ + luigi->zOffset < mario->posZ + mario->zOffset)
                luigi->zOffset = mario->posZ + mario->zOffset - luigi->posZ;
        }

        /* the room's objects and tiles stop Luigi */
        bro_resolve_room_contacts(luigi);

        switch (back->action)
        {
        case BRO_SHRINK_SWING:
            if (back->linkIndex == -1)
                back->linkIndex = back->prevLinkIndex;
            if (back->sprite->frameTime == animSpeed)
                front->sprite->scaleY = gShrinkHammerHeights[back->sprite->frame];
            if (front->sprite->scaleY < 0x100)
                front->spriteOfsY = -1;
            if (!back->sprite->animDone)
                break;

            /* a pause of 20 frames after the blow */
            timer = 20;
            sprite_set_anim(back->sprite, back->sprite->anim + 5, 0, NULL, 0);
            back->action = front->action = BRO_SHRINK_PAUSE;
            break;

        case BRO_SHRINK_PAUSE:
            /* the pause is over: mini Mario appears, Luigi walks back to him */
            if (--timer != 0)
                break;

            back->state = OBJ_STATE_TURN_WALK;
            back->set_sprite(BRO_SPRITE_LUIGI);
            front->set_sprite(BRO_SPRITE_MINI_MARIO);
            back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = 0x200 >> underwater;

            front->sprite->scaleY = 0x100;
            front->spriteOfsY = 0;
            back->shadowOnGround = 0;
            back->followsFloor = 0;

            /* Luigi walks back to where mini Mario stands, unless combos are off */
            if (!noCombos)
                back->start_straight_move(MOVE_BY_SPEED, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL,
                                          (front->posZ + front->zOffset) / ONE_PIXEL, walkSpeed);

            back->action = front->action = BRO_SHRINK_BACK;
            break;

        case BRO_SHRINK_BACK:
            /* Luigi is back on the floor: both stand, mini Mario is small */
            if ((!bro_is_stuck(back) && (back->zOffset == 0 || back->standingOn != -1)) ||
                back->move_running() == 0)
            {
                if (back->move_running() == 1)
                {
                    back->posX &= ~0xFF;
                    back->posY &= ~0xFF;
                }

                back->end_move();
                back->action = front->action = ACTION_STAND;
                back->joined = front->joined = 0;
                back->busy = front->busy = 0;
                back->airborne = 0;
                back->followsFloor = 1;
                back->onTileCorners = 0;

                /* mini Mario is mini from now on */
                front->mini = 1;
                inAction = 0;
                flying = 0;
                back->settle_on_floor(entries, false, false);
                bros_line_up(0);
            }
            else
            {
                back->step_move(entries);
                back->check_move_end();
                back->settle_on_floor(entries, false, false);
            }

            break;

        case BRO_GROW_SWING:
            if (luigi->linkIndex == -1)
                luigi->linkIndex = luigi->prevLinkIndex;
            if (luigi->sprite->frameTime == animSpeed << fastMoves)
                mario->sprite->scaleY = gGrowHammerHeights[back->sprite->frame];
            if (mario->sprite->scaleY < 0x100)
                mario->spriteOfsY = -1;

            if (!luigi->sprite->animDone)
                break;

            /* the swing is over: Mario is flat, then he stretches */
            luigi->action = mario->action = BRO_GROW_FLAT;
            luigi->state = OBJ_STATE_STILL;
            luigi->sprite->endMode = ANIM_HOLD_LAST;

            mario->sprite->endMode = ANIM_HOLD_LAST;
            mario->state = OBJ_STATE_TURN_WALK;
            mario->set_sprite(BRO_SPRITE_MARIO);
            mario->sprite->scaleY = gGrowHeights[0] << 4;
            mario->sprite->scaleX = gGrowWidths[0] << 4;
            timer = 0;
            break;

        case BRO_GROW_FLAT:
            /* Mario gets wider first, from the table of widths */
            mario->sprite->scaleX = gGrowWidths[timer] << 4;
            timer += 1 << fastMoves;
            if (timer >= 0 && timer < GROW_FRAMES)
                break;

            /* the wide stage is over: Mario stretches up */
            luigi->action = mario->action = BRO_GROW_STRETCH;
            luigi->state = OBJ_STATE_STILL;
            timer = 0;
            pauseTimer = 0;
            luigi->followsFloor = 0;
            break;

        case BRO_GROW_STRETCH:
            /* Mario grows up, from the table of heights */
            mario->sprite->scaleY = gGrowHeights[timer] << 4;
            if (mario->sprite->scaleY >= 0x100)
                mario->spriteOfsY = 0;
            if (timer >= 0 && timer < GROW_FRAMES)
                timer += 1 << fastMoves;

            /* the stretch is done once the pause timer reaches 18 pixels */
            pauseTimer += (4 * ONE_PIXEL) << fastMoves;
            if (pauseTimer < 18 * ONE_PIXEL)
                break;

            luigi->action = mario->action = BRO_GROW_SETTLE;
            luigi->state = OBJ_STATE_PLAY;
            luigi->sprite->animSpeed = -(animSpeed << fastMoves);
            luigi->followsFloor = 1;
            break;

        case BRO_GROW_SETTLE:
            mario->sprite->scaleY = gGrowHeights[timer] << 4;
            if (mario->sprite->scaleY >= 0x100)
                mario->spriteOfsY = 0;

            /* Luigi stands on Mario's head: his height follows the top of Mario */
            if (luigi->state == OBJ_STATE_STILL)
            {
                if (!noCombos)
                {
                    s32 headZ = mario->posZ + mario->zOffset - luigi->posZ;

                    if (luigi->zOffset <= headZ)
                    {
                        luigi->zOffset = headZ;
                        luigi->jumpFrame = -1;
                    }
                }
            }
            else if (timer == 14)
            {
                luigi->state = OBJ_STATE_STILL;
                luigi->set_sprite(BRO_SPRITE_LUIGI);
                luigi->shadowOnGround = 0;
                luigi->jump_at_speed(0, -1, -1);
                luigi->jumpStartZ = mario->posZ;
            }

            /* the settle goes on for GROW_FRAMES frames */
            if (timer >= 0 && timer < GROW_FRAMES)
            {
                timer += 1 << fastMoves;
                if (timer >= 0 && timer < GROW_FRAMES)
                    break;
            }

            /* Luigi waits until he lands */
            if (luigi->jumpFrame != -1)
                break;

            /* Mario is full size again; both walk on */
            luigi->state = OBJ_STATE_TURN_WALK;
            back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;
            mario->sprite->scaleY = 0x100;
            mario->spriteOfsY = 0;

            /* Luigi walks back to Mario, when Mario is in front and combos are on */
            if (front->index == 0 && !noCombos)
            {
                luigi->followsFloor = 0;
                luigi->start_straight_move(MOVE_BY_SPEED, 0, mario->posX / ONE_PIXEL, mario->posY / ONE_PIXEL,
                                           (mario->posZ + mario->zOffset) / ONE_PIXEL, walkSpeed);
            }

            luigi->action = mario->action = BRO_GROW_BACK;
            break;

        case BRO_GROW_BACK:
            /* Luigi is back on the floor, or not walking: both stand */
            if ((!bro_is_stuck(luigi) && (luigi->zOffset == 0 || luigi->standingOn != -1)) ||
                luigi->move_running() == 0)
            {
                if (luigi->move_running() == 1)
                {
                    luigi->posX &= ~0xFF;
                    luigi->posY &= ~0xFF;
                }

                luigi->end_move();
                luigi->button->actionSet = mario->button->actionSet = ACTIONS_NORMAL;
                luigi->action = mario->action = ACTION_STAND;
                luigi->joined = mario->joined = 0;
                luigi->busy = mario->busy = 0;
                luigi->airborne = 0;
                luigi->followsFloor = 1;
                luigi->onTileCorners = 0;

                /* Mario is not mini any more */
                mario->mini = 0;
                flying = 0;
                inAction = 0;
                maySwitch = 1;
                pairMove = PAIR_MOVE_NONE;
                resumesPairMove = 0;

                luigi->settle_on_floor(entries, false, false);
                bros_line_up(0);
                if (luigi->zOffset < 0)
                    luigi->zOffset = 0;
            }
            else
            {
                luigi->step_move(entries);
                luigi->check_move_end();
                luigi->settle_on_floor(entries, false, false);
            }

            break;

        case BRO_MINI_HAND_CHARGE:
        case BRO_MINI_HAND_THROW:
        case BRO_MINI_HAND_FLAME:
        case BRO_MINI_HAND_BACK:
            bros_step_hand_no_effect();
            break;
        }

        /* the shrink and grow sounds, every few frames */
        if (back->action >= BRO_SHRINK_SWING && back->action <= BRO_SHRINK_PAUSE)
        {
            if (--soundTimer == 0)
                play_sound(SOUND_SHRINK, -1);
        }
        else if (back->action >= BRO_GROW_SWING && back->action <= BRO_GROW_SETTLE)
        {
            if (--soundTimer == 0)
                play_sound(SOUND_HAMMER_FLATTENS, -1);
        }
    }
}

/* ==========================================================================
 * The dash technique
 * ========================================================================== */

/* Dash technique: Mario burns Luigi, who runs off with him. */
void Room::bros_start_dash()
{
    bros_halt(this);
    back->button->actionSet = front->button->actionSet = ACTIONS_DASH;
    back->action = front->action = BRO_DASH_CHARGE;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    back->onTileCorners = 1;
    back->attach_glow(GLOW_BEHIND);
    timer = 0;
    maySwitch = 0;
    inAction = 1;

    front->state = OBJ_STATE_TURN_PLAY;
    front->set_sprite(BRO_SPRITE_LUIGI_GETS_BURNT);
    back->state = OBJ_STATE_TURN_PLAY;
    back->set_sprite(BRO_SPRITE_MARIO_HAND);

    front->animSpeed = front->sprite->animSpeed = 8;
    pairMove = PAIR_MOVE_DASH;
    play_sound(SOUND_FIRE_CHARGE, -1);
}

/* One frame of the dash. */
void Room::bros_step_dash()
{
    u32 moved = 0;

    /* while they walk in, no tiles stop them */
    if (entering)
    {
        front->stoppedByTiles = 0;
        back->stoppedByTiles = 0;
    }

    switch (front->action)
    {
    case BRO_DASH_CHARGE:
    case BRO_DASH_THROW:
    case BRO_DASH_FLAME:
    case BRO_DASH_CRASH:
    case BRO_DASH_CRASH_PAUSE:
        break;

    case BRO_DASH_SPEED_UP:
    case BRO_DASH_RUN:
    case BRO_DASH_SLOW_DOWN:
        /* the front one moves only when he is not busy */
        if (front->busy)
            break;

    case BRO_DASH_FALL:
        front_bro_set_heading(front->heading);
        front->step_motion(entries);
        moved = 1;
        break;
    }

    /* walking in: check the map, settle, and mark the trail */
    if (entering)
    {
        bros_check_on_map();
        if (!front->offMap)
            front->settle_on_floor(entries, false, true);

        bros_extend_trail();
    }
    else
    {
        /* the room's objects and tiles stop the one in front */
        bro_resolve_room_contacts(front);
        front->check_move_end();
        front->stop_at_tiles();

        /* moved: slip around corners, then the trail and the slowdown */
        if (moved)
        {
            front->slip_around_corner();
            front->settle_on_floor(entries, false, false);
            mark_link(front);
            bros_extend_trail();

            if (front->canTurn)
                front->update_slowdown();
        }
        else if (front->action == BRO_DASH_LANDED)
        {
            front->settle_on_floor(entries, false, false);
        }
    }

    /* the one in front leaves the ground in a jump: the dash becomes a fall */
    if (((front->action >= BRO_DASH_SPEED_UP && front->action <= BRO_DASH_SLOW_DOWN) ||
         front->action == BRO_DASH_LANDED) &&
        front->jumpFrame >= 0)
    {
        front->state = OBJ_STATE_TURN_WALK;
        front->action = BRO_DASH_FALL;
        front->set_sprite(BRO_SPRITE_LUIGI);
        back->followsFloor = 1;
        sprite_delist(back->attached);
    }

    /* landed after the fall: the speed is zero */
    if (front->action == BRO_DASH_FALL && front->jumpFrame == -1)
    {
        front->speedX = front->speedY = 0;
        front->action = BRO_DASH_LANDED;
    }

    switch (back->action)
    {
    case BRO_DASH_CHARGE:
    case BRO_DASH_THROW:
    case BRO_DASH_FLAME:
    case BRO_DASH_CRASH:
    case BRO_DASH_CRASH_PAUSE:
        break;

    case BRO_DASH_SPEED_UP:
    case BRO_DASH_RUN:
    case BRO_DASH_SLOW_DOWN:
    case BRO_DASH_FALL:
        back_bro_follow_trail();
        back->step_motion(entries);
        break;
    }

    if (entering)
    {
        if (!back->offMap)
            back->settle_on_floor(entries, false, true);
    }
    else
    {
        /* the room's objects and tiles stop the one behind */
        bro_resolve_room_contacts(back);
        back->check_move_end();
        back->stop_at_tiles();
        back->settle_on_floor(entries, false, false);

        /* the stairs slow the one behind */
        back_bro_update_slowdown();
        if (front->action <= BRO_DASH_CRASH_PAUSE && front->jumpFrame == -1)
            back->jumpFrame = front->jumpFrame;
    }

    /* the dash goes on until one of the cases decides it ends */
    u32 change = DASH_GOES_ON;

    switch (back->action)
    {
    case BRO_DASH_CHARGE:
        /* the charge of the hand: the glow steps on, with a sound at the end */
        if (timer < HAND_CHARGE_FRAMES)
        {
            u32 i;

            timer++;

            ComboGlowStep *step = gDashChargeSteps;
            for (i = 0; i < 4; i++, step++)
            {
                if (step->frame == timer)
                {
                    sprite_set_anim(back->attached, step->anim, 0, NULL, 0);
                    front->animSpeed = front->sprite->animSpeed = step->frontAnimSpeed;

                    if (timer == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(SOUND_FIRE_CHARGE);
                        play_sound(SOUND_FIRE_READY, -1);
                    }
                }
            }
        }

        /* with fast moves the dash ends at once */
        if (fastMoves)
        {
            change = DASH_ENDS;
            break;
        }

        /* the button is held: the charge goes on */
        if (this->keys->held & back->button->key)
            break;

        /* let go too early: the dash ends */
        if (timer < HAND_CHARGE_FRAMES)
        {
            sound_stop_song(SOUND_FIRE_CHARGE);
            change = DASH_ENDS;
            break;
        }

        /* fully charged: the hand throws */
        sound_stop_song(SOUND_FIRE_READY);
        back->action = front->action = BRO_DASH_THROW;
        back->sync_facing(1);
        back->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(SOUND_FIRE_THROW, -1);
        break;

    case BRO_DASH_THROW:
        if (!back->sprite->animDone)
            break;

        /* the throw is over: the flame shows */
        back->state = OBJ_STATE_STILL;
        back->action = front->action = BRO_DASH_FLAME;
        sprite_set_anim(back->attached, GLOW_THROWN, 0, NULL, 0);
        back->attached->endMode = ANIM_HOLD_LAST;
        break;

    case BRO_DASH_FLAME:
        /* the flame burns until its animation is done */
        if (back->attached->anim != GLOW_THROWN)
            break;
        if (!back->attached->animDone)
            break;

        /* the dash starts: both speed up from a slow walk */
        back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = ONE_PIXEL;
        back->busy = front->busy = 0;
        timer = 4;
        front->action = back->action = BRO_DASH_SPEED_UP;
        bros_line_up(0);

        /* Luigi burns, and Mario runs with the dash sprite */
        back->state = OBJ_STATE_TURN_PLAY;
        sprite_set_anim(back->attached, GLOW_DASH, 0, NULL, 0);
        front->set_sprite(BRO_SPRITE_LUIGI_BURNS);
        back->set_sprite(BRO_SPRITE_MARIO_DASH);
        flying = 0;

        /* the dash sound starts */
        front->animSpeed = front->sprite->animSpeed = animSpeed;
        play_sound(SOUND_DASH, -1);
        break;

    case BRO_DASH_SPEED_UP:
    case BRO_DASH_SLOW_DOWN:
        /* the speed goes up or down by a pixel, step by step */
        if (front->action <= BRO_DASH_CRASH_PAUSE)
        {
            if (fastMoves)
            {
                back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = 0;
                change = DASH_ENDS;
            }
            else if (--timer == 0)
            {
                front->moveSpeed +=
                    (back->action == BRO_DASH_SPEED_UP ? ONE_PIXEL : -ONE_PIXEL) >> underwater;
                back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed;

                if (front->moveSpeed <= 0)
                {
                    back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = 0;
                    change = DASH_ENDS;
                }
                else if (front->moveSpeed == (DASH_SPEED >> underwater))
                {
                    front->action = back->action = BRO_DASH_RUN;
                }
                else
                {
                    timer = 4;
                }
            }
        }

        /* fallthrough */

    case BRO_DASH_RUN:
        /* Mario jumps: the dash ends in a fall */
        if (back->jumpFrame >= 0)
        {
            back->state = OBJ_STATE_TURN_WALK;
            back->action = BRO_DASH_FALL;
            back->set_sprite(BRO_SPRITE_MARIO);
            break;
        }

        if (fastMoves)
        {
            change = DASH_ENDS;
            break;
        }

        if (phase > ROOM_PLAY)
            break;

        /* pressing a button while dashing only buzzes */
        if (test_keys(KEYS_CHANGE_PLACES) || test_keys(KEYS_BACK_BUTTON) || test_keys(KEYS_FRONT_SWITCH) ||
            test_keys(KEYS_BACK_SWITCH))
        {
            play_buzzer();
        }

        /* something is in the way of both */
        if (front->posZ + front->zOffset == front->prev.posZ + front->prev.zOffset &&
            (front->zOffset == 0 || front->standingOn != -1) &&
            (back->zOffset == 0 || back->standingOn != -1) && (front->objSides || front->tileSides) &&
            ((front->speedX != 0 && front->speedY != 0) ||
             (front->posX == front->prev.posX && front->posY == front->prev.posY)))
        {
            sound_stop_song(SOUND_DASH);

            if (front->action == BRO_DASH_RUN)
            {
                u32 heldUp = 0; /* straight on, and not as far as the speed says */

                if (front->speedX == 0)
                {
                    s32 dy = front->posY - front->prev.posY;

                    if (front->speedY < 0)
                    {
                        if (dy > front->speedY)
                            heldUp = 1;
                    }
                    else if (dy < front->speedY)
                    {
                        heldUp = 1;
                    }
                }
                else if (front->speedY == 0)
                {
                    s32 dx = front->posX - front->prev.posX;

                    if (front->speedX < 0)
                    {
                        if (dx > front->speedX)
                            heldUp = 1;
                    }
                    else if (dx < front->speedX)
                    {
                        heldUp = 1;
                    }
                }

                /* a rock or a hard tile: they crash into it; anything else ends the dash */
                if (front->objSides)
                {
                    if (heldUp)
                    {
                        if (front->posX == front->prev.posX && front->posY == front->prev.posY)
                        {
                            if (entries[front->contactIndex]->type == FIELD_OBJ_ROCK)
                            {
                                back->action = front->action = BRO_DASH_CRASH;
                            }
                            else
                            {
                                change = DASH_ENDS;
                            }
                        }
                    }
                    else if ((front->posX == front->prev.posX && front->speedX != 0) ||
                             (front->posY == front->prev.posY && front->speedY != 0))
                    {
                        change = DASH_ENDS;
                    }
                }
                else if (front->hitTile->openTop &&
                         front->hitTile->floor + front->hitTile->height + front->hitTile->top <= 1U)
                {
                    change = DASH_ENDS;
                }
                else if (heldUp)
                {
                    back->action = front->action = BRO_DASH_CRASH;
                }
                else
                {
                    change = DASH_ENDS;
                }

                /* a crash: the one behind is put close behind the one in front */
                if (back->action == BRO_DASH_CRASH)
                {
                    front->set_sprite(BRO_SPRITE_LUIGI_CRASH);
                    sprite_delist(back->attached);
                    back->dir = front->dir;
                    back->posX = front->posX - (gDirVectors[front->dir * 2] * 4);
                    back->posY = front->posY - (gDirVectors[front->dir * 2 + 1] * 4);
                    timer = 15;
                    soundTimer = 8;
                }
            }
            else if (front->action == BRO_DASH_SPEED_UP)
            {
                change = DASH_ENDS;
            }
        }
        else if (back->action == BRO_DASH_RUN)
        {
            /* a direction other than the dash's own slows the dash down */
            u16 pad = this->keys->held & DPAD_ANY;

            if (pad)
            {
                u16 *keys = &gDashSteerKeys[front->dir * 3];
                s32 i;

                for (i = 3; i != 0; i--, keys++)
                {
                    if (pad == *keys)
                        break;
                }

                if (i == 0)
                    change = DASH_SLOWS_DOWN;
            }

            /* holding the front button slows the dash down */
            if (this->keys->held & front->button->key)
                change = DASH_SLOWS_DOWN;
        }

        /* a slope slows the dash down */
        if (back->action <= BRO_DASH_RUN && front->slopeDir)
            change = DASH_SLOWS_DOWN;

        break;

    case BRO_DASH_CRASH:
        /* the crash sound; after its timer the crash pause starts */
        if (--soundTimer == 0)
            play_sound(SOUND_DASH_CRASH, -1);
        if (--timer != 0)
            break;

        /* the crash is over: Mario is put behind the one in front */
        back->posX = front->posX - (gDirVectors[front->dir * 2] * 16);
        back->posY = front->posY - (gDirVectors[front->dir * 2 + 1] * 16);
        back->action = front->action = BRO_DASH_CRASH_PAUSE;

        timer = 20;
        front->sync_facing(1);
        rumble_start(0, 20, 0);
        break;

    case BRO_DASH_CRASH_PAUSE:
        if (--timer != 0)
            break;

        /* the dash ends: normal walk speed */
        back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;
        change = DASH_ENDS;
        break;

    case BRO_DASH_FALL:
        /* Mario has landed */
        if (back->jumpFrame == -1)
            back->action = BRO_DASH_LANDED;

        break;

    case BRO_DASH_BACK:
        /* Mario walks back to the one in front; then the dash ends */
        if ((!bro_is_stuck(back) && (back->zOffset == 0 || back->standingOn != -1)) ||
            back->move_running() == 0)
        {
            if (back->move_running() == 1)
            {
                back->posX &= ~0xFF;
                back->posY &= ~0xFF;
            }

            back->end_move();
            change = DASH_ENDS;
        }
        else
        {
            back->step_move(entries);
            back->check_move_end();
            back->settle_on_floor(entries, false, false);
        }

        break;
    }

    /* while both run, an exit can take them out of the room */
    if (front->action <= BRO_DASH_CRASH_PAUSE && back->action <= BRO_DASH_CRASH_PAUSE)
    {
        bro_check_exit(front, true, true, false);

        if (back->onTileCorners != 0)
        {
            back->onTileCorners = back->hits_tile();
            back->airborne = back->onTileCorners;
        }
    }

    /* both landed: the dash ends */
    if (front->action == BRO_DASH_LANDED && back->action == BRO_DASH_LANDED)
        change = DASH_ENDS;

    /* the dash ends or slows down, as the cases decided */
    if ((phase <= ROOM_PLAY || phase == ROOM_MENU) && change != DASH_GOES_ON)
    {
        /* slowing down: the speed drops by a pixel */
        if (change == DASH_SLOWS_DOWN)
        {
            front->moveSpeed -= ONE_PIXEL;
            back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed;
            timer = 4;
            front->action = back->action = BRO_DASH_SLOW_DOWN;
        }
        else
        {
            /* the dash ends: both go back to walking */
            back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;
            back->heading = back->dir << 5;
            front->heading = front->dir << 5;

            back->state = OBJ_STATE_TURN_WALK;
            front->state = OBJ_STATE_TURN_WALK;
            back->set_sprite(BRO_SPRITE_MARIO);
            front->set_sprite(BRO_SPRITE_LUIGI);
            sprite_delist(back->attached);

            front->animSpeed = front->sprite->animSpeed = animSpeed;
            sound_stop_song(SOUND_FIRE_READY);
            sound_stop_song(SOUND_DASH);

            /* Mario walks back to the one in front, if he has to */
            if (!entering && change == DASH_WALK_BACK)
            {
                back->followsFloor = 0;
                back->start_straight_move(MOVE_BY_SPEED, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL,
                                          front->posZ / ONE_PIXEL, walkSpeed);
                back->action = front->action = BRO_DASH_BACK;
            }
            else
            {
                /* both stand and are free again */
                back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;
                back->action = front->action = ACTION_STAND;
                back->busy = front->busy = 0;
                back->joined = front->joined = 0;
                back->airborne = 0;
                back->followsFloor = 1;
                back->onTileCorners = 0;

                pairMove = PAIR_MOVE_NONE;
                maySwitch = 1;
                inAction = 0;
                flying = 0;

                /* the walk in from a dash is over: the bros are on the tiles again */
                if (dashesIn)
                {
                    dashesIn = 0;
                    entering = 0;
                    front->stoppedByTiles = 1;
                    back->stoppedByTiles = 1;
                }

                back->hasShadow = front->hasShadow = 1;
                bros_line_up(0);
            }
        }
    }

    /* Mario's animation speed follows his speed while he runs */
    if (back->action >= BRO_DASH_SPEED_UP && back->action <= BRO_DASH_SLOW_DOWN)
        back->sprite->animSpeed = back->moveSpeed / 16;
    else
        back->sprite->animSpeed = animSpeed;
}

/* ==========================================================================
 * The sync technique: walking in step
 * ========================================================================== */

/* Sync technique: Mario electrifies Luigi, who then does what Mario does. */
void Room::bros_start_sync()
{
    bros_stop(1, 1);
    bros_refresh_buttons(1);
    back->button->actionSet = front->button->actionSet = ACTIONS_SYNC;
    back->action = front->action = BRO_SYNC_CHARGE;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    back->airborne = 1;
    back->followsFloor = 0;
    back->insideObj = 1;
    back->onTileCorners = 1;
    back->attach_glow(GLOW_BEHIND);

    syncStays = 0;
    timer = 0;
    maySwitch = 0;
    inAction = 1;
    front->state = OBJ_STATE_TURN_PLAY;
    front->set_sprite(BRO_SPRITE_MARIO_GETS_ZAPPED);

    back->state = OBJ_STATE_TURN_PLAY;
    back->set_sprite(BRO_SPRITE_LUIGI_HAND);
    pairMove = PAIR_MOVE_SYNC;
    play_sound(SOUND_THUNDER_CHARGE, -1);
}

/* One frame of walking in step. */
void Room::bros_step_sync()
{
    /* the technique goes on after the walk in */
    if (phase > ROOM_ENTER)
    {
        /* standing or walking: the pad moves both of them */
        if (front->action >= BRO_SYNC_STAND && front->action <= BRO_SYNC_WALK &&
            back->action > BRO_SYNC_FLAME && back->action <= BRO_SYNC_WALK)
        {
            u16 speedX = 0;
            u16 speedY = 0;
            u8 heading;

            /* the pad only works when the front one is not busy */
            if (!front->busy && keys != NULL)
            {
                u32 pad = (keys->held & DPAD_ANY) >> 4;

                heading = gDpadHeadingTable[pad];
                if (heading != NO_HEADING)
                {
                    speedX = gTileCodeOffsets[pad * 2];
                    speedY = gTileCodeOffsets[pad * 2 + 1];
                }
            }

            /* both get the same speed from the pad */
            front->speedX = back->speedX = speedX;
            front->speedY = back->speedY = speedY;

            /* moving: both walk; else both stand */
            if (speedX != 0 || speedY != 0)
            {
                front->action = back->action = BRO_SYNC_WALK;
                front->heading = back->heading = heading;
            }
            else
            {
                front->action = back->action = BRO_SYNC_STAND;
            }
        }
        else if (front->action == BRO_SYNC_FOLLOW || back->action == BRO_SYNC_FOLLOW)
        {
            back_bro_follow_trail();
        }

        /* both move; exits are checked for them */
        front->step_motion(entries);
        back->step_motion(entries);
        if (front->wasInZone || back->wasInZone)
            front->wasInZone = back->wasInZone = 1;
        if (!bro_check_exit(front, front->action == BRO_SYNC_WALK, true, false))
            bro_check_exit(back, front->action == BRO_SYNC_WALK, true, false);

        /* what stops one of them holds the other back as far; first the one who walks in front */
        Bro *first;
        Bro *second;
        s32 x, y;

        if (back->action == BRO_SYNC_FALL || back->action > BRO_SYNC_FOLLOW)
        {
            first = back;
            second = front;
        }
        else
        {
            first = front;
            second = back;
        }

        x = first->posX;
        y = first->posY;
        bro_resolve_room_contacts(first);
        first->check_move_end();
        second->check_move_end();
        first->stop_at_tiles();

        /* the second one follows the first; what held the first back holds the second */
        second->posX -= x - first->posX;
        second->posY -= y - first->posY;
        x = second->posX;
        y = second->posY;
        bro_resolve_room_contacts(second);
        second->stop_at_tiles();

        /* a follower stuck at a wall is put on the leader's spot */
        if (second->action == BRO_SYNC_FOLLOW &&
            ((second->tileSides & OBJ_SIDES_X) || (second->tileSides & OBJ_SIDES_Y)))
        {
            second->posX = first->posX;
            second->posY = first->posY;
        }
        else
        {
            first->posX -= x - second->posX;
            first->posY -= y - second->posY;
        }

        /* both settle on the floor, and mark their spots */
        front->settle_on_floor(entries, false, false);
        back->settle_on_floor(entries, false, false);
        mark_link(front);
        mark_link(back);
    }

    /* the end of the sync is decided below: it goes on, ends, or walks back */
    s32 change = SYNC_GOES_ON;

    switch (front->action)
    {
    case BRO_SYNC_FALL:
        if (front->jumpFrame == -1)
            front->action = BRO_SYNC_LANDED;
        else if (back->action == BRO_SYNC_FOLLOW)
            bros_extend_trail();

        break;

    case BRO_SYNC_FOLLOW:
        if (front->jumpFrame >= 0)
        {
            front->action = BRO_SYNC_FALL;
            front->speedX = front->speedY = change;
        }

        break;
    }

    switch (back->action)
    {
    case BRO_SYNC_FALL:
        if (back->jumpFrame == -1)
            back->action = BRO_SYNC_LANDED;
        else if (front->action == BRO_SYNC_FOLLOW)
            bros_extend_trail();

        break;

    case BRO_SYNC_FOLLOW:
        if (back->jumpFrame >= 0)
        {
            back->action = BRO_SYNC_FALL;
            back->speedX = back->speedY = 0;
        }

        break;
    }

    /* both landed, or on a slope: the sync ends */
    if (front->action == BRO_SYNC_LANDED && back->action == BRO_SYNC_LANDED)
    {
        change = SYNC_ENDS;
    }
    else if (front->slopeDir || back->slopeDir)
    {
        change = SYNC_ENDS;
    }
    else if (phase <= ROOM_PLAY)
    {
        switch (back->action)
        {
        case BRO_SYNC_CHARGE:
            /* the charge glow grows, with a sound at the last frame */
            if (timer < HAND_CHARGE_FRAMES)
            {
                u32 i;

                timer++;

                GlowStep *step = gSyncChargeSteps;
                for (i = 0; i < 4; i++, step++)
                {
                    if (step->frame == timer)
                    {
                        sprite_set_anim(back->attached, step->anim, 0, NULL, 0);

                        if (timer == HAND_CHARGE_FRAMES - 1)
                        {
                            sound_stop_song(SOUND_THUNDER_CHARGE);
                            play_sound(SOUND_THUNDER_READY, -1);
                        }
                    }
                }
            }

            if (fastMoves)
            {
                change = SYNC_ENDS;
                break;
            }

            /* the button is held: the charge goes on */
            if (keys->held & back->button->key)
                break;

            /* let go too early: the sync ends */
            if (timer < HAND_CHARGE_FRAMES)
            {
                sound_stop_song(SOUND_THUNDER_CHARGE);
                change = SYNC_ENDS;
                break;
            }

            /* fully charged: the thunder is thrown */
            sound_stop_song(SOUND_THUNDER_READY);
            back->action = front->action = BRO_SYNC_THROW;
            back->sync_facing(1);
            back->sprite->endMode = ANIM_HOLD_LAST;
            play_sound(SOUND_SYNC, -1);
            break;

        case BRO_SYNC_THROW:
            if (!back->sprite->animDone)
                break;

            /* the thunder hits: the flame shows */
            back->state = OBJ_STATE_STILL;
            back->action = front->action = BRO_SYNC_FLAME;
            sprite_set_anim(back->attached, GLOW_THROWN, 0, NULL, 0);
            back->attached->endMode = ANIM_HOLD_LAST;
            break;

        case BRO_SYNC_FLAME:
        {
            s32 i;

            /* the flame is done: Mario is zapped, Luigi is in his sync sprite */
            if (back->attached->anim != GLOW_THROWN)
                break;
            if (!back->attached->animDone)
                break;

            /* the sync is on: both can walk, for SYNC_FRAMES frames */
            back->busy = front->busy = 0;
            front->action = back->action = BRO_SYNC_STAND;
            bros_line_up(0);
            front->state = OBJ_STATE_PLAY;

            back->state = OBJ_STATE_WALK;
            sprite_set_anim(back->attached, GLOW_OUT, 0, NULL, 0);
            front->set_sprite(BRO_SPRITE_MARIO_ZAPPED);
            back->set_sprite(BRO_SPRITE_LUIGI_SYNC);

            timer = SYNC_FRAMES;
            back->onTileCorners = back->hits_tile();
            back->airborne = back->onTileCorners;

            /* Luigi counts as inside an object while he overlaps one */
            FieldObj **entry = &entries[2];
            for (i = 0; i < entryCount - 2; i++, entry++)
            {
                if (back->overlaps_obj(*entry))
                    break;
            }

            if (i == entryCount - 2)
                back->insideObj = 0;

            flying = 0;
            break;
        }

        case BRO_SYNC_STAND:
        case BRO_SYNC_WALK:
            if (phase <= ROOM_ENTER)
                break;

            /* a button pressed now only buzzes */
            if (test_keys(KEYS_CHANGE_PLACES) || test_keys(KEYS_FRONT_BUTTON) ||
                test_keys(KEYS_BACK_BUTTON) || test_keys(KEYS_FRONT_SWITCH) || test_keys(KEYS_BACK_SWITCH))
            {
                play_buzzer();
            }

            /* a jump: the one in front falls, or the other one follows him */
            if (front->jumpFrame >= 0)
            {
                front->action = BRO_SYNC_FALL;
            }
            else if (back->jumpFrame >= 0)
            {
                bros_line_up(1);
                front->action = BRO_SYNC_FOLLOW;
                catchUp = 1;
            }

            /* the same the other way round for the one behind */
            if (back->jumpFrame >= 0)
            {
                back->action = BRO_SYNC_FALL;
            }
            else if (front->jumpFrame >= 0)
            {
                if (back->hits_tile())
                {
                    back->posX = front->posX;
                    back->posY = front->posY;
                    back->posZ = front->posZ;
                    back->zOffset = front->zOffset;
                }

                bros_line_up(0);
                back->action = BRO_SYNC_FOLLOW;
                catchUp = 1;
            }

            /* the one behind follows the floor again when on the ground */
            if (back->zOffset == 0)
                back->followsFloor = 1;

            /* the corners on tiles are checked again */
            if (back->onTileCorners != 0)
            {
                back->onTileCorners = back->hits_tile();
                back->airborne = back->onTileCorners;
            }

            /* he is no longer inside an object when he is out of them all */
            if (back->insideObj)
            {
                FieldObj **entry = &entries[2];
                s32 i;

                for (i = 0; i < entryCount - 2; i++, entry++)
                {
                    if (back->overlaps_obj(*entry))
                        break;
                }

                if (i == entryCount - 2)
                    back->insideObj = 0;
            }

            /* one of them is in another action: both take their own sprites back */
            if (front->action > BRO_SYNC_WALK || back->action > BRO_SYNC_WALK)
            {
                back->set_sprite(BRO_SPRITE_LUIGI);
                front->set_sprite(BRO_SPRITE_MARIO);
                back->state = OBJ_STATE_WALK;
                front->state = OBJ_STATE_WALK;

                sprite_delist(back->attached);
                back->followsFloor = 1;
                front->speedX = front->speedY = back->speedX = back->speedY = 0;
                sound_stop_song(SOUND_SYNC);
                break;
            }

            /* the timer counts down unless the sync stays */
            if (!syncStays)
                timer--;
            if (!fastMoves && timer > 0)
                break;

            change = SYNC_ENDS;
            break;

        case BRO_SYNC_BACK:
            /* Luigi walks back to Mario; the sync ends when he has arrived */
            if ((!bro_is_stuck(back) && (back->zOffset == 0 || back->standingOn != -1)) ||
                back->move_running() == 0)
            {
                if (back->move_running() == 1)
                {
                    back->posX &= ~0xFF;
                    back->posY &= ~0xFF;
                }

                back->end_move();
                change = SYNC_ENDS;
            }
            else
            {
                back->step_move(entries);
                back->check_move_end();
                back->settle_on_floor(entries, false, false);
            }

            break;
        }
    }

    if (change != SYNC_GOES_ON)
    {
        /* the sync ends: both go back to walking */
        back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;
        back->heading = back->dir << 5;
        front->heading = front->dir << 5;
        back->state = OBJ_STATE_TURN_WALK;
        front->state = OBJ_STATE_TURN_WALK;

        back->set_sprite(BRO_SPRITE_LUIGI);
        front->set_sprite(BRO_SPRITE_MARIO);
        sprite_delist(back->attached);
        sound_stop_song(SOUND_THUNDER_READY);
        sound_stop_song(SOUND_SYNC);

        /* walking back: Luigi walks to Mario */
        if (change == SYNC_WALK_BACK)
        {
            back->followsFloor = 0;
            front->speedX = back->speedX = 0;
            front->speedY = back->speedY = 0;
            back->start_straight_move(MOVE_BY_SPEED, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL,
                                      (front->posZ + front->zOffset) / ONE_PIXEL, walkSpeed);
            back->action = front->action = BRO_SYNC_BACK;
        }
        else
        {
            back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;
            back->action = front->action = ACTION_STAND;
            back->busy = front->busy = 0;
            back->joined = front->joined = 0;
            back->airborne = 0;
            back->followsFloor = 1;
            back->insideObj = 0;
            back->onTileCorners = 0;

            pairMove = PAIR_MOVE_NONE;
            inAction = 0;
            maySwitch = 1;
            flying = 0;
            bros_line_up(0);
        }
    }
}

/* ==========================================================================
 * Squash: the hammer flattens the other one
 * ========================================================================== */

/* The one behind hits the other with the hammer although he does not know a technique for it: the other is
 * flat for a while. */
void Room::bros_start_squash()
{
    bros_stop(1, 1);
    bros_refresh_buttons(1);

    /* the squash actions are Mario's when the front bro is Mario, else Luigi's */
    if (front->index == 0)
    {
        back->button->actionSet = front->button->actionSet = ACTIONS_SQUASH_MARIO;
        back->action = front->action = BRO_SQUASH_MARIO_SWING;
    }
    else
    {
        back->button->actionSet = front->button->actionSet = ACTIONS_SQUASH_LUIGI;
        back->action = front->action = BRO_SQUASH_LUIGI_SWING;
    }

    /* both are busy; the bro behind jumps with his hammer */
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;
    back->shadowOnGround = 1;
    back->airborne = 1;
    back->onTileCorners = 1;
    maySwitch = 0;
    inAction = 1;

    back->state = OBJ_STATE_TURN_PLAY;
    back->set_sprite(back->index == 0 ? BRO_SPRITE_MARIO_HAMMER : BRO_SPRITE_LUIGI_HAMMER);
    back->jump_to_height((front->posZ + front->zOffset - (back->posZ + back->zOffset)) / ONE_PIXEL + 16,
                         BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    back->sprite->endMode = ANIM_HOLD_LAST;

    /* the hammer swing sound starts now */
    timer = 0;
    soundTimer = 30;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* One frame of it, for both bros' variants. */
void Room::bros_step_squash()
{
    /* the front one gets squashed: his size comes from the table, step by step */
    if ((back->action >= BRO_SQUASH_LUIGI_SWING && back->action <= BRO_SQUASH_LUIGI_RECOVER) ||
        (back->action >= BRO_SQUASH_MARIO_SWING && back->action <= BRO_SQUASH_MARIO_RECOVER))
    {
        u8 flatBro = front->index;
        s32 frames = SQUASH_FRAMES;
        SquashSize *sizes = gSquashLuigiSizes;

        if (flatBro == 0)
            sizes = gSquashMarioSizes;

        /* his own height is the reference for the squash */
        s32 ownHeight = LUIGI_HEIGHT;
        if (flatBro == 0)
            ownHeight = MARIO_HEIGHT;

        front->sprite->scaleX = sizes[timer].width << 4;
        front->sprite->scaleY = (sizes[timer].height << 8) / ownHeight;
        front->spriteOfsY = front->sprite->scaleY >= 0x100 ? 0 : -1;
        if (timer < frames)
            timer++;
    }

    switch (back->action)
    {
    case BRO_SQUASH_LUIGI_SWING:
    case BRO_SQUASH_MARIO_SWING:
        /* the hammer swing: the one behind jumps as he swings */
        back->step_jump();

        /* he stays above the height of the other one */
        if (!noCombos)
        {
            s32 frontZ;

            if (back->posZ + back->zOffset < (frontZ = front->posZ + front->zOffset))
                back->zOffset = frontZ - back->posZ;
        }

        /* the swing is over: a pause follows */
        if (!back->sprite->animDone)
            break;

        front->action++, back->action++;
        pauseTimer = 16;
        back->state = OBJ_STATE_STILL;
        back->sprite->endMode = ANIM_HOLD_LAST;
        break;

    case BRO_SQUASH_LUIGI_PAUSE:
    case BRO_SQUASH_MARIO_PAUSE:
        /* the pause ends: the next action starts */
        if (--pauseTimer == 0)
        {
            front->action++, back->action++;
            back->state = OBJ_STATE_STILL;
        }

        break;

    case BRO_SQUASH_LUIGI_LIFT:
    case BRO_SQUASH_MARIO_LIFT:
        /* the one behind lifts the other up, 4 pixels a frame */
        back->zOffset += 4 * ONE_PIXEL;

        /* at 18 pixels up, the next step starts */
        if ((pauseTimer += 4 * ONE_PIXEL) >= 18 * ONE_PIXEL)
        {
            front->action++, back->action++;
            back->state = OBJ_STATE_PLAY;
            back->sprite->animSpeed = 240;
        }

        break;

    case BRO_SQUASH_LUIGI_RECOVER:
    case BRO_SQUASH_MARIO_RECOVER:
        /* he falls back down once the hammer is up */
        if (back->state == OBJ_STATE_STILL)
        {
            back->step_jump();

            if (!noCombos)
            {
                s32 z = back->posZ;
                s32 frontZ;

                if (z + back->zOffset < (frontZ = front->posZ + front->zOffset))
                {
                    back->zOffset = frontZ - z;
                    back->jumpFrame = -1;
                }
            }
        }
        else if (back->sprite->frame == 0)
        {
            back->state = OBJ_STATE_STILL;
            back->set_sprite(back->index == 0 ? BRO_SPRITE_MARIO : BRO_SPRITE_LUIGI);
            back->shadowOnGround = 0;
            back->jump_at_speed(0, -1, -1);
            back->jumpStartZ = front->posZ;
        }

        /* the flattened one is back to full size */
        if (timer != SQUASH_FRAMES)
            break;
        if (back->jumpFrame != -1)
            break;

        /* the sizes are normal again, and both bros walk */
        front->action++, back->action++;
        back->shadowOnGround = 0;
        maySwitch = 1;

        front->sprite->scaleX = 0x100;
        front->sprite->scaleY = 0x100;
        front->spriteOfsY = 0;
        back->state = OBJ_STATE_TURN_WALK;
        front->state = OBJ_STATE_TURN_WALK;

        /* the sprites go back to Mario and Luigi by who is behind */
        if (back->index == 0)
        {
            back->set_sprite(BRO_SPRITE_MARIO);
            front->set_sprite(BRO_SPRITE_LUIGI);
        }
        else
        {
            back->set_sprite(BRO_SPRITE_LUIGI);
            front->set_sprite(BRO_SPRITE_MARIO);
        }

        timer = 8;
        break;

    case BRO_SQUASH_LUIGI_WAIT:
    case BRO_SQUASH_MARIO_WAIT:
        /* the wait ends: the front one turns and jumps */
        if (--timer == 0)
        {
            front->action++, back->action++;
            front->dir += 4;
            front->jump_at_speed(0x27A, DEFAULT_GRAVITY, -1);
            front->state = OBJ_STATE_PLAY;
        }

        break;

    case BRO_SQUASH_LUIGI_TURN:
    case BRO_SQUASH_MARIO_TURN:
    {
        /* the front one jumps while he turns around */
        front->step_jump();
        front->check_move_end();
        front->settle_on_floor(entries, false, false);
        s32 jumpFrame = front->jumpFrame;
        if (jumpFrame != -1)
            break;

        /* landed: he complains */
        front->action++, back->action++;
        front->set_sprite(front->index == 0 ? BRO_SPRITE_MARIO_COMPLAIN : BRO_SPRITE_LUIGI_COMPLAIN);
        timer = 60;
        play_sound(front->index == 0 ? SOUND_MARIO_COMPLAINS : SOUND_LUIGI_COMPLAINS, jumpFrame);
        break;
    }

    case BRO_SQUASH_LUIGI_COMPLAIN:
    case BRO_SQUASH_MARIO_COMPLAIN:
        /* the complaint is over: both walk again */
        if (--timer == 0)
        {
            back->state = front->state = OBJ_STATE_TURN_WALK;

            if (back->index == 0)
            {
                back->set_sprite(BRO_SPRITE_MARIO);
                front->set_sprite(BRO_SPRITE_LUIGI);
            }
            else
            {
                back->set_sprite(BRO_SPRITE_LUIGI);
                front->set_sprite(BRO_SPRITE_MARIO);
            }

            /* the one behind walks over to the other one */
            back->followsFloor = 0;

            if (!noCombos)
            {
                back->start_straight_move(MOVE_BY_SPEED, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL,
                                          front->posZ / ONE_PIXEL, back->moveSpeed);
            }

            front->action++, back->action++;
        }

        break;

    case BRO_SQUASH_LUIGI_BACK:
    case BRO_SQUASH_MARIO_BACK:
        /* the one behind is back on the floor, or not walking: both stand */
        if ((!bro_is_stuck(back) && (back->zOffset == 0 || back->standingOn != -1)) ||
            back->move_running() == 0)
        {
            if (back->move_running() == 1)
            {
                back->posX &= ~0xFF;
                back->posY &= ~0xFF;
            }

            back->end_move();
            back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;
            back->action = front->action = ACTION_STAND;
            back->joined = front->joined = 0;
            back->busy = front->busy = 0;
            back->airborne = 0;
            back->followsFloor = 1;
            back->onTileCorners = 0;

            inAction = 0;
            flying = 0;
            bros_line_up(0);
        }
        else
        {
            back->step_move(entries);
            back->check_move_end();
            back->settle_on_floor(entries, false, false);
        }

        break;
    }

    /* the sound of the flattening, every few frames */
    if (--soundTimer == 0)
        play_sound(SOUND_HAMMER_FLATTENS, -1);
}

/* ==========================================================================
 * Burn and zap: the charged hands
 * ========================================================================== */

/* The one behind charges his hand for longer: he burns or zaps the other. */
void Room::bros_start_burn()
{
    bros_stop(1, 1);
    bros_refresh_buttons(1);

    back->button->actionSet = front->button->actionSet = ACTIONS_BURN_LUIGI;
    back->action = front->action = BRO_BURN_LUIGI_CHARGE;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;
    back->airborne = 1;
    back->onTileCorners = 1;
    back->attach_glow(GLOW_BEHIND);

    timer = 0;
    maySwitch = 0;
    inAction = 1;
    front->state = OBJ_STATE_TURN_PLAY;
    front->set_sprite(BRO_SPRITE_LUIGI_GETS_BURNT);

    back->state = OBJ_STATE_TURN_PLAY;
    back->set_sprite(BRO_SPRITE_MARIO_HAND);
    front->animSpeed = front->sprite->animSpeed = 8;
    play_sound(SOUND_FIRE_CHARGE, -1);
}

/* The same with Mario behind. */
void Room::bros_start_zap()
{
    bros_stop(1, 1);
    bros_refresh_buttons(1);

    back->button->actionSet = front->button->actionSet = ACTIONS_ZAP_MARIO;
    back->action = front->action = BRO_ZAP_MARIO_CHARGE;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;
    back->airborne = 1;
    back->onTileCorners = 1;
    back->attach_glow(GLOW_BEHIND);

    timer = 0;
    maySwitch = 0;
    inAction = 1;
    front->state = OBJ_STATE_TURN_PLAY;
    front->set_sprite(BRO_SPRITE_MARIO_GETS_ZAPPED);

    back->state = OBJ_STATE_TURN_PLAY;
    back->set_sprite(BRO_SPRITE_LUIGI_HAND);
    play_sound(SOUND_THUNDER_CHARGE, -1);
}

/* One frame of it, for both bros' variants: charging until the button is let go, then what it does to the
 * other. */
void Room::bros_step_burn()
{
    s32 finished = 0;

    /* the room's objects and tiles stop both */
    bro_resolve_room_contacts(front);
    bro_resolve_room_contacts(back);

    switch (back->action)
    {
    case BRO_BURN_LUIGI_CHARGE:
    case BRO_ZAP_MARIO_CHARGE:
        /* the charge glow steps on, for the bro behind */
        if (timer < HAND_CHARGE_FRAMES)
        {
            const ComboGlowStep *step;

            timer++;
            s32 count = 4;

            if (back->action == BRO_BURN_LUIGI_CHARGE)
                step = gBurnChargeSteps;
            else
                step = gZapChargeSteps;

            for (s32 i = 0; i < count; i++, step++)
            {
                if (step->frame == timer)
                {
                    sprite_set_anim(back->attached, step->anim, 0, NULL, 0);
                    front->animSpeed = front->sprite->animSpeed = step->frontAnimSpeed;

                    if (timer == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(back->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE);
                        play_sound(back->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY, -1);
                    }
                }
            }
        }

        /* the button is held: the charge goes on */
        if (keys->held & back->button->key)
            break;

        /* let go too early: nothing is thrown */
        if (timer < HAND_CHARGE_FRAMES)
        {
            sound_stop_song(back->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE);
            finished = 1;
        }
        else
        {
            sound_stop_song(back->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY);
            back->action++, front->action++;
            back->sync_facing(1);
            back->sprite->endMode = ANIM_HOLD_LAST;
            play_sound(back->index == 0 ? SOUND_FIRE_THROW : SOUND_THUNDER_THROW, -1);
        }

        break;

    case BRO_BURN_LUIGI_THROW:
    case BRO_ZAP_MARIO_THROW:
        /* the throw is done: the flame is shown */
        if (back->sprite->animDone)
        {
            back->state = OBJ_STATE_STILL;
            back->action++, front->action++;
            sprite_set_anim(back->attached, GLOW_THROWN, 0, NULL, 0);
            back->attached->endMode = ANIM_HOLD_LAST;
        }

        break;

    case BRO_BURN_LUIGI_FLAME:
    case BRO_ZAP_MARIO_FLAME:
        /* the flame is over: the one in front is burnt or zapped */
        if (back->attached->anim != GLOW_THROWN || !back->attached->animDone)
            break;

        front->action++, back->action++;
        front->set_sprite(front->index == 0 ? BRO_SPRITE_MARIO_ZAPPED : BRO_SPRITE_LUIGI_BURNS);
        sprite_delist(back->attached);

        front->animSpeed = front->sprite->animSpeed = animSpeed;
        front->jump_at_speed(DEFAULT_JUMP_SPEED, DEFAULT_GRAVITY, -1);
        play_sound(front->index == 0 ? SOUND_MARIO_ZAPPED : SOUND_LUIGI_BURNT, -1);
        break;

    case BRO_BURN_LUIGI_JUMP:
    case BRO_ZAP_MARIO_JUMP:
        /* the one in front jumps as he is burnt or zapped */
        front->step_jump();
        front->check_move_end();
        front->settle_on_floor(entries, false, false);

        /* landed: both turn back to their sprites */
        if (front->jumpFrame == -1)
        {
            front->action++, back->action++;
            back->state = OBJ_STATE_TURN_WALK;
            front->state = OBJ_STATE_TURN_WALK;

            if (front->index == 0)
            {
                front->set_sprite(BRO_SPRITE_MARIO);
                back->set_sprite(BRO_SPRITE_LUIGI);
            }
            else
            {
                front->set_sprite(BRO_SPRITE_LUIGI);
                back->set_sprite(BRO_SPRITE_MARIO);
            }

            timer = 8;
        }

        break;

    case BRO_BURN_LUIGI_WAIT:
    case BRO_ZAP_MARIO_WAIT:
        /* the wait ends: the front one turns and jumps */
        if (--timer == 0)
        {
            front->dir += 4;
            front->jump_at_speed(0x27A, DEFAULT_GRAVITY, -1);
            front->state = OBJ_STATE_PLAY;
            front->action++, back->action++;
        }

        break;

    case BRO_BURN_LUIGI_TURN:
    case BRO_ZAP_MARIO_TURN:
        /* the front one jumps while he turns */
        front->step_jump();
        front->check_move_end();
        front->settle_on_floor(entries, false, false);

        if (front->jumpFrame == -1)
        {
            /* landed: he complains */
            front->set_sprite(front->index == 0 ? BRO_SPRITE_MARIO_COMPLAIN : BRO_SPRITE_LUIGI_COMPLAIN);
            front->action++, back->action++;
            timer = 60;
            sound_stop_song(back->index == 0 ? SOUND_FIRE_THROW : SOUND_THUNDER_THROW);
            play_sound(front->index == 0 ? SOUND_MARIO_COMPLAINS : SOUND_LUIGI_COMPLAINS, -1);
        }

        break;

    case BRO_BURN_LUIGI_COMPLAIN:
    case BRO_ZAP_MARIO_COMPLAIN:
        /* the complaint lasts 60 frames, then it is finished */
        if (--timer == 0)
            finished = 1;

        break;

    case BRO_BURN_LUIGI_BACK:
    case BRO_ZAP_MARIO_BACK:
        /* the one behind walks back, or stands when he is there */
        if ((!bro_is_stuck(back) && (back->zOffset == 0 || back->standingOn != -1)) ||
            back->move_running() == 0)
        {
            if (back->move_running() == 1)
            {
                back->posX &= ~0xFF;
                back->posY &= ~0xFF;
            }

            back->end_move();
            back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;
            back->action = front->action = ACTION_STAND;
            back->joined = front->joined = 0;
            back->busy = front->busy = 0;

            back->airborne = 0;
            back->followsFloor = 1;
            back->onTileCorners = 0;
            flying = 0;
            bros_line_up(0);
        }
        else
        {
            back->step_move(entries);
            back->check_move_end();
            back->settle_on_floor(entries, false, false);
        }

        break;
    }

    /* the technique is finished: both go back to walking */
    if (finished)
    {
        maySwitch = 1;
        inAction = 0;

        if (front->index == 0)
            front->action = back->action = BRO_ZAP_MARIO_BACK;
        else
            front->action = back->action = BRO_BURN_LUIGI_BACK;

        back->state = OBJ_STATE_TURN_WALK;
        front->state = OBJ_STATE_TURN_WALK;

        if (front->index == 0)
        {
            front->set_sprite(BRO_SPRITE_MARIO);
            back->set_sprite(BRO_SPRITE_LUIGI);
        }
        else
        {
            front->set_sprite(BRO_SPRITE_LUIGI);
            back->set_sprite(BRO_SPRITE_MARIO);
        }

        sprite_delist(back->attached);
        front->animSpeed = front->sprite->animSpeed = animSpeed;
        back->followsFloor = 0;

        /* the one behind walks to the front one, unless combos are off */
        if (!noCombos)
            back->start_straight_move(MOVE_BY_SPEED, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL,
                                      front->posZ / ONE_PIXEL, walkSpeed);
    }
}

/* ==========================================================================
 * A hand technique they do not know yet
 * ========================================================================== */

/* A hand technique the bros do not know yet: they touch each other, and nothing happens. */
void Room::bros_start_hand_no_effect()
{
    bros_stop(1, 1);
    bros_refresh_buttons(1);

    if (front->index == 0)
    {
        back->action = front->action = BRO_MINI_HAND_CHARGE;
    }
    else
    {
        back->action = front->action = BRO_BARREL_HAND_CHARGE;
    }

    back->busy = front->busy = 1;
    back->joined = front->joined = 1;
    back->airborne = 1;
    back->onTileCorners = 1;
    back->attach_glow(GLOW_BEHIND);

    timer = 0;
    inAction = 1;
    flying = 1;
    front->dir = back->dir;

    back->state = OBJ_STATE_TURN_PLAY;
    back->set_sprite(front->index == 0 ? BRO_SPRITE_LUIGI_HAND : BRO_SPRITE_MARIO_HAND);
    play_sound(back->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE, -1);
}

/* One frame of it, for both bros' variants. */
void Room::bros_step_hand_no_effect()
{
    switch (back->action)
    {
    case BRO_BARREL_HAND_CHARGE:
    case BRO_MINI_HAND_CHARGE:
        if (timer < HAND_CHARGE_FRAMES)
        {
            const ComboGlowStep *step;

            timer++;
            s32 count = 4;

            if (back->action == BRO_BURN_LUIGI_CHARGE)
                step = gIdleBurnChargeSteps;
            else
                step = gIdleHandChargeSteps;

            for (s32 i = 0; i < count; i++, step++)
            {
                if (step->frame == timer)
                {
                    sprite_set_anim(back->attached, step->anim, 0, NULL, 0);
                    front->animSpeed = front->sprite->animSpeed = step->frontAnimSpeed;

                    if (timer == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(back->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE);
                        play_sound(back->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY, -1);
                    }
                }
            }
        }

        /* the button is held: the charge goes on */
        if (keys->held & back->button->key)
            break;

        /* let go too early: the hand goes away, and the one behind walks back */
        if (timer < HAND_CHARGE_FRAMES)
        {
            sound_stop_song(back->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE);
            sprite_delist(back->attached);
            back->state = OBJ_STATE_TURN_WALK;
            back->set_sprite(front->index == 0 ? BRO_SPRITE_LUIGI : BRO_SPRITE_MARIO);
            back->followsFloor = 0;
            back->start_straight_move(MOVE_BY_SPEED, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL,
                                      front->posZ / ONE_PIXEL, back->moveSpeed);

            /* to the last step */
            back->action += 3;
            front->action += 3;
        }
        else
        {
            /* fully charged: the hand throws */
            sound_stop_song(back->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY);
            back->action++, front->action++;
            back->sync_facing(1);
            back->sprite->endMode = ANIM_HOLD_LAST;
            play_sound(back->index == 0 ? SOUND_FIRE_THROW : SOUND_THUNDER_THROW, -1);
        }

        break;

    case BRO_BARREL_HAND_THROW:
    case BRO_MINI_HAND_THROW:
        /* the throw is done: the flame shows, for 40 frames */
        if (back->sprite->animDone)
        {
            timer = 40;
            back->state = OBJ_STATE_STILL;
            back->action++, front->action++;
            sprite_set_anim(back->attached, GLOW_THROWN, 0, NULL, 0);
            back->attached->endMode = ANIM_HOLD_LAST;
        }

        break;

    case BRO_BARREL_HAND_FLAME:
    case BRO_MINI_HAND_FLAME:
        /* the flame fades out after it was thrown */
        if (back->attached->anim == GLOW_THROWN && back->attached->animDone)
            sprite_set_anim(back->attached, GLOW_OUT, 0, NULL, 0);

        /* the flame is over: the one behind walks back to the front one */
        if (timer != 0 && --timer == 0)
        {
            sprite_delist(back->attached);
            back->state = OBJ_STATE_TURN_WALK;
            back->set_sprite(front->index == 0 ? BRO_SPRITE_LUIGI : BRO_SPRITE_MARIO);
            back->start_straight_move(MOVE_BY_SPEED, 0, front->posX / ONE_PIXEL, front->posY / ONE_PIXEL, 0,
                                      back->moveSpeed);
            back->action++, front->action++;
            sound_stop_song(back->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE);
        }

        break;

    case BRO_BARREL_HAND_BACK:
    case BRO_MINI_HAND_BACK:
        /* he is back on the floor, or not walking: both stand */
        if ((!bro_is_stuck(back) && (back->zOffset == 0 || back->standingOn != -1)) ||
            back->move_running() == 0)
        {
            if (back->move_running() == 1)
            {
                back->posX &= ~0xFF;
                back->posY &= ~0xFF;
            }

            back->end_move();
            back->action = front->action = ACTION_STAND;
            back->busy = front->busy = 0;
            back->joined = front->joined = 0;
            back->airborne = 0;
            back->followsFloor = 1;
            back->onTileCorners = 0;

            inAction = 0;
            flying = 0;
            bros_line_up(0);
        }
        else
        {
            back->step_move(entries);
            back->check_move_end();
            back->settle_on_floor(entries, false, false);
        }

        break;
    }
}

/* ==========================================================================
 * Surfing on the boards
 * ========================================================================== */

/* The bros get onto their surfboards. */
void Room::bros_start_surf()
{
    bros_stop(1, 1);
    back->button->actionSet = front->button->actionSet = ACTIONS_SURF;
    back->action = front->action = BRO_SURF_SET_OUT;
    back->joined = front->joined = 1;
    back->state = front->state = OBJ_STATE_PLAY;
    back->set_sprite(BRO_SPRITE_MARIO_BOARDS);
    front->set_sprite(BRO_SPRITE_LUIGI_BOARD_FALLS);

    back->restart_anim(1, 1, -1);
    front->restart_anim(1, 2, -1);
    back->stoppedByTiles = front->stoppedByTiles = 0;

    front->speedX = SURF_START_SPEED;
    front->speedY = 0;
    front->cellX = front->cellY = back->cellX = back->cellY = -1;
    back->depthLayer = DEPTH_LAYER_USUAL;

    timer = 0;
    turned = 0;
    turnSpeed = 0;
    turnAngle = 0;
    braking = 0;
    drawnInFront = 2;
    pairMove = PAIR_MOVE_SURF;
    play_sound(SOUND_SURF_BOARD, -1);
}

/* The bros wait on their boards for the start; the buttons are put away. */
void Room::bros_ready_surf()
{
    together = 1;
    bros_stop(1, 1);
    bros_refresh_buttons(3);
    back->button->actionSet = front->button->actionSet = ACTIONS_SURF_READY;
    back->action = front->action = BRO_SURF_READY;
    back->joined = front->joined = 1;

    /* The button of the one in front goes back to the jump until the technique is over; then it does again
     * what it did before. */
    front->button->savedPos[0] = front->button->listPos[0];
    front->button->listPos[0] = 0;

    back->button->savedPosB[1] = back->button->listPos[1];
    back->button->listPos[1] = 0;
    maySwitch = 0;
    drawnInFront = 2;
    pairMove = PAIR_MOVE_SURF;
}

/* The whirlpool they touch pulls the bros in. */
void Room::bros_surf_into_whirlpool(u8 leavesRoom)
{
    back->action = front->action = BRO_SURF_TO_WHIRLPOOL;
    FieldObj *whirlpool = entries[front->contactIndex];
    front->start_straight_move(MOVE_BY_SPEED, 0, whirlpool->posX / ONE_PIXEL, whirlpool->posY / ONE_PIXEL, 0,
                               2 * ONE_PIXEL);
    leavesByWhirlpool = leavesRoom;
    inAction = 1;
}

/* The bros get off their boards and walk again. */
void Room::bros_end_surf()
{
    together = 0;
    back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;
    back->action = front->action = ACTION_STAND;
    back->busy = front->busy = 0;
    back->joined = front->joined = 0;
    back->blockedByOpenTop = front->blockedByOpenTop = 1;
    back->airborne = front->airborne = 0;

    front->walkSpeed = front->moveSpeed = walkSpeed;
    maySwitch = 1;
    back->state = OBJ_STATE_TURN_WALK;
    front->state = OBJ_STATE_TURN_WALK;

    drawnInFront = 0;
    pairMove = PAIR_MOVE_NONE;
    front->button->listPos[0] = front->button->savedPos[0];
    front->button->savedPos[0] = -1;

    back->button->listPos[1] = back->button->savedPosB[1];
    back->button->savedPosB[1] = -1;
    back->set_sprite(BRO_SPRITE_MARIO);
    front->set_sprite(BRO_SPRITE_LUIGI);
    bros_join(1);
}

/* ==========================================================================
 * Surfing: one frame of the board and the shore
 * ========================================================================== */

/* One frame of surfing (BRO_SURF and on). */
void Room::bros_step_surf()
{
    /* waiting on the boards: a jump turns the one behind to the board */
    if (back->button->actionSet == ACTIONS_SURF_READY)
    {
        if (back->jumpFrame >= 0)
            back->sync_facing(1);
    }
    else
    {
        /* they come in from the edge of the map */
        if (phase != ROOM_IDLE && entering)
        {
            front->stoppedByTiles = 0;
            front->step_move(entries);
            front->check_move_end();

            entering = front->move_running();
            if (entering == 0)
            {
                front->stoppedByTiles = 1;
                front->followsFloor = 1;
                front->airborne = 0;
                back->hasShadow = front->hasShadow = 1;
            }
        }

        /* the surf goes on from play on */
        if (phase >= ROOM_PLAY)
        {
            s32 distance;
            u8 heading;
            s32 y;
            s32 x;
            WhirlpoolExit *way;

            switch (back->action)
            {
            case BRO_SURF_SET_OUT:
                /* the bros sail on, until 32 pixels of the way are done */
                front->step_motion(entries);
                timer += front->speedX;
                if (timer < 32 * ONE_PIXEL)
                    break;

                /* they stop sailing and lie down on the board, in the air */
                back->stoppedByTiles = front->stoppedByTiles = 1;
                back->airborne = front->airborne = 1;
                back->blockedByOpenTop = front->blockedByOpenTop = 0;
                front->moveSpeed = front->walkSpeed = 0;

                back->action = front->action = BRO_SURF_LIE_DOWN;
                back->sync_facing(1);
                back->sprite->endMode = ANIM_HOLD_LAST;
                timer = 0;
                break;

            case BRO_SURF_LIE_DOWN:
                /* when the lie down is over, they push off */
                if (!front->sprite->animDone)
                    break;

                back->action = front->action = BRO_SURF_PUSH_OFF;
                back->sync_facing(1);
                back->sprite->endMode = ANIM_HOLD_LAST;
                play_sound(SOUND_SURF_PUSH_OFF, -1);
                break;

            case BRO_SURF_PUSH_OFF:
                /* the push off is over: Mario on his surfboard, Luigi on the board */
                if (!front->sprite->animDone)
                    break;

                back->set_sprite(BRO_SPRITE_MARIO_SURF);
                front->set_sprite(BRO_SPRITE_LUIGI_BOARD);
                back->airborne = front->airborne = 0;
                back->action = front->action = BRO_SURF;

                /* fall through */

            case BRO_SURF:
                /* in play: the front button jumps, and the other buttons buzz */
                if (phase == ROOM_PLAY)
                {
                    /* the jump is lower while they brake */
                    if (front->zOffset == 0 && test_keys(KEYS_FRONT_BUTTON))
                    {
                        if (braking)
                        {
                            front->jump_at_speed(0x200, 0x3F, front->moveSpeed);
                            lowJump = 1;
                        }
                        else
                        {
                            front->jump_at_speed(0x3F8, 0x3F, front->moveSpeed);
                            lowJump = 0;
                        }

                        play_sound(SOUND_BRO_JUMP, -1);
                    }

                    if (test_keys(KEYS_CHANGE_PLACES) || test_keys(KEYS_BACK_BUTTON))
                        play_buzzer();
                }

                /* a jump: the bros rise */
                if (front->jumpFrame != -1)
                    (back->action = front->action = BRO_SURF_RISE);

                /* fall through */

            case BRO_SURF_RISE:
            case BRO_SURF_FALL:
            case BRO_SURF_SPLASH:
                /* the splash slows the board */
                if (back->action == BRO_SURF_SPLASH)
                {
                    /* most if the board has turned in the air */
                    s32 speed = front->moveSpeed;
                    s32 slowed;

                    if (front->dir == (front->heading >> 5))
                        slowed = speed - 12;
                    else
                        slowed = speed - 128;

                    front->moveSpeed = slowed;
                    if (front->moveSpeed < 0)
                        front->moveSpeed = 0;
                }

                /* the timer counts down; the pad turns the board only when it is zero */
                if (timer > 0)
                    timer--;

                /* in play, the pad turns and brakes the board */
                if (phase == ROOM_PLAY && !front->moveMode && !front->jumpRuns)
                {
                    /* the pad turns the board, in the air to any direction */
                    if (timer == 0 && front->moveSpeed > SURF_MIN_TURN_SPEED)
                    {
                        /* on the water the pad turns the board by the course's angles */
                        if (front->action == BRO_SURF)
                        {
                            u16 *row = &gSurfTurnKeys[front->dir * 4];
                            s32 j;

                            for (j = 0; j < 4; j++, row++)
                            {
                                if ((keys->held & DPAD_ANY) == *row)
                                {
                                    front->dir -= gSurfTurnAngles[j] / -32;
                                    break;
                                }
                            }
                        }
                        else if (front->action >= BRO_SURF_RISE && front->action <= BRO_SURF_FALL)
                        {
                            u8 heading = *(gDpadHeadingTable + ((keys->held & DPAD_ANY) >> 4));

                            if (heading != NO_HEADING)
                                front->dir = heading >> 5;
                        }
                    }

                    /* the board faces its direction, unless a turn in the course is on */
                    if (front->action == BRO_SURF && turnAngle == 0)
                        front->heading = front->dir << 5;

                    /* back on the pad brakes */
                    braking = 0;

                    /* a pad direction set for braking slows the board */
                    if (front->moveSpeed >= ONE_PIXEL && turnAngle == 0)
                    {
                        u16 *row = &gSurfBrakeKeys[front->dir * 3];
                        s32 j;

                        for (j = 0; j < 3; j++, row++)
                        {
                            if ((keys->held & DPAD_ANY) == *row)
                            {
                                braking = 1;
                                front->moveSpeed -= SURF_BRAKE;
                                if (front->moveSpeed < ONE_PIXEL)
                                    front->moveSpeed = ONE_PIXEL;

                                break;
                            }
                        }
                    }

                    /* not braking: the board speeds up, up to the maximum */
                    if (front->action == BRO_SURF && !braking)
                    {
                        front->moveSpeed += SURF_ACCEL;
                        if (front->moveSpeed > SURF_MAX_SPEED)
                            front->moveSpeed = SURF_MAX_SPEED;
                    }
                }

                /* a turn in the course goes on by itself */
                if (turnAngle != 0)
                {
                    turnSpeed = arc_tan2(front->moveSpeed, 29);
                    if (turnAngle < 0)
                        turnSpeed = -turnSpeed;

                    s32 oldTurn = turned;
                    turned += turnSpeed;
                    front->heading = turnFrom + turned / 256;

                    if (turnAngle > 0)
                    {
                        if (oldTurn < TURN_SHOWS_FIRST)
                        {
                            if (turned >= TURN_SHOWS_FIRST)
                                front->dir = turnFrom / 32 + 1;
                        }
                        else if (oldTurn < TURN_SHOWS_SECOND && turned >= TURN_SHOWS_SECOND)
                        {
                            front->dir = turnFrom / 32 + 2;
                        }
                    }
                    else if (oldTurn > -TURN_SHOWS_FIRST)
                    {
                        if (turned <= -TURN_SHOWS_FIRST)
                            front->dir = turnFrom / 32 - 1;
                    }
                    else if (oldTurn > -TURN_SHOWS_SECOND && turned <= -TURN_SHOWS_SECOND)
                    {
                        front->dir = turnFrom / 32 - 2;
                    }

                    if ((turnAngle > 0 && (turnAngle << 8) <= turned) ||
                        (turnAngle < 0 && (turnAngle << 8) >= turned))
                    {
                        front->heading = turnFrom + turnAngle;
                        front->dir = front->heading >> 5;
                        turnAngle = 0;
                        turnSpeed = 0;
                        turned = 0;
                    }
                }

                /* the speed is the board's speed in its heading */
                front->speedX = front->moveSpeed * gSineTable[front->heading] / SINE_ONE;
                front->speedY = -front->moveSpeed * gCosineTable[front->heading] / SINE_ONE;
                front->step_motion(entries);

                switch (back->action)
                {
                case BRO_SURF_RISE:
                    /* the jump goes down: the board falls */
                    if (front->speedZ < 0)
                        (back->action = front->action = BRO_SURF_FALL);

                    break;

                case BRO_SURF_FALL:
                    /* on the water: a splash, or a rise when the jump goes up */
                    if (front->jumpFrame == -1)
                    {
                        back->action = front->action = BRO_SURF_SPLASH;
                        play_sound(SOUND_SPLASH, -1);
                    }
                    else if (front->speedZ > 0)
                    {
                        back->action = front->action = BRO_SURF_RISE;
                    }

                    break;

                case BRO_SURF_SPLASH:
                    /* when the splash is done the board is surfing again */
                    if (front->sprite->animDone)
                        (back->action = front->action = BRO_SURF);
                    else if (front->speedZ > 0)
                        (back->action = front->action = BRO_SURF_RISE);

                    break;
                }

                /* nothing changed: no new animation */
                if (front->action == front->prev.action && front->dir == front->prev.dir)
                {
                    break;
                }

                front->sync_facing(1);
                back->sync_facing(1);
                if (front->action != BRO_SURF_SPLASH)
                    break;

                front->sprite->endMode = ANIM_HOLD_LAST;
                back->sprite->endMode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_TO_WHIRLPOOL:
                /* the bros are pulled to the whirlpool, then it turns them for 60 frames */
                front->step_move(entries);
                if (front->move_running())
                    break;

                timer = 60;
                back->action = front->action = BRO_SURF_WHIRL;
                break;

            case BRO_SURF_WHIRL:
                /* the whirlpool turns the board every other frame */
                if (timer % 2 == 0)
                    front->dir += 1;
                if (timer > 0)
                    timer--;
                if (timer != 0)
                    break;

                /* the whirlpool takes them down: the sink sprites */
                back->action = front->action = BRO_SURF_SINK;
                back->set_sprite(BRO_SPRITE_MARIO_SINK);
                front->set_sprite(BRO_SPRITE_LUIGI_BOARD_SINKS);
                back->restart_anim(1, -1, -1);
                front->restart_anim(1, -1, -1);

                back->sprite->endMode = ANIM_HOLD_LAST;
                front->sprite->endMode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_SINK:
                /* the sinking is done: the sprites go away */
                if (front->sprite->animDone)
                {
                    front->set_visible(0);
                    front->set_active(0);
                }

                if (back->sprite->animDone)
                {
                    back->set_visible(0);
                    back->set_active(0);
                }

                /* both gone: the bros leave by the whirlpool, if it takes them out */
                if (front->visible || back->visible || !leavesByWhirlpool)
                    break;
                for (way = gWhirlpoolExits; way->room != room; way++)
                    ;

                /* the exit that belongs to this whirlpool is set */
                exit = &way->exit;
                bros_end_surf();
                start_fade(FADE_OUT, 16, RGB_BLACK, ALL_PALETTES, ALL_PALETTES);
                front->busy = 1;
                back->busy = 1;

                inAction = 0;
                phase = ROOM_CHANGE_ROOM_SURFING;
                break;

            case BRO_SURF_ASHORE:
                /* after 16 pixels they get slower */
                if (timer >= 16 * ONE_PIXEL)
                {
                    front->moveSpeed -= 8;
                    if (front->moveSpeed <= 7)
                        front->moveSpeed = 8;

                    front->speedX = front->moveSpeed * gSineTable[front->heading] / SINE_ONE;
                    front->speedY = -front->moveSpeed * gCosineTable[front->heading] / SINE_ONE;
                }

                /* they move on; after 80 pixels they jump ashore */
                timer += front->moveSpeed;
                front->step_motion(entries);

                /* after 80 pixels Mario jumps ashore */
                if (timer >= 80 * ONE_PIXEL)
                {
                    back->blockedByOpenTop = front->blockedByOpenTop = 1;
                    back->airborne = front->airborne = 0;
                    front->state = OBJ_STATE_TURN_WALK;

                    back->set_sprite(BRO_SPRITE_MARIO);
                    back->start_straight_move(MOVE_BY_FRAMES, 1,
                                              -(gSineTable[front->heading] * 24) / SINE_ONE,
                                              gCosineTable[front->heading] * 24 / SINE_ONE, 0, 25);
                    back->start_jump(1, 32);
                    back->action = front->action = BRO_SURF_OFF_UP;
                    back->sync_facing(1);
                    play_sound(SOUND_BRO_JUMP, -1);
                }

                break;

            case BRO_SURF_OFF_UP:
                /* Mario comes down from the jump */
                if (back->speedZ < 0)
                {
                    back->action = front->action = BRO_SURF_OFF_DOWN;
                    back->sync_facing(1);
                }

                /* fall through */

            case BRO_SURF_OFF_DOWN:
                back->step_move(entries);
                back->check_move_end();
                back->settle_on_floor(entries, false, false);
                if (back->jumpFrame != -1)
                    break;

                /* Mario has landed; Luigi lifts his head next */
                back->end_move();
                back->heading = back->dir << 5;
                back->state = OBJ_STATE_TURN_WALK;
                front->state = OBJ_STATE_PLAY;

                back->action = front->action = BRO_SURF_LIFT_HEAD;
                front->sync_facing(1);
                front->sprite->endMode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_LIFT_HEAD:
                if (!front->sprite->animDone)
                    break;

                /* the head is lifted: Mario gets up on his board */
                back->state = OBJ_STATE_PLAY;
                front->state = OBJ_STATE_STILL;

                back->action = front->action = BRO_SURF_PULL_UP;
                back->set_sprite(BRO_SPRITE_MARIO_SURF);
                back->sync_facing(1);
                back->sprite->endMode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_PULL_UP:
                if (!back->sprite->animDone)
                    break;

                /* Mario is pulled up; next the two shake the water off */
                back->state = OBJ_STATE_PLAY;
                front->state = OBJ_STATE_PLAY;

                back->action = front->action = BRO_SURF_SHAKE_OFF;
                back->sync_facing(1);
                front->sync_facing(1);
                front->sprite->endMode = ANIM_HOLD_LAST;
                play_sound(SOUND_SWIM, -1);
                break;

            case BRO_SURF_SHAKE_OFF:
                if (!front->sprite->animDone)
                    break;

                /* both walk again; Luigi turns round */
                back->state = OBJ_STATE_TURN_WALK;
                front->state = OBJ_STATE_TURN_WALK;
                front->dir += 4;
                front->heading = front->dir << 5;

                back->set_sprite(BRO_SPRITE_MARIO);
                front->set_sprite(BRO_SPRITE_LUIGI);
                sound_stop_song(SOUND_SWIM);

                /* Mario goes to his place behind Luigi */
                x = front->posX;
                y = front->posY;
                heading = (front->dir ^ 4) << 5;
                distance = followDistance;
                x += gSineTable[heading] * distance / SINE_ONE;
                y -= gCosineTable[heading] * distance / SINE_ONE;
                back->start_straight_move(MOVE_BY_SPEED, 0, x / ONE_PIXEL, y / ONE_PIXEL, 0, back->moveSpeed);
                back->moveStopsAtObjs = back->moveStopsAtTiles = 1;

                front->busy = 1;
                front->speedX = front->speedY = 0;
                back->action = front->action = BRO_SURF_BACK;
                break;

            case BRO_SURF_BACK:
                /* Mario walks to his place behind Luigi; then the surf ends */
                back->step_move(entries);
                back->check_move_end();
                if (back->move_running())
                    break;

                back->end_move();
                bros_end_surf();
                return;

            case BRO_SURF_STOP:
            default:
                break;
            }
        }

        if ((phase <= ROOM_PLAY || phase == ROOM_CHANGE_ROOM || phase == ROOM_MENU) && !entering &&
            back->action > BRO_SURF_PUSH_OFF && back->action <= BRO_SURF_SPLASH)
        {
            /* the shore stops the board also in the air. Where it slopes up on the whole width in front
             * of them, they slide onto the land; anywhere else they nearly stop. */
            s32 zOffset = front->zOffset;

            front->zOffset = 0;
            u8 stoppedSides = front->stop_at_tiles();
            front->zOffset = zOffset;

            if (back->action == BRO_SURF && stoppedSides != 0)
            {
                /* only straight up, left or right can reach land */
                if (!(front->dir & 1))
                {
                    if (stoppedSides & (1 << (front->dir >> 1)))
                    {
                        s32 reachesLand;

                        /* the tiles ahead must all be surf slopes that rise onto the land */
                        if (front->dir == DIR8_UP || front->dir == DIR8_LEFT || front->dir == DIR8_RIGHT)
                        {
                            s32 tileX =
                                front->posX +
                                (front->dir == DIR8_RIGHT ? front->tileBoxWidth : -front->tileBoxWidth) / 2;
                            s32 tileY = front->posY + front->boxOfsY - front->tileBoxDepth;

                            switch (front->dir)
                            {
                            case DIR8_UP:
                                tileY -= ONE_PIXEL;
                                break;
                            case DIR8_LEFT:
                                tileX -= ONE_PIXEL;
                                break;
                            case DIR8_RIGHT:
                                tileX += ONE_PIXEL;
                                break;
                            }

                            /* the check goes over two tiles ahead */
                            reachesLand = true;
                            tileX = (tileX + ONE_PIXEL - 1) & ~0xFF;
                            tileY = (tileY + ONE_PIXEL - 1) & ~0xFF;

                            for (s32 i = 2; i != 0; i--)
                            {
                                MapTile *tile = map->tile_at(tileX / ONE_CELL, tileY / ONE_CELL);

                                if (tile->kind != TILE_KIND_SURF_SLOPE ||
                                    (front->dir == DIR8_UP && tile->floorSlope != TILE_RISES_BACK) ||
                                    (front->dir == DIR8_LEFT && tile->floorSlope != TILE_RISES_LEFT) ||
                                    (front->dir == DIR8_RIGHT && tile->floorSlope != TILE_RISES_RIGHT))
                                {
                                    reachesLand = false;
                                    break;
                                }

                                if (front->dir == DIR8_UP)
                                    tileX += front->tileBoxWidth;
                                else
                                    tileY += front->tileBoxDepth;
                            }
                        }
                        else
                        {
                            reachesLand = false;
                        }

                        /* reaches land: they slide ashore, at a set speed */
                        if (reachesLand)
                        {
                            timer = 0;
                            front->heading = front->dir << 5;
                            front->speedX = gSineTable[front->heading] * SURF_ASHORE_SPEED / SINE_ONE;
                            front->speedY = -(gCosineTable[front->heading] * SURF_ASHORE_SPEED) / SINE_ONE;
                            front->walkSpeed = front->moveSpeed = SURF_ASHORE_SPEED;

                            back->action = front->action = BRO_SURF_ASHORE;
                            back->sync_facing(1);
                            front->sync_facing(1);
                            play_sound(SOUND_SURF_ASHORE, -1);
                        }
                        else
                        {
                            front->moveSpeed = SURF_ACCEL;
                        }
                    }
                    else
                    {
                        front->moveSpeed = SURF_ACCEL;
                    }
                }
                else
                {
                    front->moveSpeed = SURF_ACCEL;
                }
            }

            /* the board is never under the floor */
            if (front->zOffset < 0)
                front->zOffset = 0;
            if (front->action == BRO_SURF)
                bro_check_exit(front, true, true, true);
        }

        /* Mario is put on Luigi's spot and heading */
        if (back->action <= BRO_SURF_ASHORE)
        {
            back->posX = front->posX;
            back->posY = front->posY;
            back->posZ = front->posZ;
            back->zOffset = front->zOffset;
            back->dir = front->dir;
            back->heading = front->heading;
        }
    }

    /* both end their moves */
    front->check_move_end();
    back->check_move_end();
}
