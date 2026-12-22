/* Attacks of the Laser Snifit (a beam in two halves) and the Magikoopa (a ring of magic that the hero has to
 * jump through). */

#include "global.h"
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
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"
#include "struct/actor_part.h"
#include "actor/actor_inline.h"

/* Sends out the front and the back half of the beam. They grow until the timer of the Snifit, then fly off. */
void laser_snifit_beam_shoot(struct Actor *obj)
{
    struct Actor *upper;
    struct Actor *lower;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        effect_spawn_at(0x10EE, BASE_PX(obj), obj);
        obj->state = laser_snifit_beam_end;
        upper = obj_spawn(obj->part, 0x408E, obj->baseX / 0x100, obj->baseY / 0x100 + 1,
                          obj->baseZ / 0x100 + obj->work.laser.height, obj->sprite->oam.bits.flipX, 1);
        obj->child = upper;
        obj_child_flags(obj, upper, 2);
        upper->state = laser_beam_grow;
        upper->handler68 = actor_end_attack;
        share_attack(upper, obj);
        obj_list_push_default(upper);
        upper->u.dx = 0x100;
        upper->timer = 0;
        pass_work(upper, obj);
        upper->drawGroup = obj->drawGroup;
        upper->sprite->scaleX = 0x10;
        upper->sprite->scaleY = 0x10;
        lower = obj_spawn(obj->part, 0x408F, obj->baseX / 0x100, obj->baseY / 0x100 - 1,
                          obj->baseZ / 0x100 + obj->work.laser.height, obj->sprite->oam.bits.flipX, 1);
        upper->child = lower;
        obj_child_flags(obj, lower, 2);
        lower->state = laser_beam_grow;
        lower->handler68 = actor_end_attack;
        share_attack(lower, obj);
        obj_list_push_default(lower);
        lower->u.dx = 0x100;
        lower->timer = 0;
        pass_work(lower, obj);
        lower->drawGroup = obj->drawGroup;
        lower->sprite->scaleX = 0x10;
        lower->sprite->scaleY = 0x10;
        play_sound(0xD3, -1);
    }
}

void laser_beam_grow(struct Actor *obj)
{
    s32 camX;
    s32 camY;
    s32 camH;

    if (obj->sprite->scaleX <= 0x13F)
    {
        obj->sprite->scaleX += 0xC;
        obj->sprite->scaleY += 0xC;
        obj->posX = obj->baseX - 0x80;
        camX = obj->posX / 0x100;
        camY = obj->posY / 0x100;
        camH = obj->posZ / 0x100;
        offset_three_words_camera(&camX, &camY, &camH, 0);
    }
    else
    {
        obj->sprite->scaleX = 0x140;
        obj->sprite->scaleY = 0x140;
    }
    if (obj->part->body.timer == 0)
    {
        obj->sprite->scaleX = 0x140;
        obj->sprite->scaleY = 0x140;
        obj->state = laser_beam_fly;
    }
}

void laser_beam_fly(struct Actor *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenH;

    obj->u.dx += 0x14;
    obj->posX = obj->baseX - obj->u.dx;
    screenX = obj->posX / 0x100;
    screenY = obj->posY / 0x100;
    screenH = obj->posZ / 0x100;
    offset_three_words_camera(&screenX, &screenY, &screenH, 0);
    if (screenX < -0x10)
    {
        obj_release(obj);
    }
}

void laser_snifit_beam_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

/* The Laser Snifit's attack: stands in front of the hero, charges and shoots a beam at work.laser.height. */
u32 laser_snifit_beam(struct Actor *obj)
{
    obj->state = laser_snifit_beam_approach;
    return 1;
}

void laser_snifit_beam_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    MOVE_TO(obj, target->part->homeX + (obj->work.laser.x << 8), target->part->homeY, target->part->homeZ,
            0x200);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = laser_snifit_beam_arrive;
    play_sound(0x11B, -1);
}

void laser_snifit_beam_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = laser_snifit_beam_ready;
        sound_stop_song(0x11B);
    }
}

void laser_snifit_beam_ready(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->state = laser_snifit_beam_charge;
    }
}

void laser_snifit_beam_charge(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = obj->work.laser.charge;
        obj->state = laser_snifit_beam_charge_wait;
        effect_spawn_at(0x10E6, BASE_PX(obj), obj);
        play_sound(0x120, -1);
    }
}

void laser_snifit_beam_charge_wait(struct Actor *obj)
{
    /* While the pose's timed flag (0x8) is set, tick the object's timer down.
       When it reaches zero, switch the sprite to action 5 and hand the object
       to laser_snifit_beam_shoot. */
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            sprite_set_action(obj, 5, 0, 0);
            obj->state = laser_snifit_beam_shoot;
        }
    }
}

extern u8 gRingAction;
extern u8 gRingNextAction;

/* Lets the ring go; its halves see the flag and go by themselves */
static inline void ring_release(struct Actor *ring)
{
    struct Actor *holder = ring->child;
    struct Actor *half = holder->child;

    half->work.vars[0] = 1;
    half->child->work.vars[0] = 1;
    obj_release(holder);
    obj_release(ring);
}

/* Puts the ring with this radius around its target position */
#define RING_MOVE(obj, radius, tilt)                                                                 \
    {                                                                                                \
        ring_place(obj, (obj)->targetX, (obj)->targetY, (obj)->targetZ, radius, (obj)->timer, tilt); \
        ring_place_halves(obj, (obj)->targetX, (obj)->targetY, (obj)->targetZ, radius);              \
    }

/* Makes the ring: 12 pictures (the head and its nodes) turn around the middle. An empty holder and two halves
 * that hit follow it (ring_half_follow). */
void magikoopa_cast_release(struct Actor *obj)
{
    struct Actor *head;
    struct Actor *holder;
    struct Actor *piece0;
    struct Actor *piece1;
    struct DrawNode *node;
    struct SpriteNode *tail;
    s32 i;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        effect_spawn_at(0x12E2, BASE_PX(obj), obj);
        head = obj_spawn(obj->part, 0x412E, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                         obj->baseZ / 0x100 + 0x30, obj->sprite->oam.bits.flipX, 1);
        sprite_set_action(head, 1, 0, 0);
        gRingAction = 1;
        gRingNextAction = 0;
        obj->child = head;
        head->flags.bits.noShadow = 1;
        pass_hit_flags(head, obj);
        head->handler68 = actor_end_attack;
        share_attack(head, obj);
        head->drawGroup = obj->drawGroup;

        switch (obj->work.pick.variant)
        {
        case 0:
            head->targetX = obj->baseX - 0x1000;
            head->targetY = obj->baseY + 0x200;
            head->targetZ = obj->baseZ + 0x3000;
            head->timer = 0;
            head->work.ringFall.tilt = 0;
            head->work.ringFall.direction =
                arc_tan2((0x4000 - head->targetX) / 0x100, (0x4000 - head->targetY) / 0x100) >> 8;
            head->work.ringFall.speed = 0x200;
            head->state = ring_fall_rise;
            break;
        case 1:
        {
            struct ActorPart *home;

            head->u.dx = obj->baseX / 0x100 - 0x10;
            head->dy = obj->baseY / 0x100 + 2;
            head->dh = obj->baseZ / 0x100 + 0x30;
            head->targetX = head->u.dx << 8;
            head->targetY = head->dy << 8;
            head->targetZ = head->dh << 8;
            head->work.ringSweep.x = (home = obj->target->part)->homeX + 0x3000;
            head->work.ringSweep.y = home->homeY;
            head->work.ringSweep.tilt = 0xC;
            head->work.ringSweep.speed = 0x180;
            head->timer = 0;
            head->state = ring_sweep_approach;
            break;
        }
        case 2:
        {
            struct ActorPart *home;

            head->u.dx = obj->baseX / 0x100 - 0x10;
            head->dy = obj->baseY / 0x100 + 2;
            head->dh = obj->baseZ / 0x100 + 0x30;
            head->targetX = head->u.dx << 8;
            head->targetY = head->dy << 8;
            head->targetZ = head->dh << 8;
            head->work.ringLoop.x = (home = obj->target->part)->homeX + 0x2800;
            head->work.ringLoop.y = home->homeY;
            head->work.ringLoop.tilt = 0x1000;
            head->work.ringLoop.turn = 0x160;
            head->timer = 0;
            head->state = ring_loop_approach;
            break;
        }
        }

        tail = ACTOR_NODE(head);
        node = sprite_node_take();
        head->node = node;
        node->sprite = head->sprite;
        node->chain = ACTOR_NODE(head);
        for (i = 0; i < 11; i++)
        {
            tail->next = sprite_node_alloc(head->posX, head->posY, head->posZ);
            tail = tail->next;
        }
        tail->next = NULL;

        holder = obj_spawn(head->part, 0x700C, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2, 0,
                           obj->sprite->oam.bits.flipX, 1);
        head->child = holder;
        holder->flags.bits.noShadow = 1;
        holder->drawGroup = obj->drawGroup;
        holder->drawDepth = 0x7F;
        holder->state = NULL;

        piece0 = obj_spawn(holder->part, 0x412F, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                           obj->baseZ / 0x100 + 0x30, obj->sprite->oam.bits.flipX, 1);
        holder->child = piece0;
        piece0->flags.bits.noShadow = 1;
        pass_hit_flags(piece0, obj);
        piece0->handler68 = actor_end_attack;
        share_attack(piece0, obj);
        obj_list_push_default(piece0);
        piece0->drawGroup = obj->drawGroup;
        piece0->work.vars[0] = 0;
        piece0->u.dx = obj->baseX / 0x100 - 0x10;
        piece0->dy = obj->baseY / 0x100 + 2;
        piece0->dh = obj->baseZ / 0x100 + 0x30;
        piece0->timer = 0;
        piece0->state = ring_half_follow;

        piece1 = obj_spawn(piece0->part, 0x412F, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                           obj->baseZ / 0x100 + 0x30, obj->sprite->oam.bits.flipX, 1);
        piece0->child = piece1;
        piece1->flags.bits.noShadow = 1;
        pass_hit_flags(piece1, obj);
        piece1->handler68 = actor_end_attack;
        share_attack(piece1, obj);
        obj_list_push_default(piece1);
        piece1->drawGroup = obj->drawGroup;
        piece1->work.vars[0] = 0;
        piece1->u.dx = obj->baseX / 0x100 - 0x10;
        piece1->dy = obj->baseY / 0x100 + 2;
        piece1->dh = obj->baseZ / 0x100 + 0x30;
        piece1->timer = 1;
        piece1->state = ring_half_follow;

        obj->state = magikoopa_cast_end;
        play_sound(0x110, -1);
    }
}

/* Flies to the upper left corner while it leans over. */
void ring_fall_rise(struct Actor *obj)
{
    s32 *angle;
    const s16 *cosTable;
    s32 speed;
    s32 mask;

    RING_MOVE(obj, 0x22, obj->work.ringFall.tilt);
    speed = obj->work.ringFall.speed / 0x100;
    cosTable = gCosineTable;
    angle = &obj->work.ringFall.direction;
    mask = 0xFF;
    obj->targetX += speed * (cosTable[(u8)*angle] / 0x40);
    speed = obj->work.ringFall.speed / 0x100;
    obj->targetY += speed * (gSineTable[*angle & mask] / 0x40);
    if (obj->work.ringFall.tilt <= 0x37)
    {
        obj->work.ringFall.tilt++;
    }
    obj->timer = (obj->timer + 2) & mask;
    if (obj->targetX <= 0x4000 && obj->targetY <= 0x4000)
    {
        obj->targetX = 0x4000;
        obj->targetY = 0x4000;
        obj->work.ringFall.wait = 0;
        obj->state = ring_fall_aim;
    }
}

void ring_fall_aim(struct Actor *obj)
{
    RING_MOVE(obj, 0x22, obj->work.ringFall.tilt);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->work.ringFall.tilt <= 0x37)
    {
        obj->work.ringFall.tilt++;
    }
    if (--obj->work.ringFall.wait <= 0)
    {
        obj->state = ring_fall_wind_up;
        obj->work.ringFall.direction =
            arc_tan2((0 - obj->targetX) / 0x100, (0xF000 - obj->targetY) / 0x100) >> 8;
        obj->work.ringFall.speed = 0x180;
        obj->timer = 0;
    }
}

void ring_fall_wind_up(struct Actor *obj)
{
    s32 phase;

    RING_MOVE(obj, 0x22, obj->work.ringFall.tilt);
    phase = ((u16)obj->timer + 4) & 0xFF;
    phase--;
    obj->timer = phase;
    if (phase <= 0)
    {
        obj->state = ring_fall_drop;
        play_sound(0x10F, -1);
    }
}

/* Down across the field and off the screen. */
void ring_fall_drop(struct Actor *obj)
{
    s32 *speedPtr;
    s32 *anglePtr;
    const s16 *cosTable;
    s32 speed;
    s32 mask;
    s32 delta;

    RING_MOVE(obj, 0x22, obj->work.ringFall.tilt);
    speedPtr = &obj->work.ringFall.speed;
    speed = *speedPtr / 0x100;
    cosTable = gCosineTable;
    anglePtr = &obj->work.ringFall.direction;
    mask = 0xFF;
    delta = speed * (cosTable[(u8)*anglePtr] / 0x40);
    obj->targetX += delta;
    delta = (*speedPtr / 0x100) * (gSineTable[*anglePtr & mask] / 0x40);
    obj->targetY += delta;
    obj->timer = (obj->timer + 4) & mask;
    if (obj->targetY > 0xF000)
    {
        ring_release(obj);
    }
}

/* Stops in front of the hero. */
void ring_sweep_approach(struct Actor *obj)
{
    s32 startX;
    s32 startY;
    s32 travelled;
    s32 spanX;
    s32 spanY;

    obj->targetX -= 0x180;
    startX = obj->u.dx << 8;
    travelled = startX - obj->targetX;
    spanX = startX - obj->work.ringSweep.x;
    startY = obj->dy << 8;
    spanY = startY - obj->work.ringSweep.y;
    obj->targetY = startY - ((spanY * travelled) / spanX);
    RING_MOVE(obj, 0x22, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->targetX < obj->work.ringSweep.x)
    {
        obj->work.ringSweep.x -= 0x30;
        obj->dy = 0;
        obj->state = ring_sweep_hold;
    }
}

void ring_sweep_hold(struct Actor *obj)
{
    RING_MOVE(obj, 0x22, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (--obj->dy <= 0)
    {
        obj->dy = 0;
        obj->state = ring_sweep_wind_up;
    }
}

void ring_sweep_wind_up(struct Actor *obj)
{
    RING_MOVE(obj, 0x22, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (--obj->dy <= 0)
    {
        obj->dy = obj->work.ringSweep.y / 0x100;
        obj->state = ring_sweep_pass;
        play_sound(0x10F, -1);
    }
}

/* Over the hero to the other side. */
void ring_sweep_pass(struct Actor *obj)
{
    s32 startX;
    s32 startY;
    s32 travelled;
    s32 span;
    s32 drop;
    register s32 angle asm("r1");

    angle = obj->work.ringSweep.speed;
    obj->targetX -= angle;
    startX = obj->u.dx << 8;
    travelled = startX - obj->targetX;
    span = startX - obj->work.ringSweep.x;
    startY = obj->dy << 8;
    drop = startY - obj->work.ringSweep.y;
    obj->targetY = startY - ((drop * travelled) / span);
    RING_MOVE(obj, 0x22, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (obj->targetX < obj->target->part->homeX - 0x3000)
    {
        obj->state = ring_sweep_hold_behind;
        obj->dh = 0x30;
    }
}

void ring_sweep_hold_behind(struct Actor *obj)
{
    RING_MOVE(obj, 0x22, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (--obj->dh <= 0)
    {
        obj->state = ring_sweep_wind_up_behind;
        obj->dh = 0;
    }
}

void ring_sweep_wind_up_behind(struct Actor *obj)
{
    RING_MOVE(obj, 0x22, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (--obj->dh <= 0)
    {
        obj->state = ring_sweep_return;
        obj->dh = 0x22;
        obj->work.ringSweep.speed = 0x180;
        play_sound(0x10F, -1);
    }
}

/* Back over the hero to the Magikoopa, where it shrinks away. */
void ring_sweep_return(struct Actor *obj)
{
    s32 endX;
    s32 endY;
    s32 remX;
    s32 span;
    s32 lift;
    register s32 speed asm("r1");

    speed = obj->work.ringSweep.speed;
    obj->targetX += speed;
    endX = obj->u.dx << 8;
    remX = endX - obj->targetX;
    span = endX - obj->work.ringSweep.x;
    endY = obj->dy << 8;
    lift = endY - obj->work.ringSweep.y;
    obj->targetY = endY - ((lift * remX) / span);
    RING_MOVE(obj, obj->dh, obj->work.ringSweep.tilt);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (obj->targetX > ((obj->u.dx - 0x18) << 8))
    {
        gRingNextAction = 2;
        obj->targetZ -= 0x120;
        if (obj->dh > 0)
        {
            obj->dh--;
        }
        else
        {
            ring_release(obj);
        }
    }
    if (obj->targetX > (obj->u.dx << 8))
    {
        ring_release(obj);
    }
}

void ring_loop_approach(struct Actor *obj)
{
    s32 startX;
    s32 startY;
    s32 doneX;
    s32 spanX;
    s32 spanY;

    obj->targetX -= 0x280;
    startX = obj->u.dx << 8;
    doneX = startX - obj->targetX;
    spanX = startX - obj->work.ringLoop.x;
    startY = obj->dy << 8;
    spanY = startY - obj->work.ringLoop.y;
    obj->targetY = startY - ((spanY * doneX) / spanX);
    RING_MOVE(obj, 0x22, obj->work.ringLoop.tilt / 0x100);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->targetX < obj->work.ringLoop.x)
    {
        obj->targetX = obj->work.ringLoop.x;
        obj->targetY = obj->work.ringLoop.y;
        obj->dh = 0x96;
        obj->state = ring_loop_hold;
    }
}

void ring_loop_hold(struct Actor *obj)
{
    RING_MOVE(obj, 0x22, obj->work.ringLoop.tilt / 0x100);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (--obj->dh <= 0)
    {
        obj->dh = 0;
        obj->state = ring_loop_wind_up;
    }
}

/* The other hero is 32 pixels above or below: works out how far the ring turns per frame on the way there. */
void ring_loop_wind_up(struct Actor *obj)
{
    RING_MOVE(obj, 0x22, obj->work.ringLoop.tilt / 0x100);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (--obj->dh <= 0)
    {
        if (obj->targetY <= 0x5FFF)
        {
            obj->work.ringLoop.y = 0x2000;
        }
        else
        {
            obj->work.ringLoop.y = -0x2000;
        }
        obj->work.ringLoop.turn = 0x800000 / obj->work.ringLoop.y;
        obj->u.dx = 0x160;
        obj->dy = 0x22;
        obj->state = ring_loop_pass;
        play_sound(0x10F, -1);
    }
}

void ring_loop_pass(struct Actor *obj)
{
    register s16 *step asm("r1") = &obj->u.dx;

    obj->targetX -= *step;
    RING_MOVE(obj, 0x22, obj->work.ringLoop.tilt / 0x100);
    obj->timer = (obj->timer + 4) & 0xFF;
    if (obj->targetX <= 0x7FF)
    {
        obj->state = ring_loop_turn;
    }
}

/* Turns around to the row of the other hero. */
void ring_loop_turn(struct Actor *obj)
{
    if (obj->work.ringLoop.y >= 0)
    {
        obj->targetY += 0x100;
        obj->work.ringLoop.tilt += obj->work.ringLoop.turn;
        obj->work.ringLoop.y -= 0x100;
        if (obj->work.ringLoop.y <= 0)
        {
            obj->state = ring_loop_return;
        }
    }
    else
    {
        obj->targetY -= 0x100;
        obj->work.ringLoop.tilt += obj->work.ringLoop.turn;
        obj->work.ringLoop.y += 0x100;
        if (obj->work.ringLoop.y >= 0)
        {
            obj->state = ring_loop_return;
        }
    }
    RING_MOVE(obj, 0x22, obj->work.ringLoop.tilt / 0x100);
    obj->timer = (obj->timer + 2) & 0xFF;
    obj->u.dx = 0x160;
    play_sound(0x10F, -1);
}

/* Back over the other hero to the Magikoopa, where it shrinks away. */
void ring_loop_return(struct Actor *obj)
{
    register s16 *speed asm("r1") = &obj->u.dx;

    obj->targetX += *speed;
    RING_MOVE(obj, obj->dy, obj->work.ringLoop.tilt / 0x100);
    obj->timer = (obj->timer + 2) & 0xFF;
    if (obj->targetX > obj->work.ringLoop.x - 0x3000)
    {
        gRingNextAction = 2;
        if (obj->dy > 0)
        {
            obj->dy--;
        }
        else
        {
            ring_release(obj);
        }
    }
    if (obj->targetX > obj->work.ringLoop.x)
    {
        ring_release(obj);
    }
}

/* Puts the pictures on a circle around (cx, cy, ch): angle is the first one's place on it, tilt turns the
 * circle around the upright axis (both 256 for a full turn). Switches the picture once the action under way is
 * over. */
void ring_place(struct Actor *obj, s32 cx, s32 cy, s32 ch, s32 radius, s32 angle, s32 tilt)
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

    if (obj->sprite->flags.bits.animDone && gRingAction != gRingNextAction)
    {
        sprite_set_action(obj, gRingNextAction, 0, 0);
        if ((gRingAction = gRingNextAction) == 2)
            obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    }
    spread = (gCosineTable[angle & 0xFF] / 0x40) * radius;
    ringY = (gCosineTable[tilt & 0xFF] / 0x40) * (spread / 0x100);
    obj->posX = (gSineTable[tilt & 0xFF] / 0x40) * (spread / 0x100) + cx;
    obj->posY = ringY + cy;
    obj->posZ = (gSineTable[angle & 0xFF] / 0x40) * radius + ch;
    get_screen_pos(obj, screen);
    obj->child->posX = cx;
    obj->child->posY = cy;
    obj->child->posZ = 0;
    for (node = ACTOR_NODE(obj), i = 0; node != NULL; node = node->next, i++)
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

/* Goes where ring_place_halves tells it, until the ring is gone (work.pick.variant). */
void ring_half_follow(struct Actor *obj)
{
    s32 screenPos[3];

    obj->posX = obj->u.dx * 0x100;
    obj->posY = obj->dy * 0x100;
    obj->posZ = obj->dh * 0x100;
    get_screen_pos(obj, screenPos);
    if (obj->work.pick.variant != 0)
    {
        obj_release(obj);
    }
}

/* The ring hits at its top and its bottom. */
void ring_place_halves(struct Actor *obj, s32 x, s32 y, s32 h, s32 depthOfs)
{
    struct Actor *child = obj->child;
    struct Actor *grandchild = child->child;

    child->u.dx = grandchild->u.dx = x / 0x100;
    child->dy = grandchild->dy = y / 0x100;
    child->dh = h / 0x100 + depthOfs;
    grandchild->dh = h / 0x100 - depthOfs;
}

void magikoopa_cast_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        if (obj->work.pick.variant == 0)
        {
            obj->state = enemy_go_home_when_there;
        }
        else
        {
            if (obj->work.pick.variant == 1)
            {
                obj->work.pick.frame = 0;
            }
            else
            {
                obj->work.pick.frame = 0x96;
            }
            obj->state = magikoopa_cast_end_wait;
        }
    }
}

/* The ring goes over one hero, turns and comes back over the other. */
s32 magikoopa_cast_looping_ring(struct Actor *obj)
{
    obj->work.pick.variant = 2;
    obj->state = magikoopa_cast_start;
    return 1;
}

/* The ring goes over the hero and comes back. */
s32 magikoopa_cast_sweeping_ring(struct Actor *obj)
{
    obj->work.pick.variant = 1;
    obj->state = magikoopa_cast_start;
    return 1;
}

/* The ring comes from the upper left. */
s32 magikoopa_cast_falling_ring(struct Actor *obj)
{
    obj->work.pick.variant = 0;
    obj->state = magikoopa_cast_start;
    return 1;
}

void magikoopa_cast_end_wait(struct Actor *obj)
{
    if (--obj->work.pick.frame < 0)
    {
        obj->state = enemy_go_home_when_there;
    }
}

void magikoopa_cast_start(struct Actor *obj)
{
    if (!is_state_busy())
    {
        sprite_set_action(obj, 2, 0, 0);
        play_sound(0x118, -1);
        obj->state = magikoopa_cast_raise_wand;
    }
}

void magikoopa_cast_raise_wand(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        effect_spawn_at(0x12D5, BASE_PX(obj), obj);
        obj->state = magikoopa_cast_charge;
    }
}

void magikoopa_cast_charge(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = magikoopa_cast_release;
    }
}
