/* Appearing objects: follow modes, motion steps, sub-sprite animation, object lists, blend
 * fades and interpolation. */

#include "global.h"
#include "struct/obj_list.h"
#include "struct/vtable.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/obj_appear_motion.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "system/mt19937.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/actor.h"
#include "struct/sprite.h"

extern const struct ObjListClass gVtDe08;
extern const u8 gAppearSubClass[];
extern const u8 gAppearCallback8Class[];
extern const u8 gUnknownObjInitTableA[];
extern const u8 gUnknownObjInitTableB[];
extern const u16 gBldcntModeTable[];
extern const s32 gZoneTable[3][2]; /* the shadow: height limit, record */

struct ListObj;

struct ListObjClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct ListObj *self, u32 flags);
    OBJ_METHOD(void, update, struct ListObj *self);
};

/* An object of the list that scene_obj_list_pass runs */
struct ListObj
{
    struct ObjListNode *prev;
    struct ObjListNode *next;
    u8 filler08[0x40 - 0x08];
    const struct ListObjClass *klass;
};

struct ObjCallback8
{
    u16 mode;     /* 0-3: the BLDCNT effect, see gBldcntModeTable */
    u16 elapsed;  /* frames of the fade done */
    u16 duration; /* frames it takes */
    u8 filler6[0x8 - 0x6];
    const void *vtable;
};

/* An animated picture with a shadow below it. */
struct AnimSub
{
    u32 unk00;
    u32 unk04;
    struct Sprite *sprite;
    struct Sprite *shadow;
    const u8 *frames;      /* per frame: the record within the mode, bit 7 mirrors it */
    const u8 *recordBases; /* first record of each mode */
    void *unk18;
    s8 mode;
    s8 shownMode; /* the mode and frame the sprite shows */
    u16 framePos; /* 8.8 */
    u16 shownFramePos;
    u8 unk22;
    u8 unk23;
    u8 baseDepth;
    u8 filler25[0x28 - 0x25];
    s32 x; /* 24.8 */
    s32 y;
    s32 z;
    s32 height; /* the sprite's offset from its shadow */
    SpriteCallback callback; /* given to the records it loads */
    s32 callbackArg;
    const void *vtable;
};

/* Gives a newly appearing object its follow mode: on first use it picks a random mode (0-3) and direction, then
 * sets its position and motion for that mode: 0 and 1 fall beside a part of the world, 2 orbits the midpoint of
 * two world objects, 3 orbits at a fixed point. Sets slot 0xDB to -1 in each case. */
u32 obj_pick_follow_mode(struct Actor *obj)
{
    s32 followMode;
    s32 *centreX;
    struct ActorPart *first;
    struct ActorPart *second;

    if (obj->work.follow.speed == 0)
    {
        obj->work.follow.speed = 0x200;
        obj->work.follow.mode = mt19937_next() & 3;
        obj->work.follow.x = mt19937_next() & 1;
    }
    obj->timer = 0;
    if (obj->work.follow.x != 0)
    {
        obj->work.follow.speed = -obj->work.follow.speed;
    }
    followMode = obj->work.follow.mode;
    switch (followMode)
    {
    case 0:
    case 1:
        obj->owner = &gWorld->slots[followMode + HERO_SLOT_A]->body;
        obj->touchFlags.bits.hitOnce = 0;
        obj->touchFlags.bits.skipHurt = 0;
        obj_list_push_default(obj);
        obj->timer = 8;
        obj->work.follow.x = obj->baseX;
        obj->work.follow.y = obj->baseY;
        obj->targetX = obj->owner->part->homeX;
        obj->targetY = obj->owner->part->homeY;
        obj->u.dx = obj->work.follow.speed;
        obj->state = appear_motion_obj_fall_step;
        set_slot_value(0xDB, -1);
        break;
    case 2:
        obj->touchFlags.bits.hitOnce = 0;
        obj->touchFlags.bits.skipHurt = 0;
        obj_list_push_default(obj);
        centreX = &obj->targetX;
        first = gWorld->slots[HERO_SLOT_A];
        second = gWorld->slots[HERO_SLOT_B];
        *centreX = (first->body.baseX + second->body.baseX) / 2;
        obj->targetY = (first->body.baseY + second->body.baseY) / 2;
        obj->targetZ = (obj->baseX - obj->targetX) / 0x100;
        obj->timer = 8;
        obj->ground = 0;
        obj->state = appear_motion_obj_orbit_step;
        set_slot_value(0xDB, -1);
        break;
    case 3:
        obj->touchFlags.bits.hitOnce = 0;
        obj->touchFlags.bits.skipHurt = 0;
        obj_list_push_default(obj);
        obj->targetX = obj->baseX / 0x100 - 0x54;
        obj->timer = 8;
        obj->ground = 0;
        obj->state = obj_orbit_step_fixed;
        set_slot_value(0xDB, -1);
        break;
    }
    return 1;
}

/*
 * Motion state set up by obj_pick_follow_mode (modes 0 and 1): the object flies along the line from
 * its start point (follow.x, follow.y) through the target point (targetX, targetY), moving follow.speed per frame in x.
 * Past x = -32 px it turns round and flies back; back at the start it leaves the list, stops and
 * silences its sound (0xDB). Every 8 frames it drops a trail effect.
 */
void appear_motion_obj_fall_step(struct Actor *obj)
{
    s32 lineDx;
    s32 lineDy;

    lineDx = obj->work.follow.x - obj->targetX;
    lineDy = obj->work.follow.y - obj->targetY;
    if (--obj->timer <= 0)
    {
        if (obj->ground > 0x8000)
        {
            effect_spawn_at(0x27A9, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        else
        {
            effect_spawn_at(0x27B2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->timer = 8;
    }

    /* x moves at constant speed, y follows the line */
    obj->posX -= obj->work.follow.speed;
    obj->posY = lineDy * (obj->posX - obj->work.follow.x) / lineDx + obj->work.follow.y;

    if (obj->posX / 0x100 < -0x20)
    {
        /* off the left edge: turn round */
        obj_list_remove(obj);
        obj->work.follow.speed = -obj->work.follow.speed;
        obj_list_push_default(obj);
    }
    else if (obj->posX > obj->work.follow.x)
    {
        /* back where it started: done */
        obj_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(0xDB);
    }
}

/*
 * Motion state set up by obj_pick_follow_mode (mode 2): the object circles the
 * point between the two heroes (targetX, targetY), radius targetZ px in x and 16 px
 * in y. Its angle (ground, 0x100 per sine-table step) moves follow.speed per frame;
 * after a full turn either way it leaves the list, stops and silences its
 * sound (0xDB). Every 8 frames it drops a trail effect (0x27A9 once past half
 * a turn, 0x27B2 before).
 */
void appear_motion_obj_orbit_step(struct Actor *obj)
{
    s32 angle;

    angle = (obj->ground / 0x100) & 0xFF;
    if (--obj->timer <= 0)
    {
        if (obj->ground > 0x8000)
        {
            effect_spawn_at(0x27A9, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        else
        {
            effect_spawn_at(0x27B2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->timer = 8;
    }
    obj->posX = (gCosineTable[angle] / 0x40) * obj->targetZ + obj->targetX;
    obj->posY = (gSineTable[angle] / 0x40) * 0x10 + obj->targetY;
    obj->ground += obj->work.follow.speed;
    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if ((u32)(obj->ground + 0x10000) > 0x20000)
    {
        obj_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(0xDB);
    }
}

/*
 * Motion state set up by obj_pick_follow_mode (mode 3), like appear_motion_obj_orbit_step but
 * around the fixed point (84, 108) px: radius targetX px in x (its start x minus 84) and 32 px in
 * y. Its angle (ground, 0x100 per sine-table step) moves follow.speed per frame; after a full turn
 * either way it leaves the list, stops and silences its sound (0xDB). Every 8 frames it drops a
 * trail effect (0x27A9 once past half a turn, 0x27B2 before).
 */
void obj_orbit_step_fixed(struct Actor *obj)
{
    s32 angle;

    angle = (obj->ground / 0x100) & 0xFF;
    if (--obj->timer <= 0)
    {
        if (obj->ground > 0x8000)
        {
            effect_spawn_at(0x27A9, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        else
        {
            effect_spawn_at(0x27B2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        }
        obj->timer = 8;
    }
    obj->posX = (gCosineTable[angle] / 0x40) * obj->targetX + (84 << 8);
    obj->posY = (gSineTable[angle] / 0x40) * 0x20 + (108 << 8);
    obj->ground += obj->work.follow.speed;
    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if ((u32)(obj->ground + 0x10000) > 0x20000)
    {
        obj_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(0xDB);
    }
}

/* One frame of the straight move obj_integrate_and_speed sets up: moves the position (posX, posY, posZ) the
 * fraction step / remaining of the way to the target (targetX, targetY, targetZ), where remaining
 * (motionLeft) is the distance still to go and step (progress) the distance per frame, then counts remaining
 * down. Returns 1 once there was no distance left at the start of the frame. */
s32 obj_step_toward_target_081350A0(struct Actor *obj)
{
    s32 remaining = obj->motionLeft;
    s32 dx = obj->targetX - obj->posX;
    s32 dy = obj->targetY - obj->posY;
    s32 dh = obj->targetZ - obj->posZ;
    s32 step = obj->progress;

    if (remaining < step)
    {
        step = remaining;
    }
    if (dx != 0)
    {
        obj->posX += DIV(dx * step, remaining);
    }
    if (dy != 0)
    {
        obj->posY += DIV(dy * step, remaining);
    }
    if (dh != 0)
    {
        obj->posZ += DIV(dh * step, remaining);
    }
    obj->motionLeft -= step;
    if (remaining != 0)
    {
        return 0;
    }
    return 1;
}

/* Starts a motion: when flag 0x20 is clear the target is taken relative to the
 * object's position. If no index was preset, the index comes from the distance to
 * the target (a quarter of the way there) divided by motionSpeed. Then the motion
 * is armed: speed and start cleared, progress at 1.0 (0x100). */
void obj_integrate_and_speed(struct Actor *m)
{
    s32 motionIndex = m->motionStart << 8;
    s32 tx = m->targetX;
    s32 ty = m->targetY;
    s32 th = m->targetZ;

    if (!m->flags.motion.done)
    {
        tx += m->posX;
        ty += m->posY;
        th += m->posZ;
    }
    m->targetX = tx;
    m->targetY = ty;
    m->targetZ = th;
    if (motionIndex == 0)
    {
        s32 dist;

        tx = (tx - m->posX) / 4;
        ty = (ty - m->posY) / 4;
        th = (th - m->posZ) / 4;
        dist = SQRT(tx * tx + ty * ty + th * th);
        motionIndex = DIV(dist << 6, m->motionSpeed / 16);
    }
    m->motionLeft = motionIndex;
    m->flags.bits.absTarget = 0;
    m->motionSpeed = 0;
    m->motionStart = 0;
    m->progress = 0x100;
}

/* Advances the object's height by one frame: the accumulator takes the
 * per-frame speed, and the height is base + accumulator, clamped at the
 * limit. Returns 1 once the limit is reached (and stops the speed). */
u32 obj_step_accum_clamp(struct Actor *obj)
{
    s32 height;

    obj->arcHeight += obj->dhStep;
    height = obj->baseZ + obj->arcHeight;
    obj->posZ = height;
    if (obj->ground < height)
    {
        return 0;
    }
    obj->posZ = obj->ground;
    obj->dhStep = 0;
    return 1;
}

/* Makes the other hero react to the object if it isn't defeated */
void appear_motion_obj_track_step(struct Actor *obj)
{
    struct ActorPart *part;

    part = obj->part;
    if (part->id == PART_ID_MARIO)
    {
        if (part[1].hp != 0)
        {
            obj_track_target(&part[1].body);
        }
    }
    else if (part[-1].hp != 0)
    {
        obj_track_target(&part[-1].body);
    }
}

/* Replaces the sub's sprite with a new one from the given bank and index, plays record anim on it and gives
 * all four of its priority fields prio. */
void item_attach_sprite_8(struct AnimSub *sub, u32 bank, u32 index, u32 with_size, u32 anim, u32 prio)
{
    struct Sprite *sprite;

    release_item_8(sub);
    sub->mode = anim;
    sub->sprite = create_obj_de4(bank, index, with_size, -1, -1, -1, -1);
    obj_load_record(sub->sprite, anim, -1, NULL, 0);
    sprite_update_cd0(sub->sprite);
    sprite = sub->sprite;
    sprite->priority.bits.prio3 = prio;
    sprite->priority.bits.prio2 = prio;
    sprite->priority.bits.prio1 = prio;
    sprite->priority.bits.prio0 = prio;
    sub->sprite->depth = 0;
}

/* Advances a sub-object's animation: when its mode or frame position changed, loads the sprite
   record for the current mode and frame (frame byte: low 7 bits the record, top bit the mirror flag). */
void anim_update_frame(struct AnimSub *sub)
{
    const u8 *recordBases = sub->recordBases;

    if (recordBases != NULL)
    {
        const u8 *frames = sub->frames;

        if (frames != NULL &&
            (sub->mode != sub->shownMode || (sub->framePos >> 8) != (sub->shownFramePos >> 8)))
        {
            s8 mode = sub->mode;

            if (mode <= 3)
            {
                if (mode >= 0)
                {
                    u32 record = 0x7F & frames[sub->framePos >> 8];
                    u32 mirror = frames[sub->framePos >> 8] >> 7;

                    obj_load_record(sub->sprite, record + recordBases[mode], 0, sub->callback,
                                    sub->callbackArg);
                    sub->sprite->oam.flip.x = mirror;
                    if (sub->mode == 0)
                        sub->unk23 = 1;
                }
            }
            sub->shownMode = sub->mode;
            sub->shownFramePos = sub->framePos;
        }
    }
}

/* Places the sprite and its shadow at the sub's position minus the origin (off_x, off_y), raises the sprite
 * by the sub's height and sets its depth. */
void anim_place_record(struct AnimSub *sub, s32 off_x, s32 off_y)
{
    s32 y;

    sub->sprite->x = sub->x / 256 - off_x;
    y = sub->y + sub->z;
    sub->sprite->y = y / 256 - off_y;
    if (sub->shadow != NULL)
    {
        sub->shadow->x = sub->sprite->x;
        sub->shadow->y = sub->sprite->y;
    }
    sub->sprite->y += sub->height / 256;
    sub->sprite->depth = sub->baseDepth - (sub->z / 256 - 0x400);
}

/* One frame of the scene's object list: runs every object's update, updates
   the list, sorts it with the copied sort routine (gSpriteSortRoutine), then calls the copied emit routine
   (gSpriteEmitRoutine) to write the objects' OAM entries and keeps the pointer it returns in sys + 0x880. */
void scene_obj_list_pass(struct ObjList *head)
{
    struct ListObj *obj;

    for (obj = (struct ListObj *)head->head; obj != NULL; obj = (struct ListObj *)obj->next)
    {
        OBJ_CALL(obj, update);
    }
    update_obj_list();
    obj_list_pass_0a8c();
    WRITE_OAM_NODES(gSys.oamCur);
}

/* Returns how many entries the object list holds (its count field). */
u32 list_get_head_tail_count(struct ObjList *list)
{
    return list->count;
}

/* Returns the last node of the object list (its tail). */
struct ObjListNode *list_get_tail(struct ObjList *list)
{
    return list->tail;
}

/* Returns the first node of the object list (its head). */
struct ObjListNode *list_get_head(struct ObjList *list)
{
    return list->head;
}

/* Returns 1 when node is in the list's chain of nodes from head, 0 otherwise. */
u32 list_contains_node(struct ObjList *list, struct ObjListNode *node)
{
    struct ObjListNode *cur;
    for (cur = list->head; cur != NULL; cur = cur->next)
    {
        if (cur == node)
        {
            return 1;
        }
    }
    return 0;
}

/* Empties list by unlinking nodes from the head one at a time until none are left. Each
 * unlink fixes up the neighbours' prev/next links and the list's head and tail, and drops the count. */
void list_drain(struct ObjList *list)
{
    struct ObjListNode *node;

    while (list->head != NULL)
    {
        node = list->head;
        if (list_contains_node(list, node))
        {
            if (node->prev != NULL)
            {
                if (node->next != NULL)
                {
                    node->prev->next = node->next;
                    node->next->prev = node->prev;
                }
                else
                {
                    node->prev->next = NULL;
                    list->tail = node->prev;
                }
            }
            else if (node->next != NULL)
            {
                node->next->prev = NULL;
                list->head = node->next;
            }
            else
            {
                list->tail = NULL;
                list->head = NULL;
            }
            list->count--;
        }
    }
}

/* Unlinks node from list if the list holds it, fixing up head and tail, and decrements the count. */
void list_remove_node(struct ObjList *list, struct ObjListNode *node)
{
    if (list_contains_node(list, node))
    {
        if (node->prev != NULL)
        {
            if (node->next != NULL)
            {
                node->prev->next = node->next;
                node->next->prev = node->prev;
            }
            else
            {
                node->prev->next = NULL;
                list->tail = node->prev;
            }
        }
        else if (node->next != NULL)
        {
            node->next->prev = NULL;
            list->head = node->next;
        }
        else
        {
            list->tail = NULL;
            list->head = NULL;
        }
        list->count--;
    }
}

/* Appends node to the tail of list unless the list already holds it; the count goes up by one. */
void list_append_node(struct ObjList *list, struct ObjListNode *node)
{
    if (!list_contains_node(list, node))
    {
        if (list->head == NULL)
        {
            node->next = NULL;
            node->prev = NULL;
            list->tail = node;
            list->head = node;
        }
        else
        {
            list->tail->next = node;
            node->prev = list->tail;
            node->next = NULL;
            list->tail = node;
        }
        list->count++;
    }
}

/* Empties the list (its class is reset to gVtDe08 first) and, when flags bit 0 is set, frees the list
 * object itself. */
void obj_list_drain_free(struct ObjList *obj, u32 flags)
{
    obj->klass = &gVtDe08;
    list_drain(obj);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Sets up an empty object list: class gVtDe08, no head or tail, count 0. */
void init_obj_list_vt_de08(struct ObjList *list)
{
    list->klass = &gVtDe08;
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
}

/* Returns 1 when the sub has nothing going on: no unk18, or a count (unk22) of 0. Else 0. */
u32 obj_is_idle_08135604(struct AnimSub *sub)
{
    if (sub->unk18 == NULL)
    {
        return 1;
    }
    if (sub->unk22 == 0)
    {
        return 1;
    }
    return 0;
}

/* Picks the shadow's record by the sub's height: the first three zones of gZoneTable have one each, above
 * them the shadow is hidden. */
void obj_zone_update(struct AnimSub *sub)
{
    if (sub->shadow != NULL)
    {
        s32 zone;

        for (zone = 0; zone < 3; zone++)
        {
            if (sub->height < gZoneTable[zone][0])
            {
                if (sub->shadow->anim != gZoneTable[zone][1])
                    obj_load_record(sub->shadow, gZoneTable[zone][1], -1, NULL, 0);
                sprite_update_cd0(sub->shadow);
                break;
            }
        }
        if (zone > 2)
            obj_release_slots(sub->shadow);
    }
}

/* Refreshes an animated sub-object: advances its frame, updates the record it shows for its zone, and
 * places it on screen with no offset. Always returns 0. */
u32 anim_refresh(struct AnimSub *sub)
{
    anim_update_frame(sub);
    obj_zone_update(sub);
    anim_place_record(sub, 0, 0);
    return 0;
}

/* Entry point the animation task calls each frame: runs anim_refresh on the sub-object. Returns 0. */
u32 anim_refresh_entry(struct AnimSub *sub)
{
    return anim_refresh(sub);
}

/* Returns the sub's mode. */
u8 obj_field_accessors_10_30(struct AnimSub *sub)
{
    return sub->mode;
}

/* Sets the callback (and its argument) that the sub's records are loaded with. */
void anim_sub_set_pos(struct AnimSub *sub, SpriteCallback callback, s32 callbackArg)
{
    sub->callback = callback;
    sub->callbackArg = callbackArg;
}

/* Sets the sub's mode. */
void anim_sub_set_byte_1c(struct AnimSub *sub, u8 value)
{
    sub->mode = value;
}

/* Returns the sub's y position on screen, y + z. */
u32 anim_sub_get_bottom(struct AnimSub *sub)
{
    return sub->y + sub->z;
}

/* Returns the sub's z position. */
u32 anim_sub_get_height(struct AnimSub *sub)
{
    return sub->z;
}

/* Returns the sub's y position. */
u32 anim_sub_get_y(struct AnimSub *sub)
{
    return sub->y;
}

/* Returns the sub's x position. */
u32 anim_sub_get_x(struct AnimSub *sub)
{
    return sub->x;
}

/* Copies the sub's position (x, y, z) into out[0..2]. */
void anim_sub_copy_pos(struct AnimSub *sub, u32 *out)
{
    out[0] = sub->x;
    out[1] = sub->y;
    out[2] = sub->z;
}

/* Sets the sub's position. */
void anim_sub_set_pos_size(struct AnimSub *sub, u32 x, u32 y, u32 z)
{
    sub->x = x;
    sub->y = y;
    sub->z = z;
}

/* Returns the sub's position in its animation (8.8 frames). */
u16 anim_sub_get_field_1e(struct AnimSub *sub)
{
    return sub->framePos;
}

/* Returns the frame the sub's animation is at. */
u32 anim_sub_get_field_1e_hi(struct AnimSub *sub)
{
    return sub->framePos >> 8;
}

/* Sets the sub's position in its animation (8.8 frames). */
void anim_sub_set_field_1e(struct AnimSub *sub, u16 value)
{
    sub->framePos = value;
}

/* Sets the frame the sub's animation is at. */
void anim_sub_set_field_1e_hi(struct AnimSub *sub, u32 value)
{
    sub->framePos = value << 8;
}

/* Sets the sub's table of frames. */
void anim_sub_set_field_10(struct AnimSub *sub, const u8 *frames)
{
    sub->frames = frames;
}

/* Sets the sub's table of first records per mode. */
void anim_sub_set_field_14(struct AnimSub *sub, const u8 *recordBases)
{
    sub->recordBases = recordBases;
}

/* Releases the sub's shadow, if it has one. */
void release_item_c(struct AnimSub *sub)
{
    if (sub->shadow != NULL)
    {
        release_obj_131c(sub->shadow);
        sub->shadow = NULL;
    }
}

/* Releases the sub's sprite, if it has one. */
void release_item_8(struct AnimSub *sub)
{
    if (sub->sprite != NULL)
    {
        release_obj_131c(sub->sprite);
        sub->sprite = NULL;
    }
}

/* Replaces the sub's shadow with a new sprite from (bank, index, withSize) that shows record recordId with
 * priority flags & 3, behind everything else. */
void item_attach_sprite_c(struct AnimSub *sub, u32 bank, u32 index, u32 withSize, u32 recordId, u32 flags)
{
    release_item_c(sub);
    sub->shadow = create_obj_de4(bank, index, withSize, -1, -1, -1, -1);
    obj_load_record(sub->shadow, recordId, -1, NULL, 0);
    sprite_update_cd0(sub->shadow);
    sub->shadow->priority.bits.prio0 = flags & 3;
    sub->shadow->depth = 0xFFFF;
}

/* Resets an appear sub to its base state: no sprites, the default tables, no mode shown yet, everything else
 * 0. */
void init_appear_obj_base(struct AnimSub *sub)
{
    sub->unk00 = 0;
    sub->unk04 = 0;
    sub->sprite = NULL;
    sub->shadow = NULL;
    sub->frames = gUnknownObjInitTableA;
    sub->recordBases = gUnknownObjInitTableB;
    sub->unk18 = NULL;
    sub->shownFramePos = 0;
    sub->framePos = 0;
    sub->shownMode = -1;
    sub->mode = -1;
    sub->baseDepth = 0;
    sub->x = 0;
    sub->y = 0;
    sub->z = 0;
    sub->height = 0;
    sub->unk22 = 0;
    sub->unk23 = 0;
}

/* Releases the sub's sprite and shadow, then frees the sub itself when flags bit 0 is set. Its vtable is
 * reset to gAppearSubClass first. */
void release_items_free(struct AnimSub *sub, u32 flags)
{
    sub->vtable = gAppearSubClass;
    release_item_8(sub);
    release_item_c(sub);
    if (flags & 1)
    {
        heap_free_b(sub);
    }
}

/* Sets up an appear sub as an item: vtable, base fields, then an item sprite from (bank, index, with_size) that
 * plays anim at priority prio. Returns sub. */
struct AnimSub *init_appear_sub_item(struct AnimSub *sub, u32 bank, u32 index, u32 with_size, u32 anim,
                                     u32 prio)
{
    sub->vtable = gAppearSubClass;
    init_appear_obj_base(sub);
    item_attach_sprite_8(sub, bank, index, with_size, anim, prio);
    return sub;
}

/* Sets up an appear sub with the appear vtable and the base field values, and returns it. */
struct AnimSub *init_appear_sub_base(struct AnimSub *sub)
{
    sub->vtable = gAppearSubClass;
    init_appear_obj_base(sub);
    return sub;
}

/* Runs one frame of a brightness fade: counts the elapsed frames and, while the fade runs, writes its BLDCNT
 * effect and the BLDY level (from 16 down for modes 0 and 2, up to 16 for 1 and 3). Returns 1 once the fade
 * is done. */
s8 blend_fade_step(struct ObjCallback8 *obj)
{
    u16 level;

    level = 0x10;
    if (blend_timer_done(obj) != 0)
    {
        return 1;
    }
    obj->elapsed++;
    switch (obj->mode)
    {
    case 0:
    case 2:
        level = lerp_step_081359D8(0x10, 0, obj->duration, obj->elapsed);
        break;
    case 1:
    case 3:
        level = lerp_step_081359D8(0, 0x10, obj->duration, obj->elapsed);
        break;
    }
    REG_BLDCNT = gBldcntModeTable[obj->mode];
    REG_BLDY = level;
    return blend_timer_done(obj);
}

/* Returns 1 once the blend has run for its full duration (elapsed >= duration), else 0. */
s8 blend_timer_done(struct ObjCallback8 *obj)
{
    if (obj->elapsed >= obj->duration)
    {
        return 1;
    }
    return 0;
}

/* Starts a brightness fade on obj: mode (clamped to 0..3) picks the BLDCNT effect in
 * gBldcntModeTable, and frames is the fade length. With frames == 0 it runs one fade step at once. */
void obj_callback_8_start_fade(struct ObjCallback8 *obj, u16 mode, u16 frames)
{
    if (mode > 3)
    {
        mode = 3;
    }
    obj->mode = mode;
    obj->elapsed = 0;
    obj->duration = frames;
    if (frames == 0)
    {
        obj->duration = 1;
        blend_fade_step(obj);
    }
}

/* Resets an ObjCallback8's blend: BLDCNT mode 0 and elapsed frames 0, with the total set to 0x10 frames.
 * Used by init_obj_callback_8. */
void obj_callback_8_reset_blend(struct ObjCallback8 *obj)
{
    obj->mode = 0;
    obj->elapsed = 0;
    obj->duration = 0x10;
}

/* Resets an ObjCallback8's vtable to the callback class. flags bit 0 also frees the object's memory. */
void obj_callback_8_free(struct ObjCallback8 *obj, u32 flags)
{
    obj->vtable = gAppearCallback8Class;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Sets up an ObjCallback8 as a blend callback and starts a fade (mode, frames) on it, see
 * obj_callback_8_start_fade. */
struct ObjCallback8 *init_obj_callback_8_timer(struct ObjCallback8 *obj, u16 mode, u16 frames)
{
    obj->vtable = gAppearCallback8Class;
    obj_callback_8_start_fade(obj, mode, frames);
    return obj;
}

/* Sets the callback class of obj and resets its state (obj_callback_8_reset_blend): counters cleared, the
 * blend at 0x10. Returns obj. */
struct ObjCallback8 *init_obj_callback_8(struct ObjCallback8 *obj)
{
    obj->vtable = gAppearCallback8Class;
    obj_callback_8_reset_blend(obj);
    return obj;
}

/* Linear interpolation from `from` to `to` over `steps` steps: returns from + (to - from) * step / steps.
 * steps is at least 1 and step is clamped to 0..steps, so the result stays between from and to.
 * The division goes through the BIOS-style routine at gMathRoutines. */
s32 lerp_step_081359D8(s32 from, s32 to, s32 steps, s32 step)
{
    if (steps <= 0)
    {
        steps = 1;
    }
    if (step < 0)
    {
        step = 0;
    }
    if (step >= steps)
    {
        step = steps;
    }
    return from + DIV((to - from) * step, steps);
}

/* Eased interpolation from `from` to `to` over `steps` steps: at step `step` the value is
 * from + (to - from) * (3u^2 - 2u^3) with u = step / steps (smoothstep), so it starts and ends
 * slowly. step is clamped to 0..steps. The divisions go through the BIOS-style routine at
 * gMathRoutines. */
s32 interp_cubic_steps(s32 from, s32 to, s32 steps, s32 step)
{
    s32 off;
    s32 (*divide)(s32, s32);
    s32 (*divide2)(s32, s32);
    s32 from3;
    s32 first;
    s32 second;

    if (steps <= 0)
    {
        steps = 1;
    }
    if (step < 0)
    {
        step = 0;
    }
    if (step >= steps)
    {
        step = steps;
    }
    off = iwram_div - iwram_sqrt;
    divide = (s32 (*)(s32, s32))gMathRoutines;
    divide += off;
    from3 = from * 3;
    first = divide(divide((to * 3 - from3) * step, steps) * step, steps);
    divide2 = (s32 (*)(s32, s32))gMathRoutines;
    divide2 += off;
    second = divide2(divide2(divide2((from - to) * (step << 1), steps) * step, steps) * step, steps);
    return first + from + second;
}
