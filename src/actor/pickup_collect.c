/* Pickups that fall to the ground and are collected by either hero. */

#include "global.h"
#include "struct/sub_obj.h"
#include "struct/pickup.h"
#include "struct/game_state.h"
#include "effect/effect_scene.h"
#include "scene/scene_setup.h"
#include "system/agb_main.h"
#include "structs.h"
#include "actor/pickup_collect.h"
#include "scene/transition_states.h"

struct TileObj;

struct CharObj {
    u8 filler0[4];
    u32 unk04;
    s32 unk08;
    u8 filler0C[8];
    u16 unk14;
    u8 filler16[0x24 - 0x16];
    u8 unk24;
    u8 filler25[0x44 - 0x25];
    s32 unk44;
};

struct CharSpeedS {
    u8 filler0[0x14];
    s16 unk14;
};

extern struct GameState *gGamePtr;
struct SubObj *obj_get_sprite(void *obj);
void obj_create_sprite(void *obj, u32 zero);
void obj_set_sprite_kind(void *obj, u32 kind);
void obj_release_sprite(void *obj);

/* Messages an object's behavior gets besides the per-frame update (0). */
enum {
    OBJ_MSG_START = 3,
    OBJ_MSG_FREE = 4,
    OBJ_MSG_JUMP_TO_HERO_A = 6, // jump so it comes down where hero A will be in 90 frames
    OBJ_MSG_JUMP_AWAY = 0x12,   // jump and fall out of the screen
};

// What a behavior function returns.
enum {
    OBJ_KEEP = 0,
    OBJ_DONE = 1,     // remove it
    OBJ_MISSED = 2,   // left behind by the bros
};

enum {
    PICKUP_IDLE = 0,
    PICKUP_COLLECTED = 1, // pops up out of the hero that took it
    PICKUP_WAITING = 2,   // lies on the ground until its hero touches it
    PICKUP_LANDING = 3,   // falls until it reaches the ground
    PICKUP_LEAVING = 4,   // falls out of the screen
};

// Sound a pickup plays when it is collected.
#define SE_PICKUP 0x3B
// Upward speed (-0x190 in velY's 8.8 fixed point) a pickup jumps with.
#define PICKUP_JUMP_SPEED 0xFE70

/* Behavior of a pickup that one hero collects (collector 0: hero A, 1: hero B): it falls to the
   ground and waits there; touched by its hero it plays SE_PICKUP, adds one to the counter at
   gGamePtr->unk1CB0 and pops up out of the hero until the top of its jump (returns OBJ_DONE).
   Left more than 0x3000 behind its hero it returns OBJ_MISSED. `gravity` is the frame's fall
   speed step, `ctx` gives the ground height (view_coord). */
u32 obj_behavior_e1a0(struct Pickup *obj, struct TileObj *ctx, u16 gravity, u32 unused3, u8 msg)
{
    struct CharObj *hero;
    struct GameState *game;

    switch (msg) {
    case OBJ_MSG_START:
        obj->klass->unk34((u8 *)obj + obj->klass->unk30);
        *((u8 *)obj_get_sprite(obj) + 0x20) = 8;
        obj->state = PICKUP_WAITING;
        return OBJ_KEEP;
    case OBJ_MSG_FREE:
        return OBJ_KEEP;
    case OBJ_MSG_JUMP_AWAY:
        obj->velY = 0xFE70;
        obj->state = PICKUP_LEAVING;
        return OBJ_KEEP;
    case OBJ_MSG_JUMP_TO_HERO_A:
        if (obj->state == PICKUP_LANDING)
            return OBJ_KEEP;
        obj->velX = ((s32)gGamePtr->charA->unk04 + ((struct CharSpeedS *)gGamePtr->charA)->unk14 * 90 - obj->x) / 90;
        obj->velY = 0xFE70;
        obj->state = PICKUP_LANDING;
        return OBJ_KEEP;
    }

    switch (obj->state) {
    case PICKUP_IDLE:
        return OBJ_KEEP;
    case PICKUP_COLLECTED: {
        s32 fall;

        obj->velX = (u16)obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += obj->velX;
        obj->y += (s16)obj->velY;
        // Done at the top of the jump (velY's high byte reaches 0).
        if (*(s8 *)((u8 *)obj + 0x19) == 0) {
            obj->state = PICKUP_IDLE;
            return OBJ_DONE;
        }
        return OBJ_KEEP;
    }
    case PICKUP_WAITING: {
        if (obj->collector == 0) {
            if (hitboxes_overlap((struct Obj *)obj, (struct Obj *)gGamePtr->charA) != 0) {
                set_slot_value(SE_PICKUP, -1);
                obj_add_value(gGamePtr->mainObj, 1);
                obj->velY = 0xFE70;
                obj->velX = gGamePtr->charA->unk14;
                obj->x = gGamePtr->charA->unk04;
                obj_get_sprite(obj)->unkE = 0x13;
                obj_set_sprite_kind(obj, 0x26);
                obj->state = PICKUP_COLLECTED;
                return OBJ_KEEP;
            }
            game = gGamePtr;
            hero = game->charA;
        } else if (obj->collector == 1) {
            if (hitboxes_overlap((struct Obj *)obj, (struct Obj *)gGamePtr->charB) != 0) {
                set_slot_value(SE_PICKUP, -1);
                obj_add_value(gGamePtr->mainObj, 1);
                obj->velY = 0xFE70;
                obj->velX = gGamePtr->charB->unk14;
                obj->x = gGamePtr->charB->unk04;
                obj_get_sprite(obj)->unkE = 0x1D;
                obj_set_sprite_kind(obj, 0x26);
                obj->state = PICKUP_COLLECTED;
                return OBJ_KEEP;
            }
            game = gGamePtr;
            hero = game->charB;
        } else {
            return OBJ_KEEP;
        }
        if ((s32)hero->unk04 - obj->x > 0x3000 && (game->flags & 0x20) != 0)
            return OBJ_MISSED;
        return OBJ_KEEP;
    }
    case PICKUP_LEAVING: {
        s32 fall;

        obj->velX = (u16)obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += obj->velX;
        obj->y += (s16)obj->velY;
        if (obj->y > 0x10000)
            return OBJ_DONE;
        return OBJ_KEEP;
    }
    case PICKUP_LANDING: {
        s32 fall;

        obj->velX = (u16)obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += obj->velX;
        obj->y += (s16)obj->velY;
        if (obj->y > (s32)(view_coord(ctx, obj->x) << 16) >> 8) {
            obj->y = (s32)(view_coord(ctx, obj->x) << 16) >> 8;
            obj->state = PICKUP_WAITING;
        }
        return OBJ_KEEP;
    }
    }
    return OBJ_KEEP;
}

/* Behavior of a pickup with a sprite of its own (made on OBJ_MSG_START, freed on OBJ_MSG_FREE)
   that one hero collects (collector 0: hero A, 1: hero B): it falls to the ground and waits there;
   touched by its hero it plays SE_PICKUP, adds one to the counter at gGamePtr->unk1CB0 and pops up
   out of the hero until the top of its jump (returns OBJ_DONE). Unlike obj_behavior_e1a0 it is
   never missed. `gravity` is the frame's fall speed step, `ctx` gives the ground height. */
u32 obj_behavior_e160(struct Pickup *obj, struct TileObj *ctx, u16 gravity, u32 unused3, u8 msg)
{
    switch (msg) {
    case OBJ_MSG_START:
        obj_create_sprite(obj, 0);
        obj->klass->unk34((u8 *)obj + obj->klass->unk30);
        *((u8 *)obj_get_sprite(obj) + 0x20) = 8;
        obj->state = PICKUP_WAITING;
        return OBJ_KEEP;
    case OBJ_MSG_FREE:
        obj_release_sprite(obj);
        return OBJ_KEEP;
    case OBJ_MSG_JUMP_AWAY:
        obj->velY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LEAVING;
        return OBJ_KEEP;
    case OBJ_MSG_JUMP_TO_HERO_A:
        if (obj->state == PICKUP_LANDING)
            return OBJ_KEEP;
        obj->velX = ((s32)gGamePtr->charA->unk04 + ((struct CharSpeedS *)gGamePtr->charA)->unk14 * 90 - obj->x) / 90;
        obj->velY = PICKUP_JUMP_SPEED;
        obj->state = PICKUP_LANDING;
        return OBJ_KEEP;
    }

    switch (obj->state) {
    case PICKUP_IDLE:
        return OBJ_KEEP;
    case PICKUP_COLLECTED: {
        s32 fall;

        obj->velX = (u16)obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += obj->velX;
        obj->y += (s16)obj->velY;
        // Done at the top of the jump (velY's high byte reaches 0).
        if (*(s8 *)((u8 *)obj + 0x19) == 0) {
            obj->state = PICKUP_IDLE;
            return OBJ_DONE;
        }
        return OBJ_KEEP;
    }
    case PICKUP_WAITING:
        if (obj->collector == 0) {
            if (hitboxes_overlap((struct Obj *)obj, (struct Obj *)gGamePtr->charA) == 0)
                return OBJ_KEEP;
            set_slot_value(SE_PICKUP, -1);
            obj_add_value(gGamePtr->mainObj, 1);
            obj->velY = PICKUP_JUMP_SPEED;
            obj->velX = gGamePtr->charA->unk14;
            obj->x = gGamePtr->charA->unk04;
            obj_get_sprite(obj)->unkE = 0x13;
            obj_set_sprite_kind(obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        } else if (obj->collector == 1) {
            if (hitboxes_overlap((struct Obj *)obj, (struct Obj *)gGamePtr->charB) == 0)
                return OBJ_KEEP;
            set_slot_value(SE_PICKUP, -1);
            obj_add_value(gGamePtr->mainObj, 1);
            obj->velY = PICKUP_JUMP_SPEED;
            obj->velX = gGamePtr->charB->unk14;
            obj->x = gGamePtr->charB->unk04;
            obj_get_sprite(obj)->unkE = 0x1D;
            obj_set_sprite_kind(obj, 0x26);
            obj->state = PICKUP_COLLECTED;
        }
        return OBJ_KEEP;
    case PICKUP_LEAVING: {
        s32 fall;

        obj->velX = (u16)obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += obj->velX;
        obj->y += (s16)obj->velY;
        // Gone once it has fallen below the screen.
        if (obj->y > 0x10000)
            return OBJ_DONE;
        return OBJ_KEEP;
    }
    case PICKUP_LANDING: {
        s32 fall;

        obj->velX = (u16)obj->velX + obj->accelX;
        fall = (s16)gravity;
        fall += obj->weight;
        obj->velY = obj->velY + fall;
        obj->x += obj->velX;
        obj->y += (s16)obj->velY;
        // Lands on the ground height under it (whole pixels, to 8.8 fixed point).
        if (obj->y > (s32)(view_coord(ctx, obj->x) << 16) >> 8) {
            obj->y = (s32)(view_coord(ctx, obj->x) << 16) >> 8;
            obj->state = PICKUP_WAITING;
        }
        return OBJ_KEEP;
    }
    }
    return OBJ_KEEP;
}
