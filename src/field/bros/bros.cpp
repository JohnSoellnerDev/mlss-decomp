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
#include "math/motion.h"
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

extern void *gBroActionLists[];

static void bro_set_speed(struct Bro *sub, s32 speed)
{
    sub->savedMoveSpeed = speed;
    sub->moveSpeed = speed;
    sub->walkSpeed = speed;
}

#define WATER_FALL_SPEED -FIXED(2)

extern const u8 gDirSideMasks[];
extern u8 gAngleDirTable[];
extern const struct GlowStep gHandChargeSteps[];
extern const u16 gButtonSwitchFlags[];
extern const u16 gButtonActionFlags[];
extern const u8 gButtonActionSounds[];
extern const u16 gHammerColors[];
extern const s8 gEnterRoomSpeeds[];

static void bro_set_swim_sprite(struct Bro *sub)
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

extern const s16 gFrontBroCorners[];
extern const u8 gButtonBlockMasks[];
#define HOP_STEPS 25

extern const s8 gHopCurveHeights[HOP_STEPS]; /* of the one below, frame by frame */

extern const u16 gSpitHammerHeights[];
extern const u16 gSpraySizes[]; /* how high the one behind stands, and how wide Mario gets, for each step */

#define SPRAY_STEPS 8

/* The object the bro touches */
extern u16 gBuryHammerHeights[];
extern const struct GlowStep gBarrelHandChargeSteps[];
extern u16 gShrinkHammerHeights[];
extern u16 gGrowHammerHeights[];
#define GROW_FRAMES 17

extern s8 gGrowWidths[GROW_FRAMES]; /* of Mario while he grows, frame by frame, in 16ths */
extern s8 gGrowHeights[];

extern struct ComboGlowStep gDashChargeSteps[];
extern u16 gDashSteerKeys[]; /* 3 for each direction: the pad may point there without slowing the bros down */

#define DASH_SPEED PIXELS(4)

/* How the dash goes on after a frame */
enum DashChange
{
    DASH_GOES_ON,
    DASH_SLOWS_DOWN,
    DASH_WALK_BACK, /* unused: ends it with the one behind walking up to the other */
    DASH_ENDS
};

extern struct GlowStep gSyncChargeSteps[];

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
    s8 width;
    s8 height;
} __attribute__((packed));

extern struct SquashSize gSquashLuigiSizes[];
extern struct SquashSize gSquashMarioSizes[];

#define SQUASH_FRAMES 0x30
#define MARIO_HEIGHT  32
#define LUIGI_HEIGHT  36

extern const struct ComboGlowStep gBurnChargeSteps[];
extern const struct ComboGlowStep gZapChargeSteps[];
extern const struct ComboGlowStep gIdleHandChargeSteps[];
extern const struct ComboGlowStep gIdleBurnChargeSteps[];

/* Speeds on the board, 8.8 pixels per frame */
#define SURF_START_SPEED FIXED(0.6)

#define SURF_MAX_SPEED      PIXELS(3)
#define SURF_ACCEL          FIXED(0.1)
#define SURF_BRAKE          12   /* down to one pixel per frame */
#define SURF_MIN_TURN_SPEED 0x18 /* slower the board does not turn */
#define SURF_ASHORE_SPEED   PIXELS(2)

/* How far a turn has come (8.8 of a heading) when the board shows the next direction */
#define TURN_SHOWS_FIRST 0x1555

#define TURN_SHOWS_SECOND 0x3555

/* Where the whirlpool of a room leads */
struct WhirlpoolExit
{
    u16 room; /* the one the whirlpool is in */
    u16 filler2;
    struct RoomExit exit;
};

extern s8 gSurfTurnAngles[];
extern u16 gSurfTurnKeys[];
extern u16 gSurfBrakeKeys[];
extern struct WhirlpoolExit gWhirlpoolExits[];
extern const u8 gButtonScriptValues[];

/* Gives each bro the jump on his button. */
void Room::init_buttons()
{
    s32 slot;

    MEM_FILL(0, buttons, sizeof buttons);

    for (slot = 0; slot < 2; slot++)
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

/* Puts both bros into the state `mode` (enum PairMove): their sprites, speeds, buttons and what they can
 * pass. PAIR_MOVE_NONE ends all of it; with `unstick` the one behind is put onto the other if he is stuck
 * there. */
void Room::bros_set_pair_move(u32 mode, u32 unstick)
{
    struct Bro *mario;
    struct Bro *luigi;
    u16 slots;
    u32 together;

    pairMove = mode;
    together = this->together;
    maySwitch = together ^ 1;
    inAction = 0;
    backApproaches = 0;
    front->drawnBelowAll = 0;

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

    waterShots = 0;
    bros_stop_hand_sounds();

    switch (mode)
    {
    case PAIR_MOVE_NONE:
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

        if (front->button->actionSet == ACTIONS_TALK || front->button->actionSet == ACTIONS_LOOK)
            front->button->nextActionSet = ACTIONS_NORMAL;
        else
            front->button->actionSet = ACTIONS_NORMAL;

        front->walkSpeed = front->moveSpeed = front->savedMoveSpeed = walkSpeed;

        front->joined = 0;
        front->busy = 0;
        front->passesHardFloor = 1;
        front->passesLedges = 1;
        front->airborne = 0;
        front->followsFloor = 1;

        front->set_sprite(front->index == 0 ? BRO_SPRITE_MARIO : BRO_SPRITE_LUIGI);
        front->sprite->scaleX = front->sprite->scaleY = FIXED(1);

        front->shadowOnGround = 0;
        front->spriteOfsY = 0;
        front->mini = 0;
        front->underground = 0;
        front->waterFilled = 0;
        front->inBarrel = 0;
        front->onlyMeetsBoards = 0;

        back->insideObj = 0;
        back->onTileCorners = 0;

        if (front->button->savedPos[0] != -1)
        {
            front->button->listPos[0] = front->button->savedPos[0];
            front->button->savedPos[0] = -1;
        }

        maySwitch = 1;
        resumesPairMove = 0;

        if (back->button->actionSet == ACTIONS_TALK || back->button->actionSet == ACTIONS_LOOK)
            back->button->nextActionSet = ACTIONS_NORMAL;
        else
            back->button->actionSet = ACTIONS_NORMAL;
        back->joined = 0;
        back->busy = 0;
        back->airborne = 0;
        back->followsFloor = 1;

        back->set_sprite(back->index == 0 ? BRO_SPRITE_MARIO : BRO_SPRITE_LUIGI);
        back->sprite->scaleX = back->sprite->scaleY = FIXED(1);

        back->shadowOnGround = 0;
        back->spriteOfsY = 0;
        back->onTileCorners = 0;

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

        back->mini = 0;
        back->underground = 0;
        back->waterFilled = 0;
        back->inBarrel = 0;
        back->onlyMeetsBoards = 0;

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
        bro_set_speed(mario, FIXED(1) >> underwater);
        mario->mini = 0;
        mario->waterFilled = 1;
        mario->set_sprite(BRO_SPRITE_MARIO_FULL);

        if (waterShots == 0)
            waterShots = 3;
        if (!this->together && leftBro == NO_BRO_LEFT)
            bros_join(0);
        if (mario->button->savedPos[0] == -1)
            mario->button->savedPos[0] = mario->button->listPos[0];

        mario->button->listPos[0] = 0;

        if (luigi->button->actionSet == ACTIONS_TALK || luigi->button->actionSet == ACTIONS_LOOK)
            luigi->button->nextActionSet = ACTIONS_WATER;
        else
            luigi->button->actionSet = ACTIONS_WATER;
        luigi->underground = 0;
        luigi->inBarrel = 0;
        luigi->onlyMeetsBoards = 0;

        if (this->together)
            bro_set_speed(luigi, FIXED(1) >> underwater);
        break;

    case PAIR_MOVE_MINI:
        if (mario->exhausted)
            mario->end_exhausted();

        if (mario->button->actionSet == ACTIONS_TALK || mario->button->actionSet == ACTIONS_LOOK)
            mario->button->nextActionSet = ACTIONS_MINI;
        else
            mario->button->actionSet = ACTIONS_MINI;
        bro_set_speed(mario, FIXED(2) >> underwater);
        mario->mini = 1;
        mario->waterFilled = 0;
        mario->set_sprite(BRO_SPRITE_MINI_MARIO);

        if (luigi->button->actionSet == ACTIONS_TALK || luigi->button->actionSet == ACTIONS_LOOK)
            luigi->button->nextActionSet = ACTIONS_MINI;
        else
            luigi->button->actionSet = ACTIONS_MINI;
        luigi->underground = 0;
        luigi->inBarrel = 0;
        luigi->onlyMeetsBoards = 0;

        if (this->together)
            bro_set_speed(luigi, FIXED(2) >> underwater);
        break;

    case PAIR_MOVE_UNDERGROUND:
        if (luigi->exhausted)
            luigi->end_exhausted();

        if (luigi->button->actionSet == ACTIONS_TALK || luigi->button->actionSet == ACTIONS_LOOK)
            luigi->button->nextActionSet = ACTIONS_UNDERGROUND;
        else
            luigi->button->actionSet = ACTIONS_UNDERGROUND;

        bro_set_speed(luigi, FIXED(1) >> underwater);
        luigi->set_sprite(BRO_SPRITE_LUIGI_BURIED);
        luigi->underground = 1;
        luigi->inBarrel = 0;
        luigi->airborne = 1;
        luigi->passesHardFloor = 0;
        luigi->passesLedges = 0;
        luigi->drawnBelowAll = 1;
        luigi->onlyMeetsBoards = 0;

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

        if (mario->button->actionSet == ACTIONS_TALK || mario->button->actionSet == ACTIONS_LOOK)
            mario->button->nextActionSet = ACTIONS_UNDERGROUND;
        else
            mario->button->actionSet = ACTIONS_UNDERGROUND;
        mario->mini = 0;
        mario->waterFilled = 0;

        if (this->together)
            bro_set_speed(mario, FIXED(1) >> underwater);
        break;

    case PAIR_MOVE_BARREL:
        if (luigi->exhausted)
            luigi->end_exhausted();

        if (luigi->button->actionSet == ACTIONS_TALK || luigi->button->actionSet == ACTIONS_LOOK)
            luigi->button->nextActionSet = ACTIONS_BARREL;
        else
            luigi->button->actionSet = ACTIONS_BARREL;

        bro_set_speed(luigi, FIXED(1) >> underwater);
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

        if (mario->button->actionSet == ACTIONS_TALK || mario->button->actionSet == ACTIONS_LOOK)
            mario->button->nextActionSet = ACTIONS_BARREL;
        else
            mario->button->actionSet = ACTIONS_BARREL;
        mario->mini = 0;
        mario->waterFilled = 0;

        if (this->together)
            bro_set_speed(mario, FIXED(1) >> underwater);
        break;
    }

    flying = 0;
    front->action = ACTION_STAND;
    front->state = OBJ_STATE_TURN_WALK;

    if (this->together || back->action > BRO_HAND_FLAME)
    {
        back->action = ACTION_STAND;
        back->state = OBJ_STATE_TURN_WALK;
    }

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

/* How much the stairs slow the bro behind down, so that he keeps up with the one in front. */
void Room::back_bro_update_slowdown()
{
    u8 facing;

    facing = back->heading >> 5;

    if (front->slowdown != 0)
    {
        if (front->slopeDir == SLOPE_RISES_BACK)
        {
            if (front->slowdown == 1)
            {
                if (back->slopeDir == SLOPE_RISES_BACK)
                {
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

/* One frame of the bros while they do nothing together: buttons, walking, following and what they touch. */
void Room::bros_step_walking()
{
    s32 locked;
    s32 i;
    s32 first;
    s32 hit;
    u8 fell;
    s32 link;
    struct FieldObj **entries;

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

    locked = entering != 0;

    if (phase != ROOM_IDLE)
    {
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

        for (i = 2, entries = this->entries; i < entryCount; i++)
            this->entries[i]->ride_platform(this->entries);

        step_contacts();
        step_entries();
        entries[0]->ride_platform(entries);
        entries[1]->ride_platform(entries);
    }

    if (underwater && !(front->moveMode || front->jumpRuns) && !(back->moveMode || back->jumpRuns))
    {
        if (front->action <= ACTION_WALK)
            front->maxZ = front->posZ + PIXELS(30);
        if (back->action <= ACTION_WALK)
            back->maxZ = back->posZ + PIXELS(30);

        if (front->action == BRO_SWIM && back->action == BRO_SWIM)
        {
            front->walkSpeed = FIXED(2);
            back->walkSpeed = FIXED(2);
        }
        else if (front->action <= ACTION_WALK || back->action <= ACTION_WALK)
        {
            front->walkSpeed = FIXED(1);
            back->walkSpeed = FIXED(1);
        }

        if (front->moveSpeed < front->walkSpeed)
        {
            front->moveSpeed += FIXED(0.0625);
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
        case BRO_BARREL_BREAK

            :
            bro_step_action(front);
            break;
        default:
            front_bro_steer(keys);

            if (front->action == ACTION_FALL || front->action == BRO_SWIM)
            {
                s32 slowest = underwater ? WATER_FALL_SPEED : 0;

                if (slowest != 0 && front->speedZ < slowest)
                    front->speedZ = slowest;
            }

            front->step_motion(this->entries);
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

        if (!entering)
            bro_step_collisions(front);
        if (front->mini && front->action <= BRO_SWIM)
        {
            hit = find_bean_spot(front);
            if (hit != -1)
            {
                if (front->attached->hidden || front->attached->spriteId != SPRITE_BEAN_SIGN)
                {
                    front->attach_bean_sign();
                    rumble_start(0, 30, 0);
                }

                if (hit & BEAN_SPOT_NEAR)
                {
                    front->attached->scaleX = FIXED(1) * 7 / 10;
                    front->attached->scaleY = FIXED(1) * 7 / 10;
                }
                else
                {
                    front->attached->scaleX = FIXED(1);
                    front->attached->scaleY = FIXED(1);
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

        mark_link(front);
        if (!entering)
        {
            if (!locked)
                bros_extend_trail();
            if (!entering && front->canTurn && front->jumpFrame == -1 && !front->moveMode)
            {
                front->update_slowdown();
            }
        }

        if (together)
        {
            if (!back->kindSaved0 && !back->kindSaved1)
            {
                back->animSpeed = back->sprite->animSpeed =
                    (back->action == ACTION_WALK) ? (back->moveSpeed / 32) : animSpeed;
            }
        }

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
        case BRO_BARREL_BREAK

            :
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
            if (back->solidToBros || back->stoppedByBros)
                back->resolve_contacts(&this->entries[leader], 1, 0);
            if (pairMove == PAIR_MOVE_UNDERGROUND && charStart != 0)
                back->resolve_contacts(&this->entries[charStart], charCount, 0);
            if (boardStart != 0)
                back->resolve_contacts(&this->entries[boardStart], boardCount, 0);

            /* Barrels, rocks and blocks are the last of the this's objects. */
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
            if (back->jumpRuns && back->jumpFrame == -1)
            {
                back->end_jump();
                back->moveSpeed = front->moveSpeed;
            }

            back->stop_at_tiles();
            fell = bros_limit_distance();

            back->settle_on_floor(this->entries, false, false);
            if (!front->slopeDir && !back->slopeDir &&
                (front->prev.slopeDir == SLOPE_RISES_BACK || back->prev.slopeDir == SLOPE_RISES_BACK))
            {
                back->posX = back->prev.posX;
                back->posY = back->prev.posY;
                bros_line_up(0);
            }

            back_bro_update_slowdown();
            if (fell)
                back->zOffset = 0;
            if (catchUp && ((back->prev.zOffset == 0 && back->zOffset > 0 &&
                             back->posZ + back->zOffset <= back->prev.posZ) ||
                            front->posZ == back->posZ))
            {
                catchUp = 0;
            }

            if (together && !front->queueing && back->jumpFrame == -1 &&
                front->posZ + front->zOffset < back->posZ + back->zOffset && front->compare_depth(back))
            {
                catchUp = 1;
            }

            bro_check_dig_out(front);
        }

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
            link = front->contactIndex;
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

    if (front->action <= BRO_SWIM)
        front->update_action(underwater);
    if (back->action <= BRO_SWIM)
        back->update_action(underwater);
    if (underwater && together && !(front->moveMode || front->jumpRuns) &&
        !(back->moveMode || back->jumpRuns) && front->action <= ACTION_WALK && back->action <= ACTION_WALK &&
        (front->prev.action == BRO_SWIM || back->prev.action == BRO_SWIM))
    {
        bros_line_up(0);
    }
}

/* Stops the bro at the objects and tiles of the room and puts him on the floor. */
void Room::bro_step_collisions(struct Bro *bro)
{
    s32 first;

    if (bro->underground)
    {
        if (bro->partner != NULL)
            bro->resolve_contacts((struct FieldObj **)&bro->partner, 1, 0);

        bro->resolve_contacts(entries, entryCount, 1);
    }
    else
    {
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

    bro->check_move_end();
    bro->stop_at_tiles();
    bro->slip_around_corner();
    bro->settle_on_floor(entries, false, false);
}

/* Looks for what a bro touches this frame: the first enemy (or its body), else the first character or sign,
 * else the first block. Something he can talk to or look at gives his button that action while he faces
 * it. */
void Room::bro_update_contacts(struct Bro *bro, u8 skipEntities)
{
    struct FieldObj **slot;
    struct Enemy *other;
    struct FieldObj *touched;
    u32 left;
    s32 first;
    s32 broX, broY, touchedX, touchedY, halfWidths;
    u32 type, sides, trigger;
    s32 against;

    if (bro != NULL && bro->contactIndex == -1 && bro->active && !bro->disabled && bro->interacts)
    {
        bro->boxX = bro->posX - (bro->boxWidth >> 1);
        bro->boxY = bro->posY + bro->boxOfsY;
        bro->boxZ = (bro->zOffset > 0 || (bro->zOffset < 0 && bro->prev.zOffset < 0))
                        ? bro->posZ + bro->zOffset
                        : bro->posZ;

        if (!together && bro->stoppedByBros)
            bro->touches_obj(entries[bro->index ^ 1]);

        if (bro->stoppedByObjs && !bro->underground)
        {
            /* an enemy or its body */
            if (bro->contactIndex == -1 && enemyStart != 0)
            {
                slot = &entries[enemyStart];
                for (left = enemyCount; left != 0; left--, slot++)
                {
                    other = (struct Enemy *)*slot;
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
                    slot = &entries[first];
                    for (left = charCount + boardCount - first + 2; left != 0; left--, slot++)
                    {
                        if (bro->touches_obj(*slot) && !bro->joined)
                        {
                            touched = entries[bro->contactIndex];
                            if ((touched->type == FIELD_OBJ_CHAR && bro->meetsChars) ||
                                (touched->type == FIELD_OBJ_BOARD && bro->meetsBoards))
                            {
                                if (touched->type == FIELD_OBJ_CHAR && touched->trigger > TRIGGER_TOUCHING &&
                                    bro->zOffset == 0)
                                {
                                    broX = bro->posX;
                                    broY = bro->posY + bro->boxOfsY;
                                    touchedX = touched->posX;
                                    touchedY = touched->posY + touched->boxOfsY;
                                    halfWidths = (bro->boxWidth + touched->boxWidth) >> 1;

                                    against = 0;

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
                    struct FieldObj **dSlot = &entries[blockStart];
                    u32 dLeft;

                    for (dLeft = blockCount; dLeft != 0; dLeft--, dSlot++)
                    {
                        if (bro->touches_obj(*dSlot))
                            break;
                    }
                }
            }
        }
    }

    if (!changingPlaces && phase != ROOM_IDLE && phase <= ROOM_PLAY && (together || bro->leads))
    {
        trigger = bro->contactTrigger;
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
            if (bro->prevContactTrigger == bro->contactTrigger)
                return;

            bro->restore_action_set();
            bro_update_button(bro, bro->leads ? 0 : together, 0);
        }

        return;
    }

    bro->restore_action_set();
}

/* A buried bro cannot come out where something stands above him: that blocks his button. */
void Room::bro_check_dig_out(struct Bro *bro)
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
    s32 dx;
    s32 dy;
    u32 wasHeld;
    u32 ok;

    result = 0;

    if (together)
    {
        if (front->posX != front->prev.posX || front->posY != front->prev.posY)
        {
            dx = front->posX - back->posX;
            dy = front->posY - back->posY;
            wasHeld = atDistanceLimit != 0;
            atDistanceLimit = 0;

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

            if (atDistanceLimit)
            {
                bros_line_up(0);
                if (front->posX == front->prev.posX && front->posY == front->prev.posY)
                {
                    if (front->posZ == front->prev.posZ && front->zOffset == 0 && back->zOffset == 0 &&
                        back->posZ + ONE_CELL >= front->posZ)
                    {
                        pushFrames++;
                        ok = 0;

                        if ((pairMove == PAIR_MOVE_MINI || pairMove == PAIR_MOVE_UNDERGROUND) &&
                            pushFrames == 10 && front_bro_at_passage(pairMove != PAIR_MOVE_MINI))
                        {
                            ok = 1;
                        }

                        if (ok)
                        {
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
void Room::mark_link(struct Bro *bro)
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
    s16 *vec;
    s32 dx;
    s32 dy;
    u32 slowShift;

    front->heading = dir;
    vec = &gDirVectors[(dir >> 5) << 1];
    dx = (front->moveSpeed * vec[0]) / 256;
    slowShift = front->slowdown;
    dx >>= slowShift;
    dy = (front->moveSpeed * vec[1]) / 256;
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

    front->speedX = dx;
    front->speedY = dy;
}

/* Steers the bro in front with the d-pad. A swimming one goes on drifting for a while without it. */
void Room::front_bro_steer(struct KeyRecord *keys)
{
    u32 dpad;
    s32 dir;

    if (entering)
        return;
    if (front->moveMode != 0)
        return;

    if (phase == ROOM_PLAY && !front->busy && keys != NULL)
    {
        dpad = (keys->held & DPAD_ANY) >> 4;
        dir = gDpadHeadingTable[dpad];
        if (dir != NO_HEADING)
        {
            front_bro_set_heading(dir);
            return;
        }

        if (front->action == BRO_SWIM)
        {
            front->speedX = front->prevSpeedX;
            front->speedY = front->prevSpeedY;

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

            front->moveSpeed -= 8;
            if (front->moveSpeed < 0)
                front->moveSpeed = 0;
            back->moveSpeed = front->moveSpeed;
        }
        else
        {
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
    struct Bro *moving;
    struct Bro *partner;
    u32 dir;
    u32 index;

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
        index = moving->queuePos;
        moving->queuePos = index + (moving->moveSpeed >> moving->slowdown) / 64;
        moving->speedX = queue[moving->queuePos].x - moving->posX;
        moving->speedY = queue[moving->queuePos].y - moving->posY;
        if (moving->speedX != 0 || moving->speedY != 0)
        {
            dir += gAngleDirTable[arc_tan2(-moving->speedY, moving->speedX) >> 12];
            dir &= 7;
            moving->heading = DIR8_HEADING(dir);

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
    struct Bro *bro = (struct Bro *)entries[idx];
    struct BroButtonState *button = bro->button;
    const u8 *iconTiles;
    u32 icon;
    struct UnpackJob *icons;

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
    icons = gfx->tiles[4];
    iconTiles = gButtonIconTiles;
    icon = bro->button->action;
    dma_copy_or_queue(icons->dst + iconTiles[icon] * TILE_SIZE_4BPP, OBJ_TILES(110 + bro->index * 32),
                      gButtonIconSizes[icon] * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}

/* Stops the one in front and the one behind; the latter turns to the other one. */
void Room::bros_stop(u8 stopLead, u8 stopFollower)
{
    struct FieldObj *follower = back;
    struct FieldObj *lead = front;
    s32 dx = 0; /* also the 0 the offsets are cleared with */
    s32 dy;
    u32 angle;
    u8 dir;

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
            dy = lead->posY - follower->posY;
            if (dx != 0 || dy != 0)
            {
                angle = arc_tan2(-dy, dx);

                /* the angle's top 4 bits (16 sectors) map to a direction 0-7 */
                dir = gAngleDirTable[(angle << 16) >> 28];
                follower->heading = DIR8_HEADING(dir & 7);
                if (follower->state >= OBJ_STATE_TURN_WALK)
                    follower->dir = dir;
            }
        }
    }
}

/* Does what the bro's button shows, for a bro on his own. */
void Room::bro_press_button(struct Bro *sub)
{
    u32 sfxId;

    switch (sub->button->action)
    {
    case BUTTON_JUMP:
        if ((pairMove == PAIR_MOVE_NONE || pairMove == PAIR_MOVE_MINI) && underwater)
        {
            sub->animSpeed = sub->sprite->animSpeed = animSpeed;
            sub->swim_up();
        }
        else
        {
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

/* One frame of what a bro does on his own (BRO_HAMMER_SWING and on). */
void Room::bro_step_action(struct Bro *sub)
{
    switch (sub->action)
    {
    case BRO_SPIT_ALL:
        if (--sub->counter != 0)
            break;

        sub->button->actionSet = sub->partner->button->actionSet = ACTIONS_NORMAL;
        sub->action = sub->partner->action = ACTION_STAND;
        sub->walkSpeed = sub->partner->walkSpeed = sub->moveSpeed = sub->partner->moveSpeed = walkSpeed;
        sub->partner->joined = 0;
        sub->joined = 0;
        sub->partner->busy = 0;
        sub->busy = 0;

        pairMove = PAIR_MOVE_NONE;
        inAction = 0;
        maySwitch = 1;

        sub->state = OBJ_STATE_TURN_WALK;
        sub->set_sprite(BRO_SPRITE_MARIO);
        shots[0]->end();
        bros_line_up(0);
        break;

    case BRO_HAMMER_SWING:
    {
        u8 contact;
        u32 record;

        contact = 0;
        if (!sub->hasStruck)
            contact = sub->tool_hits_obj(0, entries, entryCount);
        if (sub->hasStruck || contact != 0 || sub->tool_hits_tile(0))
        {
            if (sub->mini)
            {
                if (sub->hasStruck)
                {
                    if (sub->sprite->frame == 4)
                        sub->action = BRO_HAMMER_HIT_LOW;
                }
                else if (contact != 0)
                {
                    /* The hammer meets the object the bro touches: a barrel breaks, a rock only if the hammer is good enough for it. */
                    struct FieldObj *entry = entries[sub->contactIndex];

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
                /* The hammer meets the object the bro touches: a barrel breaks, a rock only if the hammer is good enough for it. */
                struct FieldObj *entry = entries[sub->contactIndex];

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

        if (sub->sprite->animDone)
            sub->action = BRO_HAMMER_STOP_LOW;
        if (sub->action == BRO_HAMMER_SWING)
            break;

        record = sub->sprite->anim;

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
        if (sub->action > BRO_HAMMER_STOP_LOW)
            sub->action -= 2;

        if (sub->counter != 0 && --sub->counter == 0)
        {
            sub->end_hammer();
            sub->partner->busy = 0;
        }
        break;

    case BRO_HAND_CHARGE:
        if (sub->counter < HAND_CHARGE_FRAMES)
        {
            const struct GlowStep *rec;
            u32 i;

            sub->counter++;

            for (rec = gHandChargeSteps, i = 0; i < 4; i++, rec++)
            {
                if (rec->frame == sub->counter)
                {
                    sprite_set_anim(sub->attached, rec->anim, 0, NULL, 0);
                    if (sub->counter == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(sub->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE);
                        play_sound(sub->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY, -1);
                    }
                }
            }
        }

        sub->step_jump();
        sub->settle_on_floor(entries, false, false);
        if ((keys->held & sub->button->key) && sub->jumpFrame == -1)
            break;
        if (sub->jumpFrame != -1 || sub->counter < HAND_CHARGE_FRAMES)
        {
            sub->end_hand();
            sub->partner->busy = 0;
            break;
        }

        sound_stop_song(sub->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY);
        sub->action = BRO_HAND_THROW;
        sub->sync_facing(1);
        sub->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(sub->index == 0 ? SOUND_FIRE_THROW : SOUND_THUNDER_THROW, -1);
        break;

    case BRO_HAND_THROW:
        if (!sub->sprite->animDone)
            break;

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

        bros_stop(1, 1);
        sub->state = OBJ_STATE_TURN_WALK;
        inAction = 0;
        maySwitch = 1;
        pairMove = PAIR_MOVE_NONE;
        sub->button->actionSet = ACTIONS_NORMAL;
        sub->action = ACTION_STAND;
        sub->busy = 0;
        sub->walkSpeed = sub->moveSpeed = walkSpeed;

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

        sub->dir = sub->heading >> 5;
        resumesPairMove = 0;
        sub->button->listPos[0] = sub->button->savedPos[0];
        sub->button->savedPos[0] = -1;

        bro_update_button(sub, 0, 0);
        if (!together && !sub->leads)
        {
            sub->button->savedPosB[0] = sub->button->listPos[0];
            sub->button->listPos[0] = 0;
            bro_update_button(sub, 0, 0);
        }
        break;

    case BRO_BARREL_ENTER:
        if (--sub->counter != 0)
            break;

        sub->set_sprite(BRO_SPRITE_LUIGI_BARREL);
        sub->jump_to_height(16, 100, walkSpeed);
        sub->action = BRO_BARREL_ENTER_JUMP;
        break;

    case BRO_BARREL_ENTER_JUMP:
        sub->step_jump();
        sub->settle_on_floor(entries, false, false);
        if (sub->jumpFrame != -1)
            break;

        sub->action = ACTION_STAND;
        sub->busy = 0;
        sub->walkSpeed = sub->moveSpeed = FIXED(1) >> underwater;
        sub->partner->action = ACTION_STAND;
        sub->partner->busy = 0;
        inAction = 0;

        if (!together)
            break;

        sub->partner->walkSpeed = sub->partner->moveSpeed = FIXED(1) >> underwater;
        bros_line_up(0);
        break;

    case BRO_BARREL_BREAK:
        sub->step_jump();
        if (fastMoves)
            sub->step_jump();

        sub->settle_on_floor(entries, false, false);
        if (together && sub->leads)
        {
            s32 dx = sub->posX - sub->partner->posX;
            s32 dy = sub->posY - sub->partner->posY;

            if (SQRT(dx * dx + dy * dy) > PIXELS(16))
                forceQueue = 1;
        }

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
void Room::bro_end_barrel(struct Bro *sub)
{
    sprite_delist(sub->attached);
    inAction = 0;
    maySwitch = 1;
    pairMove = PAIR_MOVE_NONE;
    sub->onlyMeetsBoards = 0;
    sub->button->actionSet = ACTIONS_NORMAL;
    sub->action = ACTION_STAND;
    sub->busy = 0;

    if (sub->partner->button->actionSet == ACTIONS_TALK || sub->partner->button->actionSet == ACTIONS_LOOK)
    {
        sub->partner->button->nextActionSet = ACTIONS_NORMAL;
    }
    else
    {
        sub->partner->button->actionSet = ACTIONS_NORMAL;
    }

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

    if (together)
    {
        sub->partner->action = ACTION_STAND;
        bro_update_button(sub->partner, sub->leads, 0);
        sub->partner->walkSpeed = sub->partner->moveSpeed = walkSpeed;
        bros_line_up(0);
    }
}

/* Loads the icon of the bro's button into VRAM. */
void Room::bro_load_button_icon(struct Bro *bro)
{
    struct UnpackJob *tiles = gfx->tiles[4];
    const u8 *firstTiles = gButtonIconTiles;
    u32 action = bro->button->action;

    dma_copy_or_queue(tiles->dst + (firstTiles[action] << 5), OBJ_TILES(110 + bro->index * 32),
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

/* The same for the bro behind. While they walk together his jump, hammer and hand start a technique if one
 * is chosen. */
void Room::back_bro_check_button(u32 active)
{
    u32 spriteId;

    if (!entering && !inTransition && !back->jumpRuns && active != 0 &&
        ((underwater && back->button->action == BUTTON_JUMP && back->action <= BRO_SWIM) ||
         back->action <= ACTION_WALK) &&
        test_keys(KEYS_BACK_BUTTON))
    {
        if (!together)
        {
            if ((gSys.keyMask & START_BUTTON) && back->active && !back->button->blocked)
                bro_press_button(back);
            else
                play_buzzer();
        }
        else
        {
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

                    if (pairMove == PAIR_MOVE_WATER)
                        bros_start_spray();
                    else if (pairMove == PAIR_MOVE_MINI)
                        bros_start_mini_jump();
                    else
                        bros_start_high_jump();
                    break;

                case BUTTON_SPIN_JUMP:
                    back->animSpeed = back->sprite->animSpeed = animSpeed;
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

    bro_update_button(back, together, together ? active : 0);
    if (!together && test_keys(KEYS_BACK_SWITCH))
        play_buzzer();
}

/* The one behind walks up to the other for a technique with hammer or hand. (The speeds are worked out and
 * not used.) */
void Room::bros_approach()
{
    u8 angle;
    s32 speed;
    s32 vx;
    s32 vy;

    if (!noCombos && back->button->action == BUTTON_HAMMER)
    {
        /* the direction behind the one in front */
        angle = DIR8_HEADING(front->dir ^ 4);
        returnX = TO_PIXELS(back->posX);
        returnY = TO_PIXELS(back->posY);
        speed = followDistance;
        vx = gSineTable[angle] * speed;
        vx = abs(vx);

        vy = gCosineTable[angle] * speed;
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

    if (backApproaches)
        return;

    switch (back->button->action)
    {
    case BUTTON_HAMMER:
        if (pairMove == PAIR_MOVE_NONE || pairMove == PAIR_MOVE_MINI)
        {
            if (back->index == 0)
            {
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
            back->swing_hammer(underwater);
        }
        break;

    case BUTTON_HAND:
        if (pairMove == PAIR_MOVE_NONE)
        {
            if (back->index == 0)
            {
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

    front->busy = 1;
}

/* Is there no room for the bro where he stands? */
bool Room::bro_is_stuck(struct Bro *sub)
{
    struct FieldObj **entry;
    s32 countA;
    s32 countB;
    s32 startB;

    if (sub->hits_tile())
        return true;

    if (boardStart != 0)
    {
        entry = &entries[boardStart];
        for (countA = boardCount; countA != 0; countA--, entry++)
        {
            if (sub->overlaps_obj(*entry))
                return true;
        }
    }

    if (barrelStart != 0)
        startB = barrelStart;
    else if (rockStart != 0)
        startB = rockStart;
    else
        startB = 0;

    if (startB > 0)
    {
        entry = &entries[startB];
        for (countB = barrelCount + rockCount; countB != 0; countB--, entry++)
        {
            if (sub->overlaps_obj(*entry))
                return true;
        }
    }

    return false;
}

/* Shows the action of the bro's button. With `switchable` his switch button takes the next action he has
 * learnt; the buzzer sounds if there is no other. */
void Room::bro_update_button(struct Bro *bro, u32 list, u32 switchable)
{
    struct BroButtonState *button;
    s8 *actions;
    s8 prevAction;
    u8 advanced;
    s8 action;
    u16 learntFlag;
    u8 sound;

    button = bro->button;
    actions = button->actionLists[list][button->actionSet];
    if (actions[0] == -1)
        return;

    prevAction = button->action;
    advanced = false;

    if (!bro->moveMode && !bro->jumpRuns && switchable && test_keys(KEYS_FRONT_SWITCH + (bro->leads ^ 1)) &&
        test_flag(gGameVars->roomFlags, NULL, gButtonSwitchFlags[bro->index * 2 + list]))
    {
        do
        {
            button->listPos[list]++;
            action = actions[button->listPos[list]];
            if (action == -1)
            {
                button->listPos[list] = 0;
                action = actions[0];
            }

            learntFlag = gButtonActionFlags[bro->index * 28 + list * 14 + action];
        } while (learntFlag != 0 && !test_flag(gGameVars->roomFlags, NULL, learntFlag));

        advanced = true;
    }

    button->action = actions[button->listPos[list]];
    if (button->action != prevAction)
    {
        bro_load_button_icon(bro);

        if (advanced)
        {
            sound = gButtonActionSounds[bro->index * 28 + list * 14 + button->action];
            if (sound != 0)
                play_sound(sound, -1);
        }
    }
    else if (advanced)
    {
        play_buzzer();
    }
}

/* Starts a new trail: the straight line between the bros. With backLeads the one in front has to follow
 * the other. */
void Room::bros_line_up(u32 backLeads)
{
    struct Bro *follower;
    struct Bro *leader;
    s32 dx;
    s32 dy;
    s32 facing;
    s32 x;
    s32 y;
    s32 stepX;
    s32 stepY;
    s32 dist;
    s32 covered;
    s32 count;
    s32 shift;
    s32 i;

    if (!together)
        return;

    followDistance = pairMove == PAIR_MOVE_BARREL ? PIXELS(20) : ONE_CELL;
    this->backLeads = backLeads;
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

    dx = leader->posX - follower->posX;
    dy = leader->posY - follower->posY;
    if (dx != 0 || dy != 0)
    {
        facing = gAngleDirTable[arc_tan2(-dy, dx) >> 12];
        follower->heading = DIR8_HEADING(facing);
        if (follower->state >= OBJ_STATE_TURN_WALK)
            follower->dir = facing;
    }

    follower->queuePos = 255;
    follower->queueing = 0;
    leader->queuePos = 0;
    leader->queueing = 0;

    x = leader->posX;
    y = leader->posY;
    stepX = gDirVectors[(follower->heading >> 5) * 2] / 4;
    stepY = gDirVectors[(follower->heading >> 5) * 2 + 1] / 4;
    dist = SQRT(dx * dx + dy * dy);

    covered = 0;
    count = DIV(followDistance, 64);
    shift = 0;

    if (leader->slopeDir == SLOPE_RISES_BACK && follower->slopeDir == SLOPE_RISES_BACK)
        shift = leader->slowdown != 0;
    leader->queuePos = count >> shift;
    for (i = leader->queuePos - 1; i >= 0; i--)
    {
        queue[i].x = x;
        queue[i].y = y;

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
    struct Bro *mover;
    struct FieldObj *other;
    s32 dx;
    s32 dy;
    s32 stepX;
    s32 stepY;
    s32 x;
    s32 y;
    s32 count;

    if (!together)
        return;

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

    if (forceQueue || mover->posX != mover->prev.posX || mover->posY != mover->prev.posY ||
        mover->compare_depth(other) < 0)
    {
        dx = mover->posX - mover->prev.posX;
        dy = mover->posY - mover->prev.posY;

        if (dx <= 0)
        {
            stepX = 0;
            if (dx < 0)
                stepX = -FIXED(0.25);
        }
        else
        {
            stepX = FIXED(0.25);
        }

        if (dy <= 0)
        {
            stepY = 0;
            if (dy < 0)
                stepY = -FIXED(0.25);
        }
        else
        {
            stepY = FIXED(0.25);
        }

        x = mover->prev.posX;
        y = mover->prev.posY;
        for (count = (mover->moveSpeed >> mover->slowdown) / 64; count != 0; count--)
        {
            x += stepX;
            y += stepY;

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

        mover->queueing = 1;
        forceQueue = 0;
    }
    else
    {
        mover->queueing = 0;
    }
}

/* The bros walk together again. If the one behind is not at his place, he first walks there, or stands there
 * at once with atOnce. */
void Room::bros_join(u32 atOnce)
{
    struct FieldObj *follower;
    struct Bro *anchor;
    s32 spotX;
    s32 spotY;
    u8 spotAngle;
    s32 spacing;

    if (together)
        return;

    follower = back;
    anchor = front;

    anchor->solidToBros = 0;
    anchor->touchable = 0;
    anchor->stoppedByBros = 0;

    follower->solidToBros = 0;
    follower->touchable = 0;
    follower->stoppedByBros = 0;
    spotX = anchor->posX;
    spotY = anchor->posY;
    spotAngle = DIR8_HEADING(anchor->dir ^ 4);
    spacing = followDistance;
    spotX += gSineTable[spotAngle] * spacing / SINE_ONE;
    spotY -= gCosineTable[spotAngle] * spacing / SINE_ONE;

    if (pairMove == PAIR_MOVE_NONE)
        maySwitch = 1;
    else
        maySwitch = 0;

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
        follower->posX = follower->prev.posX = spotX;
        follower->posY = follower->prev.posY = spotY;
        follower->posZ = follower->prev.posZ = anchor->posZ;
        follower->zOffset = follower->prev.zOffset = anchor->zOffset;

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
    struct FieldObj *front;
    s32 facing;
    s32 x;
    s32 y;
    struct MapTile *tile;

    front = this->front;
    facing = front->heading >> 5;
    bool straight = !(facing & 1);

    if (!straight)
        return false;

    x = front->prev.posX;
    y = front->prev.posY;

    switch (facing)
    {
    case DIR8_UP:
        y += PIXELS(1);
        break;
    case DIR8_RIGHT:
        x -= front->tileBoxWidth >> 1;
        break;
    case DIR8_DOWN:
        y -= front->tileBoxDepth;
        break;
    case DIR8_LEFT:
        x += (front->tileBoxWidth >> 1) - PIXELS(1);
        break;
    }

    tile = map->tile_at(TO_CELL(x), TO_CELL(y));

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

        back->sprite->animSpeed = ANIM_SPEED(1);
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
        front->state = OBJ_STATE_WALK;
        back->state = OBJ_STATE_WALK;

        front->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(back->posX), TO_PIXELS(back->posY), 0,
                                   FIXED(2) >> underwater);
        front->moveStopsAtObjs = 1;
        front->moveStopsAtTiles = 1;

        back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY), 0,
                                  FIXED(2) >> underwater);
        back->moveStopsAtObjs = 1;
        back->moveStopsAtTiles = 1;
        iconSwap = 1;
    }
    else
    {
        s32 x = front->posX;
        s32 y = front->posY;
        s32 z = front->posZ;

        front->place(back->posX, back->posY, back->posZ, 1, 0);
        back->place(x, y, z, 1, 0);
    }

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
    u32 savedMid8;

    leader ^= 1;
    changingPlaces = 0;
    together = 1;
    switching = 0;
    cameraFollows = savedCameraFollows != 0;
    gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16] = leader;
    gFieldScript->vars[FIELD_VAR_CAMERA_TARGET - 16] = cameraTarget;

    front = (struct Bro *)entries[leader];
    back = (struct Bro *)entries[leader ^ 1];

    front->button->key = A_BUTTON;
    front->button->switchKey = R_BUTTON;
    back->button->key = B_BUTTON;
    back->button->switchKey = L_BUTTON;

    savedMid8 = front->queuePos;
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
    s32 camX;
    s32 camY;

    bros_refresh_buttons(1);
    front->busy = 1;
    back->busy = 1;

    if (leftBro == NO_BRO_LEFT)
    {
        if (mode == 0)
        {
            s32 floor;
            u8 *margin;

            if (back->linkIndex != -1)
            {
                struct FieldObj *standOn = entries[back->linkIndex];

                floor = standOn->posZ + standOn->zOffset;
            }
            else
            {
                floor = back->posZ;
            }

            camX = TO_PIXELS(back->posX) - SCREEN_WIDTH / 2;
            camY = (back->posY - floor) / 256;

            if (back->jumpFrame != -1)
                margin = &followBottom;
            else
                margin = &jumpFollowBottom;

            start_scroll(1, 0, camX, camY - *margin, FIXED(12));
        }
        else
        {
            camera_jump_to_entry(cameraTarget ^ 1, 0);
        }

        phase = ROOM_SWITCH_LEADER;
    }
    else
    {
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
bool Room::bro_check_exit(struct Bro *bro, bool engage, bool grounded, bool useDir)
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
    struct BroButtonState *button = ((struct Bro *)entries[broIndex])->button;
    u32 list = !((struct Bro *)entries[broIndex])->leads;
    u8 value = button->listPos[list];

    if (((struct Bro *)entries[broIndex])->leads || !together || button->actionSet == ACTIONS_BARREL_RIDE)
        value = gButtonScriptValues[value];
    return value;
}

/* Puts the bros one step outside the exit they came through and lets them walk in, at the speed of what they
 * are doing. The dash slows down by itself. */
void Room::bros_enter_room()
{
    s32 speed;
    s32 moveX;
    s32 moveY;
    s32 moveZ;
    s8 dir;

    if (pairMove == PAIR_MOVE_SURF && turned)
        return;

    moveZ = 0;
    back->hasShadow = front->hasShadow = 0;

    if (pairMove == PAIR_MOVE_DASH)
    {
        s32 step = FIXED(4) >> underwater;
        s32 count;
        s32 i;

        speed = 0;
        count = 0;
        for (i = 0; i < 16; i++)
        {
            speed += step;

            if ((++count) == 4)
            {
                if (step > 0)
                    step -= FIXED(1) >> underwater;
                count = 0;
            }
        }

        speed /= 256;
        dashesIn = 1;
        back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = FIXED(4) >> underwater;
    }
    else
    {
        if (front->mini)
            speed = FIXED(0.125);
        else if (front->waterFilled)
            speed = FIXED(0.0625);
        else if (front->underground)
            speed = FIXED(0.0625);
        else if (front->inBarrel)
            speed = FIXED(0.0625);
        else
            speed = gEnterRoomSpeeds[pairMove];

        if (underwater)
            speed /= 2;
        if (speed > FIXED(0.125))
            speed = FIXED(0.125);
    }

    dir = enterDir;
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

    front->posX -= moveX * 256;
    front->posY -= moveY * 256;
    front->posZ -= moveZ * 256;

    if (pairMove != PAIR_MOVE_SURF)
        front->land_on_tiles(true, false);

    front->prev.posX = front->posX;
    front->prev.posY = front->posY;
    front->prev.posZ = front->posZ;
    front->prev.zOffset = front->zOffset;
    front->slopeDir = front->layers = front->prev.slopeDir = front->prev.layers = 0;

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

    if (backWaits)
        iconsForce = ICONS_STAY_AWAY;
}

/* One frame of the walk into the room. The one behind can start later (Room.backWaits). */
void Room::bros_step_entering()
{
    if (!entering)
        return;

    front->stoppedByTiles = 0;
    front->step_move(entries);
    front->check_move_end();

    if (!backWaits && together)
    {
        back->stoppedByTiles = 0;
        back->step_move(entries);
        back->check_move_end();
    }

    if (together)
    {
        entering = back->move_running();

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

    if (!entering)
    {
        if (!underwater)
        {
            front->posZ += front->zOffset;
            front->zOffset = 0;
            front->prev.posZ += front->prev.zOffset;
            front->prev.zOffset = 0;
        }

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
    struct FieldObj *bro;
    s32 pixelX;
    s32 pixelY;

    bro = front;
    pixelX = TO_PIXELS(bro->posX);
    pixelY = TO_PIXELS(bro->posY - bro->posZ - bro->zOffset);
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
        pixelX = TO_PIXELS(bro->posX);

        /* BUG: the zOffset of the other bro */
        pixelY = TO_PIXELS(bro->posY - bro->posZ - front->zOffset);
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
    s32 index;
    u16 entry;
    struct ObjListHead *ctx;

    index = hammer_level();
    if (index > 0)
    {
        index--;
        ctx = gActiveObjList;

        entry = ctx->palSlots[0];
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

/* One frame of the bros while they do something together: the step of what they do, then what they touch,
 * stand on and look like. */
void Room::bros_update()
{
    s32 i;

    if (phase != ROOM_IDLE)
    {
        for (i = 2; i < entryCount; i++)
            entries[i]->ride_platform(entries);

        step_contacts();
        step_entries();

        for (i = 0; i < 2; i++)
            entries[i]->ride_platform(entries);

        if (backApproaches)
        {
            bros_start_tool_technique();
        }
        else
        {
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
    if (miniOnly == 1)
    {
        if (pairMove != PAIR_MOVE_MINI)
            return;

        fastMoves = 1;
        front->busy = 1;
        back->busy = 1;

        if (back->action > BRO_MINI_HAND_BACK)
            return;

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

        bros_start_resize();
        return;
    }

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
        if (!front->joined)
            bro_start_spit_out(front);
        break;

    case PAIR_MOVE_UNDERGROUND:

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

        if (!((entries[1]->action >= BRO_BURIED_JUMP_ON_UP &&
               entries[1]->action <= BRO_BURIED_JUMP_OFF_DOWN) ||
              (entries[1]->action >= BRO_BURY_SWING && entries[1]->action <= BRO_BURY_BACK)))
        {
            bro_dig_out((struct Bro *)entries[1]);
        }

        if (entries[0]->active)
        {
            if (entries[0]->action >= BRO_HAMMER_SWING && entries[0]->action <= BRO_HAMMER_HIT_LOW)
            {
                ((struct Bro *)entries[0])->end_hammer();
            }
            else if (entries[0]->action >= BRO_HAND_CHARGE && entries[0]->action <= BRO_HAND_FLAME)
            {
                ((struct Bro *)entries[0])->end_hand();
            }
        }
        break;

    case PAIR_MOVE_BARREL:
        if (front->action < BRO_BARREL_SWING || front->action > BRO_BARREL_BACK)
        {
            if (front->button->actionSet == ACTIONS_BARREL_RIDE)
                bros_start_barrel_dismount();
            else
                bro_break_barrel((struct Bro *)entries[1]);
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

/* Works out what the bros cannot do now, from where the one behind stands and from the tiles there, and
 * blocks the buttons for it. A button that has just been blocked or freed gets its icon redrawn. */
void Room::bros_check_buttons()
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    struct MapTile *tile;
    u32 corner;

    if (front->joined)
        return;

    if (front->compare_depth(back) != 0 || front->slopeDir || back->slopeDir)
        (back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);

    if (front->compare_depth(back) != 0 && front->posZ + front->zOffset != back->posZ + back->zOffset)
        (back->button->blockReasons |= BLOCK_JUMP_COMBO);
    if (front->index == 1 && front->standingOn != -1)
        (back->button->blockReasons |= BLOCK_HAMMER_COMBO);
    if (front->in_mini_passage())
        (back->button->blockReasons |= BLOCK_HAMMER_COMBO);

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
                if (WHOLE_PIXELS(front->posX) != WHOLE_PIXELS(back->posX) ||
                    WHOLE_PIXELS(front->posY) + ONE_CELL > WHOLE_PIXELS(back->posY))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }
                break;

            case DIR8_UP_RIGHT:
                if (WHOLE_PIXELS(front->posX) - PIXELS(12) < WHOLE_PIXELS(back->posX) ||
                    WHOLE_PIXELS(front->posY) + PIXELS(12) > WHOLE_PIXELS(back->posY))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }
                break;

            case DIR8_RIGHT:
                if (WHOLE_PIXELS(front->posY) != WHOLE_PIXELS(back->posY) ||
                    WHOLE_PIXELS(front->posX) - ONE_CELL < WHOLE_PIXELS(back->posX))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }
                break;

            case DIR8_DOWN_RIGHT:
                if (WHOLE_PIXELS(front->posX) - PIXELS(12) < WHOLE_PIXELS(back->posX) ||
                    WHOLE_PIXELS(front->posY) - PIXELS(12) < WHOLE_PIXELS(back->posY))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }
                break;

            case DIR8_DOWN:
                if (WHOLE_PIXELS(front->posX) != WHOLE_PIXELS(back->posX) ||
                    WHOLE_PIXELS(front->posY) - ONE_CELL < WHOLE_PIXELS(back->posY))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }
                break;

            case DIR8_DOWN_LEFT:
                if (WHOLE_PIXELS(front->posX) + PIXELS(12) > WHOLE_PIXELS(back->posX) ||
                    WHOLE_PIXELS(front->posY) - PIXELS(12) < WHOLE_PIXELS(back->posY))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }
                break;

            case DIR8_LEFT:
                if (WHOLE_PIXELS(front->posY) != WHOLE_PIXELS(back->posY) ||
                    WHOLE_PIXELS(front->posX) + ONE_CELL > WHOLE_PIXELS(back->posX))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }
                break;

            case DIR8_UP_LEFT:
                if (WHOLE_PIXELS(front->posX) + PIXELS(12) > WHOLE_PIXELS(back->posX) ||
                    WHOLE_PIXELS(front->posY) + PIXELS(12) > WHOLE_PIXELS(back->posY))
                {
                    back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO;
                }
                break;
            }
        }
    }

    /* not on slopes; and Mario cannot be driven into anything but plain ground */
    for (corner = 0; corner < 4; corner++)
    {
        tile = map->map_tile_heights(front->posX + gFrontBroCorners[corner * 2],
                                     front->posY + gFrontBroCorners[corner * 2 + 1], &floor, &blockBottom,
                                     &blockTop, false, front->stoppedByTiles != 0);

        if (front->posZ == floor)
        {
            if ((*(u32 *)tile << 29) >> 29 >= TILE_RISES_RIGHT)
                (back->button->blockReasons |= BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);

            if (pairMove == PAIR_MOVE_NONE && front->index == 1 && tile->floorSlope == TILE_HARD &&
                tile->kind == TILE_KIND_HARD)
            {
                back->button->blockReasons |= BLOCK_HAMMER_COMBO;
            }
        }
        else if (front->posZ == blockTop)
        {
            if ((*(u32 *)tile << 12) >> 28 >= TILE_RISES_RIGHT &&
                (*(u32 *)tile << 12) >> 28 <= TILE_RISES_BACK)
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

    if (entering)
    {
        front->button->blocked = 0;
        back->button->blocked = 0;
    }
    else
    {
        u8 blockedBy;

        /* The button of a bro is blocked if one of the reasons counts for its action; it then gets the cross. */
        blockedBy = gButtonBlockMasks[front->button->action * 2];
        front->button->blocked = 0;

        if (blockedBy & front->button->blockReasons)
        {
            if (!front->button->prevBlocked)
            {
                dma_copy_or_queue(gfx->tiles[4]->dst + 136 * TILE_SIZE_4BPP,
                                  OBJ_TILES(126 + front->index * 32), 4 * TILE_SIZE_4BPP, 32,
                                  DMA_NEXT_VBLANK);
            }

            front->button->blocked = 1;
        }

        /* The button of a bro is blocked if one of the reasons counts for its action; it then gets the cross. */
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
void Room::bro_resolve_room_contacts(struct Bro *bro)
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
static void bros_halt(struct Room *room)
{
    room->bros_stop(1, 1);
    room->front->restore_action_set();
    room->bro_update_button(room->front, 0, 0);
}

/* High jump: Mario jumps onto Luigi, who throws him up. */
void Room::bros_start_high_jump()
{
    s32 maxHeight;
    s32 jumpHeight;

    bros_halt(this);
    orderSwitched = 0;
    returnX = TO_PIXELS(back->posX);
    returnY = TO_PIXELS(back->posY);

    /* From less than 4 pixels away he jumps straight up. */
    back->posX &= ~0xFF;
    back->posY &= ~0xFF;

    back->prev.posX = back->posX;
    back->prev.posY = back->posY;
    if (back->posX >= front->posX - PIXELS(4) && back->posX <= front->posX + PIXELS(4) &&
        back->posY >= front->posY - PIXELS(4) && back->posY <= front->posY + PIXELS(4))
    {
        back->posX = front->posX;
        back->posY = front->posY;
    }

    back->button->actionSet = front->button->actionSet = ACTIONS_HIGH_JUMP;
    back->action = front->action = BRO_HIGH_JUMP_ON_UP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    /* 32 pixels higher than the other stands */
    maxHeight = 32;
    if (front->posZ > back->posZ && front->layers & back->layers)
        maxHeight = front->posZ - back->posZ + 32;

    jumpHeight = TO_PIXELS((front->posZ + front->zOffset) - (back->posZ + back->zOffset)) + 32;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    back->jump_to_height(jumpHeight, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY), 0,
                              underwater ? 14 : 8);

    inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* One frame of the high jump. */
void Room::bros_step_high_jump()
{
    s32 x;
    s32 y;
    s32 dy;
    u32 dir;
    u32 cameDown;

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
        s32 height = PIXELS(gHopCurveHeights[curveStep]);

        back->posZ = front->posZ;
        back->zOffset = front->zOffset + height - PIXELS(4);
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

                /* The one behind has hit his head: he falls back to where he came from, in the time he was on the way. */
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
                front->sprite->scaleY = FIXED(1);
                front->spriteOfsY = 0;
                back->busy = front->busy = 0;

                front->posX &= ~0xFF;
                front->posY &= ~0xFF;

                front->prev.posX = front->posX;
                front->prev.posY = front->posY;

                if (underwater)
                {
                    front->jump_at_speed(FIXED(3.91), FIXED(0.125), -1);
                    front->moveSpeed = FIXED(0.5);
                }
                else
                {
                    front->jump_at_speed(FIXED(7.37), DEFAULT_GRAVITY, -1);
                    front->moveSpeed = FIXED(1);
                }

                /* While the one in front carries the other, both move as one body. */
                front->boxHeight = front->boxHeight + back->boxHeight - PIXELS(8);
                front->tileBoxHeight = front->tileBoxHeight + back->tileBoxHeight - PIXELS(8);

                front->sprite->scaleX = FIXED(1);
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
                back->jump_at_speed(FIXED(3.53), FIXED(0.21), -1);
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
        x = TO_PIXELS(back->posX) + gDirVectors[(dir = back->dir, dir ^= 4) * 2] / 16;
        dy = gDirVectors[dir * 2 + 1];
        y = TO_PIXELS(back->posY) + (front->slowdown ? dy / 32 : dy / 16);

        back->busy = front->busy = 1;
        back->speedX = back->speedY = 0;
        front->speedX = front->speedY = 0;
        front->moveSpeed = walkSpeed;
        back->jump_to_height(4, BRO_JUMP_GRAVITY >> underwater, walkSpeed);

        back->start_straight_move(MOVE_BY_FRAMES, 0, x, y, 0, underwater ? 14 : 8);
        back->shadowKind = SHADOW_SMALL;
        back->state = OBJ_STATE_WALK;

        front->boxHeight = front->boxHeight - back->boxHeight + PIXELS(8);
        front->tileBoxHeight = front->tileBoxHeight - back->tileBoxHeight + PIXELS(8);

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

        cameDown = back->action == BRO_HIGH_JUMP_OFF_DOWN;
        back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;

        /* He has jumped down from the other: both stand and are free. */
        back->action = front->action = ACTION_STAND;
        back->joined = front->joined = 0;
        back->busy = front->busy = 0;

        back->state = OBJ_STATE_TURN_WALK;
        back->end_move();
        back->heading = DIR8_HEADING(back->dir);
        inAction = 0;

        if (cameDown)
            bros_line_up(0);
        break;
    }
}

/* Luigi jumps onto Mario to press the water out of him. */
void Room::bros_start_spray()
{
    bros_halt(this);
    orderSwitched = 0;
    returnX = TO_PIXELS(back->posX);
    returnY = TO_PIXELS(back->posY);

    back->action = front->action = BRO_SPRAY_ON_UP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    back->jump_to_height(TO_PIXELS(front->posZ - back->posZ) + 32, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY), 0,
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
void Room::bro_start_spit_out(struct Bro *bro)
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
    s32 slot;

    for (slot = 0; slot < ROOM_SHOTS; slot++)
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

    if (back->action == BRO_SPIT_ALL)
    {
        if (--timer != 0)
            return;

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

            if (!back->sprite->animDone)
                return;

            timer = 20;

            sprite_set_anim(back->sprite, back->sprite->anim + 5, 0, NULL, 0);
            back->action = front->action = BRO_SPIT_PAUSE;
            return;

        case BRO_SPIT_PAUSE:
            timer -= 1 << fastMoves;
            if (timer > 0)
                return;

            timer = 0;
            front->sprite->scaleY = FIXED(1);
            back->state = OBJ_STATE_TURN_WALK;
            back->set_sprite(BRO_SPRITE_LUIGI);
            if (!noCombos)
                back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY),
                                          TO_PIXELS(front->posZ), walkSpeed);

            back->action = front->action = BRO_SPIT_BACK;
            back->shadowOnGround = 0;
            if (waterShots != 0)
                return;

            front->set_sprite(BRO_SPRITE_MARIO);
            front->sprite->scaleY = FIXED(1);
            return;

        case BRO_SPIT_BACK:
            if ((!bro_is_stuck(back) && back->zOffset == 0) || back->move_running() == 0)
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

                bros_line_up(0);
                inAction = 0;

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
        curveStep--;
        timer--;

        if (curveStep >= 0)
        {
            /* Mario gets lower and wider the more the one behind presses him down. */
            height = PIXELS(gSpraySizes[(SPRAY_STEPS - curveStep) * 2]);
            back->zOffset = height - PIXELS(4);
            front->sprite->scaleY = height / 32;
            front->sprite->scaleX = gSpraySizes[(SPRAY_STEPS - curveStep) * 2 + 1];
        }
        break;

    case BRO_SPRAY_OUT:
        timer--;
        break;

    case BRO_SPRAY_STRETCH:
        curveStep++;

        /* Mario gets lower and wider the more the one behind presses him down. */
        height = PIXELS(gSpraySizes[(SPRAY_STEPS - curveStep) * 2]);
        back->zOffset = height - PIXELS(4);
        front->sprite->scaleY = height / 32;
        front->sprite->scaleX = gSpraySizes[(SPRAY_STEPS - curveStep) * 2 + 1];

        break;
    }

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

        if (back->speedZ < 0)
        {
            if ((back->objContact & OBJ_ABOVE) || (back->tileContact & TILE_ABOVE))
            {
                back->action = front->action = BRO_SPRAY_BLOCKED_DOWN;

                /* The one behind has hit his head: he falls back to where he came from, in the time he was on the way. */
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

        if (back->action != BRO_SPRAY_BLOCKED_DOWN && (back->objSides || back->tileSides))
        {
            back->action = front->action = BRO_SPRAY_BLOCKED_UP;
            back->end_move();
        }

        break;

    case BRO_SPRAY_ON_DOWN:
        if (back->move_running())
            break;

        back->action = front->action = BRO_SPRAY_PRESS;
        curveStep = SPRAY_STEPS;
        back->heading = front->heading;
        back->dir = front->dir;
        soundTimer = 4;
        break;

    case BRO_SPRAY_PRESS:
        if (--soundTimer == 0)
            play_sound(SOUND_SPRAY, -1);
        if (curveStep >= 0)
            break;

        back->action = front->action = BRO_SPRAY_OUT;
        waterShots = 0;
        timer = 60;
        break;

    case BRO_SPRAY_OUT:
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

        shots[waterShots]->start(TOOL_SPRAY, front, timer / 4);
        waterShots++;
        break;

    case BRO_SPRAY_STRETCH:
        if (curveStep != SPRAY_STEPS)
            break;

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

        if (back->jumpFrame != -1)
            break;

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
        back->heading = DIR8_HEADING(back->dir);
        inAction = 0;

        if (cameDown)
            bros_line_up(0);
        if (fastMoves)
            bro_start_spit_out(front);
        break;
    }
}

/* Spin jump: Luigi jumps over to Mario and whirls him around. */
void Room::bros_start_spin_jump()
{
    s32 maxHeight;
    s32 jumpHeight;

    bros_stop(1, 1);
    bros_refresh_buttons(1);
    orderSwitched = 0;
    returnX = TO_PIXELS(back->posX);
    returnY = TO_PIXELS(back->posY);

    back->button->actionSet = front->button->actionSet = ACTIONS_SPIN_JUMP;
    back->action = front->action = BRO_SPIN_ON_UP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    spinPad = 0;
    savedDir = front->dir;

    /* 36 pixels higher than the other stands */
    maxHeight = 36;

    if (front->posZ + front->zOffset > back->posZ + back->zOffset)
    {
        if (front->layers & back->layers)
            maxHeight = front->posZ - back->posZ + 36;
    }

    jumpHeight = TO_PIXELS((front->posZ + front->zOffset) - (back->posZ + back->zOffset)) + 36;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    back->jump_to_height(jumpHeight, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY), 0,
                              underwater ? 14 : 8);

    inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* While the bros spin low enough over the peg they touch they go on turning on it. */
void Room::bros_spin_onto_peg()
{
    s32 brosZ;
    s32 pegZ;

    if (front->action != BRO_SPIN_FLY && front->action != BRO_SPIN_FROM_PEG)
        return;

    brosZ = TO_PIXELS(front->posZ + front->zOffset);

    pegZ = TO_PIXELS(entries[front->contactIndex]->posZ + entries[front->contactIndex]->zOffset);

    if (brosZ + 8 < pegZ)
        return;
    if (brosZ - 8 > pegZ)
        return;

    back->action = front->action = BRO_SPIN_TO_PEG;
    back->busy = front->busy = 1;
    front->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(entries[front->contactIndex]->posX),
                               TO_PIXELS(entries[front->contactIndex]->posY),
                               TO_PIXELS(front->posZ + front->zOffset), 0);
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
    struct FieldObj *whirlwind;

    if ((front->action < BRO_SPIN_READY || front->action > BRO_SPIN_FALL) &&
        front->action != BRO_SPIN_WHIRL_GLIDE)
    {
        return;
    }

    whirlwind = entries[front->contactIndex];
    spinEntry = front->contactIndex;
    spinZ = whirlwind->posZ + whirlwind->zOffset + PIXELS(96);
    back->action = front->action = BRO_SPIN_TO_WHIRL;
    back->busy = front->busy = 1;
    front->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(whirlwind->posX), TO_PIXELS(whirlwind->posY),
                               TO_PIXELS(front->posZ + front->zOffset), 0);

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

        pad = (keys->held & DPAD_ANY) >> 4;
        heading = gDpadHeadingTable[pad];
        if (heading == NO_HEADING)
            break;

        front->heading = heading;
        savedDir = heading >> 5;
        break;
    }

    case BRO_SPIN_LIFT:
        front->zOffset += PIXELS(2);
        break;

    case BRO_SPIN_FLY:
        flightTime--;
        front_bro_steer(keys);
        front->step_motion(entries);
        if (front->speedX != 0 || front->speedY != 0)
            savedDir = front->heading >> 5;
        break;

    case BRO_SPIN_FALL:
        front->step_jump();
        break;

    case BRO_SPIN_TO_PEG:
        front->step_move(entries);
        break;

    case BRO_SPIN_FROM_PEG:
        flightTime--;

    case BRO_SPIN_ON_PEG:
        pad = (keys->held & DPAD_ANY) >> 4;
        if (gTileCodeOffsets[pad * 2] || gTileCodeOffsets[pad * 2 + 1])
        {
            spinPad = pad;
            back->busy = front->busy = 0;
        }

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

    case BRO_SPIN_WHIRL_GLIDE:
        front_bro_steer(keys);
        front->step_motion(entries);
        if (front->speedX != 0 || front->speedY != 0)
            savedDir = front->heading >> 5;
        break;
    }

    bro_resolve_room_contacts(front);
    front->check_move_end();

    front->stop_at_tiles();
    if (front->action != BRO_SPIN_LIFT)
        front->settle_on_floor(entries, false, false);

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
        back->zOffset = front->zOffset + PIXELS(32);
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

                /* The one behind has hit his head: he falls back to where he came from, in the time he was on the way. */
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
        if (fastMoves || test_keys(KEYS_FRONT_BUTTON))
        {
            back->jump_to_height(4, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
            back->start_straight_move(MOVE_BY_FRAMES, 0, returnX, returnY, 0, underwater ? 14 : 8);

            back->shadowKind = SHADOW_SMALL;
            back->state = OBJ_STATE_WALK;
            front->heading = DIR8_HEADING(front->dir);
            front->state = OBJ_STATE_TURN_WALK;
            back->linkIndex = front->linkIndex;
            back->action = front->action = BRO_SPIN_OFF_UP;
            play_sound(SOUND_BRO_JUMP, -1);
        }
        else if (test_keys(KEYS_BACK_BUTTON))
        {
            spinTimer = 2 << underwater;
            spinZ = front->posZ + front->zOffset + PIXELS(12);
            front->followsFloor = 0;
            back->canTurn = front->canTurn = 0;
            back->slowdown = front->slowdown = 0;
            back->state = front->state = OBJ_STATE_WALK;
            back->action = front->action = BRO_SPIN_LIFT;
            play_sound(SOUND_SPIN, -1);
        }
        break;

    case BRO_SPIN_LIFT:
        if (front->posZ + front->zOffset < spinZ)
            break;

        front->zOffset = spinZ - front->posZ;
        flightTime = 48 << underwater;
        back->busy = front->busy = 0;
        front->jumpStartZ = front->posZ;
        front->jumpStartOffset = front->zOffset;
        front->moveSpeed = PIXELS(2) >> underwater;

        /* While the one in front carries the other, both move as one body. */
        front->boxHeight = front->boxHeight + back->boxHeight - PIXELS(8);
        front->tileBoxHeight = front->tileBoxHeight + back->tileBoxHeight - PIXELS(8);

        back->action = front->action = BRO_SPIN_FLY;
        break;

    case BRO_SPIN_FROM_PEG:
        if (front->contactIndex == -1)
        {
            back->autoPriority = 1;
            front->autoPriority = 1;
        }

    case BRO_SPIN_FLY:
        if (!fastMoves && flightTime != 0)
            break;

        front->followsFloor = 1;
        front->moveSpeed = walkSpeed;
        back->busy = front->busy = 1;
        back->action = front->action = BRO_SPIN_FALL;
        break;

    case BRO_SPIN_FALL:
    case BRO_SPIN_WHIRL_GLIDE:
    {
        s32 x;
        s32 y;
        s32 dy;
        u32 dir;

        if (front->jumpFrame != -1)
            break;
        if (front->standingOn != -1 && entries[front->standingOn]->type == FIELD_OBJ_ENEMY)
            break;

        back->dir = front->dir = savedDir;

        back->heading = front->heading = DIR8_HEADING(savedDir);

        front->update_slowdown(); /* the one behind jumps down behind the other */
        x = TO_PIXELS(back->posX) + gDirVectors[(dir = back->dir, dir ^= 4) * 2] / 16;
        dy = gDirVectors[dir * 2 + 1];
        y = TO_PIXELS(back->posY) + (front->slowdown ? dy / 32 : dy / 16);

        back->jump_to_height(4, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
        back->start_straight_move(MOVE_BY_FRAMES, 0, x, y, 0, underwater ? 14 : 8);
        back->shadowKind = SHADOW_SMALL;
        back->canTurn = front->canTurn = 1;
        back->speedX = back->speedY = 0;
        front->speedX = front->speedY = 0;

        front->boxHeight = front->boxHeight - back->boxHeight + PIXELS(8);
        front->tileBoxHeight = front->tileBoxHeight - back->tileBoxHeight + PIXELS(8);

        front->heading = DIR8_HEADING(front->dir);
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
        u8 cameDown;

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

        cameDown = back->action == BRO_SPIN_OFF_DOWN;
        back->button->actionSet = front->button->actionSet = ACTIONS_NORMAL;

        /* He has jumped down from the other: both stand and are free. */
        back->action = front->action = ACTION_STAND;
        back->joined = front->joined = 0;
        back->busy = front->busy = 0;

        back->state = OBJ_STATE_TURN_WALK;
        back->end_move();
        back->heading = DIR8_HEADING(back->dir);
        inAction = 0;

        if (cameDown)
            bros_line_up(0);
        break;
    }

    case BRO_SPIN_TO_PEG:
        if (front->move_running())
            break;

        back->action = front->action = BRO_SPIN_ON_PEG;
        flightTime = 20;
        spinTimer = 1;
        break;

    case BRO_SPIN_ON_PEG:
        if (!(gSys.keys[0].pressed & DPAD_ANY))
            break;

        back->action = front->action = BRO_SPIN_FROM_PEG;
        front->moveSpeed = PIXELS(3) >> underwater;
        flightTime = 64;
        sound_stop_song(SOUND_PEG);
        play_sound(SOUND_SPIN, -1);
        break;

    case BRO_SPIN_TO_WHIRL:
        if (front->move_running())
            break;

        back->action = front->action = BRO_SPIN_WHIRL_UP;
        timer = 8;
        whirlSpeed = FIXED(0.5);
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
        case FIXED(0.5):
            whirlSpeed = FIXED(1);
            break;
        case FIXED(1):
            whirlSpeed = FIXED(2);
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

    /* The button of the one in front goes back to the jump until the technique is over; then it does again what it did before. */
    front->button->savedPos[0] = front->button->listPos[0];
    front->button->listPos[0] = 0;

    pairMove = PAIR_MOVE_UNDERGROUND;
    play_sound(SOUND_HAMMER_SWING, -1);
    soundTimer = !underwater ? 10 : 20;
}

/* The buried bro jumps out of the ground. A bean hidden right there is dug up: its spot is marked as emptied
 * in the save, and it is given to him. */
void Room::bro_dig_out(struct Bro *bro)
{
    u32 spotIndex;
    struct BeanSpot *spot;
    u32 drop;
    u16 item;
    u8 given;
    u32 count;
    u32 tableHigh;

    bros_stop(1, 1);
    bro->underground = 0;
    bro->passesHardFloor = 1;
    bro->passesLedges = 1;
    bro->action = BRO_DIG_OUT;
    bro->busy = 1;

    if (together)
    {
        if (bro->leads)
            bros_refresh_buttons(2);
        bro->partner->busy = 1;
    }

    bro->drawnBelowAll = 0;
    bro->state = OBJ_STATE_TURN_PLAY;
    bro->set_sprite(BRO_SPRITE_LUIGI_DIG_OUT);
    bro->sprite->endMode = ANIM_HOLD_LAST;
    bro->sprite->animSpeed = animSpeed << fastMoves;
    inAction = 1;
    play_sound(SOUND_DIG, -1);

    if (fastMoves)
        return;

    spotIndex = find_bean_spot(bro);
    if (spotIndex != -1 && !(spotIndex & BEAN_SPOT_NEAR))
    {
        spot = &beanSpots[spotIndex];
        spot->dug = 1;
        tableHigh = spot->def->drops[1] << 8;
        drop = ((u16 (*)(u32 index, u32 blockKind, u32 bro))drop_roll)(spot->def->drops[0] | tableHigh,
                                                                       spot->def->kind, bro->index);
        item = drop & 0xF;
        given = (drop >> 4) & 1;
        count = (drop >> 5) & 0x7F;
        show_popup(CELLS(spot->tileX) + PIXELS(8), CELLS(spot->tileY) - PIXELS(8), spot->tileZ << 11,
                   PIXELS(12), item, given, true);

        build_item_message(1, item, count, bro->sprite->y < 64);

        if (given)
        {
            set_flag(gGameVars->roomFlags, NULL, spot->flagId + 0x1360, true);
            if (!spot->hidden)
            {
                struct MapTile *tile = map->tile_at(spot->tileX, spot->tileY);

                map->make_change_group(tile->layers);
            }
        }
    }

    /* what stands on him is thrown up */
    if (bro->blockIndex != -1)
    {
        struct Enemy *above = (struct Enemy *)entries[bro->blockIndex];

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
    returnX = TO_PIXELS(back->posX);
    returnY = TO_PIXELS(back->posY);

    back->action = front->action = BRO_BURIED_JUMP_ON_UP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    back->jump_to_height(TO_PIXELS(front->posZ - back->posZ) + 20, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY), 0,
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

        if (!this->back->sprite->animDone)
            break;

        timer = 20;
        sprite_set_anim(this->back->sprite, this->back->sprite->anim + 5, 0, NULL, 0);
        this->back->action = this->front->action = BRO_BURY_PAUSE;
        break;

    case BRO_BURY_PAUSE:
        if (--timer != 0)
            break;

        this->back->state = OBJ_STATE_TURN_WALK;
        this->back->set_sprite(BRO_SPRITE_MARIO);
        this->back->walkSpeed = this->front->walkSpeed = this->back->moveSpeed = this->front->moveSpeed =
            walkSpeed >> underwater;
        this->back->shadowOnGround = 0;
        this->front->sprite->scaleY = FIXED(1);
        this->back->followsFloor = 0;

        if (!noCombos)
            this->back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(this->front->posX),
                                            TO_PIXELS(this->front->posY), TO_PIXELS(this->front->posZ),
                                            walkSpeed);
        this->back->action = this->front->action = BRO_BURY_BACK;
        break;

    case BRO_BURY_BACK:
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

            flying = 0;
            inAction = 0;
            this->back->walkSpeed = this->front->walkSpeed = this->back->moveSpeed = this->front->moveSpeed =
                FIXED(1) >> underwater;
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
        bro_check_dig_out(this->front);

        this->back->step_jump();
        this->back->step_move(entries);
        if (fastMoves)
        {
            this->back->step_jump();
            this->back->step_move(entries);
        }

        bro_resolve_room_contacts(this->back);
        this->back->check_move_end();
        this->back->stop_at_tiles();
        this->back->settle_on_floor(entries, false, false);

        switch (this->back->action)
        {
        case BRO_BURIED_JUMP_ON_UP:
            if (this->back->speedZ < 0)
            {
                this->back->action = this->front->action = BRO_BURIED_JUMP_ON_DOWN;
            }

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
            if (this->back->move_running() != 0)
                break;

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
            struct FieldObj *front;
            struct FieldObj *back;
            s32 speed;

            if (this->back->zOffset > 0 && this->back->prev.standingOn == -1)
                break;

            this->back->action = this->front->action = ACTION_STAND;
            this->back->joined = this->front->joined = 0;
            this->back->busy = this->front->busy = 0;

            this->back->state = OBJ_STATE_TURN_WALK;
            this->back->end_move();

            back = this->back;
            front = this->front;
            speed = FIXED(1) >> underwater;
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

    if (this->front->action >= BRO_BURY_SWING && this->front->action <= BRO_BURY_PAUSE && --soundTimer == 0)
    {
        play_sound(SOUND_DIG, -1);
    }
}

/* The bro gets into the barrel he touches; it disappears and he shows it instead. */
void Room::bro_enter_barrel(struct Bro *bro)
{
    entries[bro->blockIndex]->set_active(0);
    entries[bro->blockIndex]->set_visible(0);
    barrelIndex = bro->blockIndex;
    bros_stop(1, 1);
    bro->button->actionSet = ACTIONS_BARREL;
    bro->action = BRO_BARREL_ENTER;
    bro->busy = 1;

    if (together)
    {
        bro->partner->button->actionSet = ACTIONS_BARREL;
        bro->partner->busy = 1;
    }

    bro->underground = 0;
    bro->inBarrel = 1;
    bro->airborne = 0;
    bro->passesHardFloor = 1;
    bro->passesLedges = 1;
    bro->onlyMeetsBoards = 1;
    inAction = 1;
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
void Room::bro_break_barrel(struct Bro *bro)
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
    returnX = TO_PIXELS(back->posX);
    returnY = TO_PIXELS(back->posY);

    mountX = returnX - TO_PIXELS(front->posX);
    mountY = returnY - TO_PIXELS(front->posY);
    back->button->actionSet = front->button->actionSet = ACTIONS_BARREL_RIDE;
    back->action = front->action = BRO_BARREL_MOUNT_UP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    back->jump_to_height(TO_PIXELS(front->posZ - back->posZ) + 26, BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY), 0,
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
        back->step_jump();
        if (fastMoves)
            back->step_jump();

        /* He who swings the hammer does not fall lower than the other one stands. */
        if (!noCombos && back->posZ + back->zOffset < front->posZ + front->zOffset)
            back->zOffset = front->posZ + front->zOffset - back->posZ;

        if (back->sprite->frame != 3)
            break;
        if (back->sprite->frameTime > animSpeed)
            break;

        timer = 20;
        sprite_set_anim(back->sprite, back->sprite->anim + 10, 0, NULL, 0);
        front->set_sprite(BRO_SPRITE_LUIGI);
        front->attach_barrel_debris();
        back->action = front->action = BRO_BARREL_PAUSE;
        break;

    case BRO_BARREL_PAUSE:
        timer--;
        if (fastMoves)
            timer--;
        if (timer > 0)
            break;

        back->state = OBJ_STATE_TURN_WALK;
        back->set_sprite(BRO_SPRITE_MARIO);
        back->shadowOnGround = 0;

        front->state = OBJ_STATE_TURN_WALK;
        sprite_delist(front->attached);
        front->onlyMeetsBoards = 0;
        back->followsFloor = 0;

        back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;
        if (!noCombos)
            back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY),
                                      TO_PIXELS(front->posZ), walkSpeed);
        back->action = front->action = BRO_BARREL_BACK;
        break;

    case BRO_BARREL_BACK:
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
        back->step_jump();
        back->step_move(entries);
        break;

    case BRO_BARREL_RIDE:
    {
        u32 pad = (keys->held & DPAD_ANY) >> 4;
        u8 heading = gDpadHeadingTable[pad];

        if (heading != NO_HEADING)
            back->heading = heading;
        break;
    }
    }

    bro_resolve_room_contacts(front);
    front->check_move_end();
    front->stop_at_tiles();
    front->settle_on_floor(entries, false, false);

    switch (back->action)
    {
    case BRO_HAMMER_SWING:
    {
        u32 anim;
        u32 frame;
        u32 stopAnim;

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

        if (back->sprite->animDone)
            back->action = BRO_HAMMER_STOP_LOW;
        if (back->action == BRO_HAMMER_SWING)
            break;

        /* the hammer comes back from where it is: high up in frame 3, else on the ground */
        anim = back->sprite->anim;
        frame = back->sprite->frame;
        stopAnim = anim + 5;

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

        if (back->counter < HAND_CHARGE_FRAMES)
        {
            const struct GlowStep *step;
            u32 i;

            back->counter++;
            step = gBarrelHandChargeSteps;
            for (i = 0; i < 4; i++, step++)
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

        if (keys->held & back->button->key)
            break;
        if (back->counter < HAND_CHARGE_FRAMES)
        {
            back->end_hand();
            back->action = BRO_BARREL_RIDE;
            front->busy = 0;
            break;
        }

        sound_stop_song(back->index == 0 ? SOUND_FIRE_READY : SOUND_THUNDER_READY);
        back->action = BRO_HAND_THROW;
        back->sync_facing(1);
        back->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(back->index == 0 ? SOUND_FIRE_THROW : SOUND_THUNDER_THROW, -1);
        break;

    case BRO_HAND_THROW:
        if (!back->sprite->animDone)
            break;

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

    bro_resolve_room_contacts(back);
    back->check_move_end();
    back->stop_at_tiles();
    back->settle_on_floor(entries, false, false);

    switch (back->action)
    {
    case BRO_BARREL_MOUNT_UP:
        if (back->speedZ < 0)
        {
            back->action = front->action = BRO_BARREL_MOUNT_DOWN;
        }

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
        if (back->posZ + back->zOffset <= front->posZ + front->zOffset + PIXELS(22))
            back->zOffset = front->posZ + front->zOffset + PIXELS(22) - back->posZ;
        if (back->move_running() != 0)
            break;

        back->reset_jump();
        back->zOffset = front->zOffset + PIXELS(23);
        inAction = 0;
        back->hasShadow = 0;
        drawnInFront = 2;
        back->action = front->action = BRO_BARREL_RIDE;
        break;

    case BRO_BARREL_RIDE:
        back->posX += front->posX - front->prev.posX;
        back->posY += front->posY - front->prev.posY;
        back->posZ += front->posZ - front->prev.posZ;
        back->zOffset += front->zOffset - front->prev.zOffset;

        if (phase != ROOM_PLAY)
            break;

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

        if (back->zOffset > 0 && back->prev.standingOn == -1)
            break;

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
        if (fastMoves)
            bro_break_barrel(front);
        else
            bro_update_button(back, 1, 0);
        break;
    }
}

/* Luigi shrinks Mario with the hammer, or a mini Mario grows again. */
void Room::bros_start_resize()
{
    struct Bro *mario;
    struct Bro *luigi;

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

    luigi->button->actionSet = mario->button->actionSet = ACTIONS_MINI;
    luigi->busy = mario->busy = 1;
    luigi->joined = mario->joined = 1;
    luigi->airborne = 1;
    luigi->onTileCorners = 1;
    luigi->shadowOnGround = 1;
    maySwitch = 0;
    inAction = 1;
    luigi->state = OBJ_STATE_PLAY;

    if (front->index == 1)
        luigi->dir += 4;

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
    s32 maxHeight;
    s32 frontZ;
    s32 backZ;
    s32 jumpHeight;

    bros_halt(this);
    orderSwitched = 0;
    returnX = TO_PIXELS(back->posX);
    returnY = TO_PIXELS(back->posY);

    /* From less than 4 pixels away he jumps straight up. */
    back->posX &= ~0xFF;
    back->posY &= ~0xFF;

    back->prev.posX = back->posX;
    back->prev.posY = back->posY;
    if (back->posX >= front->posX - PIXELS(4) && back->posX <= front->posX + PIXELS(4) &&
        back->posY >= front->posY - PIXELS(4) && back->posY <= front->posY + PIXELS(4))
    {
        back->posX = front->posX;
        back->posY = front->posY;
    }

    back->action = front->action = BRO_MINI_JUMP;
    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    /* 48 pixels higher than the other stands */
    maxHeight = 48;
    frontZ = front->posZ + front->zOffset;
    backZ = back->posZ + back->zOffset;
    if (frontZ > backZ && (front->layers & back->layers) != 0)
        maxHeight = frontZ - backZ + 48;

    jumpHeight = TO_PIXELS((front->posZ + front->zOffset) - (back->posZ + back->zOffset)) + 48;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;
    back->jump_to_height(jumpHeight, underwater ? 53 : 107, walkSpeed);
    back->start_straight_move(MOVE_BY_FRAMES, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY), 0,
                              underwater ? 16 : 10);
    inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* One frame of shrinking, growing and the jump to mini Mario. */
void Room::bros_step_mini()
{
    if (back->action > BRO_MINI_HAND_BACK)
    {
        switch (back->action)
        {
        case BRO_MINI_JUMP:
        case BRO_MINI_JUMP_BLOCKED_UP:
        case BRO_MINI_JUMP_BLOCKED_DOWN:
        case BRO_MINI_JUMP_OFF_UP:
        case BRO_MINI_JUMP_OFF_DOWN:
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
            if (back->speedZ < 0 && ((back->objContact & OBJ_ABOVE) || (back->tileContact & TILE_ABOVE)))
            {
                u16 frames;

                back->action = front->action = BRO_MINI_JUMP_BLOCKED_DOWN;
                frames = back->moveTime;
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
                s32 height = 64 - TO_PIXELS(back->zOffset - front->jumpStartOffset);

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

            back->set_sprite(BRO_SPRITE_LUIGI);
            back->zOffset = front->posZ + front->zOffset + front->boxHeight - back->posZ;
            back->busy = front->busy = 1;
            back->action = front->action = BRO_MINI_JUMP_LAND;
            break;

        case BRO_MINI_JUMP_LAND:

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

            if (back->zOffset > 0 && back->prev.standingOn == -1)
                break;

            back->action = front->action = ACTION_STAND;
            back->joined = front->joined = 0;
            back->busy = front->busy = 0;

            back->state = OBJ_STATE_TURN_WALK;
            back->end_move();

            back->heading = DIR8_HEADING(back->dir);
            bros_line_up(0);
            inAction = 0;

            if (fastMoves)
                bros_start_resize();
            break;
        }
    }
    else
    {
        struct Bro *mario;
        struct Bro *luigi;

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

        bro_resolve_room_contacts(mario);

        if (luigi->action == BRO_GROW_STRETCH)
        {
            luigi->zOffset += PIXELS(4) << fastMoves;
        }
        else if (luigi->action == BRO_SHRINK_SWING || luigi->action == BRO_GROW_SWING ||
                 (luigi->action == BRO_GROW_SETTLE && luigi->state == OBJ_STATE_STILL))
        {
            luigi->step_jump();
            if (fastMoves)
                luigi->step_jump();
            if (!noCombos && luigi->posZ + luigi->zOffset < mario->posZ + mario->zOffset)
                luigi->zOffset = mario->posZ + mario->zOffset - luigi->posZ;
        }

        bro_resolve_room_contacts(luigi);

        switch (back->action)
        {
        case BRO_SHRINK_SWING:

            if (back->linkIndex == -1)
                back->linkIndex = back->prevLinkIndex;
            if (back->sprite->frameTime == animSpeed)
                front->sprite->scaleY = gShrinkHammerHeights[back->sprite->frame];
            if (front->sprite->scaleY < FIXED(1))
                front->spriteOfsY = -1;
            if (!back->sprite->animDone)
                break;

            timer = 20;
            sprite_set_anim(back->sprite, back->sprite->anim + 5, 0, NULL, 0);
            back->action = front->action = BRO_SHRINK_PAUSE;
            break;

        case BRO_SHRINK_PAUSE:
            if (--timer != 0)
                break;

            back->state = OBJ_STATE_TURN_WALK;
            back->set_sprite(BRO_SPRITE_LUIGI);
            front->set_sprite(BRO_SPRITE_MINI_MARIO);
            back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = FIXED(2) >> underwater;
            front->sprite->scaleY = FIXED(1);
            front->spriteOfsY = 0;
            back->shadowOnGround = 0;
            back->followsFloor = 0;

            if (!noCombos)
                back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY),
                                          TO_PIXELS(front->posZ + front->zOffset), walkSpeed);
            back->action = front->action = BRO_SHRINK_BACK;
            break;

        case BRO_SHRINK_BACK:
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
            if (mario->sprite->scaleY < FIXED(1))
                mario->spriteOfsY = -1;
            if (!luigi->sprite->animDone)
                break;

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
            mario->sprite->scaleX = gGrowWidths[timer] << 4;

            timer += 1 << fastMoves;
            if (timer >= 0 && timer < GROW_FRAMES)
                break;

            luigi->action = mario->action = BRO_GROW_STRETCH;
            luigi->state = OBJ_STATE_STILL;
            timer = 0;
            pauseTimer = 0;
            luigi->followsFloor = 0;
            break;

        case BRO_GROW_STRETCH:
            mario->sprite->scaleY = gGrowHeights[timer] << 4;
            if (mario->sprite->scaleY >= FIXED(1))
                mario->spriteOfsY = 0;
            if (timer >= 0 && timer < GROW_FRAMES)
                timer += 1 << fastMoves;

            pauseTimer += PIXELS(4) << fastMoves;
            if (pauseTimer < PIXELS(18))
                break;

            luigi->action = mario->action = BRO_GROW_SETTLE;
            luigi->state = OBJ_STATE_PLAY;
            luigi->sprite->animSpeed = -(animSpeed << fastMoves);
            luigi->followsFloor = 1;
            break;

        case BRO_GROW_SETTLE:
            mario->sprite->scaleY = gGrowHeights[timer] << 4;
            if (mario->sprite->scaleY >= FIXED(1))
                mario->spriteOfsY = 0;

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

            if (timer >= 0 && timer < GROW_FRAMES)
            {
                timer += 1 << fastMoves;
                if (timer >= 0 && timer < GROW_FRAMES)
                    break;
            }

            if (luigi->jumpFrame != -1)
                break;

            luigi->state = OBJ_STATE_TURN_WALK;
            back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;
            mario->sprite->scaleY = FIXED(1);
            mario->spriteOfsY = 0;

            if (front->index == 0 && !noCombos)
            {
                luigi->followsFloor = 0;
                luigi->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(mario->posX), TO_PIXELS(mario->posY),
                                           TO_PIXELS(mario->posZ + mario->zOffset), walkSpeed);
            }

            luigi->action = mario->action = BRO_GROW_BACK;
            break;

        case BRO_GROW_BACK:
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

    front->animSpeed = front->sprite->animSpeed = ANIM_SPEED(0.5);
    pairMove = PAIR_MOVE_DASH;
    play_sound(SOUND_FIRE_CHARGE, -1);
}

/* One frame of the dash. */
void Room::bros_step_dash()
{
    u32 moved = 0;
    u32 change;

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
        if (front->busy)
            break;

    case BRO_DASH_FALL:
        front_bro_set_heading(front->heading);
        front->step_motion(entries);
        moved = 1;
        break;
    }

    if (entering)
    {
        bros_check_on_map();
        if (!front->offMap)
            front->settle_on_floor(entries, false, true);
        bros_extend_trail();
    }
    else
    {
        bro_resolve_room_contacts(front);
        front->check_move_end();
        front->stop_at_tiles();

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
        bro_resolve_room_contacts(back);
        back->check_move_end();
        back->stop_at_tiles();
        back->settle_on_floor(entries, false, false);

        back_bro_update_slowdown();
        if (front->action <= BRO_DASH_CRASH_PAUSE && front->jumpFrame == -1)
            back->jumpFrame = front->jumpFrame;
    }

    change = DASH_GOES_ON;

    switch (back->action)
    {
    case BRO_DASH_CHARGE:
        if (timer < HAND_CHARGE_FRAMES)
        {
            struct ComboGlowStep *step;
            u32 i;

            timer++;
            step = gDashChargeSteps;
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

        if (fastMoves)
        {
            change = DASH_ENDS;
            break;
        }

        if (this->keys->held & back->button->key)
            break;
        if (timer < HAND_CHARGE_FRAMES)
        {
            sound_stop_song(SOUND_FIRE_CHARGE);
            change = DASH_ENDS;
            break;
        }

        sound_stop_song(SOUND_FIRE_READY);
        back->action = front->action = BRO_DASH_THROW;
        back->sync_facing(1);
        back->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(SOUND_FIRE_THROW, -1);
        break;

    case BRO_DASH_THROW:
        if (!back->sprite->animDone)
            break;

        back->state = OBJ_STATE_STILL;
        back->action = front->action = BRO_DASH_FLAME;
        sprite_set_anim(back->attached, GLOW_THROWN, 0, NULL, 0);
        back->attached->endMode = ANIM_HOLD_LAST;

        break;

    case BRO_DASH_FLAME:
        if (back->attached->anim != GLOW_THROWN)
            break;
        if (!back->attached->animDone)
            break;

        back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = PIXELS(1);
        back->busy = front->busy = 0;
        timer = 4;
        front->action = back->action = BRO_DASH_SPEED_UP;
        bros_line_up(0);
        back->state = OBJ_STATE_TURN_PLAY;
        sprite_set_anim(back->attached, GLOW_DASH, 0, NULL, 0);

        front->set_sprite(BRO_SPRITE_LUIGI_BURNS);
        back->set_sprite(BRO_SPRITE_MARIO_DASH);
        flying = 0;

        front->animSpeed = front->sprite->animSpeed = animSpeed;
        play_sound(SOUND_DASH, -1);
        break;

    case BRO_DASH_SPEED_UP:
    case BRO_DASH_SLOW_DOWN:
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
                    (back->action == BRO_DASH_SPEED_UP ? PIXELS(1) : -PIXELS(1)) >> underwater;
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
            s16 action;

            sound_stop_song(SOUND_DASH);
            action = front->action;
            if (action == BRO_DASH_RUN)
            {
                u32 heldUp = 0; /* straight on, and not as far as the speed says */
                s16 speedX = front->speedX;

                if (speedX == 0)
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

                    if (speedX < 0)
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
            else if (action == BRO_DASH_SPEED_UP)
            {
                change = DASH_ENDS;
            }
        }
        else if (back->action == BRO_DASH_RUN)
        {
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

            if (this->keys->held & front->button->key)
                change = DASH_SLOWS_DOWN;
        }

        if (back->action <= BRO_DASH_RUN && front->slopeDir)
            change = DASH_SLOWS_DOWN;
        break;

    case BRO_DASH_CRASH:
        if (--soundTimer == 0)
            play_sound(SOUND_DASH_CRASH, -1);
        if (--timer != 0)
            break;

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

        back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;

        change = DASH_ENDS;
        break;

    case BRO_DASH_FALL:
        if (back->jumpFrame == -1)
            back->action = BRO_DASH_LANDED;
        break;

    case BRO_DASH_BACK:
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

    if (front->action <= BRO_DASH_CRASH_PAUSE && back->action <= BRO_DASH_CRASH_PAUSE)
    {
        bro_check_exit(front, true, true, false);
        if (back->onTileCorners != 0)
        {
            back->onTileCorners = back->hits_tile();
            back->airborne = back->onTileCorners;
        }
    }

    if (front->action == BRO_DASH_LANDED && back->action == BRO_DASH_LANDED)
        change = DASH_ENDS;

    if ((phase <= ROOM_PLAY || phase == ROOM_MENU) && change != DASH_GOES_ON)
    {
        if (change == DASH_SLOWS_DOWN)
        {
            front->moveSpeed -= PIXELS(1);
            back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed;
            timer = 4;
            front->action = back->action = BRO_DASH_SLOW_DOWN;
        }
        else
        {
            back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;

            back->heading = DIR8_HEADING(back->dir);

            front->heading = DIR8_HEADING(front->dir);
            back->state = OBJ_STATE_TURN_WALK;
            front->state = OBJ_STATE_TURN_WALK;
            back->set_sprite(BRO_SPRITE_MARIO);
            front->set_sprite(BRO_SPRITE_LUIGI);
            sprite_delist(back->attached);

            front->animSpeed = front->sprite->animSpeed = animSpeed;
            sound_stop_song(SOUND_FIRE_READY);
            sound_stop_song(SOUND_DASH);

            if (!entering && change == DASH_WALK_BACK)
            {
                back->followsFloor = 0;

                back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY),
                                          TO_PIXELS(front->posZ), walkSpeed);
                back->action = front->action = BRO_DASH_BACK;
            }
            else
            {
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

    if (back->action >= BRO_DASH_SPEED_UP && back->action <= BRO_DASH_SLOW_DOWN)
        back->sprite->animSpeed = back->moveSpeed / 16;
    else
        back->sprite->animSpeed = animSpeed;
}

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
    s32 change;

    if (phase > ROOM_ENTER)
    {
        if (front->action >= BRO_SYNC_STAND && front->action <= BRO_SYNC_WALK &&
            back->action > BRO_SYNC_FLAME && back->action <= BRO_SYNC_WALK)
        {
            u16 speedX = 0;
            u16 speedY = 0;
            u8 heading;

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

            front->speedX = back->speedX = speedX;
            front->speedY = back->speedY = speedY;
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

        front->step_motion(entries);
        back->step_motion(entries);

        if (front->wasInZone || back->wasInZone)
            front->wasInZone = back->wasInZone = 1;
        if (!bro_check_exit(front, front->action == BRO_SYNC_WALK, true, false))
            bro_check_exit(back, front->action == BRO_SYNC_WALK, true, false);

        /* what stops one of them holds the other back as far; first the one who walks in front */
        struct Bro *first;
        struct Bro *second;
        s32 x;
        s32 y;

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

        second->posX -= x - first->posX;
        second->posY -= y - first->posY;
        x = second->posX;
        y = second->posY;

        bro_resolve_room_contacts(second);
        second->stop_at_tiles();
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

        front->settle_on_floor(entries, false, false);
        back->settle_on_floor(entries, false, false);
        mark_link(front);
        mark_link(back);
    }

    change = SYNC_GOES_ON;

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
            if (timer < HAND_CHARGE_FRAMES)
            {
                struct GlowStep *step;
                u32 i;

                timer++;
                step = gSyncChargeSteps;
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

            if (keys->held & back->button->key)
                break;
            if (timer < HAND_CHARGE_FRAMES)
            {
                sound_stop_song(SOUND_THUNDER_CHARGE);
                change = SYNC_ENDS;
                break;
            }

            sound_stop_song(SOUND_THUNDER_READY);
            back->action = front->action = BRO_SYNC_THROW;
            back->sync_facing(1);
            back->sprite->endMode = ANIM_HOLD_LAST;
            play_sound(SOUND_SYNC, -1);
            break;

        case BRO_SYNC_THROW:
            if (!back->sprite->animDone)
                break;

            back->state = OBJ_STATE_STILL;
            back->action = front->action = BRO_SYNC_FLAME;
            sprite_set_anim(back->attached, GLOW_THROWN, 0, NULL, 0);
            back->attached->endMode = ANIM_HOLD_LAST;

            break;

        case BRO_SYNC_FLAME:
        {
            struct FieldObj **entry;
            s32 i;

            if (back->attached->anim != GLOW_THROWN)
                break;
            if (!back->attached->animDone)
                break;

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

            entry = &entries[2];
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

            if (test_keys(KEYS_CHANGE_PLACES) || test_keys(KEYS_FRONT_BUTTON) ||
                test_keys(KEYS_BACK_BUTTON) || test_keys(KEYS_FRONT_SWITCH) || test_keys(KEYS_BACK_SWITCH))
            {
                play_buzzer();
            }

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

            if (back->zOffset == 0)
                back->followsFloor = 1;

            if (back->onTileCorners != 0)
            {
                back->onTileCorners = back->hits_tile();
                back->airborne = back->onTileCorners;
            }

            if (back->insideObj)
            {
                struct FieldObj **entry = &entries[2];
                s32 i;

                for (i = 0; i < entryCount - 2; i++, entry++)
                {
                    if (back->overlaps_obj(*entry))
                        break;
                }

                if (i == entryCount - 2)
                    back->insideObj = 0;
            }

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

            if (!syncStays)
                timer--;
            if (!fastMoves && timer > 0)
                break;
            change = SYNC_ENDS;
            break;

        case BRO_SYNC_BACK:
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
        back->walkSpeed = front->walkSpeed = back->moveSpeed = front->moveSpeed = walkSpeed;

        back->heading = DIR8_HEADING(back->dir);
        front->heading = DIR8_HEADING(front->dir);
        back->state = OBJ_STATE_TURN_WALK;
        front->state = OBJ_STATE_TURN_WALK;

        back->set_sprite(BRO_SPRITE_LUIGI);
        front->set_sprite(BRO_SPRITE_MARIO);
        sprite_delist(back->attached);
        sound_stop_song(SOUND_THUNDER_READY);
        sound_stop_song(SOUND_SYNC);

        if (change == SYNC_WALK_BACK)
        {
            back->followsFloor = 0;
            front->speedX = back->speedX = 0;
            front->speedY = back->speedY = 0;
            back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY),
                                      TO_PIXELS(front->posZ + front->zOffset), walkSpeed);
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

/* The one behind hits the other with the hammer although he does not know a technique for it: the other is
 * flat for a while. */
void Room::bros_start_squash()
{
    bros_stop(1, 1);
    bros_refresh_buttons(1);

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

    back->busy = front->busy = 1;
    back->joined = front->joined = 1;

    back->shadowOnGround = 1;
    back->airborne = 1;
    back->onTileCorners = 1;
    maySwitch = 0;
    inAction = 1;
    back->state = OBJ_STATE_TURN_PLAY;
    back->set_sprite(back->index == 0 ? BRO_SPRITE_MARIO_HAMMER : BRO_SPRITE_LUIGI_HAMMER);

    back->jump_to_height(TO_PIXELS(front->posZ + front->zOffset - (back->posZ + back->zOffset)) + 16,
                         BRO_JUMP_GRAVITY >> underwater, walkSpeed);
    back->sprite->endMode = ANIM_HOLD_LAST;
    timer = 0;
    soundTimer = 30;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* One frame of it, for both bros' variants. */
void Room::bros_step_squash()
{
    if ((back->action >= BRO_SQUASH_LUIGI_SWING && back->action <= BRO_SQUASH_LUIGI_RECOVER) ||
        (back->action >= BRO_SQUASH_MARIO_SWING && back->action <= BRO_SQUASH_MARIO_RECOVER))
    {
        u8 flatBro = front->index;
        s32 ownHeight;
        s32 frames = SQUASH_FRAMES;
        struct SquashSize *sizes = gSquashLuigiSizes;

        if (flatBro == 0)
            sizes = gSquashMarioSizes;

        ownHeight = LUIGI_HEIGHT;
        if (flatBro == 0)
            ownHeight = MARIO_HEIGHT;

        front->sprite->scaleX = sizes[timer].width << 4;
        front->sprite->scaleY = (sizes[timer].height << 8) / ownHeight;
        front->spriteOfsY = front->sprite->scaleY >= FIXED(1) ? 0 : -1;

        if (timer < frames)
            timer++;
    }

    switch (back->action)
    {
    case BRO_SQUASH_LUIGI_SWING:
    case BRO_SQUASH_MARIO_SWING:
        back->step_jump();
        if (!noCombos)
        {
            s32 frontZ;

            if (back->posZ + back->zOffset < (frontZ = front->posZ + front->zOffset))
                back->zOffset = frontZ - back->posZ;
        }

        if (!back->sprite->animDone)
            break;

        front->action++, back->action++;
        pauseTimer = 16;
        back->state = OBJ_STATE_STILL;
        back->sprite->endMode = ANIM_HOLD_LAST;
        break;

    case BRO_SQUASH_LUIGI_PAUSE:
    case BRO_SQUASH_MARIO_PAUSE:
        if (--pauseTimer == 0)
        {
            front->action++, back->action++;
            back->state = OBJ_STATE_STILL;
        }
        break;

    case BRO_SQUASH_LUIGI_LIFT:
    case BRO_SQUASH_MARIO_LIFT:
        back->zOffset += PIXELS(4);

        if ((pauseTimer += PIXELS(4)) >= PIXELS(18))
        {
            front->action++, back->action++;
            back->state = OBJ_STATE_PLAY;
            back->sprite->animSpeed = ANIM_SPEED(15);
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

        if (timer != SQUASH_FRAMES)
            break;
        if (back->jumpFrame != -1)
            break;

        front->action++, back->action++;
        back->shadowOnGround = 0;
        maySwitch = 1;
        front->sprite->scaleX = FIXED(1);
        front->sprite->scaleY = FIXED(1);
        front->spriteOfsY = 0;
        back->state = OBJ_STATE_TURN_WALK;
        front->state = OBJ_STATE_TURN_WALK;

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
        if (--timer == 0)
        {
            front->action++, back->action++;
            front->dir += 4;
            front->jump_at_speed(FIXED(2.48), DEFAULT_GRAVITY, -1);
            front->state = OBJ_STATE_PLAY;
        }
        break;

    case BRO_SQUASH_LUIGI_TURN:
    case BRO_SQUASH_MARIO_TURN:
    {
        s32 jumpFrame;

        front->step_jump();
        front->check_move_end();
        front->settle_on_floor(entries, false, false);
        jumpFrame = front->jumpFrame;
        if (jumpFrame != -1)
            break;

        front->action++, back->action++;
        front->set_sprite(front->index == 0 ? BRO_SPRITE_MARIO_COMPLAIN : BRO_SPRITE_LUIGI_COMPLAIN);
        timer = 60;
        play_sound(front->index == 0 ? SOUND_MARIO_COMPLAINS : SOUND_LUIGI_COMPLAINS, jumpFrame);
        break;
    }

    case BRO_SQUASH_LUIGI_COMPLAIN:
    case BRO_SQUASH_MARIO_COMPLAIN:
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

            back->followsFloor = 0;

            if (!noCombos)
            {
                back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY),
                                          TO_PIXELS(front->posZ), back->moveSpeed);
            }

            front->action++, back->action++;
        }
        break;

    case BRO_SQUASH_LUIGI_BACK:
    case BRO_SQUASH_MARIO_BACK:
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

    if (--soundTimer == 0)
        play_sound(SOUND_HAMMER_FLATTENS, -1);
}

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
    front->animSpeed = front->sprite->animSpeed = ANIM_SPEED(0.5);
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

    bro_resolve_room_contacts(front);
    bro_resolve_room_contacts(back);
    switch (back->action)
    {
    case BRO_BURN_LUIGI_CHARGE:
    case BRO_ZAP_MARIO_CHARGE:
        if (timer < HAND_CHARGE_FRAMES)
        {
            const struct ComboGlowStep *step;
            s32 i;
            s32 count;

            timer++;
            count = 4;

            if (back->action == BRO_BURN_LUIGI_CHARGE)
                step = gBurnChargeSteps;
            else
                step = gZapChargeSteps;

            for (i = 0; i < count; i++, step++)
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

        if (keys->held & back->button->key)
            break;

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
        front->step_jump();
        front->check_move_end();
        front->settle_on_floor(entries, false, false);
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
        if (--timer == 0)
        {
            front->dir += 4;
            front->jump_at_speed(FIXED(2.48), DEFAULT_GRAVITY, -1);
            front->state = OBJ_STATE_PLAY;
            front->action++, back->action++;
        }
        break;

    case BRO_BURN_LUIGI_TURN:
    case BRO_ZAP_MARIO_TURN:
        front->step_jump();
        front->check_move_end();
        front->settle_on_floor(entries, false, false);
        if (front->jumpFrame == -1)
        {
            front->set_sprite(front->index == 0 ? BRO_SPRITE_MARIO_COMPLAIN : BRO_SPRITE_LUIGI_COMPLAIN);
            front->action++, back->action++;
            timer = 60;
            sound_stop_song(back->index == 0 ? SOUND_FIRE_THROW : SOUND_THUNDER_THROW);
            play_sound(front->index == 0 ? SOUND_MARIO_COMPLAINS : SOUND_LUIGI_COMPLAINS, -1);
        }
        break;

    case BRO_BURN_LUIGI_COMPLAIN:
    case BRO_ZAP_MARIO_COMPLAIN:
        if (--timer == 0)
            finished = 1;
        break;

    case BRO_BURN_LUIGI_BACK:
    case BRO_ZAP_MARIO_BACK:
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

        if (!noCombos)
            back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY),
                                      TO_PIXELS(front->posZ), walkSpeed);
    }
}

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
            const struct ComboGlowStep *step;
            s32 i;
            s32 count;

            timer++;
            count = 4;

            if (back->action == BRO_BURN_LUIGI_CHARGE)
                step = gIdleBurnChargeSteps;
            else
                step = gIdleHandChargeSteps;

            for (i = 0; i < count; i++, step++)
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

        if (keys->held & back->button->key)
            break;

        if (timer < HAND_CHARGE_FRAMES)
        {
            sound_stop_song(back->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE);
            sprite_delist(back->attached);
            back->state = OBJ_STATE_TURN_WALK;
            back->set_sprite(front->index == 0 ? BRO_SPRITE_LUIGI : BRO_SPRITE_MARIO);
            back->followsFloor = 0;
            back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY),
                                      TO_PIXELS(front->posZ), back->moveSpeed);

            /* to the last step */
            back->action += 3;
            front->action += 3;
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

    case BRO_BARREL_HAND_THROW:
    case BRO_MINI_HAND_THROW:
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
        if (back->attached->anim == GLOW_THROWN && back->attached->animDone)
            sprite_set_anim(back->attached, GLOW_OUT, 0, NULL, 0);

        if (timer != 0 && --timer == 0)
        {
            sprite_delist(back->attached);
            back->state = OBJ_STATE_TURN_WALK;
            back->set_sprite(front->index == 0 ? BRO_SPRITE_LUIGI : BRO_SPRITE_MARIO);
            back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(front->posX), TO_PIXELS(front->posY), 0,
                                      back->moveSpeed);
            back->action++, front->action++;
            sound_stop_song(back->index == 0 ? SOUND_FIRE_CHARGE : SOUND_THUNDER_CHARGE);
        }
        break;

    case BRO_BARREL_HAND_BACK:
    case BRO_MINI_HAND_BACK:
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

    /* The button of the one in front goes back to the jump until the technique is over; then it does again what it did before. */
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
    struct FieldObj *whirlpool;

    back->action = front->action = BRO_SURF_TO_WHIRLPOOL;
    whirlpool = entries[front->contactIndex];
    front->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(whirlpool->posX), TO_PIXELS(whirlpool->posY), 0,
                               PIXELS(2));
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

/* One frame of surfing (BRO_SURF and on). */
void Room::bros_step_surf()
{
    s32 i;
    s32 oldTurn;
    u8 stoppedSides;
    struct WhirlpoolExit *way;
    s32 x;
    s32 y;
    u8 heading;
    s32 distance;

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

        if (phase >= ROOM_PLAY)
        {
            switch (back->action)
            {
            case BRO_SURF_SET_OUT:
                front->step_motion(entries);
                timer += front->speedX;
                if (timer < PIXELS(32))
                    break;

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
                if (!front->sprite->animDone)
                    break;

                back->action = front->action = BRO_SURF_PUSH_OFF;
                back->sync_facing(1);
                back->sprite->endMode = ANIM_HOLD_LAST;
                play_sound(SOUND_SURF_PUSH_OFF, -1);
                break;

            case BRO_SURF_PUSH_OFF:
                if (!front->sprite->animDone)
                    break;

                back->set_sprite(BRO_SPRITE_MARIO_SURF);
                front->set_sprite(BRO_SPRITE_LUIGI_BOARD);
                back->airborne = front->airborne = 0;
                back->action = front->action = BRO_SURF;
                /* fall through */

            case BRO_SURF:
                if (phase == ROOM_PLAY)
                {
                    /* the jump is lower while they brake */
                    if (front->zOffset == 0 && test_keys(KEYS_FRONT_BUTTON))
                    {
                        if (braking)
                        {
                            front->jump_at_speed(FIXED(2), FIXED(0.247), front->moveSpeed);
                            lowJump = 1;
                        }
                        else
                        {
                            front->jump_at_speed(FIXED(3.97), FIXED(0.247), front->moveSpeed);
                            lowJump = 0;
                        }

                        play_sound(SOUND_BRO_JUMP, -1);
                    }

                    if (test_keys(KEYS_CHANGE_PLACES) || test_keys(KEYS_BACK_BUTTON))
                        play_buzzer();
                }

                if (front->jumpFrame != -1)
                    (back->action = front->action = BRO_SURF_RISE);
                /* fall through */

            case BRO_SURF_RISE:
            case BRO_SURF_FALL:
            case BRO_SURF_SPLASH:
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

                if (timer > 0)
                    timer--;

                if (phase == ROOM_PLAY && !front->moveMode && !front->jumpRuns)
                {
                    /* the pad turns the board, in the air to any direction */
                    if (timer == 0 && front->moveSpeed > SURF_MIN_TURN_SPEED)
                    {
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

                    if (front->action == BRO_SURF && turnAngle == 0)
                        front->heading = DIR8_HEADING(front->dir);

                    /* back on the pad brakes */
                    braking = 0;

                    if (front->moveSpeed >= PIXELS(1) && turnAngle == 0)
                    {
                        u16 *row = &gSurfBrakeKeys[front->dir * 3];
                        s32 j;

                        for (j = 0; j < 3; j++, row++)
                        {
                            if ((keys->held & DPAD_ANY) == *row)
                            {
                                braking = 1;
                                front->moveSpeed -= SURF_BRAKE;
                                if (front->moveSpeed < PIXELS(1))
                                    front->moveSpeed = PIXELS(1);
                                break;
                            }
                        }
                    }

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

                    oldTurn = turned;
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

                front->speedX = front->moveSpeed * gSineTable[front->heading] / SINE_ONE;
                front->speedY = -front->moveSpeed * gCosineTable[front->heading] / SINE_ONE;

                front->step_motion(entries);
                switch (back->action)
                {
                case BRO_SURF_RISE:
                    if (front->speedZ < 0)
                        (back->action = front->action = BRO_SURF_FALL);
                    break;

                case BRO_SURF_FALL:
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
                    if (front->sprite->animDone)
                        (back->action = front->action = BRO_SURF);
                    else if (front->speedZ > 0)
                        (back->action = front->action = BRO_SURF_RISE);
                    break;
                }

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
                front->step_move(entries);
                if (front->move_running())
                    break;

                timer = 60;
                back->action = front->action = BRO_SURF_WHIRL;
                break;

            case BRO_SURF_WHIRL:
                if (timer % 2 == 0)
                    front->dir += 1;
                if (timer > 0)
                    timer--;
                if (timer != 0)
                    break;

                back->action = front->action = BRO_SURF_SINK;
                back->set_sprite(BRO_SPRITE_MARIO_SINK);
                front->set_sprite(BRO_SPRITE_LUIGI_BOARD_SINKS);
                back->restart_anim(1, -1, -1);
                front->restart_anim(1, -1, -1);

                back->sprite->endMode = ANIM_HOLD_LAST;
                front->sprite->endMode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_SINK:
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

                if (front->visible || back->visible || !leavesByWhirlpool)
                    break;

                for (way = gWhirlpoolExits; way->room != room; way++)
                    ;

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
                if (timer >= PIXELS(16))
                {
                    front->moveSpeed -= 8;
                    if (front->moveSpeed <= 7)
                        front->moveSpeed = 8;

                    front->speedX = front->moveSpeed * gSineTable[front->heading] / SINE_ONE;
                    front->speedY = -front->moveSpeed * gCosineTable[front->heading] / SINE_ONE;
                }

                timer += front->moveSpeed;

                front->step_motion(entries);
                if (timer >= PIXELS(80))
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

                back->end_move();
                back->heading = DIR8_HEADING(back->dir);
                back->state = OBJ_STATE_TURN_WALK;
                front->state = OBJ_STATE_PLAY;
                back->action = front->action = BRO_SURF_LIFT_HEAD;
                front->sync_facing(1);

                front->sprite->endMode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_LIFT_HEAD:
                if (!front->sprite->animDone)
                    break;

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

                back->state = OBJ_STATE_TURN_WALK;
                front->state = OBJ_STATE_TURN_WALK;
                front->dir += 4;
                front->heading = DIR8_HEADING(front->dir);
                back->set_sprite(BRO_SPRITE_MARIO);
                front->set_sprite(BRO_SPRITE_LUIGI);
                sound_stop_song(SOUND_SWIM);

                /* Mario goes to his place behind Luigi */
                x = front->posX;
                y = front->posY;
                heading = DIR8_HEADING(front->dir ^ 4);
                distance = followDistance;
                x += gSineTable[heading] * distance / SINE_ONE;
                y -= gCosineTable[heading] * distance / SINE_ONE;
                back->start_straight_move(MOVE_BY_SPEED, 0, TO_PIXELS(x), TO_PIXELS(y), 0, back->moveSpeed);

                back->moveStopsAtObjs = back->moveStopsAtTiles = 1;

                front->busy = 1;
                front->speedX = front->speedY = 0;
                back->action = front->action = BRO_SURF_BACK;
                break;

            case BRO_SURF_BACK:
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
            stoppedSides = front->stop_at_tiles();
            front->zOffset = zOffset;

            if (back->action == BRO_SURF && stoppedSides != 0)
            {
                if (!(front->dir & 1))
                {
                    if (stoppedSides & (1 << (front->dir >> 1)))
                    {
                        s32 reachesLand;

                        if (front->dir == DIR8_UP || front->dir == DIR8_LEFT || front->dir == DIR8_RIGHT)
                        {
                            s32 tileY;

                            s32 tileX =
                                front->posX +
                                (front->dir == DIR8_RIGHT ? front->tileBoxWidth : -front->tileBoxWidth) / 2;
                            tileY = front->posY + front->boxOfsY - front->tileBoxDepth;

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

                            reachesLand = true;
                            tileX = WHOLE_PIXELS(tileX + ONE_PIXEL - 1);
                            tileY = WHOLE_PIXELS(tileY + ONE_PIXEL - 1);
                            for (i = 2; i != 0; i--)
                            {
                                struct MapTile *tile = map->tile_at(TO_CELL(tileX), TO_CELL(tileY));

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

                        if (reachesLand)
                        {
                            timer = 0;

                            front->heading = DIR8_HEADING(front->dir);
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

            if (front->zOffset < 0)
                front->zOffset = 0;
            if (front->action == BRO_SURF)
                bro_check_exit(front, true, true, true);
        }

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

    front->check_move_end();
    back->check_move_end();
}
