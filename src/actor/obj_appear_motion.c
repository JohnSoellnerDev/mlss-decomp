/* Appearing objects: follow modes, motion steps, sub-sprite animation, object lists, blend
 * fades and interpolation. */

#include "global.h"
#include "struct/obj_flags77.h"
#include "struct/part_obj.h"
#include "struct/obj_list.h"
#include "struct/vt_slot.h"
#include "struct/rec_flags11.h"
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
#include "globals.h"



struct MotionObj
{
    u8 filler0[0x10];
    s32 x;
    s32 y;
    s32 h;
    u8 filler1C[0x79 - 0x1C];
    u8 flags;
    s16 motionStart;
    s16 motionSpeed;
    s16 motionProgress; /* how much of index one frame of motion_step covers */
    s32 index;          /* motion left to the target: 0 = arrived */
    s32 tgtX;           /* where the motion ends */
    s32 tgtY;
    s32 tgtH;
};


extern const u8 gVtDe08[];
extern const u8 gAppearSubClass[];
extern const u8 gAppearCallback8Class[];
extern const u8 gUnknownObjInitTableA[];
extern const u8 gUnknownObjInitTableB[];
extern const u16 gBldcntModeTable[];
extern const s32 gZoneTable[];
extern u32 gSpriteSortRoutine;
extern u32 gSpriteEmitRoutine;
extern u8 gObjLists[];

struct ListOwner
{
    u8 filler0[0x3C];
    u32 owner;
};


struct ListNode
{
    struct ListNode *prev;
    struct ListNode *next;
};

struct ObjVt
{
    u8 filler0[0x10];
    struct VtSlot slot10;
};

struct ListObj
{
    struct ListNode link;
    u8 filler08[0x40 - 0x08];
    const struct ObjVt *vt40;
};

struct ObjCallback8
{
    u16 unk0;  /* BLDCNT effect mode (0..3), index into gBldcntModeTable */
    u16 unk2;  /* frames elapsed in the current blend */
    u16 unk4;  /* total frames the blend runs for */
    u8 filler6[0x8 - 0x6];
    const void *vtable;
};

struct ItemObj
{
    u16 unk00;
    u16 unk02;
    u8 filler04[0x21 - 0x04];
    u8 unk21;
};

struct AppearObj
{
    u8 filler0[0x8];
    struct PartObj *unk08;
    u8 filler0C[0x10 - 0x0C];
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x28 - 0x1C];
    void *unk28;
    void *unk2C;
    u8 filler30[0x38 - 0x30];
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    void (*unk4C)(struct AppearObj *obj);
    u8 filler50[0x79 - 0x50];
    u8 unk79;
          u16 unk7A;
      u16 unk7C;
      s16 unk7E;
      u32 unk80;
    s32 unk84;
    s32 unk88;
    s32 unk8C;
    u8 filler90[0x92 - 0x90];
    u16 unk92;
    s32 unk94;
    s32 unk98;
    s32 unk9C;
    s32 unkA0;
    s32 unkA4;
    s32 unkA8;
    u16 unkAC;
    u16 unkAE;
};

struct AnimSub
{
    u32 unk00;
    u32 unk04;
    struct PartObj *unk08;
    struct ItemObj *unk0C;
    u32 unk10;
    u32 unk14;
    void *unk18;
    u8 unk1C;
    u8 unk1D;
    u16 unk1E;
    u16 unk20;
    u8 unk22;
    u8 unk23;
    u8 unk24;
    u8 filler25[0x28 - 0x25];
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    const void *vtable;
};


/* Gives a newly appearing object its follow mode: on first use it picks a random mode (0-3) and direction, then
 * sets its position and motion for that mode: 0 and 1 fall beside a part of the world, 2 orbits the midpoint of
 * two world objects, 3 orbits at a fixed point. Sets slot 0xDB to -1 in each case. */
u32 obj_pick_follow_mode(struct AppearObj *obj)
{
    s32 followMode;
    s32 *centreX;

    if (obj->unk9C == 0)
    {
        obj->unk9C = 0x200;
        obj->unkA0 = mt19937_next() & 3;
        obj->unkA4 = mt19937_next() & 1;
    }
    obj->unkAC = 0;
    if (obj->unkA4 != 0)
    {
        obj->unk9C = -obj->unk9C;
    }
    followMode = obj->unkA0;
    switch (followMode)
    {
    case 0:
    case 1:
        obj->unk2C = (u8 *)gWorld->slots[followMode + 6] + 8;
        ((struct ObjFlags77 *)obj)->bit6 = 0;
        ((struct ObjFlags77 *)obj)->bit5 = 0;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->unkAC = 8;
        obj->unkA4 = obj->unk38;
        obj->unkA8 = obj->unk3C;
        obj->unk84 = *(s32 *)(*(u8 **)((u8 *)obj->unk2C + 0x28) + 0xD8);
        obj->unk88 = *(s32 *)(*(u8 **)((u8 *)obj->unk2C + 0x28) + 0xDC);
        obj->unkAE = obj->unk9C;
        obj->unk4C = appear_motion_obj_fall_step;
        set_slot_value(0xDB, -1);
        break;
    case 2:
        ((struct ObjFlags77 *)obj)->bit6 = 0;
        ((struct ObjFlags77 *)obj)->bit5 = 0;
        obj_list_push_default((struct SpriteObj *)obj);
        centreX = &obj->unk84;
        {
            u8 *first;
            u8 *second;

            first = (u8 *)gWorld->slots[HERO_SLOT_A];
            second = (u8 *)gWorld->slots[HERO_SLOT_B];
            *centreX = (*(s32 *)(first + 0x40) + *(s32 *)(second + 0x40)) / 2;
            obj->unk88 = (*(s32 *)(first + 0x44) + *(s32 *)(second + 0x44)) / 2;
        }
        obj->unk8C = (obj->unk38 - obj->unk84) / 0x100;
        obj->unkAC = 8;
        obj->unk98 = 0;
        obj->unk4C = appear_motion_obj_orbit_step;
        set_slot_value(0xDB, -1);
        break;
    case 3:
        ((struct ObjFlags77 *)obj)->bit6 = 0;
        ((struct ObjFlags77 *)obj)->bit5 = 0;
        obj_list_push_default((struct SpriteObj *)obj);
        obj->unk84 = obj->unk38 / 0x100 - 0x54;
        obj->unkAC = 8;
        obj->unk98 = 0;
        obj->unk4C = obj_orbit_step_fixed;
        set_slot_value(0xDB, -1);
        break;
    }
    return 1;
}

/*
 * Motion state set up by obj_pick_follow_mode (modes 0 and 1): the object flies along the line from
 * its start point (unkA4, unkA8) through the target point (unk84, unk88), moving unk9C per frame in x.
 * Past x = -32 px it turns round and flies back; back at the start it leaves the list, stops and
 * silences its sound (0xDB). Every 8 frames it drops a trail effect.
 */
void appear_motion_obj_fall_step(struct AppearObj *obj)
{
    s32 lineDx;
    s32 lineDy;
    s32 effectTimer;

    lineDx = obj->unkA4 - obj->unk84;
    lineDy = obj->unkA8 - obj->unk88;
    effectTimer = obj->unkAC - 1;
    obj->unkAC = effectTimer;
    if ((effectTimer << 16) <= 0)
    {
        if (obj->unk98 > 0x8000)
        {
            effect_spawn_at(0x27A9, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
        }
        else
        {
            effect_spawn_at(0x27B2, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
        }
        obj->unkAC = 8;
    }

    /* x moves at constant speed, y follows the line */
    obj->unk10 -= obj->unk9C;
    obj->unk14 = lineDy * (obj->unk10 - obj->unkA4) / lineDx + obj->unkA8;

    if (obj->unk10 / 0x100 < -0x20)
    {
        /* off the left edge: turn round */
        obj_list_remove((struct SpriteObj *)obj);
        obj->unk9C = -obj->unk9C;
        obj_list_push_default((struct SpriteObj *)obj);
    }
    else if (obj->unk10 > obj->unkA4)
    {
        /* back where it started: done */
        obj_list_remove((struct SpriteObj *)obj);
        obj->unk4C = 0;
        sound_stop_song(0xDB);
    }
}

/*
 * Motion state set up by obj_pick_follow_mode (mode 2): the object circles the
 * point between the two heroes (unk84, unk88), radius unk8C px in x and 16 px
 * in y. Its angle (unk98, 0x100 per sine-table step) moves unk9C per frame;
 * after a full turn either way it leaves the list, stops and silences its
 * sound (0xDB). Every 8 frames it drops a trail effect (0x27A9 once past half
 * a turn, 0x27B2 before).
 */
void appear_motion_obj_orbit_step(struct AppearObj *obj)
{
    s32 angle;
    s32 cos;
    s32 sin;
    s32 trailTimer;

    angle = (obj->unk98 / 0x100) & 0xFF;
    trailTimer = obj->unkAC - 1;
    obj->unkAC = trailTimer;
    if ((trailTimer << 16) <= 0)
    {
        if (obj->unk98 > 0x8000)
        {
            effect_spawn_at(0x27A9, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
        }
        else
        {
            effect_spawn_at(0x27B2, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
        }
        obj->unkAC = 8;
    }
    cos = gCosineTable[angle];
    obj->unk10 = (cos / 0x40) * obj->unk8C + obj->unk84;
    sin = gSineTable[angle];
    obj->unk14 = (sin / 0x40) * 0x10 + obj->unk88;
    obj->unk98 += obj->unk9C;
    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if ((u32)(obj->unk98 + 0x10000) > 0x20000)
    {
        obj_list_remove((struct SpriteObj *)obj);
        obj->unk4C = 0;
        sound_stop_song(0xDB);
    }
}

/*
 * Motion state set up by obj_pick_follow_mode (mode 3), like appear_motion_obj_orbit_step but
 * around the fixed point (84, 108) px: radius unk84 px in x (its start x minus 84) and 32 px in
 * y. Its angle (unk98, 0x100 per sine-table step) moves unk9C per frame; after a full turn
 * either way it leaves the list, stops and silences its sound (0xDB). Every 8 frames it drops a
 * trail effect (0x27A9 once past half a turn, 0x27B2 before).
 */
void obj_orbit_step_fixed(struct AppearObj *obj)
{
    s32 angle;
    s32 cos;
    s32 sin;
    s32 trailTimer;

    angle = (obj->unk98 / 0x100) & 0xFF;
    trailTimer = obj->unkAC - 1;
    obj->unkAC = trailTimer;
    if ((trailTimer << 16) <= 0)
    {
        if (obj->unk98 > 0x8000)
        {
            effect_spawn_at(0x27A9, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
        }
        else
        {
            effect_spawn_at(0x27B2, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
        }
        obj->unkAC = 8;
    }
    cos = gCosineTable[angle];
    obj->unk10 = (cos / 0x40) * obj->unk84 + (84 << 8);
    sin = gSineTable[angle];
    obj->unk14 = (sin / 0x40) * 0x20 + (108 << 8);
    obj->unk98 += obj->unk9C;
    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if ((u32)(obj->unk98 + 0x10000) > 0x20000)
    {
        obj_list_remove((struct SpriteObj *)obj);
        obj->unk4C = NULL;
        sound_stop_song(0xDB);
    }
}

/* One frame of the straight move obj_integrate_and_speed sets up: moves the position (unk10/14/18)
 * the fraction step / remaining of the way to the target (unk84/88/8C), where remaining (unk80) is
 * the distance still to go and step (unk7E) the distance per frame, then counts remaining down.
 * Returns 1 once there was no distance left at the start of the frame. */
s32 obj_step_toward_target_081350A0(struct AppearObj *obj)
{
    s32 remaining = obj->unk80;
    s32 dx = obj->unk84 - obj->unk10;
    s32 dy = obj->unk88 - obj->unk14;
    s32 dh = obj->unk8C - obj->unk18;
    s32 step = obj->unk7E;

    if (remaining < step)
    {
        step = remaining;
    }
    if (dx != 0)
    {
        obj->unk10 += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * step, remaining);
    }
    if (dy != 0)
    {
        obj->unk14 += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * step, remaining);
    }
    if (dh != 0)
    {
        obj->unk18 += MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dh * step, remaining);
    }
    obj->unk80 -= step;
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
void obj_integrate_and_speed(struct MotionObj *m)
{
    s32 motionIndex = m->motionStart << 8;
    s32 tx = m->tgtX;
    s32 ty = m->tgtY;
    s32 th = m->tgtH;

    if (!(m->flags & 0x20))
    {
        tx += m->x;
        ty += m->y;
        th += m->h;
    }
    m->tgtX = tx;
    m->tgtY = ty;
    m->tgtH = th;
    if (motionIndex == 0)
    {
        s32 dist;

        tx = (tx - m->x) / 4;
        ty = (ty - m->y) / 4;
        th = (th - m->h) / 4;
        dist = ((s32 (*)(s32))gMathRoutines)(tx * tx + ty * ty + th * th);
        motionIndex = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dist << 6, m->motionSpeed / 16);
    }
    m->index = motionIndex;
    *(s8 *)&m->flags &= ~0x20;
    m->motionSpeed = 0;
    m->motionStart = 0;
    m->motionProgress = 0x100;
}

/* Advances the object's height by one frame: the accumulator takes the
 * per-frame speed, and the height is base + accumulator, clamped at the
 * limit. Returns 1 once the limit is reached (and stops the speed). */
u32 obj_step_accum_clamp(struct AppearObj *obj)
{
    s16 accum;
    s32 height;

    obj->unk92 = obj->unk92 + obj->unk94;
    accum = obj->unk92;
    height = obj->unk40 + accum;
    obj->unk18 = height;
    if (obj->unk98 < height)
    {
        return 0;
    }
    obj->unk18 = obj->unk98;
    obj->unk94 = 0;
    return 1;
}

/* Each frame the appearing object's part tracks its target: if the part's slot (+0xEC) is -1 it
 * walks toward the first target record (+0x138) when that record's flag (+0x226) is set; otherwise
 * it walks toward the record at -0x128 when the flag at -0x3A is set. */
void appear_motion_obj_track_step(struct AppearObj *obj)
{
    u8 *part;

    part = obj->unk28;
    if (*(s16 *)(part + 0xEC) == -1)
    {
        if (*(s16 *)(part + 0x226) != 0)
        {
            obj_track_target((struct Actor *)(part + 0x138));
        }
    }
    else
    {
        if (*(s16 *)(part - 0x3A) != 0)
        {
            obj_track_target((struct Actor *)(part - 0x128));
        }
    }
}

struct FxRecE
{
    u16 unk0;
    u16 unk2;
    u8 filler4[0xE - 0x4];
    u16 unkE;
};

struct FxBits1FLow
{
    u8 filler0[0x1F];
    u8 a : 2;
    u8 b : 2;
    u8 c : 2;
    u8 d : 2;
};

/* Replaces the item's sprite with a new one from the given bank and index, plays record anim on it and gives all four of its priority fields prio. */
void item_attach_sprite_8(struct AnimSub *sub, u32 bank, u32 index, u32 with_size, u32 anim, u32 prio)
{
    struct FxBits1FLow *bits;

    release_item_8(sub);
    sub->unk1C = anim;
    sub->unk08 = (struct PartObj *)create_obj_de4(bank, index, with_size, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)sub->unk08, anim, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)sub->unk08);
    bits = (struct FxBits1FLow *)sub->unk08;
    bits->d = prio;
    bits->c = prio;
    bits->b = prio;
    bits->a = prio;
    ((struct FxRecE *)sub->unk08)->unkE = 0;
}

/* Advances a sub-object's animation: when its mode or frame position changed, loads the sprite
   record for the current mode and frame (frame byte: low 7 bits the record, top bit the mirror flag). */
void anim_update_frame(struct AnimSub *sub)
{
    u8 *recordBases = (u8 *)sub->unk14;

    if (recordBases != NULL)
    {
        u8 *frames = (u8 *)sub->unk10;

        if (frames != NULL && (*((s8 *)sub + 0x1C) != *((s8 *)sub + 0x1D) || (sub->unk1E >> 8) != (sub->unk20 >> 8)))
        {
            s32 mode = *((s8 *)sub + 0x1C);

            if (mode <= 3)
            {
                if (mode >= 0)
                {
                    register u32 frame asm("r3") = frames[sub->unk1E >> 8];
                    u32 record = 0x7F & frame;
                    u32 mirror = frame >> 7;

                    obj_load_record((struct RecObj *)sub->unk08, record + recordBases[mode], 0, (void (*)(void *, s32))sub->unk38, sub->unk3C);
                    ((struct RecFlags11 *)sub->unk08)->bit6 = mirror;
                    if (*((s8 *)sub + 0x1C) == 0)
                        sub->unk23 = 1;
                }
            }
            *((u8 *)sub + 0x1D) = *((u8 *)sub + 0x1C);
            sub->unk20 = sub->unk1E;
        }
    }
}

/* Places the sub's sprite record from its 8.8 fixed-point position, minus the origin offset (off_x, off_y),
 * copies that position to the linked record if there is one, then applies the sub's Y offset and sets unk0E. */
void anim_place_record(struct AnimSub *sub, s32 off_x, s32 off_y)
{
    s32 y;

    sub->unk08->unk0 = sub->unk28 / 256 - off_x;
    y = sub->unk2C + sub->unk30;
    sub->unk08->unk2 = y / 256 - off_y;
    if (sub->unk0C != NULL)
    {
        sub->unk0C->unk00 = sub->unk08->unk0;
        sub->unk0C->unk02 = sub->unk08->unk2;
    }
    sub->unk08->unk2 += sub->unk34 / 256;
    sub->unk08->unk0E = sub->unk24 - (sub->unk30 / 256 - 0x400);
}

/* One frame of the scene's object list: runs every object's update (its vt40 slot 10 function), updates
   the list, sorts it with the copied sort routine (gSpriteSortRoutine), then calls the copied emit routine
   (gSpriteEmitRoutine) to write the objects' OAM entries and keeps the pointer it returns in sys + 0x880. */
void scene_obj_list_pass(struct ObjList *head)
{
    struct ListObj *obj;
    struct ListOwner *list;
    void **emitHook;
    struct Sys *sys;
    u32 owner;

    for (obj = (struct ListObj *)head->head; obj != NULL; obj = (struct ListObj *)obj->link.next)
    {
        ((void (*)(void *))obj->vt40->slot10.fn)((u8 *)obj + obj->vt40->slot10.offset);
    }
    update_obj_list();
    obj_list_pass_0a8c();
    ((void (*)(u32, u32))gSpriteSortRoutine)((list = (struct ListOwner *)gObjLists)->owner,
        list->owner + 0xA14);
    emitHook = (void **)&gSpriteEmitRoutine;
    owner = list->owner;
    sys = &gSys;
    *(u32 *)&sys->oamCur = ((u32 (*)(u32, u32))*emitHook)(owner, *(u32 *)&sys->oamCur);
}

/* Returns how many entries the object list holds (its count field). */
u32 list_get_head_tail_count(struct ObjList *list)
{
    return list->count;
}

/* Returns the last node of the object list (its tail). */
struct ListNode *list_get_tail(struct ObjList *list)
{
    return list->tail;
}

/* Returns the first node of the object list (its head). */
struct ListNode *list_get_head(struct ObjList *list)
{
    return list->head;
}

/* Returns 1 when node is in the list's chain of nodes from head, 0 otherwise. */
u32 list_contains_node(struct ObjList *list, struct ListNode *node)
{
    struct ListNode *cur = list->head;
    while (cur != NULL)
    {
        if (cur == node)
        {
            return 1;
        }
        cur = cur->next;
    }
    return 0;
}

/* Empties list by unlinking nodes from the head one at a time until none are left. Each
 * unlink fixes up the neighbours' prev/next links and the list's head and tail, and drops the count. */
void list_drain(struct ObjList *list)
{
    struct ListNode *node;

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
            else
            {
                if (node->next != NULL)
                {
                    node->next->prev = NULL;
                    list->head = node->next;
                }
                else
                {
                    list->tail = NULL;
                    list->head = NULL;
                }
            }
            list->count--;
        }
    }
}

/* Unlinks node from list if the list holds it, fixing up head and tail, and decrements the count. */
void list_remove_node(struct ObjList *list, struct ListNode *node)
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
        else
        {
            if (node->next != NULL)
            {
                node->next->prev = NULL;
                list->head = node->next;
            }
            else
            {
                list->tail = NULL;
                list->head = NULL;
            }
        }
        list->count--;
    }
}

/* Appends node to the tail of list unless the list already holds it; the count goes up by one. */
void list_append_node(struct ObjList *list, struct ListNode *node)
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

/* Empties the list (its vtable is reset to gVtDe08 first) and, when flags bit 0 is set, frees the list
 * object itself. */
void obj_list_drain_free(struct ObjList *obj, u32 flags)
{
    obj->vtable = gVtDe08;
    list_drain(obj);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Sets up an empty object list: vtable gVtDe08, no head or tail, count 0. */
void init_obj_list_vt_de08(struct ObjList *list)
{
    list->vtable = gVtDe08;
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
}

/* Returns 1 when the sub has nothing going on: no unk18 pointer, or its unk22 count is 0. Else 0. */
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

static inline void item_load_record(struct ItemObj *item, s32 record, s32 b, u32 c, u32 d)
{
    obj_load_record((struct RecObj *)item, record, b, (void (*)(void *, s32))c, d);
}

// Picks the animation record for the zone the sub's position is in. Zones 0-2 load
// the zone's record on the item when it differs from the current one and keep the
// sprite updated; zone 3 (past the last threshold) releases the item's slots.
void obj_zone_update(struct AnimSub *sub)
{
 struct ItemObj *item = sub->unk0C;
 if (item != NULL) {
  s32 zone = 0;
  const s32 *zoneTable = gZoneTable;
  s32 pos = sub->unk34;
  register s32 cbArg asm("r5") = 0;
  if (pos < zoneTable[0]) {
   if (item->unk21 != zoneTable[1]) item_load_record(item, zoneTable[1], -1, 0, 0);
   sprite_update_cd0((struct ObjNode *)sub->unk0C);
  } else if ((zone = 1), pos < zoneTable[2]) {
   if (item->unk21 != zoneTable[3]) item_load_record(item, zoneTable[3], -1, 0, cbArg);
   sprite_update_cd0((struct ObjNode *)sub->unk0C);
  } else if ((zone = 2), pos < zoneTable[4]) {
   if (item->unk21 != zoneTable[5]) item_load_record(item, zoneTable[5], -1, 0, cbArg);
   sprite_update_cd0((struct ObjNode *)sub->unk0C);
  } else zone = 3;
  if (zone > 2) obj_release_slots((struct ObjNode *)sub->unk0C);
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

/* Returns the sub's 8-bit field at 0x1C (set by anim_sub_set_byte_1c). */
u8 obj_field_accessors_10_30(struct AnimSub *sub)
{
    return sub->unk1C;
}

/* Sets the sub's position (unk38 = x, unk3C = y) that obj_load_record uses to place the record on screen. */
void anim_sub_set_pos(struct AnimSub *sub, u32 x, u32 y)
{
    sub->unk38 = x;
    sub->unk3C = y;
}

/* Setter for the byte at AnimSub.unk1C (its meaning is not known yet). */
void anim_sub_set_byte_1c(struct AnimSub *sub, u8 value)
{
    sub->unk1C = value;
}

/* Returns the sub's bottom edge: y (unk2C) plus height (unk30). */
u32 anim_sub_get_bottom(struct AnimSub *sub)
{
    return sub->unk2C + sub->unk30;
}

// Returns the sub's height (unk30). anim_sub_set_pos_size sets it together with the x (unk28) and y (unk2C) position.
u32 anim_sub_get_height(struct AnimSub *sub)
{
    return sub->unk30;
}

/* Returns the sub's y position (unk2C), the value anim_sub_set_pos_size sets. */
u32 anim_sub_get_y(struct AnimSub *sub)
{
    return sub->unk2C;
}

/* Returns the sub's x position (unk28). Paired with anim_sub_get_y (y) and anim_sub_get_height (h). */
u32 anim_sub_get_x(struct AnimSub *sub)
{
    return sub->unk28;
}

/* Copies the sub's position (unk28 x, unk2C y, unk30 h) into out[0..2]. */
void anim_sub_copy_pos(struct AnimSub *sub, u32 *out)
{
    out[0] = sub->unk28;
    out[1] = sub->unk2C;
    out[2] = sub->unk30;
}

/* Sets the sub's position: x (unk28), y (unk2C) and h (unk30), the values anim_sub_copy_pos copies out. */
void anim_sub_set_pos_size(struct AnimSub *sub, u32 x, u32 y, u32 h)
{
    sub->unk28 = x;
    sub->unk2C = y;
    sub->unk30 = h;
}

/* Returns the sub's 16-bit field at 0x1E (set by anim_sub_set_field_1e; anim_sub_get_field_1e_hi reads its high byte). */
u16 anim_sub_get_field_1e(struct AnimSub *sub)
{
    return sub->unk1E;
}

/* Returns the high byte of the sub's 16-bit field at 0x1E (set by anim_sub_set_field_1e). */
u32 anim_sub_get_field_1e_hi(struct AnimSub *sub)
{
    return sub->unk1E >> 8;
}

/* Sets the sub's 16-bit field at 0x1E (read back by anim_sub_get_field_1e). */
void anim_sub_set_field_1e(struct AnimSub *sub, u16 value)
{
    sub->unk1E = value;
}

/* Sets AnimSub.unk1E (a 16-bit field) to the value in its high byte (value << 8). */
void anim_sub_set_field_1e_hi(struct AnimSub *sub, u32 value)
{
    sub->unk1E = value << 8;
}

/* Sets the sub's 32-bit field at 0x10 (unk10). */
void anim_sub_set_field_10(struct AnimSub *sub, u32 v)
{
    sub->unk10 = v;
}

/* Setter for AnimSub.unk14 (its meaning is not known yet). */
void anim_sub_set_field_14(struct AnimSub *sub, u32 value)
{
    sub->unk14 = value;
}

/* Releases the item sprite in sub's slot C (the one item_attach_sprite_c creates) and clears the slot.
   Does nothing when the slot is empty. */
void release_item_c(struct AnimSub *sub)
{
    if (sub->unk0C != NULL)
    {
        release_obj_131c((struct ObjNode *)sub->unk0C);
        sub->unk0C = NULL;
    }
}

/* Frees the object record held in the sub's unk08 slot, if any, and clears the slot. */
void release_item_8(struct AnimSub *sub)
{
    if (sub->unk08 != NULL)
    {
        release_obj_131c((struct ObjNode *)sub->unk08);
        sub->unk08 = NULL;
    }
}


/* Replaces the item sprite attached to sub: releases the old one, creates a sprite from (bank, index, withSize),
   loads record recordId into it, updates it, and sets its low two flag bits from p5&3. The sprite's unkE is set to -1. */
void item_attach_sprite_c(struct AnimSub *sub, u32 bank, u32 index, u32 withSize, u32 recordId, u32 flags)
{
    release_item_c(sub);
    sub->unk0C = (struct ItemObj *)create_obj_de4(bank, index, withSize, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)sub->unk0C, recordId, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)sub->unk0C);
    ((struct FxBits1FLow *)sub->unk0C)->a = flags & 3;
    ((struct FxRecE *)sub->unk0C)->unkE = 0xFFFF;
}

/* Resets an appear sub to its base state: no records or items attached, the two unknown-object init
 * tables set as its tables, the markers unk1C = -1 and unk1D = 0xFF, and every other field zero. */
void init_appear_obj_base(struct AnimSub *sub)
{
    sub->unk00 = 0;
    sub->unk04 = 0;
    sub->unk08 = NULL;
    sub->unk0C = NULL;
    sub->unk10 = (u32)gUnknownObjInitTableA;
    sub->unk14 = (u32)gUnknownObjInitTableB;
    sub->unk18 = NULL;
    sub->unk20 = 0;
    sub->unk1E = 0;
    sub->unk1D = 0xFF;
    sub->unk1C = -1;
    sub->unk24 = 0;
    sub->unk28 = 0;
    sub->unk2C = 0;
    sub->unk30 = 0;
    sub->unk34 = 0;
    sub->unk22 = 0;
    sub->unk23 = 0;
}

/* Frees the appear sub's two attached item objects (sprites at unk08 and unk0C), then the sub itself
 * when flags bit 0 is set. The sub's vtable is reset to gAppearSubClass first. */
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
struct AnimSub *init_appear_sub_item(struct AnimSub *sub, u32 bank, u32 index, u32 with_size, u32 anim, u32 prio)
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

/* Runs one frame of a brightness fade: counts obj->unk2 up, and while the fade runs writes the
 * BLDCNT effect for obj->unk0 (fade out from 16 for modes 0/2, fade in for 1/3) and the BLDY
 * level interpolated over obj->unk4 frames. Returns 1 once the fade is done. */
s8 blend_fade_step(struct ObjCallback8 *obj)
{
    u16 level;

    level = 0x10;
    if ((s8)blend_timer_done(obj) != 0)
    {
        return 1;
    }
    obj->unk2 = obj->unk2 + 1;
    switch (obj->unk0)
    {
    case 0:
    case 2:
        level = lerp_step_081359D8(0x10, 0, obj->unk4, obj->unk2);
        break;
    case 1:
    case 3:
        level = lerp_step_081359D8(0, 0x10, obj->unk4, obj->unk2);
        break;
    }
    REG_BLDCNT = gBldcntModeTable[obj->unk0];
    REG_BLDY = level;
    return (s8)blend_timer_done(obj);
}

/* Returns 1 once the blend has run for its full duration (elapsed >= duration), else 0. */
s8 blend_timer_done(struct ObjCallback8 *obj)
{
    if (obj->unk2 >= obj->unk4)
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
    obj->unk0 = mode;
    obj->unk2 = 0;
    obj->unk4 = frames;
    if (frames == 0)
    {
        obj->unk4 = 1;
        blend_fade_step(obj);
    }
}

/* Resets an ObjCallback8's blend: BLDCNT mode 0 and elapsed frames 0, with the total set to 0x10 frames. Used by init_obj_callback_8. */
void obj_callback_8_reset_blend(struct ObjCallback8 *obj)
{
    obj->unk0 = 0;
    obj->unk2 = 0;
    obj->unk4 = 0x10;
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

/* Sets up an ObjCallback8 as a blend callback and starts a fade (mode, frames) on it, see obj_callback_8_start_fade. */
struct ObjCallback8 *init_obj_callback_8_timer(struct ObjCallback8 *obj, u16 mode, u16 frames)
{
    obj->vtable = gAppearCallback8Class;
    obj_callback_8_start_fade(obj, mode, frames);
    return obj;
}

/* Sets the callback class of obj and resets its state (obj_callback_8_reset_blend): counters cleared, unk4 = 0x10. Returns obj. */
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
    return from + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((to - from) * step, steps);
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
    off = (u32)iwram_div - (u32)iwram_sqrt;
    divide = (s32 (*)(s32, s32))gMathRoutines;
    divide = (s32 (*)(s32, s32))((u8 *)divide + off);
    from3 = from * 3;
    first = divide(divide((to * 3 - from3) * step, steps) * step, steps);
    divide2 = (s32 (*)(s32, s32))gMathRoutines;
    divide2 = (s32 (*)(s32, s32))((u8 *)divide2 + off);
    second = divide2(divide2(divide2((from - to) * (step << 1), steps) * step, steps) * step, steps);
    return first + from + second;
}
