/* Orbit actors: the wait, move and slide states of map objects, and the chain head's orbit,
 * slide and drop moves. */

#include "global.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/map_obj.h"
#include "struct/draw_node.h"
#include "struct/sprite_node.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/map_obj_orbit.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"

static inline void inherit_flags_77(struct MapObj *parent, struct MapObj *child)
{
    ((struct ObjFlags77 *)child)->bit6 = ((struct ObjFlags77 *)parent)->bit6;
    ((struct ObjFlags77 *)child)->bit5 = ((struct ObjFlags77 *)parent)->bit5;
}

/* Once the countdown animation has finished: play action 6 with effect 0x10EE at the object, hand
   over to map_obj_hide_step, and spawn two pieces (types 0x408E and 0x408F, one map unit above and
   below it) that inherit its link, owner and parameters and slide in from 16/256 size. Plays sound 0xD3. */
void map_view_map_obj_setup_sprites(struct MapObj *obj)
{
    struct MapObj *upper;
    struct MapObj *lower;

    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct Actor *)obj, 6, 0, 0);
        effect_spawn_at(0x10EE, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100,
                        (struct Actor *)obj);
        obj->state = map_obj_hide_step;
        upper = (struct MapObj *)obj_spawn((struct ActorPart *)obj->part, 0x408E, obj->baseX / 0x100,
                                           obj->baseY / 0x100 + 1, obj->baseH / 0x100 + obj->radius,
                                           ((u32)obj->pose->flip << 25) >> 31, 1);
        obj->sprite = upper;
        ((struct Flags78Bits *)&upper->mode78)->kind = 2;
        inherit_flags_77(obj, upper);
        upper->state = slide_in_step;
        upper->handler68 = (void (*)(struct MapObj *))on_arrive;
        upper->link = obj->link;
        upper->owner = obj->owner;
        obj_list_push_default((struct Actor *)upper);
        upper->dx = 0x100;
        upper->timer = 0;
        upper->param9C = obj->param9C;
        upper->radius = obj->radius;
        upper->wait = obj->wait;
        upper->angle = obj->angle;
        upper->tag = obj->tag;
        upper->pose->unk4 = 0x10;
        upper->pose->unk6 = 0x10;
        lower = (struct MapObj *)obj_spawn((struct ActorPart *)obj->part, 0x408F, obj->baseX / 0x100,
                                           obj->baseY / 0x100 - 1, obj->baseH / 0x100 + obj->radius,
                                           ((u32)obj->pose->flip << 25) >> 31, 1);
        upper->sprite = lower;
        ((struct Flags78Bits *)&lower->mode78)->kind = 2;
        inherit_flags_77(obj, lower);
        lower->state = slide_in_step;
        lower->handler68 = (void (*)(struct MapObj *))on_arrive;
        lower->link = obj->link;
        lower->owner = obj->owner;
        obj_list_push_default((struct Actor *)lower);
        lower->dx = 0x100;
        lower->timer = 0;
        lower->param9C = obj->param9C;
        lower->radius = obj->radius;
        lower->wait = obj->wait;
        lower->angle = obj->angle;
        lower->tag = obj->tag;
        lower->pose->unk4 = 0x10;
        lower->pose->unk6 = 0x10;
        set_slot_value(0xD3, -1);
    }
}

/* Slides the object in from the right edge, 12 pixels per frame, until its slide position passes the
   320-pixel screen width; then it parks at the edge. When the part's active flag is cleared, it parks
   there and switches to slide_out_step. */
void slide_in_step(struct MapObj *obj)
{
    s32 camX;
    s32 camY;
    s32 camH;
    u16 slideX;

    slideX = obj->pose->unk4;
    if ((s16)obj->pose->unk4 <= 0x13F)
    {
        obj->pose->unk4 = slideX + 0xC;
        obj->pose->unk6 += 0xC;
        obj->posX = obj->baseX - 0x80;
        camX = obj->posX / 0x100;
        camY = obj->posY / 0x100;
        camH = obj->posH / 0x100;
        offset_three_words_camera(&camX, &camY, &camH, 0);
    }
    else
    {
        obj->pose->unk4 = 0x140;
        obj->pose->unk6 = 0x140;
    }
    if (obj->part->flagB4 == 0)
    {
        obj->pose->unk4 = 0x140;
        obj->pose->unk6 = 0x140;
        obj->state = slide_out_step;
    }
}

/* One frame of a slide-out: moves the object 0x14 further from its base position and converts its position
 * to screen units (the camera offset applies). Releases the object once it is 16 units past the left edge. */
void slide_out_step(struct MapObj *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenH;

    obj->dx += 0x14;
    obj->posX = obj->baseX - obj->dx;
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenH = obj->posH / 0x100;
    offset_three_words_camera(&screenX, &screenY, &screenH, 0);
    if (screenX < -0x10)
    {
        obj_release((struct Actor *)obj);
    }
}

/* Hides a map object whose pose has flag 8 set: plays sprite action 2 and moves it to wait_for_index. */
void map_obj_hide_step(struct MapObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct Actor *)obj, 2, 0, 0);
        obj->state = (void (*)(struct MapObj *))wait_for_index;
    }
}

/* Switches the map object to its move state (map_obj_begin_move) and returns 1 (done). */
u32 set_obj_callback_0805e648(struct MapObj *obj)
{
    obj->state = map_obj_begin_move;
    return 1;
}

/* Starts a map object's move: its target is the owner part's target, shifted by its param9C column
   offset (8.8); sets flags79 bit 5, starts the motion at speed 0x200 and switches to action 2 and
   map_obj_wait_index. */
void map_obj_begin_move(struct MapObj *obj)
{
    struct MapObj *owner = obj->owner;
    u8 *flags79;

    obj->targetX = owner->part->targetX + (obj->param9C << 8);
    obj->targetY = owner->part->targetY;
    obj->targetH = owner->part->targetH;
    flags79 = &obj->flags79;
    *flags79 |= 0x20;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion((struct Actor *)obj);
    sprite_set_action((struct Actor *)obj, 2, 0, 0);
    obj->state = map_obj_wait_index;
    set_slot_value(0x11B, -1);
}

/* Waits for the object's index to reach 0. Then it moves on to map_obj_wait_ready and stops the
 * 0x11B sound that map_obj_begin_move started. */
void map_obj_wait_index(struct MapObj *obj)
{
    if (obj->index == 0)
    {
        obj->state = map_obj_wait_ready;
        sound_stop_song(0x11B);
    }
}

/* Waits until no state is busy (is_state_busy), then plays action 3 on the object and moves on to
 * map_obj_place_and_count. */
void map_obj_wait_ready(struct MapObj *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action((struct Actor *)obj, 3, 0, 0);
        obj->state = map_obj_place_and_count;
    }
}

/* Once the object's pose reports its animation done (flags bit 3), plays action 4, starts the
 * wait count-down (map_obj_count_down) with the object's wait time, spawns effect 0x10E6 at its
 * base position and clears slot 0x120 to -1. */
void map_obj_place_and_count(struct MapObj *obj)
{
    if (obj->pose->flags & 8)
    {
        sprite_set_action((struct Actor *)obj, 4, 0, 0);
        obj->timer = obj->wait;
        obj->state = map_obj_count_down;
        effect_spawn_at(0x10E6, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100,
                        (struct Actor *)obj);
        set_slot_value(0x120, -1);
    }
}

void map_obj_count_down(struct MapObj *obj)
{
    /* While the pose's timed flag (0x8) is set, tick the object's timer down.
       When it reaches zero, switch the sprite to action 5 and hand the object
       to map_view_map_obj_setup_sprites. */
    if (obj->pose->flags & 8)
    {
        obj->timer--;
        if ((s16)obj->timer <= 0)
        {
            sprite_set_action((struct Actor *)obj, 5, 0, 0);
            obj->state = map_view_map_obj_setup_sprites;
        }
    }
}

#define POSE_FLAG_ANIM_DONE 0x08 // MapPose.flags: the current animation has finished

extern u8 gOrbitCurAction;
extern u8 gOrbitRequestedAction;

static inline void map_obj_release_chain(struct MapObj *obj)
{
    struct MapObj *sprite = obj->sprite;
    struct MapObj *sub = sprite->sprite;

    sub->param9C = 1;
    sub->sprite->param9C = 1;
    obj_release((struct Actor *)sprite);
    obj_release((struct Actor *)obj);
}

// When the current animation ends: switches to action 5, plays effect 0x12E2 and
// spawns the attack: a head object (0x412E) trailing a chain of 11 sprite nodes, whose
// movement depends on param9C (orbit out, slide left, slide fast left), plus a holder
// (0x700C) and two pieces (0x412F) placed from offsets. Then waits in map_obj_settle.
void map_obj_action5_spawn(struct MapObj *obj)
{
    struct MapObj *head;
    struct MapObj *holder;
    struct MapObj *piece0;
    struct MapObj *piece1;
    struct DrawNode *node;
    struct SpriteNode *tail;
    s32 pattern;
    s32 i;

    if (obj->pose->flags & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action((struct Actor *)obj, 5, 0, 0);
        effect_spawn_at(0x12E2, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseH / 0x100,
                        (struct Actor *)obj);
        head = (struct MapObj *)obj_spawn((struct ActorPart *)obj->part, 0x412E, obj->baseX / 0x100 - 0x10,
                                          obj->baseY / 0x100 + 2, obj->baseH / 0x100 + 0x30,
                                          ((u32)obj->pose->flip << 25) >> 31, 1);
        sprite_set_action((struct Actor *)head, 1, 0, 0);
        gOrbitCurAction = 1;
        gOrbitRequestedAction = 0;
        obj->sprite = head;
        ((struct Flags79Bit0 *)&head->flags79)->bit0 = 1;
        ((struct ObjFlags77 *)head)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
        ((struct ObjFlags77 *)head)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
        head->handler68 = (void (*)(struct MapObj *))on_arrive;
        head->link = obj->link;
        head->owner = obj->owner;
        head->tag = obj->tag;
        pattern = obj->param9C;

        switch (pattern)
        {
        case 0:
            head->targetX = obj->baseX - 0x1000;
            head->targetY = obj->baseY + 0x200;
            head->targetH = obj->baseH + 0x3000;
            head->timer = 0;
            head->param9C = 0;
            head->angle =
                (arc_tan2((s16)((0x4000 - head->targetX) / 0x100), (s16)((0x4000 - head->targetY) / 0x100))
                 << 16) >>
                24;
            head->radius = 0x200;
            head->state = map_obj_orbit_out;
            break;
        case 1:
            head->dx = obj->baseX / 0x100 - 0x10;
            head->dy = obj->baseY / 0x100 + 2;
            head->dh = obj->baseH / 0x100 + 0x30;
            head->targetX = head->dx << 8;
            head->targetY = head->dy << 8;
            head->targetH = head->dh << 8;
            head->radius = obj->owner->part->targetX + 0x3000;
            head->wait = obj->owner->part->targetY;
            head->param9C = 0xC;
            head->angle = 0x180;
            head->timer = 0;
            head->state = map_obj_slide_left;
            break;
        case 2:
            head->dx = obj->baseX / 0x100 - 0x10;
            head->dy = obj->baseY / 0x100 + 2;
            head->dh = obj->baseH / 0x100 + 0x30;
            head->targetX = head->dx << 8;
            head->targetY = head->dy << 8;
            head->targetH = head->dh << 8;
            head->radius = obj->owner->part->targetX + 0x2800;
            head->wait = obj->owner->part->targetY;
            head->param9C = 0x1000;
            head->angle = 0x160;
            head->timer = 0;
            head->state = map_obj_slide_fast_left;
            break;
        }

        tail = (struct SpriteNode *)&head->chain0C;
        node = sprite_node_take();
        head->node4 = node;
        node->sprite = (struct Sprite *)head->pose;
        node->chain = &head->chain0C;
        for (i = 0; i < 11; i++)
        {
            tail->next = sprite_node_alloc(head->posX, head->posY, head->posH);
            tail = tail->next;
        }
        tail->next = NULL;

        holder = (struct MapObj *)obj_spawn((struct ActorPart *)head->part, 0x700C, obj->baseX / 0x100 - 0x10,
                                            obj->baseY / 0x100 + 2, 0, ((u32)obj->pose->flip << 25) >> 31, 1);
        head->sprite = holder;
        ((struct Flags79Bit0 *)&holder->flags79)->bit0 = 1;
        holder->tag = obj->tag;
        holder->unk75 = 0x7F;
        holder->state = NULL;

        piece0 = (struct MapObj *)obj_spawn((struct ActorPart *)holder->part, 0x412F,
                                            obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                                            obj->baseH / 0x100 + 0x30, ((u32)obj->pose->flip << 25) >> 31, 1);
        holder->sprite = piece0;
        ((struct Flags79Bit0 *)&piece0->flags79)->bit0 = 1;
        ((struct ObjFlags77 *)piece0)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
        ((struct ObjFlags77 *)piece0)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
        piece0->handler68 = (void (*)(struct MapObj *))on_arrive;
        piece0->link = obj->link;
        piece0->owner = obj->owner;
        obj_list_push_default((struct Actor *)piece0);
        piece0->tag = obj->tag;
        piece0->param9C = 0;
        piece0->dx = obj->baseX / 0x100 - 0x10;
        piece0->dy = obj->baseY / 0x100 + 2;
        piece0->dh = obj->baseH / 0x100 + 0x30;
        piece0->timer = 0;
        piece0->state = (void (*)(struct MapObj *))map_obj_place_from_offsets;

        piece1 = (struct MapObj *)obj_spawn((struct ActorPart *)piece0->part, 0x412F,
                                            obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                                            obj->baseH / 0x100 + 0x30, ((u32)obj->pose->flip << 25) >> 31, 1);
        piece0->sprite = piece1;
        ((struct Flags79Bit0 *)&piece1->flags79)->bit0 = 1;
        ((struct ObjFlags77 *)piece1)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
        ((struct ObjFlags77 *)piece1)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
        piece1->handler68 = (void (*)(struct MapObj *))on_arrive;
        piece1->link = obj->link;
        piece1->owner = obj->owner;
        obj_list_push_default((struct Actor *)piece1);
        piece1->tag = obj->tag;
        piece1->param9C = 0;
        piece1->dx = obj->baseX / 0x100 - 0x10;
        piece1->dy = obj->baseY / 0x100 + 2;
        piece1->dh = obj->baseH / 0x100 + 0x30;
        piece1->timer = 1;
        piece1->state = (void (*)(struct MapObj *))map_obj_place_from_offsets;

        obj->state = (void (*)(struct MapObj *))map_obj_settle;
        set_slot_value(0x110, -1);
    }
}

/* Chain head, first move of pattern 0: draws the chain, then moves the head `radius` (24.8) per frame
 * along `angle` toward (0x40, 0x40) px, while its wave (param9C, up to 0x38) widens and its phase
 * (timer) advances. Once there it holds still in map_obj_aim_down. */
void map_obj_orbit_out(struct MapObj *obj)
{
    s32 *angle;
    const s16 *cosTable;
    s32 speed;
    s32 mask;

    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    speed = obj->radius / 0x100;
    cosTable = gCosineTable;
    angle = &obj->angle;
    mask = 0xFF;
    obj->targetX += speed * (cosTable[(u8)*angle] / 0x40);
    speed = obj->radius / 0x100;
    obj->targetY += speed * (gSineTable[*angle & mask] / 0x40);
    if (obj->param9C <= 0x37)
    {
        obj->param9C++;
    }
    obj->timer = (obj->timer + 2) & mask;
    if (obj->targetX <= 0x4000)
    {
        if (obj->targetY <= 0x4000)
        {
            obj->targetX = 0x4000;
            obj->targetY = 0x4000;
            obj->wait = 0;
            obj->state = map_obj_aim_down;
        }
    }
}

/* Chain head, pattern 0, between map_obj_orbit_out and the fall: draws the chain while its wave
 * (param9C, up to 0x38) widens and its phase (timer) advances; once `wait` runs out it aims the
 * head at (0, 0xF0) px (8-bit angle), sets its speed to 1.5 px (0x180, 24.8) and goes on to
 * map_obj_orbit_wait. */
void map_obj_aim_down(struct MapObj *obj)
{
    s32 toX;
    s32 toY;

    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->param9C <= 0x37)
    {
        obj->param9C++;
    }
    obj->wait--;
    if (obj->wait <= 0)
    {
        obj->state = map_obj_orbit_wait;
        toX = (s16)((0 - obj->targetX) / 0x100);
        toY = (s16)((0xF000 - obj->targetY) / 0x100);
        {
            u32 angle16 = arc_tan2(toX, toY);
            obj->angle = (angle16 << 16) >> 24;
        }
        obj->radius = 0x180;
        obj->timer = 0;
    }
}

/* Chain head, pattern 0, after map_obj_aim_down: keeps the chain orbiting its target with the 0x22 wave
 * amplitude. The phase (timer) steps on each frame, and when it wraps past 0xFF the head switches to
 * map_obj_fall and sets slot 0x10F to -1. */
void map_obj_orbit_wait(struct MapObj *obj)
{
    s32 phase;

    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    phase = ((obj->timer + 4) & 0xFF) - 1;
    obj->timer = phase;
    if (phase <= 0)
    {
        obj->state = map_obj_fall;
        set_slot_value(0x10F, -1);
    }
}

/* Chain head, last move of pattern 0 (after map_obj_aim_down aimed it at (0, 0xF0) px): draws the
 * chain and moves the head `radius` (24.8) per frame along `angle` while its wave phase (timer)
 * advances; once it is below y 0xF0 px (off the bottom of the screen) the head and its chain are
 * released. */
void map_obj_fall(struct MapObj *obj)
{
    s32 *speedPtr;
    s32 *anglePtr;
    const s16 *cosTable;
    s32 speed;
    s32 mask;
    s32 speedY;
    s32 delta;

    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    speedPtr = &obj->radius;
    speed = *speedPtr / 0x100;
    cosTable = gCosineTable;
    anglePtr = &obj->angle;
    mask = 0xFF;
    delta = speed * (cosTable[(u8)*anglePtr] / 0x40);
    obj->targetX += delta;
    speedY = *speedPtr / 0x100;
    delta = speedY * (gSineTable[*anglePtr & mask] / 0x40);
    obj->targetY += delta;
    obj->timer = (obj->timer + 4) & mask;
    if (obj->targetY > 0xF000)
    {
        map_obj_release_chain(obj);
    }
}

/* Chain head, first move of pattern 1: moves the head 1.5 px (0x180, 24.8) left per frame along the
 * straight line from its start (dx, dy, in px) to (radius, wait) (the owner's part, 0x30 px to the
 * right), drawing the chain while its wave phase (timer) advances. Past the end point it goes on
 * to map_obj_orbit_dy_down. */
void map_obj_slide_left(struct MapObj *obj)
{
    s32 startX;
    s32 startY;
    s32 travelled;
    s32 spanX;
    s32 spanY;
    s32 dropY;
    s32 *targetY;

    obj->targetX -= 0x180;
    startX = obj->dx << 8;
    travelled = startX - obj->targetX;
    spanX = startX - obj->radius;
    startY = obj->dy << 8;
    spanY = startY - obj->wait;
    targetY = &obj->targetY;
    dropY = (spanY * travelled) / spanX;
    *targetY = startY - dropY;
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->targetX < obj->radius)
    {
        obj->radius -= 0x30;
        obj->dy = 0;
        obj->state = map_obj_orbit_dy_down;
    }
}

/* Orbit step that shrinks dy: keeps the object on its orbit around its target (radius 0x22),
 * advances the angle timer by 2 a frame and takes 1 off dy. At dy 0 it switches to map_obj_orbit_dy_reset. */
void map_obj_orbit_dy_down(struct MapObj *obj)
{
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 2) & 0xFF;
    obj->dy--;
    if (obj->dy <= 0)
    {
        obj->dy = 0;
        obj->state = map_obj_orbit_dy_reset;
    }
}

/* Chain head, pause before the second move: keeps the head where it is and draws the chain with
 * its wave phase (timer) advancing 4 a frame while dy counts down. Then dy becomes the start Y (in
 * px) of the next slide, the current end Y (wait), sound 0x10F is queued and the head goes on to
 * map_obj_slide_by_angle. */
void map_obj_orbit_dy_reset(struct MapObj *obj)
{
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 4) & 0xFF;
    obj->dy--;
    if (obj->dy <= 0)
    {
        obj->dy = obj->wait / 0x100;
        obj->state = map_obj_slide_by_angle;
        set_slot_value(0x10F, -1);
    }
}

/* Slides the object along a shallow arc: targetX moves by its angle step, and targetY follows the line from the
 * start point (dx, dy) to the target. Each frame it moves the sprite and advances its timer; once it passes
 * owner's part by 0x3000 it switches to map_obj_orbit_dh_down. */
void map_obj_slide_by_angle(struct MapObj *obj)
{
    s32 startX;
    s32 startY;
    s32 travelled;
    s32 span;
    s32 drop;
    s32 dropY;
    s32 *targetY;
    register s32 angle asm("r1");

    angle = obj->angle;
    obj->targetX -= angle;
    startX = obj->dx << 8;
    travelled = startX - obj->targetX;
    span = startX - obj->radius;
    startY = obj->dy << 8;
    drop = startY - obj->wait;
    targetY = &obj->targetY;
    dropY = (drop * travelled) / span;
    *targetY = startY - dropY;
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (obj->targetX < obj->owner->part->targetX - 0x3000)
    {
        obj->state = map_obj_orbit_dh_down;
        obj->dh = 0x30;
    }
}

/* Orbit step for an object whose height offset dh counts down: places it on its orbit at the
   fixed amplitude 0x22 and phase timer, advances the phase by 2 (mod 256) and, once dh runs out,
   hands over to map_obj_orbit_dh_reset. */
void map_obj_orbit_dh_down(struct MapObj *obj)
{
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 2) & 0xFF;
    obj->dh--;
    if (obj->dh <= 0)
    {
        obj->state = map_obj_orbit_dh_reset;
        obj->dh = 0;
    }
}

/* Chain head, pause before the last slide (pattern 1): keeps the head where it is and draws the chain
 * with its wave phase (timer) advancing 4 a frame while dh counts down. Then the chain length (dh)
 * goes back to 0x22, `angle` becomes the slide speed (0x180: 1.5 px, 24.8), sound 0x10F is queued
 * and the head goes on to map_obj_slide_drop. */
void map_obj_orbit_dh_reset(struct MapObj *obj)
{
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 4) & 0xFF;
    obj->dh--;
    if (obj->dh <= 0)
    {
        obj->state = map_obj_slide_drop;
        obj->dh = 0x22;
        obj->angle = 0x180;
        set_slot_value(0x10F, -1);
    }
}

/* The chain head's last slide: it moves on by angle each frame and drops along the line from its
   start height to the end point (endX, endY), with the chain drawn trailing behind it. Near the end
   it sets sprite action 2 (gOrbitRequestedAction), raises the head and shortens the chain dh to nothing, then
   releases the chain; past the end point the chain is released at once. */
void map_obj_slide_drop(struct MapObj *obj)
{
    s32 endX;
    s32 endY;
    s32 remX;
    s32 span;
    s32 lift;
    s32 drop;
    s32 *targetYPtr;
    register s32 speed asm("r1");

    speed = obj->angle;
    obj->targetX += speed;
    endX = obj->dx << 8;
    remX = endX - obj->targetX;
    span = endX - obj->radius;
    endY = obj->dy << 8;
    lift = endY - obj->wait;
    targetYPtr = &obj->targetY;
    drop = (lift * remX) / span;
    *targetYPtr = endY - drop;
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, obj->dh, (s16)obj->timer,
                    obj->param9C);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, obj->dh);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (obj->targetX > ((obj->dx - 0x18) << 8))
    {
        gOrbitRequestedAction = 2;
        obj->targetH -= 0x120;
        if (obj->dh > 0)
        {
            obj->dh--;
        }
        else
        {
            map_obj_release_chain(obj);
        }
    }
    if (obj->targetX > (obj->dx << 8))
    {
        map_obj_release_chain(obj);
    }
}

/* Chain head: slides left 2.5 px (0x280, 24.8) per frame along the straight line from its start
 * (dx, dy px) to its end point (radius, wait; 24.8), with y following x on that line, and draws the
 * chain with the wave's phase (timer) advancing by 2. Once past the end it stops there and holds for
 * 0x96 frames (map_obj_orbit_dh_hold). */
void map_obj_slide_fast_left(struct MapObj *obj)
{
    s32 startX;
    s32 startY;
    s32 doneX;
    s32 spanX;
    s32 spanY;
    s32 doneY;
    s32 *y;

    obj->targetX -= 0x280;
    startX = obj->dx << 8;
    doneX = startX - obj->targetX;
    spanX = startX - obj->radius;
    startY = obj->dy << 8;
    spanY = startY - obj->wait;
    y = &obj->targetY;
    doneY = (spanY * doneX) / spanX;
    *y = startY - doneY;
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C / 0x100);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->targetX < obj->radius)
    {
        obj->targetX = obj->radius;
        obj->targetY = obj->wait;
        obj->dh = 0x96;
        obj->state = map_obj_orbit_dh_hold;
    }
}

/* Chain head holding at the end of its slide (map_obj_slide_fast_left): keeps drawing the chain on
 * its orbit (wave phase timer advancing by 2 a frame, amplitude 0x22) while dh counts down from
 * 0x96; then it moves on to map_obj_orbit_dh_turn. */
void map_obj_orbit_dh_hold(struct MapObj *obj)
{
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C / 0x100);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 2) & 0xFF;
    obj->dh--;
    if (obj->dh <= 0)
    {
        obj->dh = 0;
        obj->state = map_obj_orbit_dh_turn;
    }
}

/* Chain head, after its hold: draws the chain with the wave's phase (timer) advancing by 4 while dh
 * counts down; then sets up the drift to come (wait = 32 px down if it is in the top 0x60 px, else
 * 32 px up; angle = the wave width's change per drift step; dx = 0x160 slide speed, dy = 0x22),
 * plays sound 0x10F and slides in along X (map_obj_slide_in_x). */
void map_obj_orbit_dh_turn(struct MapObj *obj)
{
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C / 0x100);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 4) & 0xFF;
    obj->dh--;
    if (obj->dh <= 0)
    {
        if (obj->targetY <= 0x5FFF)
        {
            obj->wait = 0x2000;
        }
        else
        {
            obj->wait = -0x2000;
        }
        obj->angle = 0x800000 / obj->wait;
        obj->dx = 0x160;
        obj->dy = 0x22;
        obj->state = map_obj_slide_in_x;
        set_slot_value(0x10F, -1);
    }
}

/* One frame of a slide in along x: moves the target left by the object's x step, places the object there
 * and advances its timer. Once the target is at x 0x7FF or less, the object switches to map_obj_drift_y. */
void map_obj_slide_in_x(struct MapObj *obj)
{
    register s16 *step asm("r1") = &obj->dx;

    obj->targetX -= *step;
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C / 0x100);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (obj->targetX <= 0x7FF)
    {
        obj->state = map_obj_drift_y;
    }
}

/* Chain head, after sliding in from the right: moves 1 px per frame toward its Y goal (`wait` holds
 * the distance left, signed; down while it is positive, up while negative) while the wave width
 * (param9C, 24.8) changes by `angle` per frame, and goes on to map_obj_drift_x once there. Draws the
 * chain with the wave's phase (timer) advancing by 2, sets dx to 0x160 for the next slide and keeps
 * sound 0x10F playing. */
void map_obj_drift_y(struct MapObj *obj)
{
    if (obj->wait >= 0)
    {
        obj->targetY += 0x100;
        obj->param9C += obj->angle;
        obj->wait -= 0x100;
        if (obj->wait <= 0)
        {
            obj->state = (void (*)(struct MapObj *))map_obj_drift_x;
        }
    }
    else
    {
        obj->targetY -= 0x100;
        obj->param9C += obj->angle;
        obj->wait += 0x100;
        if (obj->wait >= 0)
        {
            obj->state = (void (*)(struct MapObj *))map_obj_drift_x;
        }
    }
    obj_orbit_place((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22, (s16)obj->timer,
                    obj->param9C / 0x100);
    obj_set_sprite_offsets((struct Actor *)obj, obj->targetX, obj->targetY, obj->targetH, 0x22);
    obj->timer = (obj->timer + 2) & 0xFF;
    obj->dx = 0x160;
    set_slot_value(0x10F, -1);
}

static inline void obj_release_chain(struct Actor *obj)
{
    struct Actor *child = obj->child;
    struct Actor *grandchild = child->child;

    grandchild->param9C = 1;
    grandchild->child->param9C = 1;
    obj_release(child);
    obj_release(obj);
}

/* Drifts a map object along x at its speed (dx) and places it on its orbit. Near its end point
   (paramA0 - 0x3000) the sprite action switches to 2 and the orbit radius (dy) shrinks step by step until
   it is zero, then the chain is released; past the end point the chain is released at once. */
void map_obj_drift_x(struct Actor *obj)
{
    register s16 *speed asm("r1") = &obj->dx;

    obj->targetX += *speed;
    obj_orbit_place(obj, obj->targetX, obj->targetY, obj->targetZ, obj->dy, (s16)obj->timer,
                    obj->param9C / 0x100);
    obj_set_sprite_offsets(obj, obj->targetX, obj->targetY, obj->targetZ, obj->dy);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->targetX > obj->paramA0 - 0x3000)
    {
        gOrbitRequestedAction = 2;
        if (obj->dy > 0)
        {
            obj->dy--;
        }
        else
        {
            obj_release_chain(obj);
        }
    }
    if (obj->targetX > obj->paramA0)
    {
        obj_release_chain(obj);
    }
}

/* Places obj on an orbit around the centre (cx, cy, ch): the angle sets how high it is and how far
 * round it swings, and the tilt sets the direction. Each trail node follows the same orbit, a little
 * further round than the one before it. A changed sprite action (gOrbitRequestedAction) is applied first. */
void obj_orbit_place(struct Actor *obj, s32 cx, s32 cy, s32 ch, s32 radius, s32 angle, s32 tilt)
{
    s32 screen[3];
    struct SpriteNode *node;
    s32 i;
    s32 spread;
    s32 ringY;
    s32 nodeAngle;
    s32 nodeX;
    s32 nodeY;
    s32 nodeH;

    if (obj->sprite->flags.byte & 8)
    {
        if (gOrbitCurAction != gOrbitRequestedAction)
        {
            sprite_set_action(obj, gOrbitRequestedAction, 0, 0);
            if ((gOrbitCurAction = gOrbitRequestedAction) == 2)
                obj->sprite->flags.bits.mode = 1;
        }
    }
    spread = (gCosineTable[angle & 0xFF] / 0x40) * radius;
    ringY = (gCosineTable[tilt & 0xFF] / 0x40) * (spread / 0x100);
    obj->posX = (gSineTable[tilt & 0xFF] / 0x40) * (spread / 0x100) + cx;
    obj->posY = ringY + cy;
    obj->posZ = (gSineTable[angle & 0xFF] / 0x40) * radius + ch;
    screen[0] = obj->posX / 0x100;
    screen[1] = obj->posY / 0x100;
    screen[2] = obj->posZ / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    obj->child->posX = cx;
    obj->child->posY = cy;
    obj->child->posZ = 0;
    for (node = (struct SpriteNode *)&obj->nodes, i = 0; node != NULL; node = node->next, i++)
    {
        nodeAngle = (angle + (i << 8) / 11) & 0xFF;

        spread = (gCosineTable[nodeAngle] / 0x40) * radius;
        ringY = (gCosineTable[tilt & 0xFF] / 0x40) * (spread / 0x100);
        nodeX = (gSineTable[tilt & 0xFF] / 0x40) * (spread / 0x100) + cx;
        nodeY = ringY + cy;
        nodeH = (gSineTable[nodeAngle] / 0x40) * radius + ch;
        node->x = nodeX;
        node->y = nodeY;
        node->z = nodeH;
    }
}

/* Places a map object at its offsets dx, dy, dh (whole pixels): stores its position in 8.8 fixed
 * point, converts it back to pixels for the camera offset, and releases the object when param9C is set. */
void map_obj_place_from_offsets(struct Actor *obj)
{
    s32 screenPos[3];

    obj->posX = obj->dx * 0x100;
    obj->posY = obj->dy * 0x100;
    obj->posZ = obj->dh * 0x100;
    screenPos[0] = obj->posX / 0x100;
    screenPos[1] = obj->posY / 0x100;
    screenPos[2] = obj->posZ / 0x100;
    offset_three_words_camera(&screenPos[0], &screenPos[1], &screenPos[2], 0);
    if (obj->param9C != 0)
    {
        obj_release(obj);
    }
}

/* Sets the screen offsets of the two sprite children of obj from its 8.8 fixed-point
   position x, y and height h: both children take x and y, and their heights split h by +-depthOfs. */
void obj_set_sprite_offsets(struct Actor *obj, s32 x, s32 y, s32 h, s32 depthOfs)
{
    struct Actor *child = obj->child;
    struct Actor *grandchild = child->child;

    child->dx = grandchild->dx = x / 0x100;
    child->dy = grandchild->dy = y / 0x100;
    child->dh = h / 0x100 + depthOfs;
    grandchild->dh = h / 0x100 - depthOfs;
}

/* Once the pose's animation is done (pose flags bit 3), plays sprite action 0. Then it waits for
   the next index when param9C is 0; otherwise it counts down from paramA0 (0 for param9C 1, 0x96
   for the rest) in map_obj_settle_count. */
void map_obj_settle(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        if (obj->param9C == 0)
        {
            obj->state = wait_for_index;
        }
        else
        {
            if (obj->param9C == 1)
            {
                obj->paramA0 = 0;
            }
            else
            {
                obj->paramA0 = 0x96;
            }
            obj->state = map_obj_settle_count;
        }
    }
}

/* Sets the wait mode (param9C) to 2 and moves obj on to map_obj_wait_action2. Like map_obj_wait_mode0 and
 * map_obj_wait_mode1, it returns 1 for the step. */
s32 map_obj_wait_mode2(struct Actor *obj)
{
    obj->param9C = 2;
    obj->state = map_obj_wait_action2;
    return 1;
}

/* Puts the object into wait mode 1 (param9C = 1) and hands it to map_obj_wait_action2. Returns 1. */
s32 map_obj_wait_mode1(struct Actor *obj)
{
    obj->param9C = 1;
    obj->state = map_obj_wait_action2;
    return 1;
}

/* Sets the wait mode (param9C) to 0 and moves the object on to map_obj_wait_action2. Returns 1. */
s32 map_obj_wait_mode0(struct Actor *obj)
{
    obj->param9C = 0;
    obj->state = map_obj_wait_action2;
    return 1;
}

/* Counts down paramA0 one frame. When it runs out, the object goes to wait_for_index. */
void map_obj_settle_count(struct Actor *obj)
{
    obj->paramA0--;
    if (obj->paramA0 < 0)
    {
        obj->state = wait_for_index;
    }
}

/* Waits until no state is busy (is_state_busy), then plays action 2 on the object, plays sound 0x118
 * (set_slot_value with -1) and moves the object on to map_obj_place_at_base. */
void map_obj_wait_action2(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        set_slot_value(0x118, -1);
        obj->state = map_obj_place_at_base;
    }
}

/*
 * Puts a map object at its base spot once its pose asks for it (pose flag 8): plays
 * action 3, spawns effect 0x12D5 at the base position (in pixels), and waits in
 * map_obj_action4_wait from then on.
 */
void map_obj_place_at_base(struct Actor *obj)
{
    if (obj->sprite->flags.byte & 8)
    {
        sprite_set_action(obj, 3, 0, 0);
        effect_spawn_at(0x12D5, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = map_obj_action4_wait;
    }
}

/* Once the pose's animation is done, plays sprite action 4 and moves on to map_obj_action5_spawn. */
void map_obj_action4_wait(struct Actor *obj)
{
    if (obj->sprite->flags.byte & POSE_FLAG_ANIM_DONE)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = (void (*)(struct Actor *))map_obj_action5_spawn;
    }
}
