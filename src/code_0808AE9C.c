#include "global.h"
#include "ram_routines.h"

struct Pose
{
    u8 filler0[0x11];
    u8 turn;
    u8 unk12_0 : 1;
    u8 mode : 2;
    u8 visible : 1;
    u8 hold : 1;
    u8 unk12_5 : 3;
};

struct Part
{
    u8 filler0[0xD8];
    s32 x;
    s32 y;
    s32 h;
};

// The template record starts 8 bytes into the data record and has the layout of an actor.
struct Template
{
    u8 filler0[0x2C];
    struct Actor *owner;
    u8 filler30[0x6C - 0x30];
    const u8 *anim;
};

struct Data
{
    u8 filler0[0x7F];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
    u8 filler80[0x8C - 0x80];
    s32 spawnX;
    s32 spawnY;
    s32 spawnH;
    u8 filler98[0xB4 - 0x98];
    u16 mark;
    s16 dirX;
    s16 dirY;
    u8 fillerBA[0xD8 - 0xBA];
    s32 x;
    s32 y;
    s32 h;
    u8 fillerE4[0xEC - 0xE4];
    s16 partNo;
};

struct Flags79Bits
{
    u8 unk0 : 5;
    u8 rebuild : 1;
    u8 unk6 : 2;
};

struct Flags79Bit0
{
    u8 bit0 : 1;
    u8 unk1 : 7;
};

struct ActionBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct Lo3Bits
{
    u8 lo3 : 3;
    u8 hi5 : 5;
};

struct Counter
{
    u8 filler0[0x7];
    u8 cnt : 5;
    u8 unk7_5 : 3;
};

// The sprite node an actor draws with (sprite_node_take).
struct Oam
{
    struct Oam *next;
    struct Pose *pose;
    void **link;
    u8 index : 5;
    u8 unkC_5 : 3;
};

struct AffineSet
{
    u8 filler0[0x6];
    volatile u16 pa;
    u8 filler8[0xE - 0x8];
    volatile u16 pb;
    u8 filler10[0x16 - 0x10];
    volatile u16 pc;
    u8 filler18[0x1E - 0x18];
    volatile u16 pd;
};

struct AffineFlags
{
    u8 unk0 : 3;
    u8 bank : 1;
    u8 unk4 : 4;
};

struct Actor
{
    u8 filler0[0x04];
    struct Oam *oam;
    struct Pose *pose;
    void **nodes;
    s32 x;
    s32 y;
    s32 h;
    u8 filler1C[0x28 - 0x1C];
    struct Data *data;
    struct Actor *owner;
    struct Actor *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct Actor *);
    u8 filler50[0x6C - 0x50];
    const u8 *anim;
    u8 filler70[0x74 - 0x70];
    u8 listSlot;
    u8 unk75;
    u8 action;
    u8 flags77;
    u8 flags78;
    u8 flags79;
    u16 motionStart;
    u16 motionSpeed;
    u8 filler7E[0x84 - 0x7E];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 speed;
    s32 mode;
    s32 timer;
    s32 paramA0;
    s32 paramA4;
    s32 buttons;
    u16 step;
    u16 dx;
    s16 dy;
    u16 dh;
};

// A point of the actor's path; the actor's own position (nodes, x, y, h) is the first one.
struct PathNode
{
    struct PathNode *next;
    s32 x;
    s32 y;
    s32 h;
};

struct ObjFlags77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Flags78Bits
{
    u8 low5 : 5;
    u8 kind : 3;
};

extern u8 gSys[];

// The rotation entry of the object's sprite: sys flag bit 3 selects the bank, the OAM index the entry.
static inline struct AffineSet *oam_affine_group_of(struct Actor *obj)
{
    u32 bank = ((u32)gSys[0x888] << 28) >> 31;
    u32 off;
    bank <<= 10;
    off = (obj->oam->index << 5) + (u32)(gSys + 0x80);
    return (struct AffineSet *)(bank + off);
}

// A spawned part takes over bits 5 and 6 of the template flags.
static inline void copy_template_flags(struct Actor *part, struct Data *data)
{
    ((struct ObjFlags77 *)part)->bit6 = data->bit6;
    ((struct ObjFlags77 *)part)->bit5 = data->bit5;
}

// How far (in pixels) a jumping part lands past its owner, by its mode.
static inline s32 part_jump_overshoot(struct Actor *obj)
{
    s32 off;

    switch (obj->mode)
    {
    case 0:
        off = 0;
        break;
    case 1:
        off = 0;
        break;
    case 2:
        off = 0x1A;
        break;
    case 3:
        off = 0x1E;
        break;
    }
    return off;
}

void start_motion(struct Actor *obj);
void sub_0808C7C8(struct Actor *obj);
void set_slot_value(u32 id, s32 value);
void sprite_set_action(struct Actor *obj, u32 action, u32 part, u32 extra);
void wait_then_set_action(struct Actor *obj);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct Actor *owner);
void sound_stop_song(u32 id);
void obj_release(struct Actor *obj);
void wait_then_start_motion(struct Actor *obj);
s32 travel_aim_at_target(struct Actor *obj);
struct Actor *obj_spawn(struct Data *data, u32 kind, s32 x, s32 y, s32 h, s32 a, s32 b);
void obj_list_push_arg(struct Actor *obj, u32 arg);
void wait_then_remove_part(struct Actor *obj);
void settle_aim_then_finish(struct Actor *obj);
void settle_aim_then_remove(struct Actor *obj);
void pose_update_if_visible_e(struct Actor *obj);
void *sprite_node_alloc(s32 x, s32 y, s32 h);
void walk_then_spawn_home(struct Actor *obj);
void place_effect_and_remove(struct Actor *obj);
void pose_update_if_visible_b(struct Actor *obj);
void part_landing_step(struct Actor *obj);
void pose_update_if_visible_c(struct Actor *obj);
void pose_update_if_visible_d(struct Actor *obj);
extern u8 *gWorld;
void sprite_node_take_link(struct Actor *obj);
void arrive_when_timer_done(struct Actor *obj);
void jump_arc_step(struct Actor *obj);
void pose_update_if_visible_a(struct Actor *obj);

// Once the current animation has ended: switch to action 5, play sound 0x85 and launch a shot
// (object 0x4068, with effect 0xC52) from just in front of the actor toward a fixed point near
// the owner's target position (32 px behind, 4 px up in y, 16 px higher). The shot bursts into an
// effect when it arrives (place_effect_and_remove).
void spawn_child_4068_sprite(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *owner;
    s32 pixelX;
    s32 pixelY;
    s32 pixelH;

    if (obj->pose->visible)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = pose_update_if_visible_e;
        set_slot_value(0x85, -1);

        // Positions are 24.8 fixed point; spawning works in whole pixels.
        pixelX = obj->x / 0x100;
        pixelY = obj->y / 0x100;
        pixelH = obj->h / 0x100;
        owner = obj->owner;
        shot = obj_spawn(obj->data, 0x4068, pixelX - 12, pixelY, pixelH + 50, 1, 1);
        effect_spawn_at(0xC52, pixelX, pixelY, pixelH, obj);
        obj->child = shot;

        shot->listSlot = 0xFF;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        shot->timer = obj->timer;
        shot->paramA0 = obj->paramA0;
        shot->paramA4 = obj->paramA4;
        shot->buttons = obj->buttons;
        shot->step = 0;

        shot->targetX = owner->data->x - 0x2000;
        shot->targetY = owner->data->y - 0x400;
        shot->targetH = owner->data->h + 0x1000;
        ((struct Flags79Bits *)&shot->flags79)->rebuild = 1;
        shot->motionSpeed = 0x400;
        shot->motionStart = 0;
        start_motion(shot);

        shot->anim = obj->anim;
        obj_list_push_arg(shot, 0);
        shot->state = place_effect_and_remove;
    }
}

// Once the current animation has ended: switch to action 9, play sound 0x85 and launch a shot
// (object 0x4068, with effect 0xC52) from just in front of the actor toward a fixed point near
// the owner's target position (32 px behind, 4 px down in y, 18 px higher). The shot bursts into an
// effect when it arrives (place_effect_and_remove).
void spawn_child_4068_sprite_b(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *owner;
    s32 pixelX;
    s32 pixelY;
    s32 pixelH;

    if (obj->pose->visible)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->state = pose_update_if_visible_d;
        set_slot_value(0x85, -1);

        // Positions are 24.8 fixed point; spawning works in whole pixels.
        pixelX = obj->x / 0x100;
        pixelY = obj->y / 0x100;
        pixelH = obj->h / 0x100;
        owner = obj->owner;
        shot = obj_spawn(obj->data, 0x4068, pixelX - 10, pixelY, pixelH + 40, 1, 1);
        effect_spawn_at(0xC52, pixelX, pixelY, pixelH, obj);
        obj->child = shot;

        shot->listSlot = 0xFF;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        shot->timer = obj->timer;
        shot->paramA0 = obj->paramA0;
        shot->paramA4 = obj->paramA4;
        shot->buttons = obj->buttons;
        shot->step = 0;

        shot->targetX = owner->data->x - 0x2000;
        shot->targetY = owner->data->y + 0x400;
        shot->targetH = owner->data->h + 0x1200;
        ((struct Flags79Bits *)&shot->flags79)->rebuild = 1;
        shot->motionSpeed = 0x400;
        shot->motionStart = 0;
        start_motion(shot);

        shot->anim = obj->anim;
        obj_list_push_arg(shot, 0);
        shot->state = place_effect_and_remove;
    }
}

// Once the current animation has ended: switch to action 5, play sound 0x85 and launch a shot
// (object 0x4068, with effect 0xC59) from just in front of the actor toward the owner's target
// position, offset by (timer, paramA0, paramA4) pixels. The shot bursts into an effect when it
// arrives (place_effect_and_remove).
void spawn_child_4068_sprite_c(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *owner;
    s32 pixelX;
    s32 pixelY;
    s32 pixelH;

    if (obj->pose->visible)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = pose_update_if_visible_c;
        set_slot_value(0x85, -1);

        // Positions are 24.8 fixed point; spawning works in whole pixels.
        pixelX = obj->x / 0x100;
        pixelY = obj->y / 0x100;
        pixelH = obj->h / 0x100;
        owner = obj->owner;
        shot = obj_spawn(obj->data, 0x4068, pixelX - 12, pixelY, pixelH + 50, 1, 1);
        effect_spawn_at(0xC59, pixelX, pixelY, pixelH, obj);
        obj->child = shot;

        shot->listSlot = 0xFF;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        shot->timer = obj->timer;
        shot->paramA0 = obj->paramA0;
        shot->paramA4 = obj->paramA4;
        shot->buttons = obj->buttons;
        shot->step = 0;

        // Fly to the owner's target, offset by the pixel offsets kept in timer/paramA0/paramA4.
        shot->targetX = owner->data->x + (obj->timer << 8);
        shot->targetY = owner->data->y + (obj->paramA0 << 8);
        shot->targetH = owner->data->h + (obj->paramA4 << 8);
        ((struct Flags79Bits *)&shot->flags79)->rebuild = 1;
        shot->motionSpeed = 0x300;
        shot->motionStart = 0;
        start_motion(shot);

        shot->anim = obj->anim;
        obj_list_push_arg(shot, 0);
        shot->state = place_effect_and_remove;
    }
}

// Once the current animation has ended: switch to action 9, play sound 0x85 and launch a shot
// (object 0x4068) from just in front of the actor toward the owner's target position, offset by
// (timer, paramA0, paramA4) pixels. The shot inherits the actor's flags77 bits 5 and 6 and bursts
// into an effect when it arrives (place_effect_and_remove).
void spawn_child_4068_sprite_d(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *owner;
    s32 pixelX;
    s32 pixelY;
    s32 pixelH;

    if (obj->pose->visible)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->state = pose_update_if_visible_b;
        set_slot_value(0x85, -1);

        // Positions are 24.8 fixed point; spawning works in whole pixels.
        pixelX = obj->x / 0x100;
        pixelY = obj->y / 0x100;
        pixelH = obj->h / 0x100;
        owner = obj->owner;
        shot = obj_spawn(obj->data, 0x4068, pixelX - 10, pixelY, pixelH + 22, 1, 1);
        effect_spawn_at(0xC59, pixelX, pixelY, pixelH, obj);
        obj->child = shot;

        shot->listSlot = 0xFF;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        shot->timer = obj->timer;
        shot->paramA0 = obj->paramA0;
        shot->paramA4 = obj->paramA4;
        shot->buttons = obj->buttons;
        shot->step = 0;

        // Fly to the owner's target, offset by the pixel offsets kept in timer/paramA0/paramA4.
        shot->targetX = owner->data->x + (obj->timer << 8);
        shot->targetY = owner->data->y + (obj->paramA0 << 8);
        shot->targetH = owner->data->h + (obj->paramA4 << 8);
        ((struct Flags79Bits *)&shot->flags79)->rebuild = 1;
        shot->motionSpeed = 0x300;
        shot->motionStart = 0;
        start_motion(shot);

        shot->anim = obj->anim;
        obj_list_push_arg(shot, 0);
        ((struct ObjFlags77 *)shot)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
        ((struct ObjFlags77 *)shot)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
        shot->state = place_effect_and_remove;
    }
}

void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
/* Aims a traveller at its target: sets its affine rotation to the direction from the target to the
   traveller (the template's dx/dy hold the same cos and sin), then lays its path nodes on the straight
   line between them: at (2i - 1) / 26 of the way when it has a child to aim at, otherwise spaced at
   the template's pace (speed, from obj->dx). Returns the length of the path. */
s32 travel_aim_at_target(struct Actor *obj)
{
    struct Actor *tmpl;
    struct PathNode *node;
    s32 fromX;
    s32 fromY;
    s32 fromH;
    s32 toX;
    s32 toY;
    s32 toH;
    s32 dx;
    s32 dy;
    s32 len;
    s32 cosScaled;
    s32 sinScaled;
    struct AffineSet *affine;
    s32 pathLength;
    s32 startX;
    s32 startY;
    s32 startH;
    s32 odd;

    tmpl = (struct Actor *)((u8 *)obj->data + 8);
    fromX = obj->targetX / 0x100;
    fromY = obj->targetY / 0x100;
    fromH = obj->targetH / 0x100;
    if (obj->child != NULL)
    {
        toX = obj->child->baseX / 0x100;
        toY = obj->child->baseY / 0x100;
        toH = obj->child->baseH / 0x100;
    }
    else
    {
        toX = obj->data->spawnX / 0x100;
        toY = obj->data->spawnY / 0x100;
        toH = obj->data->spawnH / 0x100;
    }
    offset_three_words_camera(&fromX, &fromY, &fromH, 0);
    offset_three_words_camera(&toX, &toY, &toH, 0);
    dx = fromX - toX;
    dy = fromY - toY;
    len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx << 8, len);
    sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy << 8, len);
    tmpl->dx = cosScaled;
    tmpl->dy = sinScaled;
    affine = oam_affine_group_of(obj);
    affine->pa = cosScaled;
    affine->pb = sinScaled;
    affine->pc = -sinScaled;
    affine->pd = cosScaled;

    startX = obj->targetX;
    startY = obj->targetY;
    startH = obj->targetH;
    if (obj->child != NULL)
    {
        s32 endX = obj->child->baseX;
        s32 endY = obj->child->baseY;
        s32 endH = obj->child->baseH;
        s32 ofsX = endX - startX;
        s32 ofsY = endY - startY;
        s32 ofsH = endH - startH;

        for (node = (struct PathNode *)&obj->nodes, odd = 1; node != NULL; node = node->next, odd += 2)
        {
            node->x = startX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsX * odd, 0x1A);
            node->y = startY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsY * odd, 0x1A);
            node->h = startH + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(ofsH * odd, 0x1A);
        }
    }
    else
    {
        s32 endX = tmpl->targetX;
        s32 endY = tmpl->targetY;
        s32 endH = tmpl->targetH;
        s32 stepX = (endX - startX) / 8;
        s32 stepY = (endY - startY) / 8;
        s32 stepH = (endH - startH) / 8;
        s32 dist;
        s32 speed;

        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(stepX * stepX + stepY * stepY + stepH * stepH);
        pathLength = dist << 3;
        speed = (s16)obj->dx;
        stepX *= speed;
        stepY *= speed;
        stepH *= speed;
        dist *= 13;
        for (node = (struct PathNode *)&obj->nodes, odd = 1; node != NULL; node = node->next, odd += 2)
        {
            node->x = startX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(stepX * odd, dist);
            node->y = startY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(stepY * odd, dist);
            node->h = startH + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(stepH * odd, dist);
        }
    }
    return pathLength;
}

void travel_then_spawn_home(struct Actor *obj);
/*
 * Counts the object's step down each frame. When it runs out, spawns a traveler actor at this object's
 * spot, hands it the owner's links and parameters, links it to 11 new nodes and sends it to the owner's
 * position. The object then waits 6 frames and turns off the two slots 0x5C and 0x5E.
 */
void wait_then_spawn_traveler(struct Actor *obj)
{
    u16 *stepLeft;
    u16 stepBefore;
    struct Actor *traveler;
    struct Data *ownerData;
    void **node;
    void **link;
    u16 *timer;
    s32 *targetX;
    s32 *targetY;
    s32 *targetH;
    s32 i;

    stepLeft = &obj->step;
    stepBefore = *stepLeft;
    *stepLeft = stepBefore - 1;
    if ((s16)stepBefore <= 0)
    {
        traveler = obj_spawn(obj->data, 0x4066, (obj->x / 0x100) - 0xA, obj->y / 0x100, (obj->h / 0x100) + 0x18, ((u32)obj->pose->turn << 25) >> 31, 1);
        obj->child = traveler;
        traveler->dx = 0;
        ((struct Flags79Bit0 *)&traveler->flags79)->bit0 = 1;
        traveler->targetX = traveler->baseX;
        traveler->targetY = traveler->baseY;
        traveler->targetH = traveler->baseH;
        traveler->listSlot = 0;
        ((struct ActionBits *)&traveler->action)->mode = 3;
        traveler->owner = obj->owner;
        traveler->timer = obj->timer;
        traveler->paramA0 = obj->paramA0;
        traveler->paramA4 = obj->paramA4;
        traveler->buttons = obj->buttons;
        sprite_node_take_link(traveler);
        traveler->oam->index = ((struct Counter *)gWorld)->cnt--;

        timer = &obj->step;
        targetX = &obj->targetX;
        targetY = &obj->targetY;
        targetH = &obj->targetH;

        link = (void **)&traveler->nodes;
        for (i = 0; i < 11; i++)
        {
            node = sprite_node_alloc(traveler->x, traveler->y, traveler->h);
            *link = node;
            link = node;
        }
        *link = 0;
        traveler->state = travel_then_spawn_home;

        ownerData = obj->owner->data;
        *targetX = ownerData->x;
        *targetY = ownerData->y;
        *targetH = ownerData->h;
        sprite_set_action(obj, 6, 0, 0);
        obj->state = arrive_when_timer_done;
        *timer = 6;
        set_slot_value(0x5C, -1);
        set_slot_value(0x5E, -1);
    }
}

// Moves the traveler along its path to the target (travel_aim_at_target), timer / 2 px a frame
// (dx counts the distance). Once it has covered the path, spawns a copy of its data's template
// (kind 0x4066, action 1) at the data's spawn point, which waits 6 frames and is removed
// (wait_then_remove_part); the traveler itself shrinks away over 0x10 frames (settle_aim_then_finish).
void travel_then_spawn_home(struct Actor *obj)
{
    struct Data *data;
    struct Template *template;
    struct Actor *spawned;
    s32 pathLength;
    u16 *distance;

    distance = &obj->dx;
    *distance = (obj->timer << 7) + *distance;
    pathLength = travel_aim_at_target(obj);
    if (((s16)*distance << 1) >= pathLength)
    {
        data = obj->data;
        template = (struct Template *)((u8 *)data + 8);
        spawned = obj_spawn(data, 0x4066, data->spawnX / 0x100, data->spawnY / 0x100, data->spawnH / 0x100, 0, 1);
        sprite_set_action(spawned, 1, 0, 0);
        spawned->listSlot = 0xFF;
        ((struct Flags79Bit0 *)&spawned->flags79)->bit0 = 1;
        ((struct ActionBits *)&spawned->action)->mode = 3;
        spawned->owner = template->owner;
        spawned->anim = template->anim;
        obj_list_push_arg(spawned, 0);
        copy_template_flags(spawned, data);
        spawned->pose->mode = 0;
        spawned->state = wait_then_remove_part;
        spawned->step = 6;
        obj->child = spawned;
        obj->step = 0x10;
        obj->state = settle_aim_then_finish;
    }
}

// The traveler's last state: keeps it on its path (travel_aim_at_target) while it shrinks away,
// its affine matrix the data's direction (dirX, dirY) rotation scaled by 18 / step as step counts
// down from 0x10. At step 1 it clears data->mark, stops sound 0x5E and removes itself.
void settle_aim_then_finish(struct Actor *obj)
{
    u16 *step;
    s32 cosScaled;
    s32 sinScaled;
    struct AffineSet *group;

    travel_aim_at_target(obj);
    step = &obj->step;
    *step = *step - 1;
    if ((s16)*step <= 0x12)
    {
        cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->data->dirX * 18, (s16)*step);
        sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->data->dirY * 18, (s16)*step);
        group = oam_affine_group_of(obj);
        group->pa = cosScaled;
        group->pb = sinScaled;
        group->pc = -sinScaled;
        group->pd = cosScaled;
        if ((s16)*step == 1)
        {
            obj->data->mark = 0;
            sound_stop_song(0x5E);
            obj_release(obj);
        }
    }
}

struct Oam *sprite_node_take(void);
s32 move_step(s16 *outX, s16 *outY, s16 *outH, s32 dx, s32 dy, s32 dh, s32 speed);
void start_action5_if_idle(struct Actor *obj);
/* Counts the wait in obj->step down. When it runs out, spawns the walker next to the owner (on
   the side of its pose's turn), gives it its pose, nodes and parameters, and aims obj at the
   owner's position offset by a fixed step, mirrored for the second of the owner's two data
   records. Then obj starts action 4 and sets the two slots it waited for. */
void wait_then_spawn_walker(struct Actor *obj)
{
    u16 *counter;
    u16 before;
    struct Actor *walker;
    struct Oam *head;
    void **node;
    void **link;
    struct Data *firstData;
    struct Data *secondData;
    struct Data *ownerData;
    s16 offsetX;
    s16 offsetY;
    s16 offsetH;
    s32 dx;
    s32 dy;
    s32 dh;
    s32 i;

    counter = &obj->step;
    before = *counter;
    *counter = before - 1;
    if ((s16)before <= 0)
    {
        walker = obj_spawn(obj->data, 0x4066, (obj->x / 0x100) - 0xA, obj->y / 0x100, (obj->h / 0x100) + 0x18, ((u32)obj->pose->turn << 25) >> 31, 1);
        obj->child = walker;
        walker->dx = 0;
        ((struct Flags79Bit0 *)&walker->flags79)->bit0 = 1;
        walker->targetX = walker->baseX;
        walker->targetY = walker->baseY;
        walker->targetH = walker->baseH;
        walker->listSlot = 0;
        ((struct ActionBits *)&walker->action)->mode = 3;
        walker->owner = obj->owner;
        walker->timer = obj->timer;
        walker->paramA0 = obj->paramA0;
        walker->paramA4 = obj->paramA4;
        walker->buttons = obj->buttons;
        link = (void **)&walker->nodes;
        head = sprite_node_take();
        walker->oam = head;
        head->pose = walker->pose;
        head->link = link;
        head->index = ((struct Counter *)gWorld)->cnt--;

        link = (void **)&walker->nodes;
        for (i = 0; i < 11; i++)
        {
            node = sprite_node_alloc(walker->x, walker->y, walker->h);
            *link = node;
            link = node;
        }
        *link = 0;
        walker->state = walk_then_spawn_home;

        firstData = obj->owner->data;
        if (firstData->partNo == -2)
            firstData = (struct Data *)((u8 *)firstData - 0x130);
        secondData = (struct Data *)((u8 *)firstData + 0x130);
        dx = 0xE;
        dy = -0x20;
        dh = 0;
        move_step(&offsetX, &offsetY, &offsetH, dx, dy, dh, 0x2000);
        if (obj->owner->data == secondData)
        {
            offsetX = -offsetX;
            offsetY = -offsetY;
            offsetH = -offsetH;
        }
        ownerData = obj->owner->data;
        obj->targetX = ownerData->x + offsetX;
        obj->targetY = ownerData->y + offsetY;
        obj->targetH = ownerData->h + offsetH;
        sprite_set_action(obj, 4, 0, 0);
        obj->step = 1;
        obj->state = start_action5_if_idle;
        set_slot_value(0x5C, -1);
        set_slot_value(0x5E, -1);
    }
}

// Walks the object 3 px a frame (dx counts the distance) along its path to the target
// (travel_aim_at_target). Once it has covered the path, spawns a copy of its data's template
// (kind 0x4066, action 1) at the data's spawn point, which waits 60 frames and then moves to the
// partner (wait_then_start_motion); the walker itself shrinks away (settle_aim_then_remove).
void walk_then_spawn_home(struct Actor *obj)
{
    struct Data *data;
    struct Template *template;
    struct Actor *spawned;
    s32 pathLength;

    obj->dx += 0x300;
    pathLength = travel_aim_at_target(obj);
    if (((s16)obj->dx << 1) < pathLength)
        return;
    data = obj->data;
    template = (struct Template *)((u8 *)data + 8);
    spawned = obj_spawn(data, 0x4066, data->spawnX / 0x100, data->spawnY / 0x100, data->spawnH / 0x100, 0, 1);
    sprite_set_action(spawned, 1, 0, 0);
    spawned->pose->mode = 0;
    spawned->listSlot = 0xFF;
    spawned->owner = template->owner;
    ((struct Flags79Bit0 *)&spawned->flags79)->bit0 = 1;
    spawned->anim = template->anim;
    obj_list_push_arg(spawned, 0);
    copy_template_flags(spawned, data);
    spawned->step = 60;
    spawned->state = wait_then_start_motion;
    obj->child = spawned;
    obj->step = 0;
    obj->state = settle_aim_then_remove;
}

// The walker's last state (after walk_then_spawn_home): keeps it on its path (travel_aim_at_target).
// While step is non-zero (walk_then_spawn_home leaves it at 0 until it is set) it counts step down and
// shrinks away, its affine matrix the data's direction (dirX, dirY) rotation scaled by 16 / step.
// At step 1 it stops sound 0x5E, clears data->mark and removes the object it spawned and itself.
void settle_aim_then_remove(struct Actor *obj)
{
    u16 *step;
    u16 before;
    s32 cosScaled;
    s32 sinScaled;
    struct AffineSet *group;

    travel_aim_at_target(obj);
    step = &obj->step;
    before = *step;
    if (*(s16 *)step != 0)
    {
        *step = before - 1;
        cosScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->data->dirX << 4, (s16)*step);
        sinScaled = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(obj->data->dirY << 4, (s16)*step);
        group = oam_affine_group_of(obj);
        group->pa = cosScaled;
        group->pb = sinScaled;
        group->pc = -sinScaled;
        group->pd = cosScaled;
        if ((s16)*step <= 1)
        {
            sound_stop_song(0x5E);
            obj->data->mark = 0;
            obj_release(obj->child);
            obj_release(obj);
        }
    }
}

/* Counts the object's wait (step) down. Once it has run out, aims the object at its owner's part entry (the
   entry 0x130 bytes after the owner's data, or 0x130 before it when partNo is -2), starts the motion at speed
   0x100 and hands over to sub_0808C7C8. */
void wait_then_start_motion(struct Actor *obj)
{
    u16 frames = obj->step;

    obj->step = frames - 1;
    if ((s16)frames <= 0)
    {
        struct Part *entry;
        if (obj->owner->data->partNo == -2)
            entry = (struct Part *)((u8 *)obj->owner->data - 0x130);
        else
            entry = (struct Part *)((u8 *)obj->owner->data + 0x130);
        obj->targetX = entry->x;
        obj->targetY = entry->y;
        obj->targetH = entry->h;
        ((struct Flags79Bits *)&obj->flags79)->rebuild = 1;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = sub_0808C7C8;
    }
}

/* Sets slot 0xAF to -1 and plays the action for the object's mode (action 7 for modes 1 and 3, action 3 for modes 0 and 2),
   clears the pose's mode, and waits 24 frames in wait_then_set_action before the next action. */
void set_action_by_mode(struct Actor *obj)
{
    u16 wait;

    set_slot_value(0xAF, -1);
    switch (obj->mode)
    {
    case 1:
        sprite_set_action(obj, 7, 0, 0);
        break;
    case 0:
    case 2:
        sprite_set_action(obj, 3, 0, 0);
        break;
    case 3:
        sprite_set_action(obj, 7, 0, 0);
        break;
    }
    obj->pose->mode = 0;
    switch (obj->mode)
    {
    case 1:
        wait = 0x18;
        break;
    case 0:
    case 2:
        wait = 0x18;
        break;
    case 3:
        wait = 0x18;
        break;
    }
    obj->step = wait;
    obj->state = wait_then_set_action;
}

void part_jump_setup(struct Actor *obj);
/* Once the actor's pose is visible: plays its action for its mode, then spawns part 0x405D to the actor's
 * left (offsets depend on the mode), hands it the actor's parameters and starts its jump. */
void spawn_part_by_mode(struct Actor *obj)
{
    s32 nearXOff = 0x1B;
    s32 xOff;
    s32 yOff;
    s32 x;
    s32 y;
    struct Actor *part;
    struct Actor *owner;

    if (obj->pose->visible)
    {
        switch (obj->mode)
        {
        case 1:
            sprite_set_action(obj, 9, 0, 0);
            break;
        case 0:
        case 2:
            sprite_set_action(obj, 5, 0, 0);
            break;
        case 3:
            sprite_set_action(obj, 9, 0, 0);
            break;
        }
        obj->state = pose_update_if_visible_a;
        set_slot_value(0x11A, -1);
        owner = obj->owner;
        switch (obj->mode)
        {
        case 1:
            xOff = nearXOff;
            break;
        case 0:
        case 2:
            xOff = 0x35;
            break;
        case 3:
            xOff = 0x1B;
            break;
        }
        x = (obj->x / 0x100) - xOff;
        switch (obj->mode)
        {
        case 1:
            yOff = -5;
            break;
        case 0:
        case 2:
            yOff = -9;
            break;
        case 3:
            yOff = -5;
            break;
        }
        y = (obj->y / 0x100) + yOff;
        part = obj_spawn(obj->data, 0x405D, x, y, obj->h / 0x100, 1, 1);
        obj->child = part;
        part->listSlot = 0xFF;
        ((struct Flags78Bits *)&part->flags78)->kind = 1;
        part->timer = obj->timer;
        part->paramA0 = obj->paramA0;
        part->paramA4 = obj->paramA4;
        part->buttons = obj->buttons;
        part->anim = obj->anim;
        part->mode = obj->mode;
        part->owner = owner;
        part_jump_setup(part);
    }
}

u32 jump_velocity(s16 *dx, s16 *dy, s16 *dh, s32 dX, s32 dY, s32 dH, s32 a, s32 b, s32 c, s32 d);
/*
 * Starts a part's jump toward its owner's position. The landing point is pulled out along the way
 * by the overshoot, the peak height depends on the mode (0x14 for modes 0-1, 0x37 for 2-3, in 8.8),
 * and the gravity is 0x400 or 0x600 with a scale of 1. The jump speed comes from jump_velocity,
 * and the object then runs jump_arc_step.
 */
void part_jump_setup(struct Actor *obj)
{
    struct Actor *owner = obj->owner;
    struct Data *data = owner->data;
    s32 dx = (data->x - obj->baseX) / 4;
    s32 dy = (data->y - obj->baseY) / 4;
    s32 dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
    s32 apexH;
    s32 riseH;
    s32 baseGravity;
    s32 gravityScale;
    s32 gravity;

    obj->targetX = obj->baseX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * (dist + (part_jump_overshoot(obj) << 6)), dist) * 2;
    obj->targetY = obj->baseY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * (dist + (part_jump_overshoot(obj) << 6)), dist) * 2;
    obj->targetH = owner->data->h;
    switch (obj->mode)
    {
    case 0:
        apexH = 0x14;
        break;
    case 1:
        apexH = 0x14;
        break;
    case 2:
        apexH = 0x37;
        break;
    case 3:
        apexH = 0x37;
        break;
    }
    riseH = (apexH << 8) - obj->baseH;
    if (riseH <= 0)
        riseH = 1;
    switch (obj->mode)
    {
    case 0:
        baseGravity = 0x400;
        break;
    case 1:
        baseGravity = 0x400;
        break;
    case 2:
        baseGravity = 0x600;
        break;
    case 3:
        baseGravity = 0x600;
        break;
    }
    switch (obj->mode)
    {
    case 0:
        gravityScale = 0x100;
        break;
    case 1:
        gravityScale = 0x100;
        break;
    case 2:
        gravityScale = 0x100;
        break;
    case 3:
        gravityScale = 0x100;
        break;
    }
    gravity = baseGravity * gravityScale / 0x100;
    obj->speed = jump_velocity((s16 *)&obj->dx, &obj->dy, (s16 *)&obj->dh, obj->targetX - obj->baseX,
                               obj->targetY - obj->baseY, obj->targetH - obj->baseH, riseH, gravity, 0x100, 0);
    obj_list_push_arg(obj, 0);
    obj->state = jump_arc_step;
}

// One frame of a jump: the object moves along its velocity and rises or falls under its speed.
// When it reaches the target height it lands on the target point and aims a new jump at its
// owner's position (overshooting it by the mode's amount), with an apex and gravity that depend
// on the mode. Then it switches to the landing state.
void jump_arc_step(struct Actor *obj)
{
    struct Actor *owner;
    s32 dx;
    s32 dy;
    s32 dist;

    obj->dh += obj->speed;
    obj->x += (s16)obj->dx;
    obj->y += obj->dy;
    obj->h += (s16)obj->dh;
    if (obj->targetH >= obj->h)
    {
        obj->x = obj->targetX;
        obj->y = obj->targetY;
        obj->h = obj->targetH;
        owner = obj->owner;
        dx = (owner->data->x - obj->baseX) / 4;
        dy = (owner->data->y - obj->baseY) / 4;
        dist = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(dx * dx + dy * dy);
        obj->targetX = obj->baseX + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dx * (dist + (part_jump_overshoot(obj) << 6)), dist) * 4;
        obj->targetY = obj->baseY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(dy * (dist + (part_jump_overshoot(obj) << 6)), dist) * 4;
        obj->targetH = owner->data->h;
        {
            s32 apexPx;
            s32 apexH;
            s32 gravityAccel;
            s32 gravityScale;
            s32 gravity;

            switch (obj->mode)
            {
            case 0:
                apexPx = 0x14;
                break;
            case 1:
                apexPx = 0x14;
                break;
            case 2:
                apexPx = 0x37;
                break;
            case 3:
                apexPx = 0x37;
                break;
            }
            apexH = apexPx << 8;
            switch (obj->mode)
            {
            case 0:
                gravityAccel = 0x400;
                break;
            case 1:
                gravityAccel = 0x400;
                break;
            case 2:
                gravityAccel = 0x600;
                break;
            case 3:
                gravityAccel = 0x600;
                break;
            }
            switch (obj->mode)
            {
            case 0:
                gravityScale = 0x100;
                break;
            case 1:
                gravityScale = 0x100;
                break;
            case 2:
                gravityScale = 0x100;
                break;
            case 3:
                gravityScale = 0x100;
                break;
            }
            gravity = gravityAccel * gravityScale / 0x100;
            obj->speed = jump_velocity((s16 *)&obj->dx, &obj->dy, (s16 *)&obj->dh, obj->targetX - obj->baseX,
                                       obj->targetY - obj->baseY, obj->targetH - obj->baseH, apexH, gravity, 0x100, 0);
        }
        obj->state = part_landing_step;
    }
}

/* One frame of a falling part: speeds it up, moves it, and once its height reaches the target
 * it spawns the landing effect at its 8.8 fixed-point position, stops the landing song and
 * releases the part. */
void part_landing_step(struct Actor *obj)
{
    s32 pos_x;
    s32 pos_y;
    s32 height;

    obj->dh += obj->speed;
    pos_x = obj->x + (s16)obj->dx;
    obj->x = pos_x;
    pos_y = obj->y + obj->dy;
    obj->y = pos_y;
    height = obj->h + (s16)obj->dh;
    obj->h = height;
    if (obj->targetH >= height)
    {
        effect_spawn_at(0xC67, pos_x / 256, pos_y / 256, height / 256, obj);
        sound_stop_song(0x11A);
        set_slot_value(0xAD, -1);
        obj_release(obj);
    }
}
