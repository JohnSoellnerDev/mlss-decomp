/* Light chaser that floats towards hero A, and the marker on the bros' path. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/game_state.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "effect/effect_scene.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_setup.h"
#include "system/agb_main.h"
#include "actor/light_chaser.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "scene/transition_scene.h"
#include "globals.h"
#include "struct/trans_obj.h"

struct TileRing;

enum
{
    LIGHT_CHASER_GONE = 0,
    LIGHT_CHASER_CHASE = 2,
    LIGHT_CHASER_FALL = 4,
    LIGHT_CHASER_POOF = 5,
    LIGHT_CHASER_IN_LIGHT = 6,
};

/* Makes a light chaser (class E380): a random bob phase, its sprite, and a puff sprite (record 0x27) with the
 * same depth and priority. */
struct TransObj *obj_init_e380(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE380;
    obj->u.chaser.param = kind;
    obj->u.chaser.child = 0;
    obj->state = LIGHT_CHASER_GONE;
    obj->u.chaser.lightTimer = 0;
    obj->u.chaser.shake = 0;
    obj->u.chaser.puff = NULL;
    obj->u.chaser.phase = rand_below(0xFF, mt19937_next());
    obj_create_sprite(obj, 0);
    obj->u.chaser.puff = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    obj_load_record(obj->u.chaser.puff, 0x27, -1, NULL, 0);
    obj->u.chaser.puff->depth = obj->depth;
    obj->u.chaser.puff->priority.bits.prio0 = obj->priority;
    obj->u.chaser.puff->priority.bits.prio1 = obj->priority;
    obj->u.chaser.puff->priority.bits.prio2 = obj->priority;
    obj->u.chaser.puff->priority.bits.prio3 = obj->priority;
    return obj;
}

/* Behavior of the light chaser: grows in, then floats towards hero A (bobbing, facing its
   way, sending hero A message 5 on touch). Caught in the light it shakes, and after 30
   frames shrinks to a puff and is gone (returns 1). Out of the light again, it chases on.
   `gravity` is the frame's fall speed step. */
u32 obj_behavior_e360(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg)
{
    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = LIGHT_CHASER_CHASE;
        return 0;
    case TRANS_MSG_LEAVE:
        obj_release_sprite(obj);
        return 0;
    case TRANS_MSG_CREATED:
    case 2:
        return 0;
    }

    switch (obj->state)
    {
    case LIGHT_CHASER_POOF:
        if ((obj->u.chaser.puff->flags.byte & 8) == 0)
        {
            obj->u.chaser.puff->x = obj->sprite->x;
            obj->u.chaser.puff->y = obj->sprite->y;
            obj->sprite->flags.bits.refresh = 1;
            return 0;
        }
        obj->u.chaser.puff->flags.bits.refresh = 1;
        obj->state = LIGHT_CHASER_GONE;
        return 1;
    case LIGHT_CHASER_FALL:
    {
        s32 t;

        obj->pos.y += (s16)obj->speedY;
        t = (s16)gravity + obj->accelY;
        obj->speedY += t;
        obj->accelY = 0;
        break;
    }
    case LIGHT_CHASER_IN_LIGHT:
        if (obj_point_in_iris(gGamePtr->light, &obj->pos, &gGamePtr->heroA->pos) == 0)
        {
            obj_set_sprite_kind(obj, 2);
            obj->state = LIGHT_CHASER_CHASE;
            return 0;
        }
        obj->u.chaser.lightTimer += 1;
        if (obj->u.chaser.lightTimer > 0x1D)
        {
            obj->sprite->scaleX -= 4;
            obj->sprite->scaleY -= 4;
            if ((s16)obj->sprite->scaleX <= 0x20)
            {
                obj->u.chaser.puff->x = obj->sprite->x;
                obj->u.chaser.puff->y = obj->sprite->y;
                sprite_update_cd0(obj->u.chaser.puff);
                obj->state = LIGHT_CHASER_POOF;
                return 0;
            }
        }
        obj->u.chaser.shake = 4 - obj->u.chaser.shake;
        obj->pos.x += ((s8)obj->u.chaser.shake - 2) << 8;
        return 0;
    case LIGHT_CHASER_CHASE:
    {
        struct E0E0Table *heroClass;
        s32 dx;
        s32 dy;
        s32 dist;
        s32 t;
        s32 sn;
        s32 heightOffset;

        heightOffset = 0x2000;
        if (obj_point_in_iris(gGamePtr->light, &obj->pos, &gGamePtr->heroA->pos) != 0)
        {
            obj->u.chaser.lightTimer = 0;
            obj_set_sprite_kind(obj, 7);
            obj->state = LIGHT_CHASER_IN_LIGHT;
            return 0;
        }
        if (hitboxes_overlap(obj, gGamePtr->heroA) != 0)
        {
            OBJ_CALL(gGamePtr->heroA, update, ground, (s16)gravity, scroll, TRANS_MSG_HURT);
        }
        if ((s16)obj->sprite->scaleX > 0xFF)
        {
            /* full size: move half a pixel a frame towards hero A */
            obj->sprite->scaleX = 0x100;
            obj->sprite->scaleY = 0x100;
            dx = gGamePtr->heroA->pos.x - obj->pos.x;
            dy = gGamePtr->heroA->pos.y - (obj->pos.y + heightOffset);
            dist = SQRT(dx * dx + dy * dy);
            dy = (dy << 7) / dist;
            dx = (dx << 7) / dist;
            obj->speedX = dx;
            obj->speedY = dy;
            obj->pos.x += obj->speedX;
            t = obj->pos.y + (s16)obj->speedY;
            obj->pos.y = t;
            sn = gSineTable[obj->u.chaser.phase & 0xFF];
            if (sn < 0)
                sn += 0x3F;
            obj->pos.y = t + ((sn >> 6) << 1);
            obj->u.chaser.phase += 2;
        }
        else
        {
            /* growing in */
            obj->sprite->scaleX += 4;
            obj->sprite->scaleY += 4;
        }
        if (obj->speedX > 0)
        {
            obj->sprite->oam.flip.x = 1;
        }
        else
        {
            obj->sprite->oam.flip.x = 0;
        }
        return 0;
    }
    }
    return 0;
}

/* gGameMode read as the signed level in its low 5 bits */
struct GameModeLevel
{
    s8 mode : 5;
};

/* Sets up a class E100 object of the given kind. In game modes above 5 it only gets sprite kind
   0x3B. Otherwise it gets an overlay sprite, hidden, at the sprite's position with the sprite's
   2-bit fields at +0x1F; the overlay's record is 0x30-0x33 for scene states 1-4, 0xA for
   scene state 5 and 0x30 for any other. */
struct TransObj *obj_init_e100(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    struct Sprite *sprite;

    obj_init_from_record(obj, spawn);
    obj->klass = &gClassE100;
    obj->u.overlay.value = kind;
    obj_create_sprite(obj, 0);
    obj->u.overlay.sprite = NULL;
    if (((struct GameModeLevel *)gGameMode)->mode > 5)
    {
        obj_set_sprite_kind(obj, 0x3B);
        return obj;
    }
    obj->u.overlay.sprite = create_obj_de4(4, 0x5008, 0, -1, -1, -1, -1);
    if ((u8)(gGamePtr->level - 1) <= 4)
    {
        if (gGamePtr->level == 5)
            obj_load_record(obj->u.overlay.sprite, 0xA, -1, NULL, 0);
        else
            obj_load_record(obj->u.overlay.sprite, gGamePtr->level + 0x2F, -1, NULL, 0);
    }
    else
    {
        obj_load_record(obj->u.overlay.sprite, 0x30, -1, NULL, 0);
    }
    sprite_update_cd0(obj->u.overlay.sprite);
    obj->u.overlay.sprite->flags.bits.refresh = 1; /* hidden */

    /* the overlay sits on the sprite, with its 2-bit fields at +0x1F */
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->x = sprite->x;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->y = sprite->y;
    obj->u.overlay.sprite->depth = 0x13;

    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio0 = sprite->priority.bits.prio0;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio1 = (sprite->priority.byte & 0xC) >> 2;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio2 = (sprite->priority.byte & 0x30) >> 4;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio3 = sprite->priority.byte >> 6;
    return obj;
}

/* obj_behavior_e0e0's states */
enum
{
    E0E0_IDLE = 0,
    E0E0_WATCH_HEROES = 1, // tells each hero past it (TRANS_MSG_PAST_SIGN), counts them
    E0E0_WAIT_HEROES = 2,  // both are past: done once both heroes are in state 8
    E0E0_TRIGGERED = 3,    // shows its triggered sprite
};

#define SE_E0E0_TRIGGER 0xAC

/* Behavior of a marker on the bros' path: started (TRANS_MSG_ENTER) it sits on the ground under it and,
   each frame, sends TRANS_MSG_PAST_SIGN to every hero whose x is past its own; once both are past, it is
   done (returns TRANS_DONE) when both heroes are in state 8. TRANS_MSG_LEVEL_END plays SE_E0E0_TRIGGER
   and switches it to its triggered sprite (0x2F, or 0x3C without a sprite of its own). */
u32 obj_behavior_e0e0(struct TransObj *obj, struct TileRing *ctx, u32 unused2, u32 unused3, u8 msg)
{
    struct TransObj *hero;
    struct Sprite *sprite;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        sprite = obj->u.overlay.sprite;
        if (sprite != NULL)
            sprite->flags.bits.refresh = 0;
        obj->state = E0E0_WATCH_HEROES;
        return TRANS_KEEP;
    case TRANS_MSG_LEAVE:
        obj_release_sprite(obj);
        return TRANS_KEEP;
    case TRANS_MSG_LEVEL_END:
        set_slot_value(SE_E0E0_TRIGGER, -1);
        obj->state = E0E0_TRIGGERED;
        return TRANS_KEEP;
    }

    switch (obj->state)
    {
    case E0E0_IDLE:
        return TRANS_KEEP;
    case E0E0_WATCH_HEROES:
        /* counts the heroes that are past it this frame */
        obj->u.overlay.value = 0;
        hero = gGamePtr->heroA;
        if (hero->pos.x > obj->pos.x)
        {
            OBJ_CALL(hero, update, 0, 0, 0, TRANS_MSG_PAST_SIGN);
            obj->u.overlay.value++;
        }
        hero = gGamePtr->heroB;
        if (hero->pos.x > obj->pos.x)
        {
            OBJ_CALL(hero, update, 0, 0, 0, TRANS_MSG_PAST_SIGN);
            obj->u.overlay.value++;
        }
        if (obj->u.overlay.value > 1)
            obj->state = E0E0_WAIT_HEROES;
        /* stand on the ground height under it (whole pixels, to 8.8 fixed point) */
        obj->pos.y = (view_coord(ctx, obj->pos.x) << 16) >> 8;
        return TRANS_KEEP;
    case E0E0_WAIT_HEROES:
        if (gGamePtr->heroA->state != 8 || gGamePtr->heroB->state != 8)
            return TRANS_KEEP;
        return TRANS_DONE;
    case E0E0_TRIGGERED:
        if (obj->u.overlay.sprite != NULL)
            obj_set_sprite_kind(obj, 0x2F);
        else
            obj_set_sprite_kind(obj, 0x3C);
        obj_get_sprite(obj)->flags.bits.mode = 1;
        return TRANS_KEEP;
    }
    return TRANS_KEEP;
}
