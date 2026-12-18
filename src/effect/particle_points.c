/* agbcc: -fno-builtin */
/* Pair-of-hero item and fall states at its start, then effect spawning, particles, the iris
 * window effect and 3D point lists. */

#include <string.h>
#include "global.h"
#include "struct/world.h"
#include "struct/action_entry.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "struct/flags78_bits.h"
#include "struct/item_entry.h"
#include "struct/obj_flags79.h"
#include "struct/obj_flags76.h"
#include "struct/actor_part.h"
#include "struct/frame_rec.h"
#include "struct/frame_obj.h"
#include "struct/sys.h"
#include "struct/chain_node.h"
#include "struct/stream_obj.h"
#include "struct/owner_obj.h"
#include "struct/scroll_obj.h"
#include "struct/bits7_e.h"
#include "struct/light_ctx.h"
#include "struct/obj_a.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "actor/actor_motion.h"
#include "battle/battle_display.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "menu/char_menu.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "gfx/sprite_list.h"
#include "battle/partner_contact.h"
#include "actor/actor_inline.h"
#include "model_vertex.h"
#include "model_oam.h"
#include "menu/menu_objects.h"
#include "gfx/tile_slots.h"
#include "system/mt19937.h"
#include "text/text_printer.h"
#include "system/umull_high.h"
#include "system/interwork_glue.h"
#include "agb/libagbsyscall.h"
#include "globals.h"

#define ITEM_COUNT_UNUSABLE 0xFF /* the count of an item that can't be used */

extern u8 *gParty;
extern struct ItemEntry gItemTable[];
extern const u16 gEffectCodeTable[];


/*
 * Moves the object to the two heroes: its target is the midpoint of both heroes' targets (or the one
 * hero's whose partner field is set, when only one is), 0x40 px further along x, at the owner's
 * height. Starts the move at paramA0 px per frame, plays slot 0x11C and action 2, then waits in
 * obj_partner_action_timer.
 */
void obj_pair_midpoint_move_then_f3b4(struct Actor *obj)
{
    struct ActorPart *heroB;
    struct ActorPart *heroA;
    struct ActorPart *part;
    /* register variables (and the dead `if` below) keep the original's register use */
    register s32 *pTargetX asm("r3");
    s32 *pLast;
    s32 *pTargetH;

    part = (obj->owner)->part;
    /* the hero parts sit side by side; the first one's partner field is -1 */
    if (part->slot == -1)
    {
        heroA = part;
        heroB = part + 1;
    }
    else
    {
        heroA = part - 1;
        heroB = part;
    }
    if (heroA->slot != 0)
    {
        if (heroB->slot != 0)
        {
            pTargetX = &obj->targetX;
            *pTargetX = (heroA->targetX + heroB->targetX) / 2;
            pLast = &obj->targetY;
            *pLast = (heroA->targetY + heroB->targetY) / 2;
        }
        else
        {
            pLast = &obj->targetX;
            *pLast = heroA->targetX;
            obj->targetY = heroA->targetY;
            pTargetX = pLast;
        }
    }
    else
    {
        pLast = &obj->targetX;
        *pLast = heroB->targetX;
        obj->targetY = heroB->targetY;
        pTargetX = pLast;
    }
    pTargetH = &obj->targetZ;
    *pTargetH = (obj->owner)->part->targetH;
    *pTargetX += 0x4000;
    if (pTargetH == pLast)
        pTargetH = NULL;
    ((struct ObjFlags79 *)obj)->bit5 = 1;
    obj->motionSpeed = obj->paramA0 << 8;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    set_slot_value(0x11C, -1);
    sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_partner_action_timer;
}

/*
 * Item thief, waiting to strike: counts the timer down, then joins the active object list with
 * obj_random_slot_link_then_next (steal a mushroom) as its hit handler and link_slot_lookup_clear_11c
 * (stop song 0x11C) as its slot lookup, dashes at its owner's target point (speed 0x199) playing
 * action 7 and song 0x11C (set_slot_value), and waits for arrival in obj_action8_slot126_timer.
 */
void obj_timer_move_to_owner_then_f358(struct Actor *obj)
{
    struct ActorPart *victim;
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*)(struct Actor *))obj_random_slot_link_then_next;
        obj->handler60 = (void (*)(struct Actor *))link_slot_lookup_clear_11c;
        obj->targetX = (victim = (obj->owner)->part)->targetX;
        obj->targetY = victim->targetY;
        obj->targetZ = victim->targetH;
        ((struct ObjFlags79 *)obj)->bit5 = 1;
        obj->motionSpeed = 0x199;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 7, 0, 0);
        set_slot_value(0x11C, -1);
        obj->state = (void (*)(struct Actor *))obj_action8_slot126_timer;
    }
}

/* Counts the timer down; when it runs out: stops song 0x126, clears the owner's state and moves to
 * 0x40 px right of the owner's pair of parts (their midpoint, or the one that has a partner) at speed
 * 0x200, playing action 2 with the pose mirrored, and goes on to obj_slot_spawn_child_anim9. If an item
 * slot was taken (unk113 = 0x80 | slot), spawnLeft gets the object id for that item's kind. */
void obj_timer_pair_move_then_e640(struct Actor *obj)
{
    struct ActorPart *partB;
    struct ActorPart *partA;
    struct ActorPart *data;
    struct Sprite *pose;
    u8 *itemCode;
    s32 timer = obj->timer - 1;
    s32 poseByte;
    s32 mirror;
    s32 value;
    u32 code;
    register s32 *targetX asm("r3");
    s32 *dst;
    s32 *targetH;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        sound_stop_song(0x126);
        (obj->owner)->state = 0;
        data = (obj->owner)->part;
        if (data->slot == -1)
        {
            partA = data;
            partB = data + 1;
        }
        else
        {
            partA = data - 1;
            partB = data;
        }
        if (partA->slot != 0)
        {
            if (partB->slot != 0)
            {
                targetX = &obj->targetX;
                *targetX = (partA->targetX + partB->targetX) / 2;
                dst = &obj->targetY;
                *dst = (partA->targetY + partB->targetY) / 2;
            }
            else
            {
                dst = &obj->targetX;
                *dst = partA->targetX;
                obj->targetY = partA->targetY;
                targetX = dst;
            }
        }
        else
        {
            dst = &obj->targetX;
            *dst = partB->targetX;
            obj->targetY = partB->targetY;
            targetX = dst;
        }
        targetH = &obj->targetZ;
        *targetH = (obj->owner)->part->targetH;
        *targetX += 0x4000;
        /* never true: keeps the register vars live as the original's */
        if (targetH == dst)
            targetH = 0;
        ((struct ObjFlags79 *)obj)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        /* flip the pose's mirror bit (byte11 bit 6) */
        pose = obj->sprite;
        poseByte = pose->mirror;
        mirror = ((u32)poseByte << 25) >> 31;
        mirror = mirror ^ 1;
        mirror = mirror << 6;
        value = -0x41;
        value &= poseByte;
        value |= mirror;
        pose->mirror = value;
        obj->state = (void (*)(struct Actor *))obj_slot_spawn_child_anim9;
        itemCode = &obj->part->heldItem;
        code = *itemCode;
        if ((code & 0x80) && code != 0xFF)
        {
            u32 slotMask = 0x7F;
            s32 *spawnId = &obj->paramA8;
            u8 *table = (u8 *)gItemTable;
            s32 id = (table[(slotMask & *(volatile u8 *)itemCode) * 16 + 2] & 7) + 0x4188;

            *spawnId = id;
            ensure_code_entry(id);
        }
    }
}

/* Item thief, after running off with its loot (unless a message is up, and only for index 0):
 * if obj_random_slot_link_then_next got nothing (heldItem 0xFF), clears heldItem and plays action
 * 0x13; otherwise plays action 9 and sound 0xA3 (set_slot_value) and spawns the stolen item's sprite
 * (spawnLeft, set by obj_timer_pair_move_then_e640) above its head, facing the same way. Then waits
 * 0x30 frames in obj_timer_release_child_start_motion, which drops the sprite and walks back. */
void obj_slot_spawn_child_anim9(struct Actor *obj)
{
    struct Actor *itemSprite;

    if (is_state_busy())
    {
        return;
    }
    if (obj->motionLeft != 0)
    {
        return;
    }
    if (obj->part->heldItem == 0xFF)
    {
        /* index is 0 here: nothing held any more */
        obj->part->heldItem = obj->motionLeft;
        sprite_set_action((struct SpriteObj *)obj, 0x13, 0, 0);
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 9, 0, 0);
        set_slot_value(0xA3, -1);
        itemSprite = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, *(u16 *)&obj->paramA8, obj->baseX / 0x100 + 2, obj->baseY / 0x100 + 1,
                               obj->baseZ / 0x100 + 0x27, (((u32)obj->sprite->mirror << 25) >> 31), 1);
        obj->child = itemSprite;
        ((struct ObjFlags79Bit0 *)itemSprite)->bit0 = 1;
        itemSprite->owner = obj->owner;
        itemSprite->drawGroup = 0xFF;
        sprite_set_action((struct SpriteObj *)itemSprite, 0, 0, 0);
    }
    obj->timer = 0x30;
    obj->state = (void (*)(struct Actor *))obj_timer_release_child_start_motion;
}

/*
 * Counts the actor's timer down. When it runs out, releases the child object (if any), sends the
 * actor to its target point from its data, starts a motion at speed 0x200 and sets anim 2; the
 * actor then waits in obj_arrive_toggle_pose.
 */
void obj_timer_release_child_start_motion(struct Actor *obj)
{
    struct ActorPart *data;
    s32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s16)timer < 0)
    {
        if (obj->child != 0)
        {
            obj_release((struct PoolObj *)obj->child);
            obj->child = 0;
        }
        obj->targetX = (data = obj->part)->targetX;
        obj->targetY = data->targetY;
        obj->targetZ = data->targetH;
        ((struct ObjFlags79 *)obj)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 2, 0, 0);
        obj->state = (void (*)(struct Actor *))obj_arrive_toggle_pose;
    }
}

/* Hit handler of an item thief: steals one of the party's mushrooms (item ids 0-2) and holds it
 * in data->heldItem (0x80 | id, or 0xFF when the party has none). The pick is weighted: each
 * owned kind replaces the earlier pick with odds weight / (sum of weights so far), weights 70, 25
 * and 5. Then it runs the owner's handler68 and drops the hit object back to the ground. */
u32 obj_random_slot_link_then_next(struct Actor *obj, struct Actor *hit)
{
    s32 item = -1;
    u32 totalWeight = 0;
    u8 count;

    count = ((struct ItemCounts *)gParty)->count[0];
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight = 70;
        if ((u32)rand_below(totalWeight, mt19937_next()) < 70)
        {
            item = 0;
        }
    }
    count = ((struct ItemCounts *)gParty)->count[1];
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight += 25;
        if ((u32)rand_below(totalWeight, mt19937_next()) < 25)
        {
            item = 1;
        }
    }
    count = ((struct ItemCounts *)gParty)->count[2];
    if (count != 0 && count != ITEM_COUNT_UNUSABLE)
    {
        totalWeight += 5;
        if ((u32)rand_below(totalWeight, mt19937_next()) < 5)
        {
            item = 2;
        }
    }
    if (item != -1)
    {
        change_item_count((u8)item, -1);
        obj->part->heldItem = item | 0x80;
    }
    else
    {
        obj->part->heldItem = 0xFF;
    }
    if ((void (*)(struct Actor *))(obj->owner)->handler68 != 0)
    {
        ((void (*)(struct Actor *))(obj->owner)->handler68)(obj->owner);
    }
    hit->state = (void (*)(struct Actor *))obj_lower_height_512;
    return 1;
}

/* Spawns the sprite of the item in use (kind 0x4188 + the item's sprite index) at this obj,
   raised by its aim height, for the same owner and speed. When the sprite's mode is 1 or 2 it
   jumps to the owner's aim point, its arc height worked out from the owner's height (the Z offset
   for a hero's own body, else its frame box height). On landing, obj_rebuild_after_motion applies
   the item's effect to the owner. */
void obj_spawn_linked_child_jump(struct Actor *obj)
{
    struct World *world = gWorld;
    struct Actor *receiver = obj->owner;
    struct Actor *itemObj;
    struct ActionEntry *item;
    s32 height;
    s32 heightSq;

    item = world->curEntry; /* the item being used */
    itemObj = (struct Actor *)obj_spawn_linked((struct PoolObj *)obj, 0x4188 + item->kind, (struct PoolObj *)0);
    itemObj->baseZ += (s8)obj->ofsZ << 8;
    itemObj->posX = itemObj->baseX;
    itemObj->posY = itemObj->baseY;
    itemObj->posZ = itemObj->baseZ;
    ((struct Flags78Bits *)&itemObj->flags78)->kind = 1;
    itemObj->owner = obj->owner;
    itemObj->motionSpeed = obj->motionSpeed;
    if (((struct ObjFlags76 *)itemObj)->mode == 1 || ((struct ObjFlags76 *)itemObj)->mode == 2)
    {
        place_targets(itemObj, receiver->baseX / 0x100 + (s8)receiver->ofsX,
                      receiver->baseY / 0x100 + (s8)receiver->ofsY,
                      receiver->baseZ / 0x100 + (s8)receiver->ofsZ, -1);
        /* a hero's own body (embedded at its data + 8) uses its Z offset */
        if (receiver == (struct Actor *)((u8 *)receiver->part + 8))
        {
            height = (s8)receiver->ofsZ;
        }
        else
        {
            find_frame_entry((struct FrameObj *)receiver, 0);
            height = (s8)receiver->unk47;
        }
        height += receiver->baseZ / 0x100;
        heightSq = height * height;
        height += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x640, heightSq / 0x40 + 0x28);
        itemObj->arcHeight = height;
        set_motion_offsets(itemObj, 0x480);
    }
    itemObj->state = (void (*)(struct Actor *))obj_rebuild_after_motion;
}

/* Runs when a battle item has landed on its owner (its motion is done): spawns the effect, applies the
   item to the owner's HP, SP or stat boost, then releases the item. */
void obj_rebuild_after_motion(struct Actor *item)
{
    struct World **pw = &gWorld;
    struct Actor *owner = item->owner;
    s32 cursor;
    s32 t;

    step_motion(item);
    if (((struct ObjFlags79 *)item)->bit5)
    {
        effect_spawn_at(gEffectCodeTable[(*pw)->item349], owner->posX / 0x100, owner->posY / 0x100 + 2,
                        owner->posZ / 0x100 - 2, owner);
        t = (*pw)->curEntry->type - 1;
        switch (t)
        {
        case 0: /* HP */
            cursor = menu_cursor_pos(owner->part->hp, owner->part->maxHp, gWorld->curEntry->menuKind);
            popup_digit_spawn(cursor - owner->part->hp, owner->baseX / 0x100, owner->baseY / 0x100, owner->ofsZ, 1);
            owner->part->hp = cursor;
            break;
        case 1: /* cure: clear the status ailments */
            anim_stop_mode((struct AnimObj *)owner->part);
            anim_bit100_release((struct AnimObj *)owner->part);
            anim_end_mode((struct AnimObj *)owner->part);
            anim_bit8_scale10a((struct AnimObj *)owner->part);
            anim_bit20_scale10c((struct AnimObj *)owner->part);
            anim_bit80_scale11c((struct AnimObj *)owner->part);
            anim_clear_high_bits((struct AnimObj *)owner->part);
            break;
        case 10: /* SP */
            cursor = menu_cursor_pos(owner->part->sp, owner->part->maxSp, gWorld->curEntry->menuKind);
            popup_digit_spawn(cursor - owner->part->sp, owner->baseX / 0x100, owner->baseY / 0x100, owner->ofsZ, 1);
            owner->part->sp = cursor;
            break;
        case 11: /* HP and SP */
            cursor = menu_cursor_pos(owner->part->sp, owner->part->maxSp, gWorld->curEntry->menuKind);
            popup_digit_spawn(cursor - owner->part->sp, owner->baseX / 0x100 - 0xC, owner->baseY / 0x100 - 4, owner->ofsZ, 1);
            owner->part->sp = cursor;
            cursor = menu_cursor_pos(owner->part->hp, owner->part->maxHp, gWorld->curEntry->menuKind);
            popup_digit_spawn(cursor - owner->part->hp, owner->baseX / 0x100 + 0xC, owner->baseY / 0x100 + 4, owner->ofsZ, 1);
            owner->part->hp = cursor;
            break;
        case 12: /* stat boost A */
            effect_spawn_at(0xCB, owner->posX / 0x100, owner->posY / 0x100 + 2, owner->posZ / 0x100 - 2, owner);
            anim_set_motion_a((struct AnimObj *)owner->part, (u16)(gWorld->curEntry->menuKind + 0x100), 0xC8);
            anim_bit400_step((struct AnimObj *)owner->part, 0xC8);
            break;
        case 13: /* stat boost B */
            effect_spawn_at(0xCB, owner->posX / 0x100, owner->posY / 0x100 + 2, owner->posZ / 0x100 - 2, owner);
            anim_set_motion_b((struct AnimObj *)owner->part, (u16)(gWorld->curEntry->menuKind + 0x100), 0xC8);
            anim_chance_start((struct AnimObj *)owner->part, 0xC8);
            break;
        default:
            obj_release((struct PoolObj *)item);
            break;
        }
        obj_release((struct PoolObj *)item);
    }
}


struct PartnerObj;

/* ActorPose.flags: the current animation has finished. */
#define POSE_ANIM_DONE 0x08

 /* An effect script run by fx_script_step: a list of u16 commands, each followed by its
 * arguments and then the frames to wait (or one of the FX_WAIT_ codes) before the next. */
struct FxSpawnList
{
    s32 pad0;
    s32 active;
    struct Actor *owner;
    u16 *cursor;
    s16 delay;
    s16 baseX;
    s16 baseY;
    s16 baseH;
};

/* fx->delay values below 0: what to wait for before the next command */
enum FxWait
{
    FX_WAIT_END = -1,          /* the script is over */
    FX_WAIT_OWNER_IDLE = -2,   /* until the owner has no state left to run */
    FX_WAIT_NOT_BUSY = -3,     /* until is_state_busy() is false */
    FX_WAIT_OWNER_LANDED = -4, /* until the owner is at its target height */
};

/* Effect script commands; any other value spawns that effect at base + (x, y, h). */
enum FxOp
{
    FX_OP_OWNER_DONE = 0xFFFF,           /* stop the owner's data task */
    FX_OP_OWNER_DETACH = 0xFFFE,         /* detach the owner's pose */
    FX_OP_TIMED_SPRITE = 0xFFFD,         /* tile, value, frames */
    FX_OP_DISPLAY_FINISH = 0xFFFC,
    FX_OP_SPECIAL_MODE_ENTER = 0xFFFB,   /* mode */
    FX_OP_IRIS_ROWS = 0xFFFA,            /* x, y, h, size */
    FX_OP_SPECIAL_MODE_LEAVE = 0xFFF9,
    FX_OP_POINTS_LOAD = 0xFFF8,          /* index into gOffsetRows */
    FX_OP_POINTS_SCALE = 0xFFF7,         /* x, y, z */
    FX_OP_POINTS_ROTATE_SHIFTED = 0xFFF6, /* angle */
    FX_OP_POINTS_ROTATE_Y = 0xFFF5,      /* angle */
    FX_OP_POINTS_ROTATE = 0xFFF4,        /* angle */
    FX_OP_POINTS_OFFSET = 0xFFF3,        /* x, y, z */
    FX_OP_OUTLINE_ROWS = 0xFFF2,         /* x, y, h */
    FX_OP_FRAME_PAIR = 0xFFF1,           /* frame */
    FX_OP_FADE_CLEAR = 0xFFF0,
    FX_OP_SCROLL = 0xFFEF,               /* slot, value */
    FX_OP_STRIP_UPLOAD_TASK = 0xFFEE,    /* 3 words of strip */
    FX_OP_STRIP_UPLOAD_OWNER = 0xFFED,   /* 3 words of strip */
    FX_OP_SOUND = 0xFFEC,                /* sound id */
    FX_OP_SLOTS_REFRESH_TASK = 0xFFEB,   /* mask */
    FX_OP_SLOTS_REFRESH = 0xFFEA,        /* mask */
    FX_OP_OWNER_ACTION = 0xFFE9,         /* arg, action */
};

struct Particle
{
    u8 filler0[0x4];
    s32 posX;
    s32 posH;
    s32 posY;
    s16 x;
    s16 dh;
    s16 y;
    s16 timer;
    s16 dx;
};

/* The script effect_obj_frame runs: a header, then the data its node functions read. */
struct NodeFxHeader
{
    u16 flags; /* bits 0-5: the node kind (gNodeSpawnFns/gNodeUpdateFns), bits 6-7: projection */
    u8 filler2[4];
    s16 duration; /* frames to run, 0: until the nodes are gone */
};

/* One sprite node of a node effect: a point drawn as an 8x8 OAM entry. */
struct FxNode
{
    struct FxNode *next;
    s32 x;
    s32 y;
    s32 depth;
    u8 filler10[0x16 - 0x10];
    s16 alive;
};

/* A node effect (effect_obj_frame): spawns its nodes, moves them and draws them around (x, y, h). */
struct NodeFxObj
{
    u8 filler0[4];
    u32 callback;
    struct FxNode *nodes;
    struct NodeFxHeader *script;
    s16 toSpawn;
    s16 x;
    s16 y;
    s16 h;
    s16 frame;
};

/* Plays three keyframe tracks from gDeltaTable on its owner (see fx_tick_move_records). Each track is an
 * index into gDeltaTable, 0 once the track is over; script holds their first indices minus 1. */
struct FxMove
{
    u8 filler0[0x4];
    s32 active;
    struct Actor *owner;
    u16 *script;
    u16 timer;
    s16 x; /* offset track: (dx, dy, last frame) per key */
    s16 y; /* size track: (w, h, last frame) per key */
    s16 h; /* action track: (frame, action) per key */
};

struct MoveNode
{
    struct MoveNode *next;
    u8 filler4[0x4];
    u8 record[0x8];
    struct Sprite *tag;
};

struct FxSpawnFlags1B
{
    u8 filler0[0x1B];
    u8 lo7 : 7;
    u8 bit7 : 1;
};

struct SpawnedBits11
{
    u8 filler0[0x11];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 hi1 : 1;
};

struct DataFlags111
{
    u8 filler0[0x111];
    u8 bit0 : 1;
    u8 hi7 : 7;
};

struct FxScriptTask
{
    u8 filler0[0xC];
    s32 valueC;
    u16 delay10;
};

/* What effect_spawn_at builds on the stack for an effect run by a routine: the routine is called
 * on it once, and if it left a state to run, the block is copied into a list-40 task. */
struct FxTaskData
{
    u32 link;
    void (*state)();
    struct Actor *owner;
    s16 *cursor;
    s16 delay;
    s16 x;
    s16 y;
    s16 h;
    u32 unk18;
};

struct PoseBits1E
{
    u8 filler0[0x1E];
    u8 palette : 4;
    u8 hi4 : 4;
};

struct PoseBits29
{
    u8 filler0[0x29];
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 hi6 : 6;
};

struct RingNode;
void task_list_remove(struct RingNode *head);
void obj_detach_active(void *obj);
void draw_sprite_small(u32 kind, u32 x, u32 y);
struct TaskNode;
struct TaskNode *task_create_list_40(void *fn);
void display_finish(u32 a, s32 b);
extern s16 gOffsetRows[];
struct TaskNode *task_push_list_50(void *next, void *obj);
struct TaskNode *task_create_list_4c(void *fn, void *obj);

extern const s16 gDeltaTable[];
extern const u8 gPairFxTag[];
struct TaskNode *task_create_list_44(void *fn);
void queue_display_entry(u32 kind, void *text, void *dst, u32 size, u32 a, u32 b);

struct SpriteObj;
void sprite_set_action(struct SpriteObj *obj, s32 mode, s32 image, s32 flags);
void sprite_load_tables(u32 index);
void ensure_code_entry(u32 id);
u32 is_state_busy(void);
void obj_list_push_default(struct SpriteObj *obj);
void obj_list_remove(struct SpriteObj *obj);

/* Waits for the current sprite action to end. Then, if the actor holds an item, spawns the item's
 * object (kind codeId, facing the same way as the actor) 20 px behind and 20 px above its base,
 * which jumps to the owner's target (obj_begin_jump_to_data) and gives the item back if it is
 * released early (obj_unlink_release_code). The actor itself plays action 12 and goes on to
 * obj_pose_active_arrive. */
void obj_state_spawn_child(struct Actor *obj)
{
    struct Sprite *pose = obj->sprite;

    if (pose->flags.byte & 8)
    {
        struct ActorPart *data = obj->part;

        if (data->heldItem & 0x80)
        {
            struct Actor *item;

            item = (struct Actor *)obj_spawn((struct PoolObj *)data, *(u16 *)&obj->paramA8, obj->baseX / 0x100 - 0x14,
                             obj->baseY / 0x100 - 1, obj->baseZ / 0x100 + 0x14,
                             ((u32)pose->mirror << 25) >> 31, 1); /* bit 6: flipped */
            obj->child = item;
            item->flags78 = item->flags78 & 0x1F;
            copy_flags77_bits(obj, item);
            item->state = (void (*)(struct Actor *))obj_begin_jump_to_data;
            item->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
            item->anim = (const u8 *)(s32)obj->anim;
            item->owner = obj->owner;
            obj_list_push_default((struct SpriteObj *)item);
            item->handler58 = (void (*))obj_unlink_release_code;
            item->param9C = obj->param9C;
            item->paramA0 = obj->paramA0;
            item->paramA4 = obj->paramA4;
            item->paramA8 = obj->paramA8;
            item->drawGroup = 0xFF;
            sprite_set_action((struct SpriteObj *)item, 0, 0, 0);
        }
        obj->anim = 0;
        sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = (void (*)(struct Actor *))obj_pose_active_arrive;
    }
}

/* One frame of a falling object that is settling: damps its X/Y offsets by 253/256, steps its height
 * offset by dhStep (gravity) and places it at its base point plus the offsets. Once the height offset is
 * no longer positive and it has reached its ground height, it lands there and is released. */
void obj_fall_settle_step(struct Actor *obj)
{
    s32 scaled;
    s32 height;

    scaled = obj->dx * 253;
    if (scaled < 0)
    {
        scaled += 0xFF;
    }
    obj->dx = scaled >> 8;

    scaled = obj->dy * 253;
    if (scaled < 0)
    {
        scaled += 0xFF;
    }
    obj->dy = scaled >> 8;

    obj->dh = (u16)obj->dh + obj->dhStep;
    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    height = obj->baseZ + obj->dh;
    obj->posZ = height;
    if (obj->dh <= 0)
    {
        if (height <= obj->ground)
        {
            obj->posZ = obj->ground;
            obj_release((struct PoolObj *)obj);
        }
    }
}


/* Sends the object 64 px right of the owner pair's targets (their midpoint when both are there,
 * else the one that is) at the owner's target height, moving at speed paramA0; plays sound 0x11C
 * and action 0xD, then waits in obj_wait_link_then_timer. */
void obj_begin_move_pair(struct Actor *obj)
{
    struct ActorPart *owner_data = (obj->owner)->part;
    struct ActorPart *first;
    struct ActorPart *second;
    register s32 *pTargetX asm("r3");
    s32 *pLast;
    s32 *pTargetH;

    if (owner_data->slot == -1)
    {
        first = owner_data;
        second = owner_data + 1;
    }
    else
    {
        first = owner_data - 1;
        second = owner_data;
    }
    if (first->slot != 0)
    {
        if (second->slot != 0)
        {
            pTargetX = &obj->targetX;
            *pTargetX = (first->targetX + second->targetX) / 2;
            pLast = &obj->targetY;
            *pLast = (first->targetY + second->targetY) / 2;
        }
        else
        {
            pLast = &obj->targetX;
            *pLast = first->targetX;
            obj->targetY = first->targetY;
            pTargetX = pLast;
        }
    }
    else
    {
        pLast = &obj->targetX;
        *pLast = second->targetX;
        obj->targetY = second->targetY;
        pTargetX = pLast;
    }
    pTargetH = &obj->targetZ;
    *pTargetH = ((obj->owner)->part)->targetH;
    *pTargetX += 0x4000;
    /* never true: only keeps the pointers in r1-r3 */
    if (pTargetH == pLast)
        pTargetH = 0;
    ((struct ObjFlags79 *)obj)->bit5 = 1;
    obj->motionSpeed = obj->paramA0 << 8;
    obj->motionStart = 0;
    start_motion((struct MotionObj *)obj);
    set_slot_value(0x11C, -1);
    sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
    obj->state = (void (*)(struct Actor *))obj_wait_link_then_timer;
}

/* Counts the timer down; once it has run out: starts sound 0x11A, joins the object list with
 * contact handlers that stop that sound again (part_unlink_clear_11a / part_lookup_clear_11a),
 * moves at speed 0x200 to the owner's data target with action 0x12, and leaves 0x30 frames to
 * obj_timer_release_move_pair. */
void obj_timer_begin_move_to_data(struct Actor *obj)
{
    u32 timer = obj->timer - 1;

    obj->timer = timer;
    if ((s32)(timer << 16) < 0) /* (s16)timer < 0 */
    {
        set_slot_value(0x11A, -1);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->handler58 = (void (*))(s32 (*))part_unlink_clear_11a;
        obj->handler5C = (void (*)(struct Actor *))(s32 (*)(struct Actor *, s32, s32))part_lookup_clear_11a;
        obj->targetX = ((obj->owner)->part)->targetX;
        obj->targetY = ((obj->owner)->part)->targetY;
        obj->targetZ = ((obj->owner)->part)->targetH;
        ((struct ObjFlags79 *)obj)->bit5 = 1;
        obj->motionSpeed = 0x200;
        obj->motionStart = 0;
        start_motion((struct MotionObj *)obj);
        sprite_set_action((struct SpriteObj *)obj, 0x12, 0, 0);
        obj->timer = 0x30;
        obj->state = (void (*)(struct Actor *))obj_timer_release_move_pair;
    }
}

/* Once nothing is linked to it and its timer has run out: stops sound 0x11A, leaves the object
 * list and moves (speed 0x200, action 13) to 0x40 px past the pair's midpoint (or the one of the
 * pair still there) at the owner's target height, then idles until unlinked. */
void obj_timer_release_move_pair(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        u32 timer = obj->timer - 1;

        obj->timer = timer;
        if ((s32)(timer << 16) < 0)
        {
            struct ActorPart *data;
            struct ActorPart *first;
            struct ActorPart *second;
            register s32 *targetX asm("r3");
            s32 *lastSet;
            s32 *targetH;

            sound_stop_song(0x11A);
            obj_list_remove((struct SpriteObj *)obj);
            data = (obj->owner)->part;
            if (data->slot == -1)
            {
                first = data;
                second = data + 1;
            }
            else
            {
                first = data - 1;
                second = data;
            }
            if (first->slot != 0)
            {
                if (second->slot != 0)
                {
                    targetX = &obj->targetX;
                    *targetX = (first->targetX + second->targetX) / 2;
                    lastSet = &obj->targetY;
                    *lastSet = (first->targetY + second->targetY) / 2;
                }
                else
                {
                    lastSet = &obj->targetX;
                    *lastSet = first->targetX;
                    obj->targetY = first->targetY;
                    targetX = lastSet;
                }
            }
            else
            {
                lastSet = &obj->targetX;
                *lastSet = second->targetX;
                obj->targetY = second->targetY;
                targetX = lastSet;
            }
            targetH = &obj->targetZ;
            *targetH = ((obj->owner)->part)->targetH;
            *targetX += 0x4000;
            if (targetH == lastSet)
                targetH = 0;
            ((struct ObjFlags79 *)obj)->bit5 = 1;
            obj->motionSpeed = 0x200;
            obj->motionStart = 0;
            start_motion((struct MotionObj *)obj);
            sprite_set_action((struct SpriteObj *)obj, 0xD, 0, 0);
            obj->state = (void (*)(struct Actor *))obj_state_idle_if_unlinked;
        }
    }
}

/* An object with no link (obj->link == 0) switches to wait_for_index. */
void obj_state_idle_if_unlinked(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = (void (*)(struct Actor *))(void (*)(struct Actor *))wait_for_index;
    }
}

/* Stops the 0x11A sound (the one the actor plays while it waits), then looks up a and b on the object. */
u32 part_lookup_clear_11a(struct Actor *obj, u32 a, u32 b)
{
    sound_stop_song(0x11A);
    return lookup_part(obj, a, b);
}

/* Stops sound 0x11A (started by obj_timer_begin_move_to_data) and unlinks obj from partner. Used as the
   handler58 callback. */
u32 part_unlink_clear_11a(struct Actor *obj, struct PartnerObj *partner, u32 mode)
{
    sound_stop_song(0x11A);
    return partner_link_update((struct PartnerObj *)obj, partner, mode);
}

/* Waits until the object is unlinked (link == 0), then stops song 0x11C, starts action 0x11 when the
   owner's partner is present (0xF otherwise), loads the timer from param9C and moves on to
   obj_timer_begin_move_to_data. */
void obj_wait_link_then_timer(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x11C);
        sprite_set_action((struct SpriteObj *)obj, ((obj->owner)->part)->slot != -1 ? 0x11 : 0xF, 0, 0);
        obj->timer = obj->param9C;
        obj->state = (void (*)(struct Actor *))obj_timer_begin_move_to_data;
    }
}

/* Ends the object's state (it goes to obj_finish_now) and gives back the item it holds, if any: the
   item's count goes up by one and heldItem is cleared. Used when a stolen item is released early. */
s32 obj_unlink_release_code(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_finish_now;
    if ((obj->part)->heldItem & 0x80)
    {
        change_item_count((obj->part)->heldItem & 0x7F, 1);
        (obj->part)->heldItem = 0;
    }
    return 1;
}

/* Starts a jump to the owner's target point: the target height becomes obj->ground, the jump's dh step
 * is computed from the offset to that point, then the object moves to obj_fall_settle_step. */
void obj_begin_jump_to_data(struct Actor *obj)
{
    s32 *ground = &obj->ground;
    struct ActorPart *data = (obj->owner)->part;
    s32 targetH = data->targetH;

    *ground = targetH;
    obj->dhStep = jump_velocity(&obj->dx, (s16 *)((u8 *)ground + 0x18), &obj->dh,
                                data->targetX - obj->baseX, data->targetY - obj->baseY,
                                targetH - obj->baseZ, 0x2800, 0x7CC, 0xFD, 0);
    obj->state = (void (*)(struct Actor *))obj_fall_settle_step;
}

/* Once the pose's animation has finished, plays sprite action 0 and calls on_arrive, the arrival hook for the object's state. */
void obj_pose_active_arrive(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        on_arrive(obj);
    }
}

/* Lowers the object by 0x200 (2 px) of height each frame, stopping at ground level (posH 0). */
void obj_lower_height_512(struct Actor *obj)
{
    if (obj->posZ > 0x200)
    {
        obj->posZ = obj->posZ - 0x200;
    }
    else
    {
        obj->posZ = 0;
    }
}

/* Once obj's link is 0, plays action 0, flips bit 0x40 of pose->byte11 (set if it was clear, cleared if it was set),
 * then calls on_arrive. */
void obj_arrive_toggle_pose(struct Actor *obj)
{
    struct Sprite *pose;
    s32 flags;
    s32 bit;
    s32 cleared;

    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        pose = obj->sprite;
        flags = pose->mirror;
        bit = ((u32)flags << 25) >> 31;
        bit = bit ^ 1;
        bit = bit << 6;
        cleared = -0x41 & flags;
        cleared = cleared | bit;
        pose->mirror = cleared;
        on_arrive(obj);
    }
}

/* Item thief, once its dash ends (no link): switches to action 8, plays song 0x126 and waits 0x30 frames,
 * then goes on to obj_timer_pair_move_then_e640. */
void obj_action8_slot126_timer(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
        set_slot_value(0x126, -1);
        obj->timer = 0x30;
        obj->state = (void (*)(struct Actor *))obj_timer_pair_move_then_e640;
    }
}

/* Stops sound 0x11C, then looks up obj's link slot with lookup_link_slot. Used as a handler60
   callback. */
u32 link_slot_lookup_clear_11c(struct Actor *obj, u32 a, u32 b)
{
    sound_stop_song(0x11C);
    return lookup_link_slot(obj, a, b);
}

/* Once the object has no link, starts its partner's action (6 when the owner has a partner, else 4),
 * stops song 0x11C, and sets the timer for the move back to the owner. */
void obj_partner_action_timer(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, ((obj->owner)->part)->slot != -1 ? 6 : 4, 0, 0);
        sound_stop_song(0x11C);
        obj->timer = obj->param9C;
        obj->state = (void (*)(struct Actor *))obj_timer_move_to_owner_then_f358;
    }
}

/* Step: switches the object to obj_wait_not_busy_then_begin_pair, which waits until no state is busy
 * before it starts the pair move. Returns 1. */
s32 sprite_state_chain_e(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_not_busy_then_begin_pair;
    return 1;
}

/* Step: switches the object to obj_load_code_entry_then_wait, which loads the code entry of the item it holds;
 * returns 1 (step done). */
s32 obj_enter_load_code_entry(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_load_code_entry_then_wait;
    return 1;
}

/* Entry step: moves the actor into obj_select_code_entry_world, which picks the held item's code entry. */
s32 obj_enter_select_code_entry_world(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_select_code_entry_world;
    return 1;
}

/* Enter step: switches the object to obj_wait_not_busy_then_e321, which waits until it is not busy on the next frame. Returns 1 (step done). */
s32 obj_enter_wait_not_busy_then_e321(struct Actor *obj)
{
    obj->state = (void (*)(struct Actor *))obj_wait_not_busy_then_e321;
    return 1;
}

/* Picks one of four next states at random (0-3). Each waits until the object's state is not busy, then
   runs its own chain of poses; the chosen one becomes the object's next state. Returns 1. */
s32 obj_random_next_state(struct Actor *obj)
{
    u32 pick = rand_below(4, mt19937_next());

    switch (pick)
    {
    case 0:
        obj->state = (void (*)(struct Actor *))obj_wait_not_busy_then_e321;
        break;
    case 1:
        obj->state = (void (*)(struct Actor *))obj_select_code_entry_world;
        break;
    case 2:
        obj->state = (void (*)(struct Actor *))obj_load_code_entry_then_wait;
        break;
    case 3:
        obj->state = (void (*)(struct Actor *))obj_wait_not_busy_then_begin_pair;
        break;
    }
    return 1;
}

/* While the game state is busy, keeps waiting. Once it's free, hands the object over to obj_begin_move_pair. */
void obj_wait_not_busy_then_begin_pair(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = (void (*)(struct Actor *))obj_begin_move_pair;
    }
}

/* Ends an actor object at once by releasing it. */
void obj_finish_now(struct Actor *obj)
{
    obj_release((struct PoolObj *)obj);
}

/* If the object holds an item (heldItem bit 7 set and not 0xFF), points its codeId at that item's
 * effect code (0x4188 + the item's fx, the third byte of its gItemTable row), loads that code entry
 * and waits until the object is not busy. Otherwise it has nothing to load and clears the state. */
void obj_load_code_entry_then_wait(struct Actor *obj)
{
    u8 *heldItem = &(obj->part)->heldItem;
    u32 held = *heldItem;
    void (*nextState)(struct Actor *);

    if ((held & 0x80) == 0)
    {
        nextState = 0;
    }
    else if (held == 0xFF)
    {
        nextState = 0;
    }
    else
    {
        u32 indexMask = 0x7F;
        u32 *codeIdSlot = &obj->paramA8;
        u8 *itemTable = (u8 *)gItemTable;
        u32 codeId = (itemTable[(indexMask & *(volatile u8 *)heldItem) * 16 + 2] & 7) + 0x4188;

        *codeIdSlot = codeId;
        ensure_code_entry(codeId);
        nextState = obj_wait_not_busy_action10;
    }
    obj->state = (void (*)(struct Actor *))nextState;
}

/* Makes the item the actor holds (data->heldItem: bit 7 set, bits 0-6 its gItemTable index, 0xFF none) the
   world's current item (gWorld 0x349 index, 0x2DC row pointer), loads its sprite tables and moves on to
   obj_action10_pose_mode. With no item the state is cleared. */
void obj_select_code_entry_world(struct Actor *obj)
{
    u32 itemIndex = (obj->part)->heldItem;
    void (*next)(struct Actor *);

    if ((itemIndex & 0x80) == 0)
    {
        next = 0;
    }
    else if (itemIndex == 0xFF)
    {
        next = 0;
    }
    else
    {
        itemIndex = itemIndex & 0x7F;
        gWorld->item349 = itemIndex;
        *(u8 **)&gWorld->curEntry = (u8 *)gItemTable + (itemIndex << 4);
        sprite_load_tables(itemIndex);
        obj->motionSpeed = 0x100;
        next = obj_action10_pose_mode;
    }
    obj->state = (void (*)(struct Actor *))next;
}

/* Waits while the world is busy (is_state_busy). Once it is free, moves the pair's midpoint
 * (obj_pair_midpoint_move_then_f3b4), then goes on to obj_partner_action_timer. */
void obj_wait_not_busy_then_e321(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        obj->state = (void (*)(struct Actor *))obj_pair_midpoint_move_then_f3b4;
    }
}

/* Waits until is_state_busy() is false (the world is free); then plays sprite action 0xA in pose
 * mode 1 and moves on to obj_pose_active_action11. */
void obj_wait_not_busy_action10(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = (void (*)(struct Actor *))obj_pose_active_action11;
    }
}

/* Plays sprite action 10, sets the pose to hold its last frame (mode 1), and makes obj_pose_active_action11_notify (which waits for the pose to finish) the next state. */
void obj_action10_pose_mode(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
    obj->sprite->flags.bits.mode = 1;
    obj->state = (void (*)(struct Actor *))obj_pose_active_action11_notify;
}

/* Waits for the pose's animation to finish (POSE_ANIM_DONE); then plays sprite action 0xB in pose
 * mode 1 and moves on to obj_state_spawn_child. */
void obj_pose_active_action11(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = (void (*)(struct Actor *))obj_state_spawn_child;
    }
}

/* Once the pose's animation has finished (flags bit 3): plays sprite action 0xB in pose mode 1,
 * sets slot 0x128 to -1 (the notify variant of obj_pose_active_action11) and moves on to
 * obj_wait_idle_then_action12. */
void obj_pose_active_action11_notify(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0xB, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        set_slot_value(0x128, -1);
        obj->state = (void (*)(struct Actor *))obj_wait_idle_then_action12;
    }
}

/* State: once the pose's animation has finished (flags bit 3), waits until the world is free.
   Then it spawns the linked child jump, starts action 0xC, sets the pose mode to 1 and moves
   on to obj_pose_active_arrive_idle. */
void obj_wait_idle_then_action12(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        u32 busy = is_state_busy();

        if (busy == 0)
        {
            obj_spawn_linked_child_jump(obj);
            obj->anim = (const u8 *)busy;
            sprite_set_action((struct SpriteObj *)obj, 0xC, 0, 0);
            obj->sprite->flags.bits.mode = 1;
            obj->state = (void (*)(struct Actor *))obj_pose_active_arrive_idle;
        }
    }
}

/* Once the pose's animation has finished (POSE_ANIM_DONE), starts idle action 0 and runs on_arrive. */
void obj_pose_active_arrive_idle(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        on_arrive(obj);
    }
}

void fx_obj_spawn(u32 a, u32 b, u32 c, u32 d, void *next, u32 key, u32 recArg, u32 flag,
                  u32 count, u32 bit7Arg, u32 bit6Arg, u32 *src, u32 words)
{
    struct FxSpawnList *task;
    struct Actor *spawned;
    u32 keyId = key;
    u32 *out;
    u32 total;
    u32 *p;
    u32 *q;
    s32 angle;
    s32 sine;

    task = (struct FxSpawnList *)task_create_list_44(next);
    task->baseX = a;
    task->baseY = b;
    task->baseH = c;
    task->delay = (u16)d;
    ((struct FxSpawnFlags1B *)task)->bit7 = bit7Arg;
    spawned = (struct Actor *)spawn_obj_by_id((u16)keyId, recArg, 2, 1);
    ((struct SpawnedBits11 *)spawned)->bit6 = bit6Arg;
    task->owner = spawned;
    total = count;
    out = heap_alloc_raw(1, (count * 3 + words) << 2, gPairFxTag);
    task->cursor = (u16 *)out;
    words = words - 1;
    if (words != -1)
    {
        do
        {
            *out++ = *src++;
            words--;
        } while (words != -1);
    }
    if (flag == 0)
    {
        count = count - 1;
        if (count != -1)
        {
            do
            {
                *(q = out++) = gCosineTable[MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(count << 8, total) & 0xFF] / 0x40;
                *(q = out++) = 0;
                angle = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(count << 8, total);
                p = out;
                sine = gSineTable[angle & 0xFF];
                out = p + 1;
                if (sine < 0)
                    sine += 0x3F;
                *p = sine >> 6;
                count = count - 1;
            } while (count != -1);
        }
    }
}

extern void (*const gEffectRoutineTable[])();
extern const s16 gEffectScriptTable[];
/* Runs effect `type` at x, y, h for `owner` (may be 0). Type 0 does nothing; FX_OP_* codes
   detach or finish the owner or start a timed sprite; a type with the 0xF000 bits runs a
   routine from gEffectRoutineTable; any other type is an offset into the effect script table
   gEffectScriptTable, whose commands start a stream routine (as a task that outlives the call),
   change the owner's sprite, or hand off to another effect. Returns the task started, or 0. */
void *effect_spawn_at(s32 type, s32 x, s32 y, s32 h, struct Actor *owner)
{
    struct FxScriptTask *countdown;
    struct ActorPart *data;
    void (*routine)();
    s16 *cursor;
    s32 skipWords;
    u32 mirror;
    u32 tile;
    u32 attr;

    if (type == 0)
        return 0;
    if (owner != 0)
        mirror = ((struct SpawnedBits11 *)owner->sprite)->bit6;
    else
        mirror = 0;
    switch (type)
    {
    case FX_OP_OWNER_DETACH:
        if (owner == 0)
            return 0;
        if (owner->part == 0)
            return 0;
        if (owner->sprite == 0)
            return 0;
        obj_detach_active(owner->sprite);
        break;
    case FX_OP_OWNER_DONE:
        if (owner == 0)
            return 0;
        data = owner->part;
        if (data == 0)
            return 0;
        ((struct DataFlags111 *)data)->bit0 = 0;
        task_list_remove((struct RingNode *)data);
        set_cur_flags_pending(0x2000);
        break;
    case FX_OP_TIMED_SPRITE:
        draw_sprite_small(4, (u16)x, y);
        countdown = (struct FxScriptTask *)task_create_list_40(count_down_then_stop);
        countdown->delay10 = h;
        return countdown;
    case FX_OP_DISPLAY_FINISH:
        display_finish(1, -1);
        break;
    default:
        if ((type & 0xF000) == 0xF000)
        {
            gEffectRoutineTable[type & 0xFFF](x, y - h, -y, mirror);
            break;
        }
        cursor = (s16 *)&gEffectScriptTable[type];
        skipWords = *cursor++;
        cursor += skipWords;
        switch (*cursor++)
        {
        case 0:
        case 1:
            return 0;
        case 5:
            return effect_spawn_at(cursor[0], mirror ? x - cursor[1] : x + cursor[1], y + cursor[2], h + cursor[3], owner);
        case 2:
            routine = start_stream_state_faed;
            goto start;
        case 3:
            routine = start_stream_state_232d;
            goto start;
        case 4:
            routine = start_stream_state_fe29;
            goto start;
        case 6:
            routine = start_obj_from_stream;
            goto start;
        case 7:
            routine = fx_tick_move_records;
            goto start;
        case 8:
            if ((owner->part)->slot == -2)
                cursor += 2;
            tile = owner->sprite->key16 | ((((struct PoseBits1E *)owner->sprite)->palette << 12) + 0x1000);
            attr = owner->sprite->anim;
            owner->unk70 = 0;
            owner->unk72 = 0;
            sprite_set_action((struct SpriteObj *)owner, cursor[1], cursor[0], 0);
            owner->unk70 = tile;
            owner->unk72 = attr;
            owner->sprite->callback5C = flush_pending_count;
            ((struct PoseBits29 *)owner->sprite)->bit1 = 0;
            owner->sprite->data60 = owner->part;
            return 0;
        case 9:
            routine = start_obj_frame;
            goto start;
        case 10:
            routine = stream_next_halfword;
            goto start;
        case 11:
            if (owner != 0)
                upload_strip_from_rec((struct StripObj *)owner->sprite, (struct StripRec *)cursor);
            return 0;
        default:
            for (;;)
                ;
        start:
        {
            struct FxTaskData local;
            struct FxTaskData *task;
            u32 link;

            local.x = x;
            local.y = y;
            local.h = h;
            local.cursor = cursor;
            local.owner = owner;
            local.delay = 0;
            local.state = routine;
            routine(&local);
            if (local.state != 0)
            {
                task = (struct FxTaskData *)task_create_list_40(local.state);
                link = task->link;
                *task = local;
                task->link = link;
                return task;
            }
            break;
        }
        }
        break;
    }
    return 0;
}

/*
 * Runs an effect script for one frame: counts down the current wait (or checks its FX_WAIT_
 * condition), then executes commands until one is followed by a wait. See enum FxOp.
 */
void fx_script_step(struct FxSpawnList *fx)
{
    u16 *args;
    u32 op;

    for (;;)
    {
        if (fx->delay > 0)
        {
            fx->delay--;
            return;
        }
        switch (fx->delay)
        {
        case FX_WAIT_END:
            fx->active = 0;
            return;
        case FX_WAIT_OWNER_IDLE:
            if (fx->owner != 0 && (void (*)(struct Actor *))fx->owner->state != 0 && ((struct ObjFlags76 *)fx->owner)->mode != 3)
                return;
            break;
        case FX_WAIT_NOT_BUSY:
            if ((u8)is_state_busy())
                return;
            break;
        case FX_WAIT_OWNER_LANDED:
            if (fx->owner != 0 && ((struct ObjFlags76 *)fx->owner)->mode != 3 && fx->owner->posZ != (fx->owner->part)->targetH)
                return;
            break;
        }
        args = fx->cursor;
        op = *args++;
        switch (op)
        {
        case FX_OP_OWNER_DONE:
            if (fx->owner != 0)
            {
                struct ActorPart *data = fx->owner->part;

                if (data != 0)
                {
                    ((struct DataFlags111 *)data)->bit0 = 0;
                    task_list_remove((struct RingNode *)data);
                    set_cur_flags_pending(0x2000);
                }
            }
            break;
        case FX_OP_OWNER_DETACH:
            if (fx->owner != 0 && fx->owner->part != 0)
                obj_detach_active(fx->owner->sprite);
            break;
        case FX_OP_TIMED_SPRITE:
            /* only one at a time: gWorld[0xC] bit 1 is cleared by FX_OP_DISPLAY_FINISH */
            if (!(gWorld->flagsC.byte & 2))
            {
                draw_sprite_small(4, args[0], (s16)args[1]);
                ((struct FxScriptTask *)task_create_list_40(count_down_then_stop))->delay10 = args[2];
                gWorld->flagsC.byte |= 2;
            }
            args += 3;
            break;
        case FX_OP_DISPLAY_FINISH:
            display_finish(1, -1);
            gWorld->flagsC.bits.bit1 = 0;
            break;
        case FX_OP_SPECIAL_MODE_ENTER:
            enter_special_mode(args[0]);
            args++;
            break;
        case FX_OP_IRIS_ROWS:
            build_iris_rows(fx->baseX + (s16)args[0], fx->baseY + (s16)args[1], fx->baseH + (s16)args[2], (s16)args[3]);
            args += 4;
            break;
        case FX_OP_POINTS_LOAD:
            load_records_from_stream(&gOffsetRows[args[0]]);
            args++;
            break;
        case FX_OP_POINTS_SCALE:
            scale_point_list((s16)args[0], (s16)args[1], (s16)args[2]);
            args += 3;
            break;
        case FX_OP_POINTS_ROTATE_SHIFTED:
            rotate_point_list_shifted((s16)args[0]);
            args++;
            break;
        case FX_OP_POINTS_ROTATE_Y:
            rotate_point_list_y((s16)args[0]);
            args++;
            break;
        case FX_OP_POINTS_ROTATE:
            rotate_point_list((s16)args[0]);
            args++;
            break;
        case FX_OP_POINTS_OFFSET:
            add_offset_to_records((s16)args[0], (s16)args[1], (s16)args[2]);
            args += 3;
            break;
        case FX_OP_OUTLINE_ROWS:
            rasterize_outline_rows(fx->baseX + (s16)args[0], fx->baseY + (s16)args[1], fx->baseH + (s16)args[2]);
            args += 3;
            break;
        case FX_OP_SPECIAL_MODE_LEAVE:
            leave_special_mode();
            break;
        case FX_OP_FRAME_PAIR:
            show_frame_pair((s16)args[0]);
            args++;
            break;
        case FX_OP_FADE_CLEAR:
            frame_copy_fade_clear();
            break;
        case FX_OP_SCROLL:
            set_scroll_slot((s16)args[0], (s16)args[1]);
            args += 2;
            break;
        case FX_OP_STRIP_UPLOAD_TASK:
            task_push_list_50((void (*)(void))upload_obj_strip, args);
            args += 3;
            break;
        case FX_OP_STRIP_UPLOAD_OWNER:
            if (fx->owner != 0)
                upload_strip_from_rec((struct StripObj *)fx->owner->sprite, (struct StripRec *)args);
            args += 3;
            break;
        case FX_OP_SOUND:
            set_slot_value((s16)args[0], -1);
            args++;
            break;
        case FX_OP_SLOTS_REFRESH_TASK:
        {
            struct Actor *owner = fx->owner;

            ((struct FxScriptTask *)task_create_list_4c(alloc_slot_refresh_for_node, owner->sprite))->valueC = (s16)args[0];
            args++;
            break;
        }
        case FX_OP_SLOTS_REFRESH:
            refresh_slots_for_mask((struct SpriteEnt *)fx->owner->sprite, (s16)args[0]);
            args++;
            break;
        case FX_OP_OWNER_ACTION:
            sprite_set_action((struct SpriteObj *)fx->owner, (s16)args[1], (s16)args[0], 0);
            args += 2;
            break;
        default:
            /* any other value is an effect to spawn */
            effect_spawn_at(op, fx->baseX + (s16)args[0], fx->baseY + (s16)args[1], fx->baseH + (s16)args[2], fx->owner);
            args += 3;
            break;
        }
        fx->delay = *args++;
        fx->cursor = args;
    }
}

/* Runs an effect spawn list for one frame. Each record is 5 u16s: effect type, x, y, h, frames to
 * wait before the next record. Records whose wait has run out spawn their effect at the list's
 * base point plus (x, y, h) for the owner, with x mirrored when the owner's pose is flipped
 * (byte11 bit 6); type 0xFFFD is spawned at (x, y, h) as given, without an owner. A negative wait
 * ends the list (active = 0). */
void fx_spawn_list_step(struct FxSpawnList *fx)
{
    while (fx->delay == 0)
    {
        u16 *rec = fx->cursor;
        u32 type = rec[0];

        if (type == 0xFFFD)
        {
            effect_spawn_at(type, (s16)rec[1], (s16)rec[2], (s16)rec[3], 0);
        }
        else
        {
            s32 x = fx->baseX;
            struct Actor *owner = fx->owner;

            if (owner != 0 && (owner->sprite->mirror & 0x40))
            {
                x -= (s16)rec[1];
            }
            else
            {
                x += (s16)rec[1];
            }
            effect_spawn_at(type, x, fx->baseY + (s16)rec[2], fx->baseH + (s16)rec[3], owner);
        }
        fx->delay = rec[4];
        fx->cursor = rec + 5;
    }
    if (fx->delay < 0)
    {
        fx->active = 0;
    }
    else
    {
        fx->delay--;
    }
}

/* Effect task, once per frame: moves and resizes the owner's sprite record (and those of its flagged
 * children and its data's other records) by the current offset and size keys from gDeltaTable, plays
 * the action track's sprite actions on their frames, steps each track on to its next key once its
 * last frame is past, and stops when the offset and the other two tracks are all over. */
void fx_tick_move_records(struct FxMove *fx)
{
    struct Actor *owner;
    struct Actor *child;
    struct MoveNode *listHead;
    struct MoveNode *first;
    struct MoveNode *cur;
    s32 frame;
    s32 timer;
    s32 offsetTrack;
    s32 sizeTrack;
    s32 actionTrack;

    frame = (s16)(fx->timer = fx->timer + 1);
    if (frame == 1)
    {
        u16 *script = fx->script;

        fx->x = script[0] + 1;
        fx->y = script[1] + 1;
        fx->h = script[2] + 1;
    }
    owner = fx->owner;
    timer = (s16)fx->timer;
    offsetTrack = fx->x;
    sizeTrack = fx->y;
    actionTrack = fx->h;
    move_record_by_table((struct StreamObj *)owner, offsetTrack, sizeTrack);
    /* an owner that is its data's own object also moves its children and the data's record list */
    if (owner->part != 0 && (u8 *)owner->part + 8 == (u8 *)owner)
    {
        child = owner->child;
        if (child != 0)
        {
            do
            {
                if ((child->flags & 8) != 0)
                {
                    move_record_by_table((struct StreamObj *)child, offsetTrack, sizeTrack);
                }
                child = child->child;
            } while (child != 0);
        }
        listHead = (struct MoveNode *)owner->part;
        first = listHead->next;
        if (first != 0)
        {
            cur = first;
            if (cur != listHead)
            {
                do
                {
                    if (cur->tag != owner->sprite)
                    {
                        move_record_by_table((struct StreamObj *)cur->record, offsetTrack, sizeTrack);
                    }
                    cur = cur->next;
                } while (cur != listHead);
            }
        }
    }
    if (offsetTrack != 0)
    {
        const s16 *key = &gDeltaTable[offsetTrack];

        if (key[2] < 0)
        {
            fx->x = 0;
        }
        else if (key[2] < timer)
        {
            fx->x = fx->x + 3;
        }
    }
    if (sizeTrack != 0)
    {
        const s16 *key = &gDeltaTable[sizeTrack];

        if (key[2] < 0)
        {
            fx->y = 0;
        }
        else if (key[2] < timer)
        {
            fx->y = fx->y + 3;
        }
    }
    if (actionTrack != 0)
    {
        const s16 *key = &gDeltaTable[actionTrack];

        if (key[0] < timer)
        {
            /* key[2] is the next key's frame */
            if (key[2] < 0)
            {
                fx->h = 0;
            }
            else
            {
                fx->h = fx->h + 2;
            }
        }
        else if (key[0] == timer)
        {
            if ((owner->sprite->flags.byte & 0x20) == 0)
            {
                sprite_set_action((struct SpriteObj *)owner, key[1], 0, 0);
            }
        }
    }
    /* y and h read as one word: both tracks over */
    if (fx->x == 0 && *(s32 *)&fx->y == 0)
    {
        fx->active = 0;
    }
}

/* Particle init: picks a random direction from one mt19937 word, byte by byte. Byte 0 (e) gives
   the vertical part e*e and the horizontal length sqrt(~(e^4)), so both lie on one sphere of
   radius 0x10000; byte 1 is the heading around it; byte 2 plus src[0] is the distance; bit 24
   flips the vertical part downwards. The offset (distance * direction >> 13) goes into posX, posH
   and posY (plus src[1] px). The spin x and dh start at 0 and y at src[2] px; timer 1. */
u32 spawn_random_particle(struct Particle *obj, s16 *src)
{
    u32 rnd;
    u32 elev;
    u32 vert;
    s32 horiz;
    u32 heading;
    s32 v;
    s32 t;
    s32 dirX;
    s32 dirY;
    s32 dist;

    rnd = mt19937_next();
    elev = rnd & 0xFF;
    rnd = rnd >> 8;
    vert = elev * elev;
    horiz = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(~(vert * vert));
    heading = rnd & 0xFF;
    rnd = rnd >> 8;
    v = gCosineTable[heading & 0xFF];
    if (v < 0)
    {
        v += 0x3F;
    }
    t = horiz * (v >> 6);
    if (t < 0)
    {
        t += 0xFF;
    }
    dirX = t >> 8;
    v = gSineTable[heading & 0xFF];
    if (v < 0)
    {
        v += 0x3F;
    }
    t = horiz * (v >> 6);
    if (t < 0)
    {
        t += 0xFF;
    }
    dirY = t >> 8;
    dist = (rnd & 0xFF) + src[0];
    rnd = rnd >> 8;
    if ((rnd & 1) != 0)
    {
        vert = -vert;
    }
    t = dirX * dist;
    if (t < 0)
    {
        t += 0x1FFF;
    }
    obj->posX = t >> 13;
    t = vert * dist;
    if (t < 0)
    {
        t += 0x1FFF;
    }
    obj->posH = t >> 13;
    t = dirY * dist;
    if (t < 0)
    {
        t += 0x1FFF;
    }
    obj->posY = (t >> 13) + (src[1] << 8);
    obj->x = 0;
    obj->dh = 0;
    t = src[2];
    obj->y = t << 8;
    obj->timer = 1;
    return 1;
}

/* Particle init: starts it 4 px above its origin with a random rise and a random drift, from one
   mt19937 word byte by byte. Byte 0 scales src[0] by 0.75-1.0 into dh (negated); byte 1 is the
   heading; byte 2 scales src[1] by 0.75-1.0 into the drift speed, split by the heading's cos/sin
   (tables hold 1.0 as 0x4000) into x and y. timer 1; returns 5. */
u32 init_drift_particle(struct Particle *obj, s16 *src)
{
    u32 rnd;
    u32 riseScale;
    u32 speedScale;
    u32 speed;
    u32 heading;
    s32 t;
    s32 v;

    obj->posX = 0;
    obj->posY = 0;
    obj->posH = -0x400;
    rnd = mt19937_next();
    riseScale = (0 - ((rnd & 0xFF) + 0x300)) >> 2;
    obj->dh = ((u32)src[0] * riseScale) >> 8;
    rnd >>= 8;
    heading = rnd & 0xFF;
    rnd >>= 8;
    speedScale = ((rnd & 0xFF) + 0x300) >> 2;
    speed = ((u32)src[1] * speedScale) >> 8;
    v = gCosineTable[heading & 0xFF];
    if (v < 0)
        v += 0x3F;
    t = speed * (v >> 6);
    if (t < 0)
        t += 0xFF;
    obj->x = t >> 8;
    v = gSineTable[heading & 0xFF];
    if (v < 0)
        v += 0x3F;
    t = speed * (v >> 6);
    if (t < 0)
        t += 0xFF;
    obj->y = t >> 8;
    obj->timer = 1;
    return 5;
}

/* One frame of a particle that spirals out around its origin: in polar form, `x` is the radius,
   the low byte of `y` the angle and `dx` the radial speed. Rises by `dh`, turns by params[3]
   per frame, damps dh by params[4] / 256 and dx by params[5] / 256, then places it at
   (radius * cos, radius * sin) and counts its timer down. */
void step_particle(struct Particle *obj, s16 *params)
{
    s32 scaled;
    s32 trig;
    s32 radius;

    obj->posH = obj->posH - obj->dh;
    obj->x = (u16)obj->x + (u16)obj->dx;
    obj->y = (u16)obj->y + (u16)params[3];

    scaled = obj->dh * params[4];
    if (scaled < 0)
    {
        scaled += 0xFF;
    }
    obj->dh = scaled >> 8;

    scaled = obj->dx * params[5];
    if (scaled < 0)
    {
        scaled += 0xFF;
    }
    obj->dx = scaled >> 8;

    /* the tables hold 1.0 as 0x4000; >> 6 makes it 0x100 */
    radius = obj->x;
    trig = gCosineTable[*(u8 *)&obj->y];
    if (trig < 0)
    {
        trig += 0x3F;
    }
    scaled = radius * (trig >> 6);
    if (scaled < 0)
    {
        scaled += 0xFF;
    }
    obj->posX = scaled >> 8;

    trig = gSineTable[*(u8 *)&obj->y];
    if (trig < 0)
    {
        trig += 0x3F;
    }
    scaled = radius * (trig >> 6);
    if (scaled < 0)
    {
        scaled += 0xFF;
    }
    obj->posY = scaled >> 8;
    obj->timer = (u16)obj->timer - 1;
}

/* Rotates the pair (*a, *b) by the table angle; cos/sin are scaled down to 1.0 = 0x100. */
static inline void rotate_pair(s32 *a, s32 *b, s32 angle)
{
    s32 t = *a;

    *a = ((t * (gCosineTable[angle] / 64)) - (*b * (gSineTable[angle] / 64))) / 256;
    *b = ((*b * (gCosineTable[angle] / 64)) + (t * (gSineTable[angle] / 64))) / 256;
}

void orbit_point(struct Particle *obj)
{
  s32 radius;
  s32 angle;
  s32 x;
  s32 y;
  s32 z;
  radius = obj->x;
  angle = obj->dh;
  radius = (radius * 254) / 256;
  angle += 4;
  x = radius * (gCosineTable[angle & 0xFF] / 64);
  y = radius * (gSineTable[angle & 0xFF] / 64);
  z = 0;
  rotate_pair(&y, &z, 20);
  rotate_pair(&z, &x, 20);
  obj->posX = x;
  obj->posH = y;
  obj->posY = z;
  obj->x = radius;
  obj->dh = angle;
  obj->timer--;
}

/* Shows frame obj->rec of a picture-archive animation on a sprite: queues the 0x100 bytes of tiles
 * of archive entry rec->index to OBJ VRAM 0x06016800 and copies the entry after it (the one after
 * that while linked) as sprite palette 15, marking that palette changed. Then waits rec->delay
 * frames in effect_obj_frame. */
void start_obj_frame(struct FrameObj *obj)
{
    struct FrameRec *rec = obj->rec;
    const u16 *entries = gTileHalfTable; /* archive entry numbers */
    void (*copy)(u8 *, u8 *, u32);
    s32 palEntry;
    u32 palEntryOfs;
    s32 zero;

    queue_display_entry(2, (void *)(gPictureArchiveData + *(u32 *)(gPictureArchiveData + (entries[rec->index] << 2))), (void *)0x06016800, 0x100, 0, 0);
    copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    palEntry = rec->index + 1;
    if (gSys.linkMode != 0)
    {
        palEntryOfs = (palEntry + 1) << 1;
    }
    else
    {
        palEntryOfs = palEntry << 1;
    }
    /* gObjPalette15Shadow: sprite palette 15 of the palette buffer */
    copy((u8 *)(gPictureArchiveData + *(u32 *)(gPictureArchiveData + (*(u16 *)((u8 *)entries + palEntryOfs) << 2))), gObjPalette15Shadow, 0x20);
    gSys.objPalDirty |= 1 << 15;
    zero = 0;
    ((struct { u8 filler0[9]; u8 lo4 : 4; u8 hi4 : 4; } *)((u8 *)gWorld))->lo4++;
    obj->pose = (struct FramePose *)zero;
    obj->delay = rec->delay;
    obj->zero18 = zero;
    obj->callback = (u32)effect_obj_frame;
}

extern s32 (*gNodeSpawnFns[])(struct FxNode *node, u16 *data, struct NodeFxObj *obj);
extern void (*gNodeUpdateFns[])(struct FxNode *node, u16 *data, struct NodeFxObj *obj);
extern u8 **gPartListsA[];
extern u8 **gPartListsB[];
struct SpriteNode;
struct SpriteNode *sprite_node_alloc_default(void);
u32 sprite_node_release(struct SpriteNode *node);
void offset_three_words_camera(s32 *x, s32 *y, s32 *z, u32 flags);
struct MenuTable;
u32 display_fade_running(struct MenuTable *menu);
void effect_obj_frame(struct NodeFxObj *obj)
{
    u16 *oam;
    u16 *script;
    u32 kind;
    u32 mode;
    s32 pos[3];
    s32 ret;
    struct FxNode *node;
    struct FxNode *prev;
    struct FxNode *next;
    s32 depth;
    s32 x;
    s32 y;
    s16 duration;

    oam = gSys.oamCur;
    script = (u16 *)obj->script;
    kind = script[0];
    duration = ((struct NodeFxHeader *)script)->duration;
    if (duration != 0 && duration < ++obj->frame)
    {
        node = obj->nodes;
        while (node != NULL)
        {
            struct FxNode *nx = node->next;

            sprite_node_release((struct SpriteNode *)node);
            node = nx;
        }
        if (((struct { u8 filler0[9]; u8 lo4 : 4; u8 hi4 : 4; } *)((u8 *)gWorld))->lo4 != 0
            && --((struct { u8 filler0[9]; u8 lo4 : 4; u8 hi4 : 4; } *)((u8 *)gWorld))->lo4 == 0)
        {
            u8 *pal;

            if (gSys.linkMode == 1 && gPartListsA[7] != NULL)
                pal = gPartListsB[7][1];
            else
                pal = gPartListsA[7][1];
            MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(pal, gObjPalette15Shadow, 0x20);
            gSys.objPalDirty |= 1 << 15;
            if ((u8)display_fade_running((void *)gWorld->menu248))
                MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(pal, *(u8 **)((u8 *)gWorld->menu248 + 0x1C) + 0x3E0, 0x20);
        }
        obj->callback = 0;
        return;
    }
    script += 4;
    {
        s16 k = kind;

        mode = k & 0xC0;
        kind = k & 0x3F;
    }
    pos[0] = obj->x;
    pos[1] = obj->y;
    pos[2] = obj->h;
    offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
    ret = -1;
    while (obj->toSpawn != 0)
    {
        struct FxNode *added;

        obj->toSpawn--;
        added = (struct FxNode *)sprite_node_alloc_default();
        added->next = obj->nodes;
        obj->nodes = added;
        if (ret < 0)
            ret = gNodeSpawnFns[kind](added, script, obj);
        else
            gNodeSpawnFns[kind](added, script, obj);
        if (--ret <= 0)
            break;
    }
    prev = NULL;
    for (node = obj->nodes; node != NULL; node = next)
    {
        next = node->next;
        if (node->alive != 0)
        {
            prev = node;
            gNodeUpdateFns[(s16)kind](node, script, obj);
            depth = node->depth + 0x8000;
        }
        else
        {
            /* a dead node: unlink and free it */
            if (prev != NULL)
                prev->next = next;
            else
                obj->nodes = next;
            sprite_node_release((struct SpriteNode *)node);
            continue;
        }
        /* skip nodes behind the camera or too far away */
        if (depth <= 0)
            continue;
        if (depth > 0x40000)
            continue;
        x = node->x;
        y = node->y;
        if ((s16)mode != 0)
        {
            x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(x << 8, depth) + pos[0];
            if ((s16)mode == 0x40)
                y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(y << 8, depth) + pos[1];
            else
                y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((y + 0x3000) << 8, depth) + pos[1] - 0x60;
        }
        else
        {
            x = x / 128 + pos[0];
            y = y / 128 + pos[1];
        }
        if (x >= -8 && y >= -8 && x <= 0xF0 && y <= 0xA0)
        {
            oam[0] = y & 0xFF;
            oam[1] = x & 0x1FF;
            oam[2] = 0xF340;
            if ((s16)mode != 0)
            {
                if (depth > 0x15555)
                    oam[2] += 7;
                else if (depth > 0xCCCC)
                    oam[2] += 6;
                else if (depth > 0x9249)
                    oam[2] += 5;
                else if (depth > 0x71C7)
                    oam[2] += 4;
                else if (depth > 0x5D17)
                    oam[2] += 3;
                else if (depth > 0x4EC4)
                    oam[2] += 2;
                else if (depth > 0x4444)
                    oam[2] += 1;
            }
            oam += 4;
        }
    }
    gSys.oamCur = oam;
    if (obj->nodes != NULL)
        return;
    if (--((struct { u8 filler0[9]; u8 lo4 : 4; u8 hi4 : 4; } *)((u8 *)gWorld))->lo4 == 0)
    {
        u8 *pal;

        if (gSys.linkMode == 1 && gPartListsA[7] != NULL)
            pal = gPartListsB[7][1];
        else
            pal = gPartListsA[7][1];
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(pal, gObjPalette15Shadow, 0x20);
        gSys.objPalDirty |= 1 << 15;
        if ((u8)display_fade_running((void *)gWorld->menu248))
            MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(pal, *(u8 **)((u8 *)gWorld->menu248 + 0x1C) + 0x3E0, 0x20);
    }
    obj->callback = 0;
}

struct StripObj
{
    u8 filler0[0x4C];
    u8 *dst;
};

struct ObjStripRec
{
    u8 filler0[4];
    u32 unk4;
    struct StripRec *rec;
};

struct StripRec
{
    s16 count;
    s16 first;
    s16 second;
};
extern u16 gBg2HOfsShadow;
extern u16 gBg2VOfsShadow;
extern u16 gBldCntShadow;
extern u16 gWin0HShadow;
extern u16 gBgPalette14Color14Shadow;

struct ChainSpr
{
    u16 unk0;
    u16 unk2;
    u16 unk4;
    u16 unk6;
    u32 unk8;
    u8 fillerC[4];
    struct ChainSpr *next;
};

struct SprPool
{
    u8 filler0[0x38];
    struct ChainSpr *freeSpr;
};

extern u8 *gModelCtx;

void chain_nodes_spawn_sprites(struct ChainNode *nodes, s32 count)
{
    struct ChainSpr *spr;
    s32 pos[3];
    s32 i;
    u32 flags;
    u32 pal;

    for (i = 0; i < count; i++)
    {
        nodes[i].h -= 0x56;
        if (nodes[i].z < 0 && nodes[i].h < 0)
        {
            nodes[i].x = 0;
            nodes[i].y = 0;
            nodes[i].h = 0;
            nodes[i].z = 0;
        }
    }
    chain_links_step((struct ChainLink *)nodes, count);
    spr = ((struct SprPool *)gModelCtx)->freeSpr;
    flags = 0;
    for (i = 0; i < count; i++)
    {
        u32 bits = flags & 0x3FF;
        u16 zero = 0;

        pos[0] = nodes[i].unk10 / 256;
        pos[1] = nodes[i].unk14 / 256;
        pos[2] = nodes[i].z / 256;
        offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
        pos[0] -= 4;
        pos[1] -= 4;
        pal = 1;
        if (pos[0] >= -4 && pos[1] >= -4 && pos[0] <= 244 && pos[1] <= 164)
        {
            spr->unk6 = zero;
            spr->unk8 = (pos[2] << 14) | 0x80000000;
            spr->unk0 = zero;
            spr->unk2 = zero;
            spr->unk4 = zero;
            part_set_screen_position((struct PartObj *)spr, pos[0], pos[1]);
            spr->unk4 = (spr->unk4 & 0xFC00) | 4 | bits;
            spr->unk4 = (spr->unk4 & 0x0FFF) | (pal << 12) | bits;
            spr->unk4 = (spr->unk4 & 0xF3FF) | ((spr->unk8 >> 30) << 10);
            spr = spr->next;
        }
    }
    ((struct SprPool *)gModelCtx)->freeSpr = spr;
}

struct DmaCtl0
{
    u8 filler0[0xA];
    u16 cnt_h;
};

/*
 * Turns the iris (circle window) effect on, unless it already is (saved260 holds the replaced IRQ
 * callback while it's on): saves the BLDCNT (gBldCntShadow) and WINOUT (gWinOutShadow) shadows
 * in tile26C/tile26E and the type-2 callback (gSys + 0x8C4) in saved260, sets BLDCNT 0x3744,
 * WINOUT 0x3F3B and WIN0H (gWin0HShadow) 0, installs reset_display_step, clears the start of the
 * window table (gWorkBuf + 0x3EF0), fills BG tile 0x3FF at 0x06007FE0 with colour 0xE, stores
 * `mode` in gBgPalette14Color14Shadow, sets bit 0x4000 of gSys's halfword 2 and selects table half 0
 * (flags0B bit 5). leave_special_mode undoes it.
 */
void enter_special_mode(u32 mode)
{
    u16 irisMode = mode;
    struct World *world = gWorld;
    u32 savedIrq = world->saved260;
    struct Sys *sys;

    if (savedIrq == 0)
    {
        world->tile26C = gBldCntShadow;
        world->tile26E = gWinOutShadow;
        sys = &gSys;
        world->saved260 = sys->irqCallback;
        gBldCntShadow = 0x3744;
        gWinOutShadow = 0x3F3B;
        gWin0HShadow = savedIrq; /* 0 */
        set_irq_callback(2, reset_display_step);
        ((void (*)(u32, u8 *, u32))gMemRoutines)(0, gWorkBuf + 0x3EF0, 4);
        *(u32 *)0x06007FFC = 0xEEEEEEEE;
        *(u32 *)0x06007FF8 = 0xEEEEEEEE;
        *(u32 *)0x06007FF4 = 0xEEEEEEEE;
        *(u32 *)0x06007FF0 = 0xEEEEEEEE;
        *(u32 *)0x06007FEC = 0xEEEEEEEE;
        *(u32 *)0x06007FE8 = 0xEEEEEEEE;
        *(u32 *)0x06007FE4 = 0xEEEEEEEE;
        *(u32 *)0x06007FE0 = 0xEEEEEEEE;
        gBgPalette14Color14Shadow = irisMode;
        sys->bgPalDirty |= 0x4000;
        gWorld->flags0B.bits.bit5 = 0;
    }
}

/* Leaves the special mode if one was entered: restores the two saved display registers, puts back the
   IRQ callback that was saved on entry, clears the 0x500-byte block at VRAM 0x0600F000 and switches off
   DMA channel 0's control bits. */
void leave_special_mode(void)
{
    struct World *world = gWorld;
    u32 savedIrq = world->saved260;
    register u16 *ram asm("r1");
    struct DmaCtl0 *dma;
    if (savedIrq != 0) {
        ram = &gBldCntShadow;
        *ram = world->tile26C;
        ram -= 3;
        *ram = world->tile26E;
        ram -= 5;
        *ram = 0xF0;
        set_irq_callback(2, (void *)savedIrq);
        gWorld->tile26C = 0;
        gWorld->tile26E = 0;
        gWorld->saved260 = 0;
        ((void (*)(u32, u8 *, u32))gMemRoutines)(0, (u8 *)0x0600F000, 0x500);
        dma = (struct DmaCtl0 *)0x040000B0;
        dma->cnt_h = *(vu16 *)&dma->cnt_h & 0xC5FF;
        dma->cnt_h = *(vu16 *)&dma->cnt_h & 0x7FFF;
        *(vu16 *)&dma->cnt_h;
    }
}


/*
 * Fills the window table of the iris (circle) effect for one frame. Only while the effect is on
 * (saved260 holds the IRQ callback enter_special_mode replaced): the world point (x, y, z) goes
 * through the camera to the screen, and for each of the 160 scanlines a u32 gets the circle's
 * span around it, as a window register value (left << 8 | right) in both halves; 0 hides the
 * line. The table is the half of gWorkBuf + 0x3EF0 that flags0B bit 5 selects (double buffered,
 * 160 * 4 bytes each).
 */
void build_iris_rows(s32 x, s32 y, s32 z, u32 radius)
{
    u32 *out;
    u32 radiusSq;
    s32 row;

    if (gWorld->saved260 != 0)
    {
        offset_three_words(gWorld->focus24C, &x, &y, &z, 0);
        out = (u32 *)(gWorkBuf + ((((((u32)gWorld->flags0B.byte << 26) >> 31) * 5) << 7) + 0x3EF0));
        radiusSq = radius * radius;
        for (row = 0; row < 160; row++)
        {
            s32 half;
            s32 right;
            u32 span;

            /* half width of the circle on this row: sqrt(r^2 - dy^2) */
            half = y - row;
            half = half * half;
            half = radiusSq - half;
            if (half <= 0)
            {
                *out++ = 0;
                continue;
            }
            half = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(half);
            right = x + half;
            if (right < 0)
            {
                *out++ = 0;
                continue;
            }
            if (right > 240)
            {
                right = 240;
            }
            half = x - half; /* the left edge */
            if (half > 239)
            {
                *out++ = 0;
                continue;
            }
            if (half < 0)
            {
                *out++ = right | (right << 16);
            }
            else
            {
                span = (half << 8) | right;
                *out++ = span | (span << 16);
            }
        }
    }
}

/* Scales the world's point list (count270 points at gWorkBuf + 0x52F0, 24.8 fixed point) by
 * scaleX, scaleY and scaleZ, then reverses its order when the X and Z scales have opposite signs.
 * Does nothing unless saved260 is set. */
void scale_point_list(s32 scaleX, s32 scaleY, s32 scaleZ)
{
    struct RecXYZ *points;
    struct RecXYZ swap;
    s32 count;
    s32 reverseOrder;
    s32 i;

    if (gWorld->saved260 != 0)
    {
        points = (struct RecXYZ *)(gWorkBuf + 0x52F0);
        count = gWorld->count270;
        reverseOrder = scaleX * scaleZ;
        for (i = 0; i < count; i++)
        {
            points[i].x = (points[i].x * scaleX) / 256;
            points[i].y = (points[i].y * scaleY) / 256;
            points[i].z = (points[i].z * scaleZ) / 256;
        }
        if (reverseOrder < 0)
        {
            for (i = 0, count--; i < count; i++, count--)
            {
                swap = points[i];
                points[i] = points[count];
                points[count] = swap;
            }
        }
    }
}

/* While the special (iris) mode is on, turns its point list by angle (0-255) in the y/z plane,
 * then reverses the list's order when the cosine is negative (the point order is kept facing the
 * camera). */
void rotate_point_list_shifted(s32 angle)
{
    struct RecXYZ *points;
    struct RecXYZ swap;
    s32 cosine;
    s32 sine;
    s32 y;
    s32 z;
    s32 count;
    s32 i;

    if (gWorld->saved260 != 0)
    {
        points = (struct RecXYZ *)(gWorkBuf + 0x52F0);
        count = gWorld->count270;
        cosine = gCosineTable[angle & 0xFF] / 64;
        sine = gSineTable[angle & 0xFF] / 64;
        for (i = 0; i < count; i++)
        {
            y = points[i].y;
            z = points[i].z;
            points[i].y = (y * cosine - z * sine) / 256;
            points[i].z = (z * cosine + y * sine) / 256;
        }
        if (cosine < 0)
        {
            for (i = 0, count--; i < count; i++, count--)
            {
                swap = points[i];
                points[i] = points[count];
                points[count] = swap;
            }
        }
    }
}

/* While the special (iris) mode is on, turns its point list by angle (0-255) in the x/z plane. */
void rotate_point_list_y(s32 angle)
{
    struct RecXYZ *points;
    s32 cosine;
    s32 sine;
    s32 x;
    s32 z;
    s32 count;
    s32 i;

    if (gWorld->saved260 != 0)
    {
        points = (struct RecXYZ *)(gWorkBuf + 0x52F0);
        count = gWorld->count270;
        cosine = gCosineTable[angle & 0xFF] / 64;
        sine = gSineTable[angle & 0xFF] / 64;
        for (i = 0; i < count; i++)
        {
            z = points[i].z;
            x = points[i].x;
            points[i].z = (z * cosine - x * sine) / 256;
            points[i].x = (x * cosine + z * sine) / 256;
        }
    }
}

/* While the special (iris) mode is on, turns its point list by angle (0-255) in the x/y plane,
 * then reverses the list's order when the cosine is negative (the point order is kept facing the
 * camera). */
void rotate_point_list(s32 angle)
{
    struct RecXYZ *points;
    struct RecXYZ swap;
    s32 cosine;
    s32 sine;
    s32 x;
    s32 y;
    s32 count;
    s32 i;

    if (gWorld->saved260 != 0)
    {
        points = (struct RecXYZ *)(gWorkBuf + 0x52F0);
        count = gWorld->count270;
        cosine = gCosineTable[angle & 0xFF] / 64;
        sine = gSineTable[angle & 0xFF] / 64;
        for (i = 0; i < count; i++)
        {
            x = points[i].x;
            y = points[i].y;
            points[i].x = (x * cosine - y * sine) / 256;
            points[i].y = (y * cosine + x * sine) / 256;
        }
        if (cosine < 0)
        {
            for (i = 0, count--; i < count; i++, count--)
            {
                swap = points[i];
                points[i] = points[count];
                points[count] = swap;
            }
        }
    }
}

void rasterize_outline_rows(s32 x, s32 y, s32 z)
{
    u8 *rows;
    struct RecXYZ *pts;
    struct RecXYZ *p;
    struct RecXYZ cur;
    u32 n;
    s32 prevX;
    s32 prevY;
    s32 x0;
    s32 y0;
    s32 x1;
    s32 y1;
    u8 *out;
    s32 dx;
    s32 dy;
    s32 step;
    s32 err;
    u32 v;
    u32 old;
    u8 left;

    if (gWorld->saved260 == 0)
        return;
    gWorld->flags0B.bits.bit5 ^= 1;
    rows = gWorkBuf + ((((((u32)gWorld->flags0B.byte << 26) >> 31) * 5) << 7) + 0x3EF0);
    pts = (struct RecXYZ *)(gWorkBuf + 0x52F0);
    n = gWorld->count270;
    ((void (*)(s32, u8 *, u32))gMemRoutines)(-1, rows, 0x280);
    p = pts + n - 1;
    cur.x = p->x / 0x100 + x;
    cur.y = p->y / 0x100 + y;
    cur.z = p->z / 0x100 + z;
    offset_three_words(gWorld->focus24C, &cur.x, &cur.y, &cur.z, 0);
    while (n-- != 0)
    {
        p = pts++;
        prevX = cur.x;
        prevY = cur.y;
        cur.x = p->x / 0x100 + x;
        cur.y = p->y / 0x100 + y;
        cur.z = p->z / 0x100 + z;
        offset_three_words(gWorld->focus24C, &cur.x, &cur.y, &cur.z, 0);
        if (prevY < cur.y)
        {
            x0 = prevX;
            y0 = prevY;
            x1 = cur.x;
            y1 = cur.y;
            out = rows;
        }
        else
        {
            x0 = cur.x;
            y0 = cur.y;
            x1 = prevX;
            y1 = prevY;
            out = rows + 1;
        }
        if (y1 > 0 && y0 < 0xA0)
        {
            dx = x1 - x0;
            y1++;
            dy = y1 - y0;
            if (dx < 0)
            {
                step = -1;
                dx = -dx;
            }
            else
            {
                step = 1;
            }
            if (y0 < 0)
            {
                for (err = dx * y0; err < 0; err += dy)
                    x0 += step;
                y0 = 0;
            }
            else
            {
                err = 0;
                out += y0 * 4;
            }
            if (y1 > 0xA0)
                y1 = 0xA0;
            y1 -= y0;
            while (--y1 != 0)
            {
                err -= dx;
                while (err < 0)
                {
                    x0 += step;
                    err += dy;
                }
                if (x0 < 0)
                    v = 0;
                else if (x0 < 0xF0)
                    v = (u8)x0;
                else
                    v = 0xF0;
                old = out[0];
                left = old;
                if (left == 0xFF)
                    out[0] = v;
                else if (left < v)
                    out[2] = v;
                else
                {
                    out[2] = old;
                    out[0] = v;
                }
                out += 4;
            }
        }
    }
}

/* Moves a stream-driven object along its path. The stream holds triples (dx, dy, frames):
   when the frame count runs out, the next triple shifts the world's item offset by the change from
   the last point and sets the new frame count. A negative count ends the path: it undoes the
   offset, clears the world's bit 1 and returns the object to state 0. */
void advance_path(struct StreamObj *obj)
{
    u16 *stream;
    u16 frames;

    if ((s16)obj->unk10 == 0)
    {
        do
        {
            stream = obj->stream;
            add_obj_target_offset(gWorld->focus24C, (s16)stream[0] - (s16)obj->unk12, (s16)stream[1] - (s16)obj->unk14);
            obj->unk12 = stream[0];
            obj->unk14 = stream[1];
            obj->unk10 = stream[2];
            obj->stream = stream + 3;
        } while ((u16)obj->unk10 == 0);
    }
    frames = obj->unk10;
    if ((s16)obj->unk10 < 0)
    {
        add_obj_target_offset(gWorld->focus24C, -(s16)obj->unk12, -(s16)obj->unk14);
        gWorld->flags.bits.bit1 = 0;
        obj->state = 0;
    }
    else
    {
        obj->unk10 = frames - 1;
    }
}

/* Shows picture `index` of the picture archive gPictureArchiveData (u32 offsets to its entries, which
   gTileHalfTable numbers): entry [index] is the tile graphics, queued to BG VRAM at 0x06004000;
   [index+2] and [index+3] are two palettes of the same size (the second one when gSys[0x888] & 6),
   loaded into BG palette banks 8 and up (gBgPalette8Shadow) after the old colours are saved to
   gWorkBuf + 0x3DF0, with those banks marked for upload; copy_bg_block_flipped then writes the
   tilemap [index+1]. */
void show_frame_pair(u32 index)
{
    u32 *palEndOfs;
    u32 *palOfs;
    u32 *srcPalOfs;
    s32 palSize;
    u32 palEntry;
    u32 altPalEntry;
    u32 srcEntry;
    s32 roundedSize;
    u8 *tiles;
    void (*saveCopy)(u8 *, u8 *, u32);
    void (*loadCopy)(u8 *, u8 *, u32);

    gWorld->tile26C = index;
    tiles = (u8 *)((u32)gPictureArchiveData + *(u32 *)((u32)gPictureArchiveData + gTileHalfTable[index] * 4));
    queue_display_entry(2, tiles, (void *)0x06004000, -1, 0, 0);
    /* byte offsets into gTileHalfTable of entries index+3 and index+2 */
    altPalEntry = (index + 3) << 1;
    palEndOfs = (u32 *)((u32)gPictureArchiveData + *(u16 *)((u32)gTileHalfTable + altPalEntry) * 4);
    palEntry = (index + 2) << 1;
    palOfs = (u32 *)((u32)gPictureArchiveData + *(u16 *)((u32)gTileHalfTable + palEntry) * 4);
    palSize = *palEndOfs - *palOfs;
    saveCopy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    saveCopy(gBgPalette8Shadow, gWorkBuf + 0x3DF0, palSize);
    loadCopy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    srcEntry = palEntry;
    if (gSys.linkMode != 0)
    {
        srcEntry = altPalEntry;
    }
    srcPalOfs = (u32 *)((u32)gPictureArchiveData + *(u16 *)((u32)gTileHalfTable + srcEntry) * 4);
    loadCopy((u8 *)((u32)gPictureArchiveData + *srcPalOfs), gBgPalette8Shadow, palSize);
    /* one dirty bit per 32-byte palette bank, from bank 8 up */
    roundedSize = palSize;
    if (roundedSize < 0)
    {
        roundedSize += 0x1F;
    }
    gSys.bgPalDirty |= (0xFF00 >> (8 - (roundedSize >> 5))) & 0xFF00;
    task_push_list_50(copy_bg_block_flipped, 0);
}

/* Takes down the picture show_frame_pair put up (gWorld->tile26C): copies the colours it saved at
   gWorkBuf + 0x3DF0 back into BG palette banks 8 and up (gBgPalette8Shadow), marks those banks for
   upload, stops the scroll task and zeroes the scroll offsets (gBg2HOfsShadow/1A), and clears the
   picture's tilemap at 0x0600F000. */
void frame_copy_fade_clear(void)
{
    s32 palSize;
    u32 index;
    u32 *palEndOfs;
    u32 *palOfs;
    u8 *bgPal;
    struct ScrollBlock *scroll;
    u16 *scrollOfs;
    struct Sys *sys;

    index = gWorld->tile26C;
    palEndOfs = (u32 *)((u32)gPictureArchiveData + gTileHalfTable[index + 3] * 4);
    palOfs = (u32 *)((u32)gPictureArchiveData + gTileHalfTable[index + 2] * 4);
    palSize = *palEndOfs;
    palSize -= *palOfs;
    bgPal = gBgPalette8Shadow;
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gWorkBuf + 0x3DF0, bgPal, palSize);
    sys = &gSys;
    /* one dirty bit per 32-byte palette bank, from bank 8 up */
    if (palSize < 0)
    {
        palSize += 0x1F;
    }
    sys->bgPalDirty |= (0xFF00 >> (8 - (palSize >> 5))) & ~0xFF;
    scroll = gWorld->scrollBlock;
    if (scroll != 0)
    {
        scroll->unk4 = 0;
        gWorld->scrollBlock = 0;
        scrollOfs = &gBg2HOfsShadow;
        *scrollOfs = 0;
        scrollOfs += 1;
        *scrollOfs = 0;
    }
    dma_fill_or_queue(0, (void *)0x0600F000, 0x800, 0x20, 0);
}

/* Turns the pair (*a, *b) by angle (0-255) in its plane. The table values are used at 1/64, so the
 * result is 64 times as large. */
static inline void rotate_pair_x64(s32 *a, s32 *b, s32 angle)
{
    s32 a0 = *a;

    *a = a0 * (gCosineTable[angle & 0xFF] / 64) - *b * (gSineTable[angle & 0xFF] / 64);
    *b = *b * (gCosineTable[angle & 0xFF] / 64) + a0 * (gSineTable[angle & 0xFF] / 64);
}

/* Fills the next free OAM affine matrix for a square turned in 3D. The corner (-0x800, -0x800, 0) and
 * the axis points (0x800, 0, 0) and (0, 0x800, 0) are turned by spin in the x/y plane, by tilt in the
 * y/z plane, by turn - spin in the x/y plane and by yaw in the z/x plane. Their x/y offsets from the
 * corner's x, scaled by scaleX and scaleY, form a 2x2 matrix whose inverse is written to the matrix
 * slot gWorld byte 7 counts down, in the OAM buffer half that gSys[0x888] bit 3 selects. Nothing is
 * written if an entry does not fit in 16 bits. The angles and scales are never set here. */
void build_corner_affine_inverse(void)
{
    s32 spin;
    s32 turn;
    s32 yaw;
    s32 scaleX;
    s32 scaleY;
    s32 tilt;
    s32 ox, ux, vx;
    s32 oy, uy, vy;
    s32 oz, uz, vz;

    ox = -0x800;
    oy = -0x800;
    oz = 0;
    ux = 0x800;
    uy = 0;
    uz = 0;
    vx = 0;
    vy = 0x800;
    vz = 0;

    rotate_pair_x64(&ox, &oy, spin);
    rotate_pair_x64(&ux, &uy, spin);
    rotate_pair_x64(&vx, &vy, spin);

    rotate_pair_x64(&oy, &oz, tilt);
    rotate_pair_x64(&uy, &uz, tilt);
    rotate_pair_x64(&vy, &vz, tilt);

    turn -= spin;
    rotate_pair_x64(&ox, &oy, turn);
    rotate_pair_x64(&ux, &uy, turn);
    rotate_pair_x64(&vx, &vy, turn);

    rotate_pair_x64(&oz, &ox, yaw);
    rotate_pair_x64(&uz, &ux, yaw);
    rotate_pair_x64(&vz, &vx, yaw);

    {
        s32 a, b, c, d, det;
        s32 pa, pb, pc, pd;
        u32 slot;
        u32 bank;
        u32 off;
        struct OamAffineParams *affine;

        a = (ux - ox) * scaleX / 256;
        b = (uy - ox) * scaleY / 256;
        c = (vx - ox) * scaleX / 256;
        d = (vy - ox) * scaleY / 256;
        det = (a * d - b * c) / 256;
        pa = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(d << 12, det);
        if (pa > 0x7FFF)
            return;
        if (pa < -0x7FFF)
            return;
        pb = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(-c << 12, det);
        if (pb > 0x7FFF)
            return;
        if (pb < -0x7FFF)
            return;
        pc = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(-b << 12, det);
        if (pc > 0x7FFF)
            return;
        if (pc < -0x7FFF)
            return;
        pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(a << 12, det);
        if (pd > 0x7FFF)
            return;
        if (pd < -0x7FFF)
            return;
        slot = gWorld->affine.bits.affineNext--;
        bank = gSys.oamBank;
        bank <<= 10;
        off = (slot << 5) + (u32)&gSys.oam;
        affine = (struct OamAffineParams *)(bank + off);
        affine->pa = pa;
        affine->pb = pb;
        affine->pc = pc;
        affine->pd = pd;
    }
}

/* Moves a strip of tiles into obj's buffer (obj->dst) as described by rec: rec->count, rec->first and
   rec->second are in 32-byte units. Copies count units from dst + first to dst + second, or clears
   them there (iwram_fill) when first is negative. Does nothing if obj or its buffer is null. */
void upload_strip_from_rec(struct StripObj *obj, struct StripRec *rec)
{
    u8 *dst;
    s32 size;
    s32 srcOfs;
    s32 dstOfs;

    if (obj == 0)
    {
        return;
    }
    dst = obj->dst;
    if (dst == 0)
    {
        return;
    }
    size = rec->count << 5;
    srcOfs = rec->first << 5;
    dstOfs = rec->second << 5;
    if (srcOfs < 0)
    {
        MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)(0, dst + dstOfs, size);
    }
    else
    {
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(dst + srcOfs, dst + dstOfs, size);
    }
}

/* Uploads a strip record's block to VRAM at 0x06004000: the block at `second` (counts in 32-byte units) is
 * copied to `first`, or cleared when `first` is negative. Then marks the record done (unk4 = 0). */
void upload_obj_strip(struct ObjStripRec *obj)
{
    struct StripRec *rec = obj->rec;
    s32 count;
    s32 first;
    s32 second;

    count = rec->count << 5;
    first = rec->first << 5;
    second = rec->second << 5;
    if (first < 0)
    {
        MEM_ROUTINE(void (*)(u32, u8 *, u32), iwram_fill)(0, (u8 *)(second + 0x06004000), count);
    }
    else
    {
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)((u8 *)(first + 0x06004000), (u8 *)(second + 0x06004000), count);
    }
    obj->unk4 = 0;
}

/* Stores the scroll position x, y in the world's scroll block, creating the block and its update task on
 * first use. The block also takes the current BG2 scroll offsets (gBg2HOfsShadow / gBg2VOfsShadow), in 8.8. */
void set_scroll_slot(s32 x, s32 y)
{
    struct ScrollBlock *block = gWorld->scrollBlock;
    if (block == 0)
    {
        block = (struct ScrollBlock *)task_create_list_40((void (*)(void *))update_scroll_shadows);
    }
    block->unk12 = x;
    block->unk14 = y;
    block->unk10 = gBg2HOfsShadow << 8;
    block->unk18 = gBg2VOfsShadow << 8;
    gWorld->scrollBlock = block;
}

/* Copies 0x200 words (one 2 KiB block) from the picture archive entry that follows gWorld->tile26C
   into VRAM at 0x0600F000, adding 0x8000 to each 16-bit half (the top bit of every pixel is flipped).
   Then clears obj->state. */
void copy_bg_block_flipped(struct StreamObj *obj)
{
 u32 tile = gWorld->tile26C;
 register u32 *src asm("r0");
 u32 *dst;
 u32 remaining;
 register u32 flip asm("r3");
 u32 offset = *(u32 *)(gPictureArchiveData + (gTileHalfTable[tile + 1] << 2));
 flip = 0x80008000;
 src = (u32 *)(gPictureArchiveData + offset);
 dst = (u32 *)0x0600F000;
 remaining = 0x200;
loop:
 dst[0] = src[0] + flip;
 dst[1] = src[1] + flip;
 dst[2] = src[2] + flip;
 dst[3] = src[3] + flip;
 src += 4;
 dst += 4;
 remaining -= 4;
 if (remaining != 0) goto loop;
 obj->state = (void (*)())(void (*)(void))remaining;
}

/* One node of the array effect_node_spawn_type3 allocates (0x28 bytes). */
struct EffectNode
{
    u16 kind;       /* 0x900 for every node */
    u8 linked;      /* 1 for every node but the first */
    u8 filler03[0x10 - 0x03];
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x28 - 0x1C];
};

/* Offset in gWorkBuf of the special mode's RecXYZ point list (World.pointCount entries). */
#define WORKBUF_SPECIAL_POINTS 0x52F0

/* IRQ callback slot the special mode uses (set_irq_callback). */
#define IRQ_SLOT_SPECIAL_MODE 2
extern const u8 gTagYbtb[];


/* Starts reading a halfword stream. If the world's flag 0x2 is already set, the object's state is cleared.
   Otherwise it sets that flag, takes the stream's first halfword as obj->unk10, clears unk12 and unk14, and
   moves on to advance_path. */
void stream_next_halfword(struct StreamObj *obj)
{
    struct World *world = gWorld;
    u16 *stream;

    if (world->flags.byte & 2)
    {
        obj->state = 0;
    }
    else
    {
        world->flags.byte |= 2;
        stream = obj->stream;
        obj->unk12 = 0;
        obj->unk14 = 0;
        obj->unk10 = *stream++;
        obj->stream = stream;
        obj->state = (void (*)())(void (*)(void))advance_path;
    }
}

/* While the special mode is on, moves each of its points by (dx, dy, dz) whole pixels. */
void add_offset_to_records(s32 dx, s32 dy, s32 dz)
{
    struct World *world = gWorld;
    struct RecXYZ *points;
    s32 count;
    s32 i;

    if (world->saved260 != 0)
    {
        points = (struct RecXYZ *)(gWorkBuf + WORKBUF_SPECIAL_POINTS);
        count = world->count270;
        for (i = 0; i < count; i++)
        {
            points[i].x += dx << 8;
            points[i].y += dy << 8;
            points[i].z += dz << 8;
        }
    }
}

/* While the special mode is on, loads its point list from a stream: a count, then x, y, z of each
   point in whole pixels, stored as 8.8 fixed point. */
void load_records_from_stream(s16 *stream)
{
    struct World *world;
    struct RecXYZ *points;
    s32 count;
    s32 i;

    world = gWorld;
    if (world->saved260 != 0)
    {
        points = (struct RecXYZ *)(gWorkBuf + WORKBUF_SPECIAL_POINTS);
        count = *stream++;
        world->count270 = count;
        for (i = 0; i < count; i++)
        {
            points[i].x = *stream++ << 8;
            points[i].y = *stream++ << 8;
            points[i].z = *stream++ << 8;
        }
    }
}

/* IRQ 2 handler while the special mode is on: runs the callback it replaced, clears the window
   registers, refills the 0x500-byte block at VRAM 0x0600F000 and puts itself back for the next frame. */
void reset_display_step(void)
{
    ((void (*)(void))gWorld->saved260)();
    REG_WIN0H = 0;
    REG_WIN1H = 0;
    ((void (*)(u32, u8 *, u32))gMemRoutines)(0xE1FFE1FF, (u8 *)0x0600F000, 0x500);
    set_irq_callback(IRQ_SLOT_SPECIAL_MODE, dma_win0_from_buffer);
}

/* Allocates an array of `count` effect nodes, all of kind 0x900 at (x, y, z); every node but the
 * first is marked linked. */
struct EffectNode *effect_node_spawn_type3(s32 count, s32 x, s32 y, s32 z)
{
    struct EffectNode *nodes;
    struct EffectNode *node;
    s32 i;

    nodes = heap_alloc_raw(1, count * sizeof(struct EffectNode), gTagYbtb);
    for (i = 0; i < count; i++)
    {
        node = &nodes[i];
        node->x = x;
        node->y = y;
        node->z = z;
        node->kind = 0x900;
        node->linked = 1;
    }
    nodes->linked = 0;
    return nodes;
}

/* Fills a scroll slot's fields: fixed 400 at +0x10, the source's +0x10 value negated into +0x12, fixed 500 at +0x16.
   Returns 1. The second argument is unused. */
s32 scroll_slot_fill_fixed(struct ScrollSlot *dst, s32 unused, struct SlotSource *src)
{
    dst->unk10 = 0x190;
    dst->unk12 = -src->unk10;
    dst->unk16 = 0x1F4;
    return 1;
}

/* Fills p's three random fields from one mt19937 word: each is scaled by the matching src value
   (a, b, c) with a random 0x100..0x1FF factor, and the leftover byte goes to unk14. Returns 1 or 2
   from the low bit of that byte. */
s32 randomize_obj_params(struct ObjParams *p, struct ObjParamSrc *src)
{
    u32 rnd;

    p->unk8 = 0;
    rnd = mt19937_next();
    p->unk16 = (((rnd & 0xFF) + 0x100) * src->a) >> 8;
    rnd >>= 8;
    p->unk12 = (((rnd & 0xFF) + 0x100) * src->b) >> 8;
    rnd >>= 8;
    p->unk18 = (((rnd & 0xFF) + 0x100) * src->c) >> 8;
    p->unk10 = 0;
    rnd >>= 8;
    p->unk14 = rnd;
    return (rnd & 1) + 1;
}

struct Rec
{
    u16 x;
    u16 y;
    u16 w4;
    u16 h6;
    u8 unk8;
    u8 filler9[8];
    u8 flags11;
    u8 flags12;
    u8 filler13[0x78 - 0x13];
    u16 count78;
    u16 extra7A;
    u8 filler7C[2];
    u8 flags7E;
};

struct PosObj
{
    u8 filler0[4];
    s32 x;
    s32 y;
    s32 z;
    s16 vx;
    s16 vy;
    s16 vz;
    u16 bounce;
};

struct FallParams
{
    u8 filler0[4];
    u16 gravity;
    s16 limit;
};

struct CellObj
{
    u8 filler0[0x18];
    const u8 *vtable;
    u32 *unk1C;
    u16 unk20;
    u16 unk22;
    u8 unk24;
    u8 unk25;
    u16 unk26;
    u16 unk28;
};

/* A shadow OAM entry (gSys + 0x80, bank picked by gSys[0x888] bit 3); attr3 holds one affine parameter. */
struct CellOamEntry
{
    u16 attr0;
    u16 attr1;
    u32 attr2 : 16;
    u32 affine : 16;
};
extern const u8 gCellVtable[];
extern u16 gBg2CntShadow;
extern u8 gPaletteGrayPink[];
extern const u32 gTileBlock5x2Table[];
extern void fx_spawn_list_step();
extern void fx_script_step();
void run_command_stream(struct StreamObj *obj);
void display_pause(void);
void obj_release_node(struct SpriteObj *obj);
void write_entry_offsets_camera(u16 *entry, u32 x, u32 y, u32 z, u32 unused);
struct Actor;
void *effect_spawn_at(s32 type, s32 x, s32 y, s32 h, struct Actor *owner);
void release_or_update_rec(struct StreamObj *obj);

/* One frame of a falling object: moves it by its velocity and adds gravity to its fall speed vy. Once it
 * reaches the ground (y >= 0), a fall slower than params->limit ends the bounce (bounce = 0); a faster
 * one bounces back up at 3/4 of its speed, plus the limit, and y is set back to the ground. */
void fall_and_bounce(struct PosObj *obj, struct FallParams *params)
{
    s32 y;
    s32 vy;
    u16 limit;

    obj->x += obj->vx;
    y = obj->y + obj->vy;
    obj->y = y;
    obj->z += obj->vz;
    {
        register u32 gravity asm("r0") = params->gravity;
        vy = gravity + (u16)obj->vy;
    }
    obj->vy = vy;
    if (y >= 0)
    {
        s32 fall_speed = (s16)vy;
        limit = params->limit;
        if (fall_speed < params->limit)
        {
            obj->bounce = 0;
        }
        else
        {
            obj->vy = limit + (-obj->vy * 3) / 4;
            obj->y = 0;
        }
    }
}

/* Z-axis step of a falling object: moves z by vz. The bounce ends (bounce = 0) when z goes
 * past -32768 while rising (vz < 0), or past params->limit << 8 while falling. */
void advance_z(struct PosObj *obj, struct FallParams *params)
{
    obj->z += obj->vz;
    if (obj->vz < 0)
    {
        if (obj->z < -32768)
            obj->bounce = 0;
    }
    else if ((params->limit << 8) < obj->z)
    {
        obj->bounce = 0;
    }
}

/* Moves and resizes the record of obj by two tracks of gDeltaTable, as used by fx_tick_move_records.
   offsetTrack (if not 0) is a key index of (dx, dy): the record moves by it, backwards in x when
   flags11 bit 6 is set. sizeTrack (if not 0) is a key index of (w, h): the record takes that size. */
void move_record_by_table(struct StreamObj *obj, u32 offsetTrack, u32 sizeTrack)
{
    struct Rec *rec = obj->rec;
    if (rec == 0)
    {
        return;
    }
    if (offsetTrack != 0)
    {
        const s16 *offset = &gDeltaTable[offsetTrack];
        if (rec->flags11 & 0x40)
        {
            rec->x = rec->x - offset[0];
        }
        else
        {
            rec->x = rec->x + offset[0];
        }
        rec->y = rec->y + offset[1];
    }
    if (sizeTrack != 0)
    {
        const s16 *size = &gDeltaTable[sizeTrack];
        rec->w4 = size[0];
        rec->h6 = size[1];
    }
}

/* Spawns the object named by the stream (stream[0] = id, stream[1] = signed argument), updates its
 * sprite, keeps it in obj->rec, and hands obj to release_or_update_rec, which it runs at once. */
void start_obj_from_stream(struct StreamObj *obj)
{
    u32 handle = (u32)spawn_obj_by_id(obj->stream[0], (s16)obj->stream[1], 2, 1);
    sprite_entry_update((struct SpriteEnt *)handle);
    obj->rec = (struct Rec *)handle;
    obj->state = release_or_update_rec;
    release_or_update_rec(obj);
}

/* Reads the next word of the object's stream into unk10, moves the stream past it, and switches to
 * fx_spawn_list_step, which it runs at once. */
void start_stream_state_fe29(struct StreamObj *obj)
{
    u16 *stream = obj->stream;
    obj->unk10 = *stream;
    obj->stream = stream + 1;
    obj->state = fx_spawn_list_step;
    obj->state(obj);
}

/* Reads the first word of the object's stream as its wait timer (unk10), steps the stream past it, and
 * switches to run_command_stream, which it runs at once. */
void start_stream_state_232d(struct StreamObj *obj)
{
    u16 *stream = obj->stream;
    obj->unk10 = *stream;
    obj->stream = stream + 1;
    obj->state = run_command_stream;
    obj->state(obj);
}

/* Reads the next halfword of the object's script stream into unk10, advances the stream, and switches
 * the object to fx_script_step, which runs at once. */
void start_stream_state_faed(struct StreamObj *obj)
{
    u16 *stream = obj->stream;
    obj->unk10 = *stream;
    obj->stream = stream + 1;
    obj->state = fx_script_step;
    obj->state(obj);
}

/* Takes the record's pending sprite change (its image in count78 and action in extra7A) and clears
   both, together with the stream object's two counters at +0x5C and +0x60. If a change was pending and
   the record's busy flags (0x38) are set, it starts that action on the record's sprite and clears
   the flag's middle bits. */
void flush_pending_count(struct StreamObj *obj, struct Rec *rec)
{
    u32 image = rec->count78;
    u32 action = rec->extra7A;
    rec->count78 = 0;
    rec->extra7A = 0;
    obj->unk5C = 0;
    obj->unk60 = 0;
    if (image != 0 && (rec->flags7E & 0x38) != 0)
    {
        sprite_set_action((struct SpriteObj *)(&rec->unk8), action, image, 0);
        ((struct Bits7E *)&rec->flags7E)->mid3 = 0;
    }
}

/* Counts obj->unk10 down one per call while it is above 0. When it reaches 0, pauses the display
 * and clears the state (obj->state = 0). */
void count_down_then_stop(struct StreamObj *obj)
{
    u16 timer = obj->unk10;
    if ((s16)obj->unk10 > 0)
    {
        obj->unk10 = timer - 1;
    }
    else
    {
        display_pause();
        obj->state = 0;
    }
}

/* Stores the s16 entry at index of the table gEffectScriptTable in *value and returns the address just past
 * that entry (the entry's address plus 2). */
u32 load_table_value(s32 *value, u32 index)
{
    const u8 *table = (const u8 *)gEffectScriptTable;
    u32 offset = index << 1;
    *value = *(s16 *)(table + offset);
    table += 2;
    return offset + (u32)table;
}

/* Moves the scroll by its speed (8.8 fixed point), then copies the whole-pixel part of the position
 * into the BG2 scroll shadows: gBg2HOfsShadow (BG2HOFS) and gBg2VOfsShadow (BG2VOFS). */
void update_scroll_shadows(struct ScrollObj *obj)
{
    s32 px;
    s32 py;
    s32 hofs;
    s32 vofs;
    obj->posX = obj->posX + obj->speedX;
    obj->posY = obj->posY + obj->speedY;
    px = (s16)obj->posX;
    if (px < 0)
    {
        px += 0xFF;
    }
    hofs = px >> 8;
    gBg2HOfsShadow = hofs;
    py = (s16)obj->posY;
    if (py < 0)
    {
        py += 0xFF;
    }
    vofs = py >> 8;
    gBg2VOfsShadow = vofs;
}

/* Loads the window 0 registers (WIN0H/WIN0V) from the work buffer: the world's bank bit picks one of the
 * two 640-byte halves, and one word from that half is DMA3-copied into the window registers, then
 * copied again by the CPU. */
void dma_win0_from_buffer(u32 arg0, u32 arg1, u32 arg2, u32 arg3)
{
 vu32 *dma;
 u32 base, world;
 vu32 *win0;
 typeof(gWorld) *worldPtr = &gWorld;
 typeof(gWorkBuf) *buf;
 (*(void (**)(void))&(*worldPtr)->saved260)();
 dma = (vu32 *)0x040000B0;
 ((vu16 *)dma)[5] &= 0xC5FF;
 ((vu16 *)dma)[5] &= 0x7FFF;
 ((vu16 *)dma)[5];
 buf = &gWorkBuf;
 world = (u32)*worldPtr;
 {
 u32 bank = *(u8 *)(world + 11);
 u32 offset;
 bank <<= 26;
 bank >>= 31;
 offset = bank * 640 + 0x3ef0;
 base = (u32)*buf;
 dma[0] = base + offset;
 }
 win0 = (vu32 *)0x04000040;
 dma[1] = (u32)win0;
 dma[2] = 0xA6600001;
 dma[2];
 {
 u32 bank = *(u8 *)(world + 11);
 bank <<= 26;
 bank >>= 31;
 *win0 = *(u32 *)(bank * 640 + base + 0x3ef0);
 }
}

/* Each frame, a stream object writes its record's entry offsets from its stream values. Once the record's
   flags12 bit 3 is set, it releases the record's node and stops the stream object (state 0). */
void release_or_update_rec(struct StreamObj *obj)
{
    struct Rec *rec = obj->rec;
    u32 doneFlag = rec->flags12 & 8;
    if (doneFlag == 0)
    {
        write_entry_offsets_camera((u16 *)rec, (s16)obj->unk12, (s16)obj->unk14, obj->unk16, doneFlag);
    }
    else
    {
        obj_release_node((struct SpriteObj *)rec);
        obj->state = 0;
    }
}

/* Plays the effect command stream: while the wait counter is 0, spawns the effect of the next (effect id,
 * wait) pair at the object's position and loads its wait. A negative wait ends the stream (state 0);
 * otherwise the wait counts down one frame. */
void run_command_stream(struct StreamObj *obj)
{
    if ((s16)obj->unk10 == 0)
    {
        u16 *cmd;
        do
        {
            cmd = obj->stream;
            effect_spawn_at(cmd[0], (s16)obj->unk12, (s16)obj->unk14, obj->unk16, (struct Actor *)obj->rec);
            obj->unk10 = cmd[1];
            obj->stream = cmd + 2;
        } while (obj->unk10 == 0);
    }
    {
        u16 timer = obj->unk10;
        if ((s16)obj->unk10 < 0)
        {
            obj->state = 0;
        }
        else
        {
            obj->unk10 = timer - 1;
        }
    }
}

/* A model vertex: its source position (src) and the position spin_model_draw works out from it */
struct ModelEntryA
{
    s32 e0;
    s32 e1;
    s32 e2;
    s32 *src;
};

/* A model triangle: its three vertices and its tile */
struct ModelEntryB
{
    s32 *p0;
    s32 *p1;
    s32 *p2;
    u16 tile;
    u16 pad;
};

struct SpinModel
{
    u16 countA;                 /* vertices in tableA */
    u16 countB;                 /* triangles in tableB */
    struct ModelEntryA *tableA;
    u8 b8;
    u8 b9;
    u8 filler0A[2];
    struct ModelEntryB *tableB;
    s32 k16;
    s32 k14;
    s32 k18;
    s32 scale1c;
    s32 scale20;
    s32 off24;
    s32 off28;
    s32 off2c;
};

/* The model view_model_init_from_tris builds: SpinModel's two tables with more view parameters */
struct ViewModel
{
    u16 countA;                 /* vertices in tableA */
    u16 countB;                 /* triangles in tableB */
    struct ModelEntryA *tableA;
    struct ModelEntryB *tableB;
    u16 unkC;
    u8 unkE;
    u8 unkF;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 scale1c;
    s32 scale20;
    s32 off24;
    s32 off28;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    s32 unk38;
    u8 unk3C;
    u8 unk3D;
};

extern const u8 gTagObj3A[];
extern const u8 gTagObj3B[];

/* Adds v to the list of distinct vertices (*count of them so far) unless it is in it already. */
static inline void model_add_vertex(s32 **verts, s32 *v, s32 *count)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (i == *count)
        {
            verts[*count] = v;
            (*count)++;
            return;
        }
        if (verts[i] == v)
            return;
    }
}

struct ViewModel *view_model_init_from_tris(struct ViewModel *model, struct ModelEntryB *tris, s32 count, u32 unkC, u32 unkE, u32 unkF)
{
    s32 *verts[32];
    s32 n;
    s32 i;
    s32 j;

    n = 0;
    for (i = 0; i < count; i++)
    {
        model_add_vertex(verts, tris[i].p0, &n);
        model_add_vertex(verts, tris[i].p1, &n);
        model_add_vertex(verts, tris[i].p2, &n);
    }
    model->tableA = heap_alloc_raw(1, n << 4, gTagObj3A);
    model->tableB = heap_alloc_raw(1, count << 4, gTagObj3A);
    model->countB = count;
    model->countA = n;
    model->unkC = unkC;
    model->unkE = unkE;
    model->unkF = unkF;
    model->unk10 = 0;
    model->unk14 = 0;
    model->unk18 = 0;
    model->scale1c = 0x100;
    model->scale20 = 0x100;
    model->off24 = 0x7800;
    model->off28 = 0x5000;
    model->unk2C = 0;
    model->unk30 = 0;
    model->unk34 = 0xA000;
    model->unk38 = 0xA000;
    model->unk3C = 0x10;
    model->unk3D = 0xF0;
    for (j = 0; j < n; j++)
        model->tableA[j].src = verts[j];
    for (j = 0; j < count; j++)
    {
        model->tableB[j].p0 = (s32 *)&model->tableA[model_find_vertex(verts, tris[j].p0)];
        model->tableB[j].p1 = (s32 *)&model->tableA[model_find_vertex(verts, tris[j].p1)];
        model->tableB[j].p2 = (s32 *)&model->tableA[model_find_vertex(verts, tris[j].p2)];
        model->tableB[j].tile = tris->tile;
    }
    return model;
}

/* Projects the model's faces to the screen: rotates and scales the entry table, then for each face that faces the camera writes its affine inverse into the affine slot, lights it, and emits one OAM entry. *slotCounter counts the faces emitted so far. */
void view_model_project_faces(struct ViewModel *model, u32 *slotCounter)
{
    struct OamOut *oam;
    s32 i;
    struct ModelEntryA *entry;
    s32 angle;
    u32 slot;
    s32 affIndex;
    s32 tileAttr;
    struct ModelEntryB *face;
    s32 *v0;
    s32 *v1;
    s32 *v2;
    s32 v1x;
    s32 v1y;
    s32 v2x;
    s32 v2y;
    s32 e1x;
    s32 e1y;
    s32 e2x;
    s32 e2y;
    s32 det;
    s32 invA;
    s32 invB;
    s32 invC;
    s32 invD;
    s32 z1;
    s32 z2;
    s32 nx;
    s32 ny;
    s32 nz;
    s32 lx;
    s32 ly;
    s32 lz;
    s32 len;
    s32 dot;
    s32 light;
    u32 color;
    u32 rb;
    s32 f;
    u32 addRB;
    u32 addG;
    u32 page;
    u32 slotAddr;
    vu16 *cell;
    u16 *paletteBuf;
    s32 pos[3];

    paletteBuf = (u16 *)gObjPaletteShadow;
    oam = *(struct OamOut **)(gModelCtx + 0x38);
    for (i = 0; i < model->countA; i++)
    {
        entry = &model->tableA[i];
        entry->e0 = entry->src[0];
        entry->e1 = entry->src[1];
        entry->e2 = entry->src[2];
        angle = (u8)(model->unk10 / 0x100);
        if (angle != 0)
        {
            s32 t = entry->e1;

            entry->e1 = (t * (gCosineTable[angle] / 0x40) - (gSineTable[angle] / 0x40) * entry->e2) / 0x100;
            entry->e2 = (entry->e2 * (gCosineTable[angle] / 0x40) + t * (gSineTable[angle] / 0x40)) / 0x100;
        }
        angle = (u8)(model->unk14 / 0x100);
        if (angle != 0)
        {
            s32 t = entry->e2;

            entry->e2 = (t * (gCosineTable[angle] / 0x40) - (gSineTable[angle] / 0x40) * entry->e0) / 0x100;
            entry->e0 = (entry->e0 * (gCosineTable[angle] / 0x40) + t * (gSineTable[angle] / 0x40)) / 0x100;
        }
        angle = (u8)(model->unk18 / 0x100);
        if (angle != 0)
        {
            s32 t = entry->e0;

            entry->e0 = (t * (gCosineTable[angle] / 0x40) - (gSineTable[angle] / 0x40) * entry->e1) / 0x100;
            entry->e1 = (entry->e1 * (gCosineTable[angle] / 0x40) + t * (gSineTable[angle] / 0x40)) / 0x100;
        }
        entry->e0 = entry->e0 * model->scale1c / 0x100;
        entry->e1 = entry->e1 * model->scale1c / 0x100;
        entry->e2 = entry->e2 * model->scale20 / 0x100;
    }

    slot = *slotCounter;
    affIndex = slot + model->unkF;
    tileAttr = slot * 16 + model->unkC + (model->unkE << 12) + 0x800;
    for (i = 0; i < model->countB; i++)
    {
        face = &model->tableB[i];
        v0 = face->p0;
        v1 = face->p1;
        v2 = face->p2;
        pos[0] = v0[0];
        pos[1] = -v0[2];
        pos[2] = v0[1];
        v1x = v1[0];
        v1y = -v1[2];
        v2x = v2[0];
        v2y = -v2[2];
        e1x = v1x - pos[0];
        e1y = v1y - pos[1];
        e2x = v2x - pos[0];
        e2y = v2y - pos[1];
        det = (e2y * e1x - e1y * e2x) / 0x100;
        if (det <= 0)
            continue;
        pos[0] = (v1x + v2x) / 0x200 - 0x10;
        pos[1] = (v1y + v2y) / 0x200 - 0x10;
        pos[0] += model->off24 / 0x100;
        pos[1] += model->off28 / 0x100;
        pos[2] = model->unk2C / 0x100;
        offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -0x20 || pos[1] < -0x20 || pos[0] > 0x110 || pos[1] > 0xC0)
            continue;
        invA = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e2y << 13, det);
        if (invA > 0x7FFF)
            continue;
        if (invA < -0x7FFF)
            continue;
        invB = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((-e2x) << 13, det);
        if (invB > 0x7FFF)
            continue;
        if (invB < -0x7FFF)
            continue;
        invC = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((-e1y) << 13, det);
        if (invC > 0x7FFF)
            continue;
        if (invC < -0x7FFF)
            continue;
        invD = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(e1x << 13, det);
        if (invD > 0x7FFF)
            continue;
        if (invD < -0x7FFF)
            continue;
        page = gSys.oamBank << 10;
        slotAddr = (affIndex << 5) + (u32)&gSys.oam;
        cell = (vu16 *)(page + slotAddr);
        cell[3];
        cell[3] = invA;
        cell[7];
        cell[7] = invB;
        cell[11];
        cell[11] = invC;
        cell[15];
        cell[15] = invD;

        e1x = v1[0] - v0[0];
        e2x = v2[0] - v0[0];
        e1y = v1[1] - v0[1];
        e2y = v2[1] - v0[1];
        z1 = v1[2] + v0[2];
        z2 = v2[2] + v0[2];
        nx = (e1y * z2 - e2y * z1) / 0x8000;
        ny = (z1 * e2x - z2 * e1x) / 0x8000;
        nz = (e1x * e2y - e2x * e1y) / 0x8000;
        lx = (0x7800 - model->unk30) / 0x80;
        ly = (0x5000 - model->unk34) / 0x80;
        lz = (-model->unk38) / 0x80;
        len = (nx * nx + ny * ny + nz * nz) / 0x100;
        len *= (lx * lx + ly * ly + lz * lz) / 0x100;
        dot = nx * lx + ny * ly + nz * lz;
        light = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dot, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(len));
        light = ((light + 0x100) * ((s8)model->unk3C - (s8)model->unk3D)) / 0x200 + (s8)model->unk3D;
        color = face->tile;
        if (light != 0)
        {
            if (light < 0)
            {
                f = light + 0x20;
                addRB = 0;
                addG = 0;
            }
            else
            {
                f = 0x20 - light;
                addRB = (light << 5) | (light << 15);
                addG = light << 10;
            }
            rb = color & 0x7C1F;
            color &= 0x3E0;
            color = (((rb * f + addRB) >> 5) & 0x7C1F) | (((color * f + addG) >> 5) & 0x3E0);
        }
        paletteBuf[model->unkE * 16 + ++slot] = color;
        oam->a0 = (pos[1] & 0xFF) | 0x100;
        oam->a1 = (s16)((pos[0] & 0x1FF) | 0x8000) | (affIndex << 9);
        affIndex++;
        oam->a2 = tileAttr;
        tileAttr += 0x10;
        oam->a8 = (pos[2] << 14) | 0x80000000;
        oam->a6 = 0;
        oam = oam->next;
    }
    *slotCounter = slot;
    gSys.objPalDirty |= 1 << model->unkE;
    *(struct OamOut **)(gModelCtx + 0x38) = oam;
}

void owner_obj_free_bufs_4_8(struct OwnerObj *obj, u32 flags)
{
    /* Frees the buffers at unk4 and unk8; flags bit 0 also frees obj itself. */
    heap_free(obj->unk4);
    heap_free(obj->unk8);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}


/*
 * Builds a spinning 3D model from a list of triangles. Collects the distinct vertices of the triangles
 * into a vertex table (tableA) and makes the triangle table (tableB) point at them, so each triangle
 * keeps its tile. Sets the scale to 1.0 (0x100) and the offsets to their defaults. Returns the model.
 */
struct SpinModel *spin_model_build_from_tris(struct SpinModel *model, struct ModelEntryB *tris, s32 count, u32 b8, u32 b9)
{
    s32 *vertList[32];
    s32 vertCount;
    s32 i;
    s32 j;

    vertCount = 0;
    for (i = 0; i < count; i++)
    {
        model_add_vertex(vertList, tris[i].p0, &vertCount);
        model_add_vertex(vertList, tris[i].p1, &vertCount);
        model_add_vertex(vertList, tris[i].p2, &vertCount);
    }
    model->tableA = heap_alloc_raw(1, vertCount << 4, gTagObj3B);
    model->tableB = heap_alloc_raw(1, count << 4, gTagObj3B);
    model->countB = count;
    model->countA = vertCount;
    model->b8 = b8;
    model->b9 = b9;
    model->k16 = 0;
    model->k14 = 0;
    model->k18 = 0;
    model->scale1c = 0x100;
    model->scale20 = 0x100;
    model->off24 = 0x7800;
    model->off28 = 0x5000;
    model->off2c = 0;
    for (j = 0; j < vertCount; j++)
        model->tableA[j].src = vertList[j];
    for (j = 0; j < count; j++)
    {
        model->tableB[j].p0 = (s32 *)&model->tableA[model_find_vertex(vertList, tris[j].p0)];
        model->tableB[j].p1 = (s32 *)&model->tableA[model_find_vertex(vertList, tris[j].p1)];
        model->tableB[j].p2 = (s32 *)&model->tableA[model_find_vertex(vertList, tris[j].p2)];
        model->tableB[j].tile = tris[j].tile;
    }
    return model;
}

void spin_model_draw(struct SpinModel *arg, u32 *arg1)
{
    struct OamOut *out;
    s32 i;
    u32 base;
    s32 rotIndex;
    s32 attr2;
    struct ModelEntryB *eb;
    s32 a1;
    s32 b1;
    s32 a2;
    s32 b2;
    s32 det;
    struct ModelEntryA *ea;
    s32 k;
    s32 *p0;
    s32 *p1;
    s32 *p2;
    s32 x1;
    s32 y1;
    s32 x2;
    s32 y2;
    s32 pa;
    s32 pb;
    s32 pc;
    s32 pd;
    u32 page;
    u32 mat;
    vu16 *cell;
    struct Sys *sys = &gSys;
    u8 *mats = gModelOamMatrices;
    s32 pos[3];

    out = *(struct OamOut **)(gModelCtx + 0x38);
    for (i = 0; i < arg->countA; i++)
    {
        ea = &arg->tableA[i];
        ea->e0 = ea->src[0];
        ea->e1 = ea->src[1];
        ea->e2 = ea->src[2];
        k = (u8)(arg->k14 / 0x100);
        if (k != 0)
        {
            s32 t = ea->e2;

            ea->e2 = (t * (gCosineTable[k] / 0x40) - (gSineTable[k] / 0x40) * ea->e0) / 0x100;
            ea->e0 = (ea->e0 * (gCosineTable[k] / 0x40) + t * (gSineTable[k] / 0x40)) / 0x100;
        }
        k = (u8)(arg->k16 / 0x100);
        if (k != 0)
        {
            s32 t = ea->e1;

            ea->e1 = (t * (gCosineTable[k] / 0x40) - ea->e2 * (gSineTable[k] / 0x40)) / 0x100;
            ea->e2 = (ea->e2 * (gCosineTable[k] / 0x40) + t * (gSineTable[k] / 0x40)) / 0x100;
        }
        k = (u8)(arg->k18 / 0x100);
        if (k != 0)
        {
            s32 t = ea->e0;

            ea->e0 = (t * (gCosineTable[k] / 0x40) - ea->e1 * (gSineTable[k] / 0x40)) / 0x100;
            ea->e1 = (ea->e1 * (gCosineTable[k] / 0x40) + t * (gSineTable[k] / 0x40)) / 0x100;
        }
        ea->e0 = ea->e0 * arg->scale1c / 0x100;
        ea->e1 = ea->e1 * arg->scale1c / 0x100;
        ea->e2 = ea->e2 * arg->scale20 / 0x100;
    }

    base = *arg1;
    rotIndex = base + arg->b9;
    attr2 = (arg->b8 << 12) + 0x800;
    for (i = 0; i < arg->countB; i++)
    {
        eb = &arg->tableB[i];
        p0 = eb->p0;
        p1 = eb->p1;
        p2 = eb->p2;
        pos[0] = p0[0];
        pos[1] = -p0[1];
        pos[2] = p0[2];
        x1 = p1[0];
        y1 = -p1[1];
        x2 = p2[0];
        y2 = -p2[1];
        a1 = (((x1 - pos[0]) * 31) << 3) / 0x100;
        b1 = (((y1 - pos[1]) * 31) << 3) / 0x100;
        a2 = (((x2 - pos[0]) * 31) << 3) / 0x100;
        b2 = (((y2 - pos[1]) * 31) << 3) / 0x100;
        det = (b2 * a1 - b1 * a2) / 0x100;
        if (det <= 0)
            continue;
        pos[0] = ((x1 + x2 + 0x100) / 0x200) - 0x10;
        pos[1] = ((y1 + y2 + 0x100) / 0x200) - 0x10;
        pos[0] += (arg->off24 + 0x80) / 0x100;
        pos[1] += (arg->off28 + 0x80) / 0x100;
        pos[2] = (arg->off2c + 0x80) / 0x100;
        offset_three_words_camera(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -0x10 || pos[1] < -0x10 || pos[0] > 0x100 || pos[1] > 0xB0)
            continue;
        pa = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(b2 << 12, det);
        if (pa > 0x7FFF)
            continue;
        if (pa < -0x7FFF)
            continue;
        pb = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((-a2) << 12, det);
        if (pb > 0x7FFF)
            continue;
        if (pb < -0x7FFF)
            continue;
        pc = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((-b1) << 12, det);
        if (pc > 0x7FFF)
            continue;
        if (pc < -0x7FFF)
            continue;
        pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(a1 << 12, det);
        if (pd > 0x7FFF)
            continue;
        if (pd < -0x7FFF)
            continue;
        page = (sys->oamBank) << 10;
        mat = (rotIndex << 5) + (u32)mats;
        cell = (vu16 *)(page + mat);
        cell[3];
        cell[3] = pa;
        cell[7];
        cell[7] = pb;
        cell[11];
        cell[11] = pc;
        cell[15];
        cell[15] = pd;
        out->a0 = (pos[1] & 0xFF) | 0x300;
        out->a1 = (pos[0] & 0x1FF) | 0x4000;
        out->a1 |= rotIndex << 9;
        rotIndex++;
        out->a2 = attr2 | eb->tile;
        out->a8 = (pos[2] << 14) | 0x80000000;
        out->a6 = 0;
        out = out->next;
    }
    *arg1 = base;
    gSys.objPalDirty |= 1 << arg->b8;
    *(struct OamOut **)(gModelCtx + 0x38) = out;
}

/* Frees the buffers at unk4 and unkC; flags bit 0 also frees obj itself. */
void owner_obj_free_bufs_4_c(struct OwnerObj *obj, u32 flags)
{
    heap_free(obj->unk4);
    heap_free(obj->unkC);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Spin the grid one diagonal at a time. Cells on the same diagonal share an
   affine matrix. Once no diagonals remain, clear the completion flag. */
void spin_cell_grid(struct CellObj *obj)
{
    u8 *sys;
    s32 frame;
    s32 base;
    u32 palette;
    s32 cols;
    s32 rows;
    s32 speed;
    s32 step;
    u8 grid;
    s32 cellW;
    s32 cellH;
    s32 mask;
    s32 k;
    s32 c;
    s32 b;
    s32 i;
    s32 tmp;

    sys = (u8 *)&gSys;
    frame = obj->unk20;
    base = obj->unk22;
    grid = obj->unk24;
    palette = ((u32)grid << 28) >> 28;
    cols = grid >> 4;
    rows = ((u32)obj->unk25 << 28) >> 28;
    speed = (s16)obj->unk26;
    step = (s16)obj->unk28;
    cellW = (cols + 0xEF) / cols;
    cellH = (rows + 0x9F) / rows;
    mask = 0;
    if (speed)
    {
        obj->unk20 = frame + 1;
    }
    for (k = 0x21 - (cols + rows); k <= 0x1F; k++)
    {
        s32 t = frame * speed + k * step - (step << 5);

        if (t <= 0)
        {
            volatile struct CellOamEntry *cell = (volatile struct CellOamEntry *)(((((u32)sys[0x888] << 0x1C) >> 0x1F) << 10) + (u32)&sys[(k << 5) + 0x80]);
            s32 pa;
            s32 pd;

            tmp = (s32)gMathRoutines;
            pa = MATH_ROUTINE_AT(tmp, s32 (*)(s32, s32), iwram_div)(0x2000, cellW);
            cell[0].affine = pa;
            cell[1].affine = 0;
            cell[2].affine = 0;
            tmp = (s32)gMathRoutines;
            pd = MATH_ROUTINE_AT(tmp, s32 (*)(s32, s32), iwram_div)(0x2000, cellH);
            cell[3].affine = pd;
            mask |= 1 << k;
        }
        else if (t <= 0x3F)
        {
            volatile struct CellOamEntry *cell;
            s32 q, a, cc, d;

            c = gCosineTable[t & 0xFF] / 0x40;
            i = c + 0x100;
            a = (cellW * i) / 2;
            q = c - 0x100;
            cc = (q * cellH) / 2;
            d = (cellW * q) / 2;
            b = (i * cellH) / 2;
            /* Invert the transform using its 8.8 determinant. */
            c = (a * b - cc * d) / 0x100;
            tmp = (s32)gMathRoutines;
            b = MATH_ROUTINE_AT(tmp, s32 (*)(s32, s32), iwram_div)((b * 31) << 8, c);
            tmp = (s32)gMathRoutines;
            d = MATH_ROUTINE_AT(tmp, s32 (*)(s32, s32), iwram_div)((d * -31) << 8, c);
            tmp = (s32)gMathRoutines;
            cc = MATH_ROUTINE_AT(tmp, s32 (*)(s32, s32), iwram_div)((cc * -31) << 8, c);
            tmp = (s32)gMathRoutines;
            a = MATH_ROUTINE_AT(tmp, s32 (*)(s32, s32), iwram_div)((a * 31) << 8, c);
            cell = (volatile struct CellOamEntry *)(((((u32)sys[0x888] << 0x1C) >> 0x1F) << 10) + (u32)&sys[(k << 5) + 0x80]);
            cell[0].affine = b;
            cell[1].affine = d;
            cell[2].affine = cc;
            cell[3].affine = a;
            mask |= 1 << k;
        }
    }
    if (!mask)
    {
        if (obj)
        {
            obj->vtable = gCellVtable;
            if (obj->unk1C != 0)
            {
                *obj->unk1C = 0;
            }
            task_remove((struct ListNode *)obj, 3);
        }
    }
    else
    {
        u32 attr2;
        s32 yacc;
        s32 n;

        tmp = (s32)((u8 *)&gSys);
        b = *(s32 *)(tmp + 0x880);
        attr2 = palette << 12;
        attr2 |= base;
        for (i = 0, yacc = (cellH - 0x20) / 2; i < rows; i++, yacc += cellH)
        {
            yacc &= 0xFF;
            for (tmp = 0, c = (cellW - 0x20) / 2; tmp < cols; tmp++, c += cellW)
            {
                n = 0x1F - (i + tmp);
                if ((1 << n) & mask)
                {
                    c &= 0x1FF;
                    ((u16 *)b)[0] = (short)yacc | 0x100;
                    ((u16 *)b)[1] = c | 0x8000 | (n << 9);
                    ((u16 *)b)[2] = attr2;
                    b += 8;
                }
            }
        }
        tmp = (s32)((u8 *)&gSys);
        *(s32 *)(tmp + 0x880) = b;
    }
}

/* Resets a cell object to the cell vtable, clears the flag word at unk1C if it has one, and removes the object from task list `kind`. */
void reset_obj_hook(struct CellObj *obj, u32 kind)
{
    obj->vtable = gCellVtable;
    if (obj->unk1C != 0)
    {
        *obj->unk1C = 0;
    }
    task_remove((struct ListNode *)obj, kind);
}

/* Initialises a cell object: inserts it into the task list, sets its vtable and
   clears its counters, then fills its two header bytes (unk24: 0xC0 | low nibble
   of unk24arg, then 5) and sets unk26 = 3, unk28 = 6. Returns obj. */
struct CellObj *cell_obj_init_task(struct CellObj *obj, u32 kind, u8 *data, u32 unk22arg, u32 unk24arg)
{
    u8 *byte;
    task_insert((struct ListNode *)obj, kind, data);
    obj->vtable = gCellVtable;
    obj->unk20 = 0;
    obj->unk1C = 0;
    obj->unk22 = unk22arg;
    byte = &obj->unk24;
    *byte = (unk24arg & 0xF) | 0xC0;
    byte++;
    *byte = 5;
    obj->unk26 = 3;
    obj->unk28 = 6;
    return obj;
}

// Sets up BG2 as a text layer (tiles at char base 1, tilemap at screen base 30, scrolled down 8
// lines): builds its 32x21 tilemap from gTileBlock5x2Table with every entry in palette bank 8,
// queues the map to VRAM 0x0600F000, loads gPaletteGrayPink into BG palette bank 8 and marks every
// palette for upload.
void bg2_setup_text_layer(s32 n)
{
    // the shadows of BG2CNT (gBg2CntShadow), BG2HOFS and BG2VOFS
    register vu16 *bgReg asm("r1");
    s32 i;
    struct Sys *sys;
    u16 allBanks;
    u8 *work;
    u8 *map;
    u32 off;

    bgReg = &gBg2CntShadow;
    *bgReg = BGCNT_SCREENBASE(30) | BGCNT_CHARBASE(1) | BGCNT_PRIORITY(0);
    bgReg += 6;
    *bgReg = 0;
    bgReg++;
    *bgReg = 8;
    // two tilemap entries per word
    for (i = 0; i < 0x150; i++)
    {
        work = gWorkBuf;
        off = i * 4;
        map = work + 0x5470;
        *(u32 *)(map + off) = gTileBlock5x2Table[i] + (((u32)TILEMAP_PALETTE(8) << 16) | TILEMAP_PALETTE(8));
    }
    dma_copy_or_queue(gWorkBuf + 0x5470, (void *)(VRAM + 0xF000), 0x540, 0x20, 0);
    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gPaletteGrayPink, gBgPalette8Shadow, 0x20);
    sys = &gSys;
    allBanks = 0xFFFF;
    sys->bgPalDirty = allBanks;
    sys->palMask = -1; /* reload every palette */
}

struct SpinTask
{
    u8 filler0[4];
    void *callback;
    u8 filler8[0x12 - 8];
    u16 unk12;
    s16 unk14;
    u16 unk16;
};

struct WorldRef
{
    u8 filler0[0xB];
    u8 flagsB;
    u8 filler0C[0x248 - 0xC];
    void *entry248;
    void *camera; /* for offset_three_words */
    void *unk250;
    u8 filler254[0x260 - 0x254];
    void *unk260; // VBlank callback saved while the HBlank scroll effect runs
    u8 filler264[0x2D8 - 0x264];
    struct ObjA *obj2D8;
};

/* An OAM record of gModelCtx's list: the OBJ attributes, a sort key and the next free record. */
struct OamRec
{
    u16 attr0;
    u16 attr1;
    u16 attr2;
    u16 attr3;
    u32 key;
    u8 fillerC[4];
    struct OamRec *next;
};

struct PendingCtx
{
    u8 filler0[2];
    u8 count2;       /* OAM records used, two per place_layer_tile */
    u8 filler3[0xC - 0x3];
    u16 pending[16]; /* owner of each OBJ palette: 0xFFFF free, 0x1FFF lent to place_layer_tile */
    u8 filler2C[0x38 - 0x2C];
    struct OamRec *cursor; /* next free OAM record */
};

/* A halfword of an OAM entry copied as a whole (e.g. attr1). */
struct OamHalf
{
    u16 v;
} __attribute__((packed, aligned(2)));

extern u8 gShadowShapes083a16c8[];
// RAM copies of REG_BG0HOFS..REG_BG3VOFS (HOFS, VOFS per BG)
extern u16 gBg0HOfsShadow;
extern u16 gBg0VOfsShadow;
extern u16 gBg1HOfsShadow;
extern u16 gBg1VOfsShadow;
extern u16 gBg3HOfsShadow;
extern u16 gBg3VOfsShadow;
extern u8 rect_fill_routine[];
extern u8 gBgPaletteShadow[];
/* RAM copy of rect_fill_routine, copied by iwram_copy_var_routines */
extern void *gRectFillRoutinePtr;
/* RAM copy of the var-block routines (base of the block starting at gRamRoutinesRomEnd + 0x80) */
extern void *gVarBlockRoutineBase;
extern u8 gObjPaletteOwners[];
extern const u8 gSpriteHalfSizes[];

/* Starts a zoom spin with direction n (positive or negative): hooks copy_scroll_and_start_dma into the
 * VBlank-chained IRQ callback so the per-scanline scroll runs, and creates the zoom_spin_task that drives it. */
struct SpinTask *zoom_spin_start(s32 n)
{
    struct SpinTask *task;
    bg2_setup_text_layer(n);
    {
        void **slot = &((struct WorldRef *)gWorld)->unk260;
        struct Sys *sys = &gSys;
        *slot = *(void **)&sys->irqCallback;
    }
    set_irq_callback(2, copy_scroll_and_start_dma);
    gWorld->flags0B.bits.bit5 = 0;
    task = (struct SpinTask *)task_create_list_4c(zoom_spin_task, 0);
    task->unk12 = (n > 0) ? 0 : 0x4000;
    task->unk14 = n;
    if (n < 0)
        task->unk16 = 0x43;
    else
        task->unk16 = 0x34;
    zoom_spin_task(task);
    return task;
}

// gWorkBuf + SCANLINE_SCROLL_TABLE: per-scanline BG0HOFS..BG3VOFS values (16 bytes a line, 160 lines),
// double buffered; flagsB bit 5 picks the half the HBlank DMA reads.
#define SCANLINE_SCROLL_TABLE 0x3EF0
#define SCROLL_LINE_SIZE 0x10

// Byte offset of the half of the scanline scroll table that flagsB bit 5 selects (0 or 0xA00).
static inline u32 scroll_bank_offset(void)
{
    u32 bank = ((u32)gWorld->flags0B.byte << 26) >> 31;
    return ((bank << 2) + bank) << 9;
}

/* IRQ callback of the per-scanline scroll effect: runs the callback it replaced, copies line 0 of
 * the current scanline scroll table half into BG0HOFS..BG3VOFS and restarts DMA0 so that on every
 * HBlank it copies the next line's 16 bytes into the scroll registers. */
void copy_scroll_and_start_dma(void)
{
    void (*copy)(u8 *, u8 *, u32);
    u8 **workBuf;
    u8 *dma0;
    if (((struct WorldRef *)gWorld)->unk260 != 0)
        ((void (*)(void))((struct WorldRef *)gWorld)->unk260)();
    copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    workBuf = &gWorkBuf;
    copy(*workBuf + (scroll_bank_offset() + SCANLINE_SCROLL_TABLE), (u8 *)REG_ADDR_BG0HOFS, SCROLL_LINE_SIZE);
    dma0 = (u8 *)REG_ADDR_DMA0SAD;
    *(vu16 *)(dma0 + 0xA) = *(vu16 *)(dma0 + 0xA) & DMA_STOP_MASK;
    *(vu16 *)(dma0 + 0xA) = *(vu16 *)(dma0 + 0xA) & (u16)~DMA_ENABLE;
    (void)*(vu16 *)(dma0 + 0xA);
    *(vu32 *)dma0 = (u32)(gWorkBuf + (scroll_bank_offset() + SCANLINE_SCROLL_TABLE));
    *(vu32 *)(dma0 + 4) = REG_ADDR_BG0HOFS;
    *(vu32 *)(dma0 + 8) = ((u32)(DMA_ENABLE | DMA_START_HBLANK | DMA_32BIT | DMA_REPEAT | DMA_DEST_RELOAD) << 16)
                        | (SCROLL_LINE_SIZE / 4);
    (void)*(vu32 *)(dma0 + 8);
}

/* Ends the per-scanline scroll effect started by zoom_spin_start: stops the HBlank
 * DMA0 into the scroll registers, restores the saved VBlank callback, reloads the
 * BG tiles and puts the RAM scroll copies (BG2 VOFS reset to 0) back in the registers. */
void apply_bg_scroll_shadows(void)
{
    u8 *dma0 = (u8 *)REG_ADDR_DMA0SAD;
    *(vu16 *)(dma0 + 0xA) = *(vu16 *)(dma0 + 0xA) & DMA_STOP_MASK;
    *(vu16 *)(dma0 + 0xA) = *(vu16 *)(dma0 + 0xA) & (u16)~DMA_ENABLE;
    (void)*(vu16 *)(dma0 + 0xA);
    set_irq_callback(2, ((struct WorldRef *)gWorld)->unk260);
    gBg2VOfsShadow = 0;
    load_vram_tiles(gWorld->slot4);
    ((struct WorldRef *)gWorld)->unk260 = 0;
    REG_BG0HOFS = gBg0HOfsShadow;
    REG_BG1HOFS = gBg1HOfsShadow;
    REG_BG2HOFS = gBg2HOfsShadow;
    REG_BG3HOFS = gBg3HOfsShadow;
    REG_BG0VOFS = gBg0VOfsShadow;
    REG_BG1VOFS = gBg1VOfsShadow;
    REG_BG2VOFS = gBg2VOfsShadow;
    REG_BG3VOFS = gBg3VOfsShadow;
}

/* Per-frame task of the zoom spin: advances the angle by the speed and ends the effect once it passes
 * frame 63 (or 0 going backwards). Otherwise flips the scroll table half, fills its 160 scanlines (each
 * BG either waved by the flag bits in unk16 or a plain 0x1000 - line gradient), sets the four affine
 * groups to the new scale and moves the sprites of the OAM bank to match. */
void zoom_spin_task(struct SpinTask *task)
{
    u8 halfSizes[12];
    s32 flags;
    s32 flags2;
    s32 speed;
    s32 angle;
    s32 sinv;
    s32 cosv;
    s32 top;
    s32 rows;
    s32 step;
    s32 step2;
    u32 *dst;
    u8 **workBuf;
    u32 h0;
    u32 h1;
    u32 h2;
    u32 h3;
    u32 v0;
    u32 v1;
    u32 v2;
    u32 v3;
    s32 t;
    u32 vofs;
    u16 *oamBase;
    u16 *oam;
    u32 a0;
    u16 size;
    s32 half;
    u16 mode;
    u16 *mat;

    gWorld->flags0B.bits.bit5 ^= 1;
    flags = (s16)task->unk16;
    flags2 = (s16)task->unk16 >> 4;
    speed = task->unk14;
    task->unk12 += speed;
    angle = (s16)task->unk12 / 0x100;
    if ((speed > 0 && angle > 0x3F) || (speed < 0 && angle <= 0))
    {
        set_irq_callback(2, apply_bg_scroll_shadows);
        task->callback = 0;
        return;
    }
    sinv = gSineTable[angle & 0xFF] / 64;
    cosv = gCosineTable[angle & 0xFF] / 64;
    top = ((0x100 - cosv - sinv) * 0x50) / 0x100;
    rows = ((cosv + 0x100 - sinv) * 0x50) / 0x100;
    step = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, cosv) - 0x100;
    workBuf = &gWorkBuf;
    dst = (u32 *)(*workBuf + (scroll_bank_offset() + SCANLINE_SCROLL_TABLE));
    h0 = gBg0HOfsShadow;
    h1 = gBg1HOfsShadow;
    h2 = gBg2HOfsShadow;
    h3 = gBg3HOfsShadow;
    v0 = gBg0VOfsShadow;
    v1 = gBg1VOfsShadow;
    v2 = gBg2VOfsShadow;
    v3 = gBg3VOfsShadow;
    /* The line counter reuses the task variable: the task is not needed any more. */
    for (task = 0; (s32)task < rows; task = (struct SpinTask *)((s32)task + 1))
    {
        t = (((s32)task - top) * step) / 0x100 - top;
        vofs = (flags & 1) ? (t + v0) & 0xFFFF : 0x1000 - (s32)task;
        dst[0] = (vofs << 16) | h0;
        vofs = (flags & 2) ? (t + v1) & 0xFFFF : 0x1000 - (s32)task;
        dst[1] = (vofs << 16) | h1;
        vofs = (flags & 4) ? (t + v2) & 0xFFFF : 0x1000 - (s32)task;
        dst[2] = (vofs << 16) | h2;
        vofs = (flags & 8) ? (t + v3) & 0xFFFF : 0x1000 - (s32)task;
        dst[3] = (vofs << 16) | h3;
        dst += 4;
    }
    step2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, sinv) - 0x100;
    for (; (s32)task < 160; task = (struct SpinTask *)((s32)task + 1))
    {
        t = (((s32)task - rows) * step2) / 0x100 - rows;
        vofs = (flags2 & 1) ? (t + v0) & 0xFFFF : 0x1000 - (s32)task;
        dst[0] = (vofs << 16) | h0;
        vofs = (flags2 & 2) ? (t + v1) & 0xFFFF : 0x1000 - (s32)task;
        dst[1] = (vofs << 16) | h1;
        vofs = (flags2 & 4) ? (t + v2) & 0xFFFF : 0x1000 - (s32)task;
        dst[2] = (vofs << 16) | h2;
        vofs = (flags2 & 8) ? (t + v3) & 0xFFFF : 0x1000 - (s32)task;
        dst[3] = (vofs << 16) | h3;
        dst += 4;
    }
    oamBase = (u16 *)((gSys.oamBank << 10) + (u32)&gSys.oam);
    oam = oamBase;
    if (speed > 0)
    {
        s32 k;
        u16 scale;
        u16 oldY; /* old Y of the sprite, not used */
        struct OamHalf a1;
        u32 bits;
        s32 dy;
        s32 y;

        scale = step2 + 0x100;
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)((gSys.oamBank << 10) + (u32)&gSys.oam[0][112]);
            aff[0].affine = 0x100;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)((gSys.oamBank << 10) + (u32)&gSys.oam[0][116]);
            aff[0].affine = 0xFF00;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)((gSys.oamBank << 10) + (u32)&gSys.oam[0][120]);
            aff[0].affine = 0x100;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = -scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)((gSys.oamBank << 10) + (u32)&gSys.oam[0][124]);
            aff[0].affine = 0xFF00;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = -scale;
        }
        for (k = 127; k >= 0; k--)
        {
            memcpy(halfSizes, gSpriteHalfSizes, sizeof(halfSizes));
            a1 = *(struct OamHalf *)&oam[1]; /* attr1, kept as a halfword */
            bits = a1.v << 16;
            half = halfSizes[(bits >> 30) | ((oam[0] >> 14) << 2)];
            a0 = oam[0];
            mode = a0 & 0x300;
            if (mode != 0x200)
            {
                if (mode == 0x300)
                    half <<= 1;
                oldY = a0 & 0xFF;
                dy = 0x50 - ((a0 & 0xFF) + half);
                y = ((cosv + 0x100) * 0x50) / 0x100 - (dy * sinv) / 0x100 - half;
                if (mode != 0)
                {
                    oam[0] = (a0 & 0xFF00) | (y & 0xFF);
                    mat = oamBase + ((bits >> 25) & 0x1F) * 16;
                    mat[15] = (mat[15] * scale) / 0x100;
                }
                else
                {
                    oam[0] = (a0 & 0xFF00) | (y & 0xFF) | 0x100;
                    size = a1.v & 0x3000;
                    oam[1] = (a1.v & 0xCFFF) + (size >> 3) + 0x3800 - ((size >> 12) & 1);
                }
            }
            oam += 4;
        }
    }
    else
    {
        s32 k;
        u16 scale;
        u16 oldY; /* old Y of the sprite, not used */
        struct OamHalf a1;
        u32 bits;
        s32 dy;
        s32 y;

        scale = step + 0x100;
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)((gSys.oamBank << 10) + (u32)&gSys.oam[0][112]);
            aff[0].affine = 0x100;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)((gSys.oamBank << 10) + (u32)&gSys.oam[0][116]);
            aff[0].affine = 0xFF00;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)((gSys.oamBank << 10) + (u32)&gSys.oam[0][120]);
            aff[0].affine = 0x100;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = -scale;
        }
        {
            volatile struct ShadowOamEntry *aff = (volatile struct ShadowOamEntry *)((gSys.oamBank << 10) + (u32)&gSys.oam[0][124]);
            aff[0].affine = 0xFF00;
            aff[1].affine = 0;
            aff[2].affine = 0;
            aff[3].affine = -scale;
        }
        for (k = 127; k >= 0; k--)
        {
            memcpy(halfSizes, gSpriteHalfSizes, sizeof(halfSizes));
            a1 = *(struct OamHalf *)&oam[1]; /* attr1, kept as a halfword */
            bits = a1.v << 16;
            half = halfSizes[(bits >> 30) | ((oam[0] >> 14) << 2)];
            a0 = oam[0];
            mode = a0 & 0x300;
            if (mode != 0x200)
            {
                if (mode == 0x300)
                    half <<= 1;
                oldY = a0 & 0xFF;
                dy = 0x50 - ((a0 & 0xFF) + half);
                y = ((0x100 - sinv) * 0x50) / 0x100 - (dy * cosv) / 0x100 - half;
                if (mode != 0)
                {
                    oam[0] = (a0 & 0xFF00) | (y & 0xFF);
                    mat = oamBase + ((bits >> 25) & 0x1F) * 16;
                    mat[15] = (mat[15] * scale) / 0x100;
                }
                else
                {
                    oam[0] = (a0 & 0xFF00) | (y & 0xFF) | 0x100;
                    size = a1.v & 0x3000;
                    oam[1] = (a1.v & 0xCFFF) + (size >> 3) + 0x3800 - ((size >> 12) & 1);
                }
            }
            oam += 4;
        }
    }
}

/* Starts a zoom spin in direction dir (zoom_spin_start), then rewrites the task's layer flags (unk16)
 * with the opposite pair: 0x34 for a negative dir, 0x43 otherwise. */
struct SpinTask *zoom_spin_start_layers(s32 dir)
{
    u32 task = (u32)zoom_spin_start(dir);
    if (dir < 0)
        ((struct SpinTask *)task)->unk16 = 0x34;
    else
        ((struct SpinTask *)task)->unk16 = 0x43;
    return (struct SpinTask *)task;
}

/* Uploads the shadow shape tiles to BG VRAM at 0x06004000 by DMA (queue mode 2, whole block). */
void shadow_upload_tiles(void)
{
    queue_display_entry(2, gShadowShapes083a16c8, (void *)0x06004000, -1, 0, 0);
}

/* Places one background tile of a layer as an object at (x, y, z): the position is moved by the
 * camera, the layer's scroll is added and the result is rounded to tiles. The two map entries
 * there are read from VRAM and their tile graphics are copied to object VRAM at slot. The palette
 * bank of the first entry gets a slot in the slot table at 0x03000F78; when it has none yet, a
 * free slot is taken and the bank's colors are brightened into the object palette shadow. Then an
 * object entry is written into the current record. */
void place_layer_tile(s32 x, s32 y, s32 z, u32 layer, u32 slot)
{
    u16 bgcnt;
    s32 col;
    s32 row;
    u32 idx;
    u8 *objTiles;
    u8 *chars;
    u16 *map;
    u16 tile0;
    u16 tile1;
    u32 pal;
    s32 i;
    struct PendingCtx *ctx;
    struct OamRec *oam;

    offset_three_words(gWorld->focus24C, &x, &y, &z, 0);
    /* BG control and scroll shadows, written as plain EWRAM addresses. */
    bgcnt = ((u16 *)0x02000008)[layer];
    {
        s32 scrollX = ((u16 *)0x02000010)[layer * 2] + 4;
        s32 px = x + scrollX;

        /* Rounds toward zero like a division by 8. */
        if (px < 0)
            px += 7;
        col = px >> 3;
    }
    {
        s32 scrollY = ((u16 *)0x02000012)[layer * 2] + 4;

        row = (y + scrollY) / 8;
    }
    idx = col & 0x1F;
    if ((bgcnt & 0x4000) && (col & 0x3F) > 0x1F)
        idx += 0x400;
    idx += (((bgcnt & 0x8000) ? 0x3F : 0x1F) & row) << 5;
    map = (u16 *)(VRAM + (((bgcnt >> 8) & 0x1F) << 11));
    tile0 = map[idx];
    tile1 = map[idx + 1];
    chars = (u8 *)VRAM + (((bgcnt >> 2) & 3) << 14);
    objTiles = (u8 *)0x06010000;
    MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(chars + (tile0 & 0x3FF) * 32, objTiles + slot * 32, 0x20);
    MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(chars + (tile1 & 0x3FF) * 32, objTiles + (slot + 1) * 32, 0x20);
    pal = tile0 >> 12;
    for (i = 0; i < 16; i++)
    {
        if (((s8 *)gObjPaletteOwners)[i] == pal)
            goto found;
    }
    /* No slot holds this bank: take the highest free slot (owner byte -1) and blend the bank's
     * palette row into it. */
    {
        s32 n;
        u32 dofs;
        u32 add;
        u32 fix;
        u32 *dst;
        u32 *src;

        for (i = 15; ((s8 *)gObjPaletteOwners)[i] != -1; i--)
            ;
        ((struct PendingCtx *)gModelCtx)->pending[i] = 0x1FFF;
        dofs = i << 5;
        add = 0x04430443;
        /* The base is set before fix and the row offset added afterwards. */
        dst = (u32 *)0x02000280;
        fix = 0x3DEF3DEF;
        dst = (u32 *)((u8 *)dst + dofs);
        src = (u32 *)(0x02000080 + (pal << 5));
        for (n = 0; n < 8; n++)
        {
            u32 c = *src;
            int carry = ((((c & add) << 1) + ((c ^ add) & 0x7BDE7BDE)) & 0x84208420) >> 5;

            carry = (carry + fix) ^ fix;
            c += add;
            *dst = ((u32)c - carry) | carry;
            dst++;
            src++;
        }
        gSys.objPalDirty |= 1 << i;
        gObjPaletteOwners[i] = pal;
    }
found:
    ctx = (struct PendingCtx *)gModelCtx;
    oam = ctx->cursor;
    oam->attr0 = (y & 0xFF) | 0x4000;
    oam->attr1 = (x & 0x1FF) | ((tile0 & 0xC00) << 2);
    oam->attr2 = (slot & 0x3FF) | (i << 12) | 0x800;
    oam->key = 0x8FFFFFFF;
    oam->attr3 = 0;
    ctx->count2 += 2;
    ((struct PendingCtx *)gModelCtx)->cursor = oam->next;
}

/* Marks each of the 16 OBJ palettes in gObjPaletteOwners: 0xFF (-1) if its owner is 0xFFFF (free) or
 * 0x1FFF (lent to place_layer_tile), 0xFE (-2) if something else uses it. */
void refresh_slot_flags(void)
{
    s32 palette = 0;
    u16 freeOwner = 0xFFFF;
    u16 lentOwner = 0x1FFF;

    for (; palette < 16; palette++)
    {
        u8 *mark = gObjPaletteOwners + palette;
        u16 owner = ((struct PendingCtx *)gModelCtx)->pending[palette];
        register s32 value asm("r1");
        register s32 out asm("r0");

        if (owner == freeOwner || owner == lentOwner)
            value = -1;
        else
            value = -2;
        out = value;
        *mark = (u8)out;
    }
}

/* Returns 1 while the world's entry248 object is still running (the entry is busy, not ready yet), 0 once
 * it has finished. */
u8 world_entry_ready(void)
{
    if ((u8)display_fade_running((void *)gWorld->menu248) != 0)
        return 1;
    return 0;
}

/* Calls display_start_fade on the world's entry248 with the count from gWorld->obj2D8's unkA (0 when there
   is no obj2D8), then sets gSys's pending word at 0x884 to -1. */
void run_obj_entry(u32 arg)
{
    struct ObjA *obj;
    u32 n;
    obj = (struct ObjA *)gWorld->oldEffect;
    n = 0;
    if (obj != 0)
        n = obj->unkA;
    display_start_fade((void *)gWorld->menu248, 0, n, 0x10, 0xFFFF, 0xFFFF, 0, 0);
    {
        struct Sys *base = &gSys;
        base->palMask = -1;
    }
}

/* Clears BG character VRAM 0x06004000-0x0600CFFF and the tilemap block at 0x0600F000-0x0600FFFF
   (the function name is historical: it clears BG memory, not OBJ). Both fills go through the IWRAM fill routine. */
void clear_obj_bg_vram(void)
{
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x06004000, 0x9000);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x0600F000, 0x1000);
}

/* Polled each frame while the world is being set up (task_wait_poll_flag). Returns 1 while a state is
 * still busy (is_state_busy). Once the world is idle it writes 0 to gSys's pending palette-reload word
 * (+0x884: 0 = no palettes to reload) and returns 0. */
u8 poll_flag_bd0(void)
{
    u8 busy = is_state_busy();
    if (busy != 0)
        return 1;
    {
        struct Sys *base = &gSys;
        base->palMask = busy;
    }
    return 0;
}

/* Fills the shadow buffer gBgPaletteShadow with the fill value of the obj2D8 object (0 when there is none):
   a fill of 0x200, then a fill of 0x400 with the value repeated in both halves of a word. Afterwards
   resets the sys block's unk2 and unk0 to 0xFFFF and -1, and its unk884 to -1. */
void clear_ewram_from_obj(void)
{
    struct ObjA *obj;
    u32 fillValue;

    obj = (struct ObjA *)gWorld->oldEffect;
    fillValue = 0;
    if (obj != 0)
        fillValue = obj->unkA;
    ((void (*)(u32, void *, u32))gMemRoutines)(fillValue, gBgPaletteShadow, 0x200);
    fillValue |= fillValue << 16;
    ((void (*)(u32, void *, u32))gMemRoutines)(fillValue, gBgPaletteShadow, 0x400);
    gSys.bgPalDirty = 0xFFFF;
    gSys.objPalDirty = -1;
    gSys.palMask = -1;
}

/* Computes two coefficients (*outA, *outB) for an arc from (startX, startY) to (endX, endY), both above
   groundY, scaled by scale. Returns 0 if scale is not positive or either point is at or below groundY,
   else 1. The heights are reused for their square roots (gMathRoutines). Meaning of the outputs: unverified. */
s32 arc_coeffs_from_endpoints(s32 *outA, s32 *outB, s32 startX, s32 startY, s32 endX, s32 endY, s32 groundY, s32 scale)
{
    s32 h0;
    s32 h1;
    s32 dy;

    if (scale <= 0)
        return 0;
    h0 = startY - groundY;
    h1 = endY - groundY;
    if (h0 <= 0 || h1 <= 0)
        return 0;
    h0 = ((s32 (*)(s32))gMathRoutines)((h0 << 1) * scale);
    *outB = -h0;
    dy = startY - endY;
    if (dy != 0)
    {
        h1 = ((s32 (*)(s32))gMathRoutines)((h1 << 1) * scale);
        *outA = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((endX - startX) * (h0 - h1) - dy, dy << 1);
    }
    else
    {
        *outA = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((endX - startX) * scale, h0) / 2;
    }
    return 1;
}

void tile_draw_rle_rows(u32 *dst, s32 pitch, s32 h, unsigned int x0, s32 row, s32 color, u8 *data)
{
  s32 acc;
  s32 x;
  s32 len;
  u32 *line;
  s32 end;
  if (((((dst == NULL) || (color == 0)) || (data == NULL)) || (pitch < 0)) || (h < 0))
  {
    return;
  }
  end = (2 * h) * 4;
  if (row >= end)
  {
    return;
  }
  acc = 0;
  row--;
  skip_row:
  row++;

  if (row >= 0)
  {
    goto draw_row;
  }
  skip_run:
  if ((*(data++)) == 0xFF)
  {
    goto skip_row;
    line = (dst + (row & 7)) + (pitch * (row & (~7)));
  }

  if ((!x) && (!x))
  {
  }
  len = *(data++);
  if (len == 0)
  {
    return;
  }
  acc += len;
  goto skip_run;
  next_row:
  row++;

  if (row >= end)
  {
    return;
  }
  draw_row:
  line = (dst + (row & 7)) + (pitch * (row & (~7)));

  x = x0;
  draw_run:
  len = *(data++);

  if (len == 0xFF)
  {
    goto next_row;
  }
  x = x + len;
  len = *(data++);
  if (len == 0)
  {
    return;
  }
  {
    register u32 routine asm("r0");
    u32 blockStart;
    ((void (*)(u32 *, u8, s32, s32, s32, s32)) (((u8 *) gVarBlockRoutineBase) + ((routine = (u32)(gRamRoutinesRomEnd + 0x1F8)) - (blockStart = (u32)(gRamRoutinesRomEnd + 0x80)))))(line, pitch, x, len, color, acc);
  }
  acc += len;
  goto draw_run;
}

/* Copies the rect fill routine (rect_fill_routine up to var_block_routine) from ROM into IWRAM at buf,
   rounded up to a word, and points gRectFillRoutinePtr (the RAM rect fill routine) at the copy. Returns the first
   free byte after it. With buf == 0 the pointer goes back to the ROM routine and it returns 0. */
u8 *set_text_buffer(u8 *buf)
{
    u32 size;
    u8 *dst;
    u8 *src;
    if (buf == 0)
    {
        gRectFillRoutinePtr = rect_fill_routine;
        return 0;
    }
    dst = (u8 *)(((u32)buf + 3) & -4);
    src = rect_fill_routine;
    size = (u32)var_block_routine - (u32)src;
    cpu_set(src, dst, (size << 10) >> 11);
    gRectFillRoutinePtr = dst;
    return dst + size;
}

/* Copies the var-block routines from ROM into IWRAM at buf (rounded up to a word). gVarBlockRoutineBase
   then points at the copy and gRectFillRoutinePtr at the copy of rect_fill_routine; with buf == 0 they
   point into ROM instead. Returns the first free byte after the copy. */
u8 *iwram_copy_var_routines(u8 *buf)
{
    u8 *dst;
    u8 *src;
    u32 size;
    u32 off;

    if (buf == 0)
    {
        gVarBlockRoutineBase = gRamRoutinesRomEnd + 0x80;
        return 0;
    }
    dst = (u8 *)(((u32)buf + 3) & -4);
    src = gRamRoutinesRomEnd + 0x80;
    size = (u32)var_block_routine - (u32)src;
    cpu_set(src, dst, (size << 10) >> 11);
    gVarBlockRoutineBase = dst;
    gRectFillRoutinePtr = dst + (off = (u32)rect_fill_routine - (u32)src);
    return dst + size;
}

/* A vertex of a SpinMesh: its source position and the position spin_mesh_emit_oam works out from it */
struct MeshVertex
{
    s32 *src;
    s32 x;
    s32 y;
    s32 z;
};

/* What a mesh triangle is drawn with */
struct MeshFaceDef
{
    u32 tile;
    s32 unk4;
    u8 unk8;
    u8 side : 2;
    u8 unk9_2 : 6;
};

/* A triangle as spin_mesh_build gets it */
struct MeshTri
{
    s32 *p[3];
    struct MeshFaceDef *def;
};

/* A triangle of a SpinMesh */
struct MeshFace
{
    u8 mask;   /* gLowBitMasks4[side] */
    u8 side;
    u16 tile;
    s32 unk4;
    s32 *v[3]; /* &MeshVertex.x */
};

/* A model built by spin_mesh_build: the header, then its vertices, then its faces */
struct SpinMesh
{
    u32 faceCount : 8;
    u32 vertexCount : 10;
    u32 flag18 : 1;
    u32 unk0_19 : 13;
    struct SpinMesh *next;
    void *xform;
    s32 x;
    s32 y;
    s32 z;
    s32 angleX;
    s32 angleY;
    s32 angleZ;
    struct MeshVertex verts[0];
};

extern const u8 gTagObj3C[];
extern const u8 gLowBitMasks4[];

/* Adds v to the list of distinct vertices (n of them so far) unless it is in it already; returns the
   new count. */
static inline s32 mesh_add_vertex(s32 **verts, s32 *v, s32 n)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (i == n)
        {
            verts[n] = v;
            return n + 1;
        }
        if (verts[i] == v)
            return n;
    }
}

/* A position copied as a whole (ldmia/stmia) */
struct SpinVec
{
    s32 x;
    s32 y;
    s32 z;
};

/* Rotates the pair (*pa, *pb) by the angle's high byte (gCosineTable/gSineTable at 1/64, 8.8 result). */
static inline void spin_rotate(s32 *pa, s32 *pb, s32 angle)
{
    u8 a = angle / 256;

    if (a != 0)
    {
        s32 a0 = *pa;

        *pa = (a0 * (gCosineTable[a] / 64) - (gSineTable[a] / 64) * *pb) / 256;
        *pb = (*pb * (gCosineTable[a] / 64) + (gSineTable[a] / 64) * a0) / 256;
    }
}

/* A link of a chain moved by chain_links_step: each link is pulled back to within len of its neighbours */
struct ChainLink
{
    s16 len;
    u8 flags; /* bit 0: moves */
    u8 unk3;
    s32 vx;
    s32 vy;
    s32 vz;
    s32 x;
    s32 y;
    s32 z;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
};

/* Advances a chain of `count` links one frame: a link with flag bit 0 moves by its velocity,
   one without it stops. Then each pair of neighbours that is stretched past its rest length
   (cur->len) is pulled back together, the two links getting equal and opposite velocity
   changes, in 12-bit fixed point. */
void chain_links_step(struct ChainLink *links, s32 count)
{
    s32 i;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 dist;
    s32 restLen;
    struct ChainLink *cur;
    struct ChainLink *prev;
    struct ChainLink *next;

    if (links == NULL)
        return;
    if (count <= 0)
        return;
    for (i = 0; i < count; i++)
    {
        if (links[i].flags & 1)
        {
            links[i].x += links[i].vx;
            links[i].y += links[i].vy;
            links[i].z += links[i].vz;
        }
        else
        {
            links[i].vx = 0;
            links[i].vz = 0;
            links[i].vy = 0;
        }
    }
    for (i = 0; i < count; i++)
    {
        cur = &links[i];
        if (i > 0)
        {
            prev = &links[i - 1];
            dx = prev->x - cur->x;
            dy = prev->y - cur->y;
            dz = prev->z - cur->z;
            dist = dx * dx + dy * dy + dz * dz;
            restLen = cur->len;
            if (restLen * restLen < dist)
            {
                dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dist);
                dist = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dist - restLen) << 12, dist);
                dx = dx * dist / 0x10000;
                dy = dy * dist / 0x10000;
                dz = dz * dist / 0x10000;
                cur->vx += dx;
                cur->vy += dy;
                cur->vz += dz;
                prev->vx -= dx;
                prev->vy -= dy;
                prev->vz -= dz;
            }
        }
        if (i < count - 1)
        {
            next = &links[i + 1];
            dx = next->x - cur->x;
            dy = next->y - cur->y;
            dz = next->z - cur->z;
            dist = dx * dx + dy * dy + dz * dz;
            restLen = cur->len;
            if (restLen * restLen < dist)
            {
                dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dist);
                dist = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((dist - restLen) << 12, dist);
                dx = dx * dist / 0x10000;
                dy = dy * dist / 0x10000;
                dz = dz * dist / 0x10000;
                cur->vx += dx;
                cur->vy += dy;
                cur->vz += dz;
                next->vx -= dx;
                next->vy -= dy;
                next->vz -= dz;
            }
        }
    }
}

/* Builds a SpinMesh from triangles: the distinct vertices (by pointer) go into one array, the mesh
   is allocated with its vertices and one face per triangle (its tile and side from the triangle's
   MeshFaceDef, its mask from gLowBitMasks4), and the mesh is linked after list (or starts it when
   list is NULL). */
struct SpinMesh *spin_mesh_build(struct SpinMesh *list, void *xform, struct MeshTri *tris, s32 count)
{
    s32 *verts[32];
    u8 masks[4];
    s32 vertCount;
    s32 i;
    s32 j;
    u32 size;
    struct SpinMesh *mesh;
    struct MeshVertex *vtx;
    struct MeshFace *faces;

    vertCount = 0;
    for (i = 0; i < count; i++)
    {
        vertCount = mesh_add_vertex(verts, tris[i].p[0], vertCount);
        vertCount = mesh_add_vertex(verts, tris[i].p[1], vertCount);
        vertCount = mesh_add_vertex(verts, tris[i].p[2], vertCount);
    }
    mesh = heap_alloc_raw(1, vertCount * sizeof(struct MeshVertex) + (size = count * sizeof(struct MeshFace) + sizeof(struct SpinMesh)), gTagObj3C);
    mesh->faceCount = count;
    mesh->vertexCount = vertCount;
    mesh->xform = xform;
    mesh->x = 0;
    mesh->y = 0;
    mesh->z = 0;
    mesh->angleX = 0;
    mesh->angleY = 0;
    mesh->angleZ = 0;
    if (list != NULL)
    {
        mesh->next = list->next;
        list->next = mesh;
    }
    else
    {
        mesh->next = NULL;
    }
    vtx = mesh->verts;
    for (j = 0; j < vertCount; j++)
        vtx[j].src = verts[j];
    faces = (struct MeshFace *)&vtx[vertCount];
    memcpy(masks, gLowBitMasks4, sizeof(masks));
    for (j = 0; j < count; j++)
    {
        struct MeshFaceDef *def = tris[j].def;

        faces[j].mask = masks[def->side];
        faces[j].side = def->side;
        faces[j].tile = def->tile;
        faces[j].unk4 = def->unk4;
        faces[j].v[0] = &vtx[model_find_vertex(verts, tris[j].p[0])].x;
        faces[j].v[1] = &vtx[model_find_vertex(verts, tris[j].p[1])].x;
        faces[j].v[2] = &vtx[model_find_vertex(verts, tris[j].p[2])].x;
    }
    return mesh;
}

/* The shading setup made by light_ctx_get_or_alloc (0x60 bytes). */

extern const u8 gTagOb3l[];
extern u8 gModelOamMatrices[];
/* Draws a chain of meshes as affine objects. Each mesh position is moved through its chain of
 * transforms; meshes too near or too far are skipped. The vertices are rotated from their source
 * positions. The faces are walked back to front, and back faces are dropped by the sign of their
 * screen-space area. Each remaining face is projected to the screen, its 2x2 matrix is written to
 * affine slot n of the OAM shadow, and an object entry with a depth key is added. With bit 2 of the
 * mesh flags set, the palette is shaded by the face normal. */
struct OamRec *spin_mesh_emit_oam(struct SpinMesh *mesh, struct OamRec *oam, s32 n)
{
    s32 pos[3];
    struct SpinMesh *p;
    s32 i;
    struct Sys *sys = &gSys;
    u8 *mats = gModelOamMatrices;

    if (gLightShadeCtx == 0)
        return oam;
    for (; mesh != NULL; mesh = mesh->next)
    {
        struct MeshVertex *verts;

        pos[0] = mesh->x;
        pos[1] = mesh->y;
        pos[2] = mesh->z;
        for (p = mesh->xform; p != NULL; p = p->xform)
        {
            spin_rotate(&pos[1], &pos[2], p->angleX);
            spin_rotate(&pos[2], &pos[0], p->angleY);
            spin_rotate(&pos[0], &pos[1], p->angleZ);
            pos[0] += p->x;
            pos[1] += p->y;
            pos[2] += p->z;
        }
        if (pos[2] <= 0x7FFF)
            continue;
        if (pos[2] > 0x100000)
            continue;

        verts = mesh->verts;
        i = mesh->vertexCount;
        while (i-- > 0)
        {
            struct MeshVertex *v = &verts[i];

            *(struct SpinVec *)&v->x = *(struct SpinVec *)v->src;
            for (p = mesh; p != NULL; p = p->xform)
            {
                spin_rotate(&v->y, &v->z, p->angleX);
                spin_rotate(&v->z, &v->x, p->angleY);
                spin_rotate(&v->x, &v->y, p->angleZ);
            }
        }

        {
            struct MeshFace *face;
            s32 count = (s8)mesh->faceCount;

            i = count;
            face = (struct MeshFace *)&verts[mesh->vertexCount] + count;
            while (i-- > 0)
            {
                s32 *a;
                s32 *b;
                s32 *c;
                s32 x;
                s32 y;
                s32 bx;
                s32 by;
                s32 cx;
                s32 cy;
                s32 dx1;
                s32 dy1;
                s32 dx2;
                s32 dy2;
                s32 area;
                s32 s;
                s32 pa;
                s32 pb;
                s32 pc;
                s32 pd;
                u32 page;
                u32 mat;
                vu16 *cell;
                s32 pal;

                face--;
                a = face->v[0];
                b = face->v[1];
                c = face->v[2];
                x = a[0];
                y = a[1];
                bx = b[0];
                by = b[1];
                cx = c[0];
                cy = c[1];
                dx1 = (bx - x) / 2;
                dy1 = (by - y) / 2;
                dx2 = (cx - x) / 2;
                dy2 = (cy - y) / 2;
                area = (dy2 * dx1 - dy1 * dx2) / 256 * 32;
                if (area <= 0)
                    continue;
                x = (bx + cx) / 2 - face->mask * 256;
                y = (by + cy) / 2 - face->mask * 256;
                x = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((x + pos[0] - 0x7800) * 256, pos[2]) + 0x78;
                y = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((y + pos[1] - 0x5000) * 256, pos[2]) + 0x50;
                if (x < -0x20 || y < -0x20 || x > 0x110 || y > 0xC0)
                    continue;
                s = face->mask * pos[2] / 16;
                pa = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(s * dy2, area);
                if (pa > 0x7FFF)
                    continue;
                if (pa < -0x7FFF)
                    continue;
                pb = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(s * -dx2, area);
                if (pb > 0x7FFF)
                    continue;
                if (pb < -0x7FFF)
                    continue;
                pc = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(s * -dy1, area);
                if (pc > 0x7FFF)
                    continue;
                if (pc < -0x7FFF)
                    continue;
                pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx1 * s, area);
                if (pd > 0x7FFF)
                    continue;
                if (pd < -0x7FFF)
                    continue;
                page = (sys->oamBank) << 10;
                mat = (n << 5) + (u32)mats;
                cell = (vu16 *)(page + mat);
                cell[3];
                cell[3] = pa;
                cell[7];
                cell[7] = pb;
                cell[11];
                cell[11] = pc;
                cell[15];
                cell[15] = pd;
                if (((u8 *)mesh)[2] & 4)
                    pal = light_obj_palette_for_shade((const u16 *)face->unk4, mesh_face_shade(face));
                else
                    pal = light_obj_palette_for_shade((const u16 *)face->unk4, 0);
                oam->attr0 = (y & 0xFF) | 0x300;
                oam->attr1 = (x & 0x1FF) | (face->side << 14) | (n << 9);
                n++;
                oam->attr2 = (pal << 12) | face->tile;
                oam->key = (pos[2] + (a[2] + b[2] + c[2]) / 2) >> 8;
                oam->attr3 = 0;
                oam = oam->next;
            }
        }
    }
    return oam;
}

/* Returns the shading setup, allocating and clearing it on first use (shade range -16..16). */
struct LightCtx *light_ctx_get_or_alloc(void)
{
    if (gLightShadeCtx == NULL)
    {
        gLightShadeCtx = heap_alloc_raw(1, 0x60, gTagOb3l);
        MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, gLightShadeCtx, 0x60);
        gLightShadeCtx->min = -0x10;
        gLightShadeCtx->max = 0x10;
        gLightShadeCtx->start = 0;
        gLightShadeCtx->end = 0x10;
    }
    return gLightShadeCtx;
}

/* Shade of a face: the cosine between its normal (cross product of two edges) and the direction
 * from the light to the screen center, mapped linearly onto min..max. */
s32 mesh_face_shade(struct MeshFace *face)
{
    s32 *a = face->v[0];
    s32 *b = face->v[1];
    s32 *c = face->v[2];
    s32 ux = (b[0] - a[0]) / 128;
    s32 uy = (b[1] - a[1]) / 128;
    s32 uz = (b[2] - a[2]) / 128;
    s32 vx = (c[0] - a[0]) / 128;
    s32 vy = (c[1] - a[1]) / 128;
    s32 vz = (c[2] - a[2]) / 128;
    s32 nx = (uy * vz - vy * uz) / 2;
    s32 ny = (uz * vx - ux * vz) / 2;
    s32 nz = (ux * vy - vx * uy) / 2;
    s32 lx = (0x7800 - gLightShadeCtx->x) / 128;
    s32 ly = (0x5000 - gLightShadeCtx->y) / 128;
    s32 lz = -gLightShadeCtx->z / 128;
    s32 len;
    s32 lo;
    s32 d;
    s32 dot;
    s32 hi;

    /* Product of both squared lengths, multiplied in place. */
    len = (nx * nx + ny * ny + nz * nz) / 256;
    len *= (lx * lx + ly * ly + lz * lz) / 256;
    len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(len);
    /* The dot product is computed before the division routine's address. */
    dot = nx * lx + ny * ly + nz * lz;
    d = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dot, len);
    lo = gLightShadeCtx->min;
    hi = gLightShadeCtx->max;
    return (d + 256) * (hi - lo) / 512 + lo;
}

/* End of the text printer code that gets copied to IWRAM (the next routine starts there). */
extern const u8 gTagYwav[];
extern u8 *gLineScrollBuf;
extern void *gPrevVBlankCallback;     /* the VBlank callback start_dma_window replaced (and calls first) */
extern void *gWindowLineTable;     /* window line table: 2 banks of 160 lines x WIN0H/WIN1H (0x280 bytes each) */
extern s32 gLineScrollDmaChannel;       /* DMA channel (0-3) that streams the line table to the window registers */
extern u8 gObjPaletteShadow[];
extern const u8 gWindowBufTag[];
extern u16 gWinInShadow;       /* shadow WININ, then WINOUT (copied to 0x04000048) */
extern u8 gWin0VShadow[];      /* shadow WIN0V, then WIN1V (copied to 0x04000044) */
extern u32 gWindowLineBank;       /* bank of gWindowLineTable being drawn into (0 or 1); the other one is shown */
extern u8 menu_obj_routine[];
extern const u8 gEngineBlockTag[];
extern s32 gLineScrollFirstCol;
extern s32 gLineScrollColCount;
extern u32 gLineScrollBank;

struct ListNode
{
    u8 unk0;
    u8 filler1[3];
    struct ListNode *unk4;
    void *unk8;
};

/* A polygon vertex in 24.8 fixed-point screen coordinates (clip_edges_to_lines). */
struct EdgePoint
{
    s32 x;
    s32 y;
};

/* Hands out an OBJ palette of the light context for pal at the given shade. */
s32 light_obj_palette_for_shade(const u16 *pal, s32 shade)
{
    s32 slot = -1;
    s32 i;
    u16 *dst;
    u32 factor;
    u32 addRB;
    u32 addG;
    u32 color;
    u32 rb;
    u32 g;
    s32 n;

    i = gLightShadeCtx->end;
    while (i-- != gLightShadeCtx->start)
    {
        if (gLightShadeCtx->src[i] == 0)
            slot = i;
        else if (gLightShadeCtx->src[i] == pal && gLightShadeCtx->shade[i] == shade)
            return i;
    }
    if (slot < 0)
        return -1;
    {
        register u32 offset asm("r0") = slot * 32;
        dst = (u16 *)(gObjPaletteShadow + offset);
    }
    gLightShadeCtx->src[slot] = pal;
    gLightShadeCtx->shade[slot] = shade;
    gSys.objPalDirty |= 1 << slot;
    if (shade == 0)
    {
        MEM_ROUTINE(void (*)(const void *, void *, u32), iwram_copy)(pal, dst, 0x20);
    }
    else
    {
        if (shade < 0)
        {
            factor = shade + 32;
            addRB = 0;
            addG = 0;
        }
        else
        {
            factor = 32 - shade;
            addRB = (shade << 5) | (shade << 15);
            addG = shade << 10;
        }
        for (n = 0; n < 16; n++)
        {
            color = pal[n];
            rb = color & 0x7C1F;
            g = color & 0x3E0;
            dst[n] = (((rb * factor + addRB) >> 5) & 0x7C1F) | (((g * factor + addG) >> 5) & 0x3E0);
        }
    }
    return slot;
}

/* Frees the OBJ palette slot table (gLightShadeCtx, struct LightCtx) and clears the pointer. */
void light_ctx_free(void)
{
    heap_free(gLightShadeCtx);
    gLightShadeCtx = 0;
}

/* Clears the 16 source-palette pointers (src) of the PalSlots table, so every OBJ palette slot is free. */
void light_ctx_clear_pal_slots(void)
{
    ((void (*)(u32, void *, u32))gMemRoutines)(0, gLightShadeCtx->src, sizeof(gLightShadeCtx->src));
}

/* Removes key from the list along with the nodes it owns (unk8), directly or through other owned
 * nodes; the marked nodes (unk0 0xFF, set by node_list_mark_owned) are freed here. key 0 frees the whole
 * list and returns 0. Returns the new head. */
struct ListNode *node_list_remove_owned(struct ListNode *head, void *key)
{
    struct ListNode *cur;
    struct ListNode *node;
    struct ListNode *next;
    struct ListNode *prev;

    if (key == 0)
    {
        struct ListNode *all;

        all = head;
        if (all != 0)
        {
            do
            {
                next = all->unk4;
                heap_free(all);
                all = next;
            } while (all != 0);
        }
        return 0;
    }
    for (cur = head; cur != 0; cur = cur->unk4)
    {
        if (key == cur->unk8)
        {
            node_list_mark_owned(head, cur);
        }
        else if (key == cur)
        {
            cur->unk0 = 0xFF;
        }
    }
    prev = 0;
    for (node = head; node != 0; node = next)
    {
        next = node->unk4;
        if ((s8)node->unk0 < 0)
        {
            if (prev != 0)
            {
                prev->unk4 = next;
            }
            else
            {
                head = next;
            }
            heap_free(node);
        }
    }
    return head;
}

/* Marks key (unk0 = 0xFF) and every node it owns (nodes whose unk8 points at a marked node, found
 * through the list). node_list_remove_owned frees the marked nodes. */
void node_list_mark_owned(struct ListNode *head, void *key)
{
    struct ListNode *node;

    for (node = head; node != 0; node = node->unk4)
    {
        if (key == node->unk8)
        {
            node_list_mark_owned(head, node);
        }
        else if (key == node)
        {
            node->unk0 = 0xFF;
        }
    }
}

static inline void dma_ctrl_stop(u8 *base)
{
    *(vu16 *)(base + 0xA) &= 0xC5FF;
    *(vu16 *)(base + 0xA) &= 0x7FFF;
    *(vu16 *)(base + 0xA);
}

/* Stops the DMA that streams the window line table (channel gLineScrollDmaChannel), frees the table, and
 * restores the interrupt callback that start_dma_window replaced. */
void stop_dma_channel(void)
{
    s32 channel;

    heap_free(gWindowLineTable);
    gWindowLineTable = 0;
    channel = gLineScrollDmaChannel;
    switch (channel)
    {
        case 0:
            dma_ctrl_stop((u8 *)REG_ADDR_DMA0SAD);
            break;
        case 1:
            dma_ctrl_stop((u8 *)REG_ADDR_DMA1SAD);
            break;
        case 2:
            dma_ctrl_stop((u8 *)REG_ADDR_DMA2SAD);
            break;
        case 3:
            dma_ctrl_stop((u8 *)REG_ADDR_DMA3SAD);
            break;
    }
    set_irq_callback(2, gPrevVBlankCallback);
    *(vu16 *)0x02000000 &= 0x9FFF;
}

static inline void dma_window_start(u8 *base)
{
    *(vu16 *)(base + 0xA) &= 0xC5FF;
    *(vu16 *)(base + 0xA) &= 0x7FFF;
    *(vu16 *)(base + 0xA);
    *(vu32 *)base = (u32)gWindowLineTable + ((gWindowLineBank * 5) << 7);
    *(vu32 *)(base + 4) = 0x04000040;
    *(vu32 *)(base + 8) = 0xA6600001;
    *(vu32 *)(base + 8);
}

/* VBlank callback of the scanline window effect: runs the callback it replaced, restarts the
   HBlank DMA on the chosen channel to stream the finished bank of the line table into
   WIN0H/WIN1H, writes line 0's entry itself, and flips to the other bank for the next frame. */
void start_dma_window(void)
{
    vu32 *winRegs;
    u32 bank;
    u32 lineTable;

    ((void (*)(void))gPrevVBlankCallback)();
    switch (gLineScrollDmaChannel)
    {
        case 0:
            dma_window_start((u8 *)REG_ADDR_DMA0SAD);
            break;
        case 1:
            dma_window_start((u8 *)REG_ADDR_DMA1SAD);
            break;
        case 2:
            dma_window_start((u8 *)REG_ADDR_DMA2SAD);
            break;
        case 3:
            dma_window_start((u8 *)REG_ADDR_DMA3SAD);
            break;
    }
    winRegs = (vu32 *)REG_ADDR_WIN0H;
    bank = gWindowLineBank;
    lineTable = (u32)gWindowLineTable;
    *winRegs = *(u32 *)(((bank * 5) << 7) + lineTable);
    gWindowLineBank = bank ^ 1;
}

void clip_edges_to_lines(struct EdgePoint *pts, s32 count)
{
    u8 *line;
    struct EdgePoint *prev;
    struct EdgePoint *from;
    s32 x;
    s32 y;
    s32 x1;
    s32 y1;
    s32 dx;
    s32 dy;
    s32 err;
    s32 step;
    u8 *p;
    u32 old;
    u32 v;
    u8 left;

    line = (u8 *)gWindowLineTable + ((gWindowLineBank * 5) << 7);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0xFFFFFFFF, line, 0x280);
    prev = pts + count - 1;
    while (--count != -1)
    {
        from = prev;
        prev = pts;
        pts++;
        if (from->y < prev->y)
        {
            x = from->x / 256;
            y = from->y / 256;
            x1 = prev->x / 256;
            y1 = prev->y / 256;
            p = line;
        }
        else
        {
            x = prev->x / 256;
            y = prev->y / 256;
            x1 = from->x / 256;
            y1 = from->y / 256;
            p = line + 1;
        }
        if (y1 > 0 && y < 160)
        {
            dx = x1 - x;
            y1++;
            dy = y1 - y;
            if (dx < 0)
            {
                step = -1;
                dx = -dx;
            }
            else
            {
                step = 1;
            }
            if (y < 0)
            {
                err = dx * y;
                while (err < 0)
                {
                    x += step;
                    err += dy;
                }
                y = 0;
            }
            else
            {
                err = 0;
                p += y * 4;
            }
            if (y1 > 160)
                y1 = 160;
            y1 -= y;
            while (--y1 != 0)
            {
                err -= dx;
                while (err < 0)
                {
                    x += step;
                    err += dy;
                }
                if (x < 0)
                    v = 0;
                else if (x < 240)
                    v = (u8)x;
                else
                    v = 240;
                old = *p;
                left = old;
                if (left == 0xFF)
                    *p = v;
                else if (left < v)
                    p[2] = v;
                else
                {
                    p[2] = old;
                    *p = v;
                }
                p += 4;
            }
        }
    }
}

void fill_iris_spans(s32 cx, s32 cy, s32 scale, s32 radius)
{
    s32 midY;
    s32 radSq;
    s32 rcp;
    s32 dy;
    s32 dySq;
    s32 half;
    s32 left;
    s32 right;
    u8 *line;

    line = (u8 *)gWindowLineTable + ((gWindowLineBank * 5) << 7);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0xFFFFFFFF, line, 0x280);
    midY = cy;
    radSq = radius * radius;
    rcp = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x40000000, radSq);
    for (cy = 0; cy < 160; line += 4, cy++)
    {
        dy = cy - midY;
        dySq = dy * dy;
        if (dySq >= radSq)
            continue;
        half = scale * MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(0x4000 - dySq * rcp / 0x10000) / 128;
        left = cx - half;
        if (left > 239)
            continue;
        if (left < 0)
            line[1] = 0;
        else
            line[1] = left;
        right = cx + half;
        if (right < 0)
            line[0] = 0;
        if (right > 239)
            continue;
        line[0] = right;
    }
}

/* Starts the scanline window effect unless it already runs (returns 0 then, 1 when started):
   turns on windows 0 and 1 in the shadow DISPCNT, shows `layers` inside both windows and the other
   layers outside, makes both windows full height, allocates the two-bank line table and hooks
   start_dma_window in as the VBlank callback (saving the old one). dmaChannel (clamped to 0-3) is
   the DMA channel that streams the table into WIN0H/WIN1H. */
u32 start_window_buffer(s32 dmaChannel, u32 layers)
{
    vu16 *winIn;
    vu16 *winV;
    u32 started;
    void *lineTable;
    u32 vblankCbOffset;

    lineTable = gWindowLineTable;
    if (lineTable != 0)
    {
        started = 0;
    }
    else
    {
        *(vu16 *)0x02000000 |= DISPCNT_WIN0_ON | DISPCNT_WIN1_ON;
        winIn = (vu16 *)&gWinInShadow;
        *winIn = (layers << 8) | layers;
        winIn++;
        *winIn = layers ^ 0x3F;
        winV = (vu16 *)gWin0VShadow;
        *winV = 0xA0;
        winV++;
        *winV = 0xA0;
        gWindowLineTable = heap_alloc_raw(1, 0xA0 << 3, gWindowBufTag);
        gWindowLineBank = (u32)lineTable;
        vblankCbOffset = 0x8C4;
        gPrevVBlankCallback = *(void **)(((u8 *)&gSys) + vblankCbOffset);
        set_irq_callback(2, start_dma_window);
        if (dmaChannel > 3)
        {
            dmaChannel = 3;
        }
        if (dmaChannel < 0)
        {
            dmaChannel = 0;
        }
        gLineScrollDmaChannel = dmaChannel;
        started = 1;
    }
    return started;
}

/* Fills buffer gLineScrollBank of the line-scroll table gLineScrollBuf (one HOFS/VOFS pair per layer
 * and line): the first `lines` lines copy the BG scroll shadows, the lines below subtract a sine wave
 * from the vertical offsets. Window 0 covers the waving lines and darkens them slightly. */
void line_scroll_fill_wave(s32 phase, s32 lines, s32 start, s32 amp, s32 freq)
{
    u16 *dst;
    u16 *src;
    s32 i;
    s32 j;
    s32 k;
    s32 end;
    s32 off;

    dst = (u16 *)(gLineScrollBuf + ((gLineScrollColCount * 5) << 7) * gLineScrollBank);
    if (lines > 0xA0)
        lines = 0xA0;
    for (i = 0; i < lines; i++)
    {
        s32 last = gLineScrollFirstCol + gLineScrollColCount;
        s32 col = gLineScrollFirstCol;

        for (; col < last; col++)
        {
            *(u32 *)dst = ((u32 *)0x02000010)[col];
            dst += 2;
        }
    }
    for (k = 0, i = lines; i < 0xA0; i++)
    {
        off = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(freq << 8, k + start);
        off = k * 2 + amp * (k + start) * (gSineTable[(off + phase) & 0xFF] / 64 + 0x100) / 0x10000;
        k++;
        end = gLineScrollFirstCol + gLineScrollColCount;
        for (j = gLineScrollFirstCol; j < end; j++)
        {
            src = (u16 *)0x02000010 + j * 2;
            *dst = *src;
            src++;
            *++dst = *src - off;
            dst++;
        }
    }
    /* DISPCNT shadow: enable window 0, then the WININ/WINOUT, WIN0H/WIN0V, BLDCNT and BLDY shadows */
    *(u16 *)0x02000000 |= 0x2000;
    *(u16 *)0x02000048 = 0x3F;
    *(u16 *)0x0200004A = 0x1F;
    *(u16 *)0x02000040 = 0xF0;
    *(u16 *)0x02000044 = (lines << 8) | 0xA0;
    *(u16 *)0x02000050 = 0xCE;
    *(u16 *)0x02000054 = 2;
}

/* Stops the line-scroll effect: frees its line buffer (gLineScrollBuf) and clears the IRQ 2 callback. */
void line_scroll_stop(void)
{
    heap_free(gLineScrollBuf);
    set_irq_callback(2, 0);
}

/* Starts the per-column scroll effect: clamps the first and last of the four
 * columns to 0..3 (last is never below first), sets gLineScrollFirstCol (first column)
 * and gLineScrollColCount (column count), allocates a double-buffered line buffer of
 * count * 5 * 256 bytes, clears it, and hooks start_dma0_line_copy to the IRQ
 * that streams it to the BG0 horizontal offsets every line. */
void line_scroll_start(s32 first, s32 last)
{
    if (first < 0)
    {
        first = 0;
    }
    else if (first > 3)
    {
        first = 3;
    }
    if (last < 0)
    {
        last = 0;
    }
    else if (last > 3)
    {
        last = 3;
    }
    if (last < first)
    {
        last = first;
    }
    gLineScrollFirstCol = first;
    gLineScrollColCount = last - first + 1;
    gLineScrollBuf = heap_alloc_raw(1, (gLineScrollColCount * 5) << 8, gTagYwav);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, gLineScrollBuf, (gLineScrollColCount * 5) << 8);
    gLineScrollBank = 0;
    set_irq_callback(2, start_dma0_line_copy);
}

struct DmaChannel
{
    vu32 sad;
    vu32 dad;
    vu32 cnt;
};

/* IRQ callback: streams the current bank of the line-scroll buffer (gLineScrollBuf,
   gLineScrollColCount columns of 5 * 256 bytes each) into BG scroll registers from column
   gLineScrollFirstCol on DMA0, then flips to the other bank for the next frame. */
void start_dma0_line_copy(void)
{
    struct DmaChannel *dma = (struct DmaChannel *)0x040000B0;
    s32 rows4;
    u32 sad;
    u32 dad;

    *(vu16 *)((u8 *)dma + 0xA) &= 0xC5FF;
    *(vu16 *)((u8 *)dma + 0xA) &= 0x7FFF;
    *(vu16 *)((u8 *)dma + 0xA);
    sad = (u32)gLineScrollBuf + ((((rows4 = gLineScrollColCount << 2) + gLineScrollColCount) << 7) * gLineScrollBank);
    dad = (gLineScrollFirstCol << 2) + REG_ADDR_BG0HOFS;
    dma->sad = sad;
    dma->dad = dad;
    if (rows4 < 0)
    {
        rows4 += 3;
    }
    dma->cnt = ((rows4 >> 2) | 0xA6600000);
    dma->cnt;
    gLineScrollBank ^= 1;
}

/* Frees the engine block that load_engine_block allocated (the overlay code, the driver tables and
 * the text buffer that follow it). */
void free_engine_block(void)
{
    heap_free(gTileShiftCodeRam);
}

/* Allocates the engine block (the overlay code copied from tile_shift_copy to menu_obj_routine, then the driver
 * tables after it and the text buffer after those) and fills it in: copies the code with CpuSet, sets up the
 * driver tables from gDriverParams, and sets the text buffer. */
void load_engine_block(void)
{
    u32 driverOff;
    u32 textOff;
    u32 size;
    u8 **block;

    block = &gTileShiftCodeRam;
    driverOff = (u32)menu_obj_routine - (u32)tile_shift_copy;
    textOff = driverOff + ((u32)umull_high - (u32)iwram_overlay);
    size = textOff + ((u32)var_block_routine - (u32)rect_fill_routine);
    *block = heap_alloc_raw(0, size, gEngineBlockTag);
    cpu_set(tile_shift_copy, *block, ((driverOff << 9) >> 11) | 0x04000000);
    text_printer_init(*block + driverOff, gDriverParams);
    set_text_buffer(*block + textOff);
}
