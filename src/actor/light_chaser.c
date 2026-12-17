/* Light chaser that floats towards hero A, and the marker on the bros' path. */

#include "global.h"
#include "struct/sub_obj.h"
#include "struct/sprite.h"
#include "struct/sprite_mode12.h"
#include "struct/game_state.h"
#include "structs.h"
#include "ram_routines.h"
#include "effect/effect_scene.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_setup.h"
#include "system/agb_main.h"
#include "actor/light_chaser.h"

struct InitRecord;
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

extern struct GameState *gGamePtr;
struct SubObj *obj_get_sprite(void *obj);

struct SubFlagBits {
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

extern const u8 gClassE380[];
u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
void obj_init_from_record(void *obj, struct InitRecord *arg);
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
extern s16 gSineTable[];

struct E0E0Char {
    u8 filler0[4];
    s32 unk04;
    s32 unk08;
    u8 filler0C[0x18];
    u8 unk24;
    u8 filler25[0xB];
    struct E0E0Table *unk30;
    struct SubObj *unk34;
    u16 unk38;
};

/* An enemy (class E380, made by obj_init_e380) that floats towards hero A and vanishes
   when it stays in the light circle around hero A. Positions are 8.8 pixels. 0x44 bytes. */
struct LightChaser {
    struct SubObj *sprite;  /* unk04/unk06: scale (0x100 = full size), unk11 bit 6: mirror */
    s32 posX;
    s32 posY;
    u8 filler0C[8];
    s16 velX;
    u8 filler16[2];
    u16 velY;
    u8 filler1A[6];
    u16 fallAccel;          /* added to the frame's gravity while falling */
    u8 filler22[2];
    u8 state;               /* LIGHT_CHASER_* */
    u8 filler25[7];
    u8 unk2C;               /* unk2C/unk2D: bytes 0xA/0xB of the init record */
    u8 unk2D;
    u8 filler2E[2];
    struct E0E0Table *klass;
    u32 unk34;
    struct SubObj *poof;    /* puff shown where it vanishes */
    u16 kind;
    u16 bobPhase;           /* gSineTable index of the up-and-down bob */
    u8 lightTimer;          /* frames spent in the light */
    u8 shake;               /* 0 or 4: x jitter while in the light */
};

enum {
    LIGHT_CHASER_GONE = 0,
    LIGHT_CHASER_CHASE = 2,
    LIGHT_CHASER_FALL = 4,
    LIGHT_CHASER_POOF = 5,
    LIGHT_CHASER_IN_LIGHT = 6,
};

/* Sets up a light chaser (class E380) of the given kind from its init record: a random bob phase,
   its sprite, and the puff it shows where it vanishes (record 0x27; record bytes 0xA and 0xB go to
   the puff's unkE and to each of its four 2-bit fields at +0x1F). */
struct LightChaser *obj_init_e380(struct LightChaser *obj, u32 initArg, u16 kind)
{
    obj_init_from_record(obj, (struct InitRecord *)initArg);
    obj->klass = (struct E0E0Table *)gClassE380;
    obj->kind = kind;
    obj->unk34 = 0;
    obj->state = LIGHT_CHASER_GONE;
    obj->lightTimer = 0;
    obj->shake = 0;
    obj->poof = NULL;
    obj->bobPhase = rand_below(0xFF, mt19937_next());
    obj_create_sprite(obj, 0);
    obj->poof = (struct SubObj *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->poof, 0x27, -1, (void (*)(void *, s32))0, 0);
    obj->poof->unkE = obj->unk2C;
    ((struct SubFlagBits *)&obj->poof->unk1F)->f0 = obj->unk2D;
    ((struct SubFlagBits *)&obj->poof->unk1F)->f2 = obj->unk2D;
    ((struct SubFlagBits *)&obj->poof->unk1F)->f4 = obj->unk2D;
    ((struct SubFlagBits *)&obj->poof->unk1F)->f6 = obj->unk2D;
    return obj;
}

/* Behavior of the light chaser: grows in, then floats towards hero A (bobbing, facing its
   way, sending hero A message 5 on touch). Caught in the light it shakes, and after 30
   frames shrinks to a puff and is gone (returns 1). Out of the light again, it chases on.
   `gravity` is the frame's fall speed step. */
u32 obj_behavior_e360(struct LightChaser *obj, u32 ctx, u16 gravity, u32 arg3, u8 msg)
{
    switch (msg) {
    case OBJ_MSG_START:
        obj->klass->unk34((u8 *)obj + obj->klass->unk30);
        obj->state = LIGHT_CHASER_CHASE;
        return 0;
    case OBJ_MSG_FREE:
        obj_release_sprite(obj);
        return 0;
    case 1:
    case 2:
        return 0;
    }

    switch (obj->state) {
    case LIGHT_CHASER_POOF:
        if ((obj->poof->unk12 & 8) == 0) {
            obj->poof->unk00 = obj->sprite->unk00;
            obj->poof->unk02 = obj->sprite->unk02;
            ((struct FlagBit5 *)&obj->sprite->unk12)->bit5 = 1;
            return 0;
        }
        ((struct FlagBit5 *)&obj->poof->unk12)->bit5 = 1;
        obj->state = LIGHT_CHASER_GONE;
        return 1;
    case LIGHT_CHASER_FALL: {
        s32 t;

        obj->posY += (s16)obj->velY;
        t = (s16)gravity + obj->fallAccel;
        obj->velY = obj->velY + t;
        obj->fallAccel = 0;
        break;
    }
    case LIGHT_CHASER_IN_LIGHT:
        if (obj_point_in_iris((struct Obj *)gGamePtr->camTarget, &obj->posX, &((struct E0E0Char *)gGamePtr->charA)->unk04) == 0) {
            obj_set_sprite_kind(obj, 2);
            obj->state = LIGHT_CHASER_CHASE;
            return 0;
        }
        obj->lightTimer += 1;
        if (obj->lightTimer > 0x1D) {
            obj->sprite->unk04 -= 4;
            obj->sprite->unk06 -= 4;
            if ((s16)obj->sprite->unk04 <= 0x20) {
                obj->poof->unk00 = obj->sprite->unk00;
                obj->poof->unk02 = obj->sprite->unk02;
                sprite_update_cd0((struct ObjNode *)obj->poof);
                obj->state = LIGHT_CHASER_POOF;
                return 0;
            }
        }
        obj->shake = 4 - obj->shake;
        obj->posX += ((s8)obj->shake - 2) << 8;
        return 0;
    case LIGHT_CHASER_CHASE: {
        struct E0E0Table *heroClass;
        s32 dx;
        s32 dy;
        s32 dist;
        s32 t;
        s32 sn;
        s32 heightOffset;

        heightOffset = 0x2000;
        if (obj_point_in_iris((struct Obj *)gGamePtr->camTarget, &obj->posX, &((struct E0E0Char *)gGamePtr->charA)->unk04) != 0) {
            obj->lightTimer = 0;
            obj_set_sprite_kind(obj, 7);
            obj->state = LIGHT_CHASER_IN_LIGHT;
            return 0;
        }
        if (hitboxes_overlap((struct Obj *)obj, (struct Obj *)gGamePtr->charA) != 0) {
            heroClass = ((struct E0E0Char *)gGamePtr->charA)->unk30;
            heroClass->unk14((u8 *)gGamePtr->charA + heroClass->unk10, ctx, (s16)gravity, arg3, 5);
        }
        if ((s16)obj->sprite->unk04 > 0xFF) {
            /* full size: move half a pixel a frame towards hero A */
            obj->sprite->unk04 = 0x100;
            obj->sprite->unk06 = 0x100;
            dx = ((struct E0E0Char *)gGamePtr->charA)->unk04 - obj->posX;
            dy = ((struct E0E0Char *)gGamePtr->charA)->unk08 - (obj->posY + heightOffset);
            dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dx * dx + dy * dy);
            dy = (dy << 7) / dist;
            dx = (dx << 7) / dist;
            obj->velX = dx;
            obj->velY = dy;
            obj->posX += obj->velX;
            t = obj->posY + (s16)obj->velY;
            obj->posY = t;
            sn = gSineTable[obj->bobPhase & 0xFF];
            if (sn < 0)
                sn += 0x3F;
            obj->posY = t + ((sn >> 6) << 1);
            obj->bobPhase = obj->bobPhase + 2;
        } else {
            /* growing in */
            obj->sprite->unk04 += 4;
            obj->sprite->unk06 += 4;
        }
        if ((s16)obj->velX > 0) {
            ((struct Bits8 *)&obj->sprite->unk11)->b6 = 1;
        } else {
            ((struct Bits8 *)&obj->sprite->unk11)->b6 = 0;
        }
        return 0;
    }
    }
    return 0;
}
struct ModeBits {
    s8 mode : 5;
};

extern const u8 gClassE100[];
extern u8 gGameMode;

/* Class E100 object (made by obj_init_e100): a sprite with an overlay sprite that the scene
   state picks. */
struct E100Obj {
    struct SubObj *sprite;
    u8 filler04[0x2C];
    const void *klass;
    struct SubObj *overlay; /* 0 in game modes above 5 */
    u16 kind;
};

/* Sets up a class E100 object of the given kind. In game modes above 5 it only gets sprite kind
   0x3B. Otherwise it gets an overlay sprite, hidden, at the sprite's position with the sprite's
   2-bit fields at +0x1F; the overlay's record is 0x30-0x33 for scene states 1-4, 0xA for
   scene state 5 and 0x30 for any other. */
struct E100Obj *obj_init_e100(struct E100Obj *obj, u32 initArg, u16 kind)
{
    struct SubObj *sprite;

    obj_init_from_record(obj, (struct InitRecord *)initArg);
    obj->klass = gClassE100;
    obj->kind = kind;
    obj_create_sprite(obj, 0);
    obj->overlay = NULL;
    if (((struct ModeBits *)&gGameMode)->mode > 5) {
        obj_set_sprite_kind(obj, 0x3B);
        return obj;
    }
    obj->overlay = (struct SubObj *)create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    /* gGamePtr->unk1F20: the scene state */
    if ((u8)(gGamePtr->sceneState - 1) <= 4) {
        if (gGamePtr->sceneState == 5)
            obj_load_record((struct RecObj *)obj->overlay, 0xA, -1, (void (*)(void *, s32))0, 0);
        else
            obj_load_record((struct RecObj *)obj->overlay, gGamePtr->sceneState + 0x2F, -1, (void (*)(void *, s32))0, 0);
    } else {
        obj_load_record((struct RecObj *)obj->overlay, 0x30, -1, (void (*)(void *, s32))0, 0);
    }
    sprite_update_cd0((struct ObjNode *)obj->overlay);
    ((struct FlagBit5 *)&obj->overlay->unk12)->bit5 = 1; /* hidden */

    /* the overlay sits on the sprite, with its 2-bit fields at +0x1F */
    sprite = obj_get_sprite(obj);
    obj->overlay->unk00 = sprite->unk00;
    sprite = obj_get_sprite(obj);
    obj->overlay->unk02 = sprite->unk02;
    obj->overlay->unkE = 0x13;

    sprite = obj_get_sprite(obj);
    ((struct SubFlagBits *)&obj->overlay->unk1F)->f0 = (u32)(sprite->unk1F << 30) >> 30;
    sprite = obj_get_sprite(obj);
    ((struct SubFlagBits *)&obj->overlay->unk1F)->f2 = (sprite->unk1F & 0xC) >> 2;
    sprite = obj_get_sprite(obj);
    ((struct SubFlagBits *)&obj->overlay->unk1F)->f4 = (sprite->unk1F & 0x30) >> 4;
    sprite = obj_get_sprite(obj);
    ((struct SubFlagBits *)&obj->overlay->unk1F)->f6 = sprite->unk1F >> 6;
    return obj;
}

/* obj_behavior_e0e0's states (E0E0Char.unk24) */
enum {
    E0E0_IDLE = 0,
    E0E0_WATCH_HEROES = 1, // tells each hero past it (OBJ_MSG_HERO_PASSED), counts them
    E0E0_WAIT_HEROES = 2,  // both are past: done once both heroes are in state 8
    E0E0_TRIGGERED = 3,    // shows its triggered sprite
};

#define OBJ_MSG_E0E0_TRIGGER 0xC // what obj_behavior_e0e0 gets to switch to E0E0_TRIGGERED
#define OBJ_MSG_HERO_PASSED 0xD  // what obj_behavior_e0e0 sends a hero that is past it
#define SE_E0E0_TRIGGER 0xAC

/* Behavior of a marker on the bros' path: started (OBJ_MSG_START) it sits on the ground under it and,
   each frame, sends OBJ_MSG_HERO_PASSED to every hero whose x is past its own; once both are past, it is
   done (returns OBJ_DONE) when both heroes are in state 8. OBJ_MSG_E0E0_TRIGGER plays SE_E0E0_TRIGGER
   and switches it to its triggered sprite (0x2F, or 0x3C without a sprite of its own). */
u32 obj_behavior_e0e0(struct E0E0Char *obj, struct TileObj *ctx, u32 unused2, u32 unused3, u8 msg)
{
    struct E0E0Char *hero;
    struct SubObj *sprite;

    switch (msg) {
    case OBJ_MSG_START:
        obj->unk30->unk34((u8 *)obj + obj->unk30->unk30);
        sprite = obj->unk34;
        if (sprite != 0)
            ((struct FlagBit5 *)&sprite->unk12)->bit5 = 0;
        obj->unk24 = E0E0_WATCH_HEROES;
        return OBJ_KEEP;
    case OBJ_MSG_FREE:
        obj_release_sprite(obj);
        return OBJ_KEEP;
    case OBJ_MSG_E0E0_TRIGGER:
        set_slot_value(SE_E0E0_TRIGGER, -1);
        obj->unk24 = E0E0_TRIGGERED;
        return OBJ_KEEP;
    }

    switch (obj->unk24) {
    case E0E0_IDLE:
        return OBJ_KEEP;
    case E0E0_WATCH_HEROES:
        /* unk38: how many heroes are past it this frame; each gets its class's message handler */
        obj->unk38 = 0;
        hero = (struct E0E0Char *)gGamePtr->charA;
        if (hero->unk04 > obj->unk04) {
            hero->unk30->unk14((u8 *)hero + hero->unk30->unk10, 0, 0, 0, OBJ_MSG_HERO_PASSED);
            obj->unk38++;
        }
        hero = (struct E0E0Char *)gGamePtr->charB;
        if (hero->unk04 > obj->unk04) {
            hero->unk30->unk14((u8 *)hero + hero->unk30->unk10, 0, 0, 0, OBJ_MSG_HERO_PASSED);
            obj->unk38++;
        }
        if (obj->unk38 > 1)
            obj->unk24 = E0E0_WAIT_HEROES;
        /* stand on the ground height under it (whole pixels, to 8.8 fixed point) */
        obj->unk08 = (s32)(view_coord(ctx, obj->unk04) << 16) >> 8;
        return OBJ_KEEP;
    case E0E0_WAIT_HEROES:
        if (((struct E0E0Char *)gGamePtr->charA)->unk24 != 8 || ((struct E0E0Char *)gGamePtr->charB)->unk24 != 8)
            return OBJ_KEEP;
        return OBJ_DONE;
    case E0E0_TRIGGERED:
        if (obj->unk34 != 0)
            obj_set_sprite_kind(obj, 0x2F);
        else
            obj_set_sprite_kind(obj, 0x3C);
        ((struct SpriteMode12 *)&obj_get_sprite(obj)->unk12)->mode = 1;
        return OBJ_KEEP;
    }
    return OBJ_KEEP;
}

/* The same object as FallObj, seen from obj_create_sprite_record. */
struct RecObj {
    u8 filler0[4];
    struct Sprite *unk04; /* its sprite */
    u16 unk08;            /* state of obj_anim_fall_step, 1: moving */
    u8 filler0A[2];
    u32 unk0C;            /* x (8.8) */
    u32 unk10;            /* y (8.8) */
};
