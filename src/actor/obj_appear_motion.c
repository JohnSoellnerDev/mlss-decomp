/* The spin of Ludwig and Roy in their shells, and after it a part of a small library that nothing in the game
 * uses: moves of an actor, a list of objects, a sprite with a shadow, fades and interpolation. */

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
#include "actor/actor_inline.h"

extern const struct ObjListClass gNodeListClass;
extern const u8 gShadowSpriteClass[];
extern const u8 gScreenFadeClass[];
extern const u8 gShadowSpriteFrames[];
extern const u8 gShadowSpriteRecordBases[];
extern const u16 gScreenFadeBlendModes[];
extern const s32 gShadowSizes[3][2]; /* the shadow: height limit, record */

struct ListObj;

struct ListObjClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct ListObj *self, u32 flags);
    OBJ_METHOD(void, update, struct ListObj *self);
};

/* An object of the list that node_list_update_all runs */
struct ListObj
{
    struct ObjListNode *prev;
    struct ObjListNode *next;
    u8 filler08[0x40 - 0x08];
    const struct ListObjClass *klass;
};

struct ScreenFade
{
    u16 mode; /* 0-3: the BLDCNT effect, see gScreenFadeBlendModes */
    u16 elapsed; /* frames of the fade done */
    u16 duration; /* frames it takes */
    u8 filler6[0x8 - 0x6];
    const void *vtable;
};

/* An animated picture with a shadow below it. */
struct ShadowSprite
{
    struct ListObj *prev;
    struct ListObj *next;
    struct Sprite *sprite;
    struct Sprite *shadow;
    const u8 *frames; /* per frame: the record within the mode, bit 7 mirrors it */
    const u8 *recordBases; /* first record of each mode */
    void *script; /* never set */
    s8 mode;
    s8 shownMode; /* the mode and frame the sprite shows */
    u16 framePos; /* 8.8 */
    u16 shownFramePos;
    u8 running; /* the script */
    u8 standing; /* it shows mode 0 */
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

/* A puff of dust every 8 frames, on the other side for the way back */
static inline void koopaling_spin_dust(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        if (obj->ground > 0x8000)
        {
            effect_spawn_at(0x27A9, BASE_PX(obj), obj);
        }
        else
        {
            effect_spawn_at(0x27B2, BASE_PX(obj), obj);
        }
        obj->timer = 8;
    }
}

/* The arguments: the speed (0: everything at random), the path (0 to Mario and back, 1 to Luigi and back, 2
 * round both, 3 round the whole field) and whether it goes the other way round. */
u32 koopaling_spin(struct Actor *obj)
{
    s32 *centreX;
    struct ActorPart *first;
    struct ActorPart *second;

    if (obj->work.shellSpin.speed == 0)
    {
        obj->work.shellSpin.speed = 0x200;
        obj->work.shellSpin.path = mt19937_next() & 3;
        obj->work.shellSpin.x = mt19937_next() & 1;
    }
    obj->timer = 0;
    if (obj->work.shellSpin.x != 0)
    {
        obj->work.shellSpin.speed = -obj->work.shellSpin.speed;
    }
    switch (obj->work.shellSpin.path)
    {
    case 0:
    case 1:
        obj->target = &gWorld->slots[obj->work.shellSpin.path + SLOT_MARIO]->body;
        obj->touchFlags.bits.hitOnce = 0;
        obj->touchFlags.bits.skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->timer = 8;
        obj->work.shellSpin.x = obj->baseX;
        obj->work.shellSpin.y = obj->baseY;
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->u.dx = obj->work.shellSpin.speed;
        obj->state = koopaling_spin_there_and_back;
        play_sound(0xDB, -1);
        break;
    case 2:
        obj->touchFlags.bits.hitOnce = 0;
        obj->touchFlags.bits.skipHurt = 0;
        contact_list_add_enemy(obj);
        centreX = &obj->targetX;
        first = gWorld->slots[SLOT_MARIO];
        second = gWorld->slots[SLOT_LUIGI];
        *centreX = (first->body.baseX + second->body.baseX) / 2;
        obj->targetY = (first->body.baseY + second->body.baseY) / 2;
        obj->targetZ = (obj->baseX - obj->targetX) / 0x100;
        obj->timer = 8;
        obj->ground = 0;
        obj->state = koopaling_spin_round_heroes;
        play_sound(0xDB, -1);
        break;
    case 3:
        obj->touchFlags.bits.hitOnce = 0;
        obj->touchFlags.bits.skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->targetX = obj->baseX / 0x100 - 0x54;
        obj->timer = 8;
        obj->ground = 0;
        obj->state = koopaling_spin_round_field;
        play_sound(0xDB, -1);
        break;
    }
    return 1;
}

void koopaling_spin_there_and_back(struct Actor *obj)
{
    s32 lineDx;
    s32 lineDy;

    lineDx = obj->work.shellSpin.x - obj->targetX;
    lineDy = obj->work.shellSpin.y - obj->targetY;
    koopaling_spin_dust(obj);

    obj->posX -= obj->work.shellSpin.speed;
    obj->posY = lineDy * (obj->posX - obj->work.shellSpin.x) / lineDx + obj->work.shellSpin.y;

    if (obj->posX / 0x100 < -0x20)
    {
        contact_list_remove(obj);
        obj->work.shellSpin.speed = -obj->work.shellSpin.speed;
        contact_list_add_enemy(obj);
    }
    else if (obj->posX > obj->work.shellSpin.x)
    {
        contact_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(0xDB);
    }
}

void koopaling_spin_round_heroes(struct Actor *obj)
{
    s32 angle;

    angle = (obj->ground / 0x100) & 0xFF;
    koopaling_spin_dust(obj);
    obj->posX = (gCosineTable[angle] / 0x40) * obj->targetZ + obj->targetX;
    obj->posY = (gSineTable[angle] / 0x40) * 0x10 + obj->targetY;
    obj->ground += obj->work.shellSpin.speed;
    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if ((u32)(obj->ground + 0x10000) > 0x20000)
    {
        contact_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(0xDB);
    }
}

void koopaling_spin_round_field(struct Actor *obj)
{
    s32 angle;

    angle = (obj->ground / 0x100) & 0xFF;
    koopaling_spin_dust(obj);
    obj->posX = (gCosineTable[angle] / 0x40) * obj->targetX + (84 << 8);
    obj->posY = (gSineTable[angle] / 0x40) * 0x20 + (108 << 8);
    obj->ground += obj->work.shellSpin.speed;
    /* the angle left -0x10000 .. 0x10000: a full turn is done */
    if ((u32)(obj->ground + 0x10000) > 0x20000)
    {
        contact_list_remove(obj);
        obj->state = NULL;
        sound_stop_song(0xDB);
    }
}

s32 unused_motion_step(struct Actor *obj)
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

void unused_motion_start(struct Actor *m)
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

u32 unused_fall_step(struct Actor *obj)
{
    obj->arcHeight += obj->dhStep;
    obj->posZ = obj->baseZ + obj->arcHeight;
    if (obj->ground < obj->posZ)
    {
        return 0;
    }
    obj->posZ = obj->ground;
    obj->dhStep = 0;
    return 1;
}

void unused_other_hero_go_home(struct Actor *obj)
{
    struct ActorPart *part;

    part = obj->part;
    if (part->id == PART_ID_MARIO)
    {
        if (part[1].hp != 0)
        {
            actor_walk_home(&part[1].body);
        }
    }
    else if (part[-1].hp != 0)
    {
        actor_walk_home(&part[-1].body);
    }
}

void shadow_sprite_create_sprite(struct ShadowSprite *self, u32 bank, u32 index, u32 with_size, u32 anim,
                                 u32 prio)
{
    struct Sprite *sprite;

    shadow_sprite_release_sprite(self);
    self->mode = anim;
    self->sprite = create_obj_de4(bank, index, with_size, -1, -1, -1, -1);
    sprite_set_anim(self->sprite, anim, -1, NULL, 0);
    sprite_update_cd0(self->sprite);
    sprite = self->sprite;
    sprite->priority.bits.prio3 = prio;
    sprite->priority.bits.prio2 = prio;
    sprite->priority.bits.prio1 = prio;
    sprite->priority.bits.prio0 = prio;
    self->sprite->depth = 0;
}

void shadow_sprite_update_frame(struct ShadowSprite *self)
{
    const u8 *recordBases = self->recordBases;

    if (recordBases != NULL)
    {
        const u8 *frames = self->frames;

        if (frames != NULL &&
            (self->mode != self->shownMode || (self->framePos >> 8) != (self->shownFramePos >> 8)))
        {
            s8 mode = self->mode;

            if (mode <= 3)
            {
                if (mode >= 0)
                {
                    u32 record = 0x7F & frames[self->framePos >> 8];
                    u32 mirror = frames[self->framePos >> 8] >> 7;

                    sprite_set_anim(self->sprite, record + recordBases[mode], 0, self->callback,
                                    self->callbackArg);
                    self->sprite->oam.flip.x = mirror;
                    if (self->mode == 0)
                        self->standing = 1;
                }
            }
            self->shownMode = self->mode;
            self->shownFramePos = self->framePos;
        }
    }
}

void shadow_sprite_place(struct ShadowSprite *self, s32 off_x, s32 off_y)
{
    s32 y;

    self->sprite->x = self->x / 256 - off_x;
    y = self->y + self->z;
    self->sprite->y = y / 256 - off_y;
    if (self->shadow != NULL)
    {
        self->shadow->x = self->sprite->x;
        self->shadow->y = self->sprite->y;
    }
    self->sprite->y += self->height / 256;
    self->sprite->depth = self->baseDepth - (self->z / 256 - 0x400);
}

void node_list_update_all(struct ObjList *head)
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

u32 node_list_count(struct ObjList *list)
{
    return list->count;
}

struct ObjListNode *node_list_tail(struct ObjList *list)
{
    return list->tail;
}

struct ObjListNode *node_list_head(struct ObjList *list)
{
    return list->head;
}

u32 node_list_contains(struct ObjList *list, struct ObjListNode *node)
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

static inline void node_list_unlink(struct ObjList *list, struct ObjListNode *node)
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

void node_list_clear(struct ObjList *list)
{
    struct ObjListNode *node;

    while (list->head != NULL)
    {
        node = list->head;
        if (node_list_contains(list, node))
        {
            node_list_unlink(list, node);
        }
    }
}

void node_list_remove(struct ObjList *list, struct ObjListNode *node)
{
    if (node_list_contains(list, node))
    {
        node_list_unlink(list, node);
    }
}

void node_list_append(struct ObjList *list, struct ObjListNode *node)
{
    if (!node_list_contains(list, node))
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

void node_list_destroy(struct ObjList *obj, u32 flags)
{
    obj->klass = &gNodeListClass;
    node_list_clear(obj);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

void node_list_init(struct ObjList *list)
{
    list->klass = &gNodeListClass;
    list->tail = NULL;
    list->head = NULL;
    list->count = 0;
}

u32 shadow_sprite_is_idle(struct ShadowSprite *self)
{
    if (self->script == NULL)
    {
        return 1;
    }
    if (self->running == 0)
    {
        return 1;
    }
    return 0;
}

/* The higher the sprite, the smaller its shadow. */
void shadow_sprite_update_shadow(struct ShadowSprite *self)
{
    if (self->shadow != NULL)
    {
        s32 zone;

        for (zone = 0; zone < 3; zone++)
        {
            if (self->height < gShadowSizes[zone][0])
            {
                if (self->shadow->anim != gShadowSizes[zone][1])
                    sprite_set_anim(self->shadow, gShadowSizes[zone][1], -1, NULL, 0);
                sprite_update_cd0(self->shadow);
                break;
            }
        }
        if (zone > 2)
            obj_release_slots(self->shadow);
    }
}

u32 shadow_sprite_update(struct ShadowSprite *self)
{
    shadow_sprite_update_frame(self);
    shadow_sprite_update_shadow(self);
    shadow_sprite_place(self, 0, 0);
    return 0;
}

u32 shadow_sprite_update_method(struct ShadowSprite *self)
{
    return shadow_sprite_update(self);
}

u8 shadow_sprite_mode(struct ShadowSprite *self)
{
    return self->mode;
}

void shadow_sprite_set_callback(struct ShadowSprite *self, SpriteCallback callback, s32 callbackArg)
{
    self->callback = callback;
    self->callbackArg = callbackArg;
}

void shadow_sprite_set_mode(struct ShadowSprite *self, u8 value)
{
    self->mode = value;
}

u32 shadow_sprite_screen_y(struct ShadowSprite *self)
{
    return self->y + self->z;
}

u32 shadow_sprite_z(struct ShadowSprite *self)
{
    return self->z;
}

u32 shadow_sprite_y(struct ShadowSprite *self)
{
    return self->y;
}

u32 shadow_sprite_x(struct ShadowSprite *self)
{
    return self->x;
}

void shadow_sprite_get_pos(struct ShadowSprite *self, u32 *out)
{
    out[0] = self->x;
    out[1] = self->y;
    out[2] = self->z;
}

void shadow_sprite_set_pos(struct ShadowSprite *self, u32 x, u32 y, u32 z)
{
    self->x = x;
    self->y = y;
    self->z = z;
}

u16 shadow_sprite_frame_pos(struct ShadowSprite *self)
{
    return self->framePos;
}

u32 shadow_sprite_frame(struct ShadowSprite *self)
{
    return self->framePos >> 8;
}

void shadow_sprite_set_frame_pos(struct ShadowSprite *self, u16 value)
{
    self->framePos = value;
}

void shadow_sprite_set_frame(struct ShadowSprite *self, u32 value)
{
    self->framePos = value << 8;
}

void shadow_sprite_set_frames(struct ShadowSprite *self, const u8 *frames)
{
    self->frames = frames;
}

void shadow_sprite_set_record_bases(struct ShadowSprite *self, const u8 *recordBases)
{
    self->recordBases = recordBases;
}

void shadow_sprite_release_shadow(struct ShadowSprite *self)
{
    if (self->shadow != NULL)
    {
        release_obj_131c(self->shadow);
        self->shadow = NULL;
    }
}

void shadow_sprite_release_sprite(struct ShadowSprite *self)
{
    if (self->sprite != NULL)
    {
        release_obj_131c(self->sprite);
        self->sprite = NULL;
    }
}

void shadow_sprite_create_shadow(struct ShadowSprite *self, u32 bank, u32 index, u32 withSize, u32 recordId,
                                 u32 flags)
{
    shadow_sprite_release_shadow(self);
    self->shadow = create_obj_de4(bank, index, withSize, -1, -1, -1, -1);
    sprite_set_anim(self->shadow, recordId, -1, NULL, 0);
    sprite_update_cd0(self->shadow);
    self->shadow->priority.bits.prio0 = flags & 3;
    self->shadow->depth = 0xFFFF;
}

void shadow_sprite_clear(struct ShadowSprite *self)
{
    self->prev = NULL;
    self->next = NULL;
    self->sprite = NULL;
    self->shadow = NULL;
    self->frames = gShadowSpriteFrames;
    self->recordBases = gShadowSpriteRecordBases;
    self->script = NULL;
    self->shownFramePos = 0;
    self->framePos = 0;
    self->shownMode = -1;
    self->mode = -1;
    self->baseDepth = 0;
    self->x = 0;
    self->y = 0;
    self->z = 0;
    self->height = 0;
    self->running = 0;
    self->standing = 0;
}

void shadow_sprite_destroy(struct ShadowSprite *self, u32 flags)
{
    self->vtable = gShadowSpriteClass;
    shadow_sprite_release_sprite(self);
    shadow_sprite_release_shadow(self);
    if (flags & 1)
    {
        heap_free_b(self);
    }
}

struct ShadowSprite *shadow_sprite_init_with_sprite(struct ShadowSprite *self, u32 bank, u32 index,
                                                    u32 with_size, u32 anim, u32 prio)
{
    self->vtable = gShadowSpriteClass;
    shadow_sprite_clear(self);
    shadow_sprite_create_sprite(self, bank, index, with_size, anim, prio);
    return self;
}

struct ShadowSprite *shadow_sprite_init(struct ShadowSprite *self)
{
    self->vtable = gShadowSpriteClass;
    shadow_sprite_clear(self);
    return self;
}

/* Returns 1 once the fade is over. */
s8 screen_fade_step(struct ScreenFade *obj)
{
    u16 level;

    level = 0x10;
    if (screen_fade_is_done(obj) != 0)
    {
        return 1;
    }
    obj->elapsed++;
    switch (obj->mode)
    {
    case 0:
    case 2:
        level = lerp_steps(0x10, 0, obj->duration, obj->elapsed);
        break;
    case 1:
    case 3:
        level = lerp_steps(0, 0x10, obj->duration, obj->elapsed);
        break;
    }
    REG_BLDCNT = gScreenFadeBlendModes[obj->mode];
    REG_BLDY = level;
    return screen_fade_is_done(obj);
}

s8 screen_fade_is_done(struct ScreenFade *obj)
{
    if (obj->elapsed >= obj->duration)
    {
        return 1;
    }
    return 0;
}

void screen_fade_start(struct ScreenFade *obj, u16 mode, u16 frames)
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
        screen_fade_step(obj);
    }
}

void screen_fade_reset(struct ScreenFade *obj)
{
    obj->mode = 0;
    obj->elapsed = 0;
    obj->duration = 0x10;
}

void screen_fade_destroy(struct ScreenFade *obj, u32 flags)
{
    obj->vtable = gScreenFadeClass;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

struct ScreenFade *screen_fade_init_started(struct ScreenFade *obj, u16 mode, u16 frames)
{
    obj->vtable = gScreenFadeClass;
    screen_fade_start(obj, mode, frames);
    return obj;
}

struct ScreenFade *screen_fade_init(struct ScreenFade *obj)
{
    obj->vtable = gScreenFadeClass;
    screen_fade_reset(obj);
    return obj;
}

s32 lerp_steps(s32 from, s32 to, s32 steps, s32 step)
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

/* from + (to - from) * (3t^2 - 2t^3) with t = step / steps */
s32 smoothstep_steps(s32 from, s32 to, s32 steps, s32 step)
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
