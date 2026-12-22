/* Attacks of enemies: Yo Bro's yo-yo (yo_bro_yoyo_*, yoyo_*), the Koopalings Larry and Ludwig whirling round
 * the bros (koopaling_whirl_*), Larry's tennis (larry_tennis_*, tennis_ball_*), Wendy's rings
 * (wendy_rings_*, wendy_ring_*), and Queen Bean's punches and the beans she throws (queen_bean_punch_*,
 * queen_bean_throw_*, beanie_bean_*). The functions of one attack do not stand together. */

#include "global.h"
#include "struct/actor_part.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "gfx/sprite_objects.h"
#include "scene/scene_obj_states.h"
#include "gfx/sprite_list.h"
#include "effect/particle_points.h"
#include "actor/actor_candidates.h"
#include "actor/actor_inline.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "struct/actor.h"
#include "struct/task.h"

/* The action (or the sprite) for the bro it attacks. */
#define FOR_BRO(obj, mario, luigi) (-(obj)->target->part->id != -PART_ID_MARIO ? (luigi) : (mario))

#define GO_HOME(obj, speed)                             \
    {                                                   \
        path_set_end(obj, HOME_PX((obj)->part), 0x100); \
        path_set_speed(obj, speed);                     \
    }

/* It is done and stands as before. */
#define ATTACK_OVER(obj)                   \
    {                                      \
        sprite_set_action(obj, -1, -1, 0); \
        (obj)->state = NULL;               \
    }

/* Moves an object from where it appeared, in pixels. */
#define MOVE_BY(obj, dx, dy, dz)                 \
    {                                            \
        (obj)->posX = (obj)->baseX += (dx) << 8; \
        (obj)->posY = (obj)->baseY += (dy) << 8; \
        (obj)->posZ = (obj)->baseZ += (dz) << 8; \
    }

#define SOUND_WALK 0x11B

/* The ball gets smaller or bigger with every stroke; an entry is 1 + the shadow, or 0 for none. */
#define BALL_SHADOW(ball, stroke)                                           \
    {                                                                       \
        if (gTennisBallShadows[stroke] != 0)                                \
            (ball)->showFlags.bits.shadow = gTennisBallShadows[stroke] - 1; \
        else                                                                \
            (ball)->flags.bits.noShadow = 1;                                \
    }

/* The way along an axis from one end of the path to the other */
#define PATH_SPAN(span, target)     \
    {                               \
        s32 ends = target;          \
        s32 to = PATH_TO(ends);     \
        s16 from = PATH_FROM(ends); \
                                    \
        span = to - from;           \
    }

/* Sets a bean off to (targetX, targetY), `step` (8.8) pixels per frame on the ground: dh frames. */
#define BEAN_FLY(bean, step)                           \
    {                                                  \
        s32 dx = (bean)->targetX - (bean)->baseX;      \
        s32 dy = (bean)->targetY - (bean)->baseY;      \
        s32 frames = SQRT(dx * dx + dy * dy) / (step); \
        s32 fall = (bean)->baseZ / (frames * frames);  \
        s32 *beanFall = &(bean)->work.bean.fall;       \
                                                       \
        if (fall <= 1)                                 \
        {                                              \
            if (fall < -1)                             \
                *beanFall = -fall;                     \
            else                                       \
                *beanFall = 2;                         \
        }                                              \
        else                                           \
            *beanFall = fall;                          \
        (bean)->u.dx = dx / 0x100;                     \
        (bean)->dy = dy / 0x100;                       \
        (bean)->dh = frames;                           \
        (bean)->timer = 0;                             \
    }

#define YOYO_STRING_NODES 5

/* The dust of somebody who runs to the left and to the right */
#define EFFECT_DUST_LEFT 0x2677
#define EFFECT_DUST_RIGHT 0x2680
#define EFFECT_BEAN_DUST_LEFT 0x2971
#define EFFECT_BEAN_DUST_RIGHT 0x297A

/* Ellipse around the bros on which the Koopaling circles */
#define WHIRL_LEFT 25
#define WHIRL_RIGHT 48
#define WHIRL_Y 108
#define WHIRL_RADIUS_X 48
#define WHIRL_RADIUS_Y 36
#define WHIRL_LAPS 6
#define WHIRL_LAPS_WITH_BROS 2

/* ActorWork.whirl.flags */
#define WHIRL_BROS_REACTED 1
#define WHIRL_STANDS_UP 2

/* The Koopaling circles faster and faster, in 8.8 of 1/256 of a lap per frame. */
struct WhirlSpeeds
{
    u16 step[4];
};

extern const struct WhirlSpeeds gKoopalingWhirlSpeeds[];
extern const u16 gKoopalingWhirlSpeedChanges[][4]; /* laps in 1/256 after which the next speed begins */
extern const u16 gKoopalingWhirlSounds[]; /* one for each speed, 0: none */
/* by the number of strokes so far */
extern const u16 gLarryTennisChances[]; /* of hitting back, percent */
extern u32 gTennisBallFrames[]; /* of the flight */
extern u16 gTennisBallSizes[]; /* 8.8 */
extern u32 gTennisBallDamage[]; /* ActorPart.onceScale */
extern u16 gTennisBallShadows[];

/* The yo-yo, and the string between it and his hand, which is drawn at several places. */
void yo_bro_yoyo_throw(struct Actor *obj)
{
    struct Actor *yoyo;
    struct Actor *string;
    struct SpriteNode *tail;
    struct SpriteNode *node;
    s32 i;

    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(obj, FOR_BRO(obj, 5, 8));
        yoyo = actor_spawn_child(obj, FOR_BRO(obj, 0x40A7, 0x40A8), NULL);
        yoyo->posX = yoyo->baseX = obj->baseX - (27 << 8);
        yoyo->posY = yoyo->baseY = obj->baseY + (2 << 8);
        yoyo->posZ = yoyo->baseZ = obj->baseZ + (15 << 8);
        yoyo->drawDepth = obj->drawDepth - 1;
        yoyo->state = yoyo_start;
        yoyo->showFlags.bits.shadow = 1;
        string = actor_spawn(obj->part, 0x40A9, obj->baseX / 0x100 - 0xE, obj->baseY / 0x100 - 1,
                             obj->baseZ / 0x100 + 0x10, obj->sprite->oam.bits.flipX, 1);
        yoyo->child = string;
        sprite_set_action(string, 0, 0, 0);
        string->state = yoyo_string_update;
        string->showFlags.bits.shadow = 0;
        /* the string itself counts as the node before the first */
        tail = ACTOR_NODE(string);
        DRAW_AT_NODES(string);
        for (i = 0; i < YOYO_STRING_NODES; i++)
        {
            node = sprite_node_alloc(string->posX, string->posY, string->posZ);
            tail->next = node;
            tail = node;
        }
        tail->next = NULL;
        obj->state = yo_bro_yoyo_catch;
    }
}

/* Spreads the pieces of the string evenly between the hand and the yo-yo. */
void yoyo_string_update(struct Actor *obj)
{
    struct ActorPart *part;
    struct SpriteNode *anchor;
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    s32 targetY;
    s32 stepX;
    s32 stepY;
    s32 stepZ;
    struct SpriteNode *node;
    s32 i;

    part = obj->part;
    node = ACTOR_NODE(&part->body);
    anchor = ACTOR_NODE(part->body.child);
    baseX = node->x - 0xE00;
    targetY = node->y;
    baseY = targetY - 0x100;
    baseZ = node->z + 0x1000;
    stepX = anchor->x - baseX;
    targetY += 0x100;
    stepY = anchor->y - targetY;
    stepZ = anchor->z - baseZ;
    for (node = ACTOR_NODE(obj), i = 1; node != NULL; node = node->next, i++)
    {
        node->x = (stepX * i) / 6 + baseX;
        node->y = (stepY * i) / 6 + baseY;
        node->z = (stepZ * i) / 6 + baseZ;
    }
}

void yoyo_start(struct Actor *obj)
{
    struct ActorPart *part = obj->target->part;

    path_set_end(obj, part->homeX / 0x100, part->homeY / 0x100, part->homeZ / 0x100 + 4, 0x100);
    path_set_speed(obj, 0x300);
    obj->drawDepth = part->body.drawDepth - 1;
    contact_list_add_enemy(obj);
    obj->handlers[CONTACT_JUMP] = yoyo_on_jump;
    obj->state = yoyo_fly;
    play_sound(0x89, -1);
}

/* Waits until the yo-yo is back. */
void yo_bro_yoyo_catch(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        PLAY_ONCE(obj, FOR_BRO(obj, 6, 9));
        obj->state = yo_bro_yoyo_end;
    }
}

/* Yo Bro throws his yo-yo at the bro, who has to jump over it. With an argument he only pretends to. */
u32 yo_bro_yoyo_start(struct Actor *obj)
{
    obj->state = obj->work.pick.variant != 0 ? yo_bro_yoyo_feint : yo_bro_yoyo_wind_up;
    return 1;
}

/* A jump does not stop it. */
s32 yoyo_on_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    return 1;
}

void yoyo_fly(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, 1, 0, 0);
        path_set_frames(obj, 4);
        effect_spawn_at(FOR_BRO(obj, 0x20CD, 0x20D5), BASE_PX(obj), obj);
        obj->state = yoyo_turn;
        sound_stop_song(0x89);
        play_sound(0x41, -1);
    }
}

void yo_bro_yoyo_feint(struct Actor *obj)
{
    PLAY_ONCE(obj, FOR_BRO(obj, 0x11, 0x12));
    obj->state = yo_bro_yoyo_feint_end;
}

void yo_bro_yoyo_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        ATTACK_OVER(obj);
    }
}

void yo_bro_yoyo_wind_up(struct Actor *obj)
{
    PLAY_ONCE(obj, FOR_BRO(obj, 0xF, 0x10));
    obj->state = yo_bro_yoyo_swing;
    play_sound(0x89, -1);
}

/* At the bro it stays for a moment before it goes back. */
void yoyo_turn(struct Actor *obj)
{
    struct Actor *src;

    if (path_advance(obj) == 0)
    {
        src = &obj->part->body;
        path_set_end(obj, src->baseX / 0x100 - 0x1B, src->baseY / 0x100 + 2, src->baseZ / 0x100 + 0xF, 0x100);
        path_set_speed(obj, 0x600);
        sprite_set_action(obj, 0, 0, 0);
        obj->state = yoyo_return;
        sound_stop_song(0x41);
    }
}

void yo_bro_yoyo_feint_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(obj, FOR_BRO(obj, 0xA, 0xB));
        obj->state = yo_bro_yoyo_end;
    }
}

void yo_bro_yoyo_swing(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(obj, FOR_BRO(obj, 4, 7));
        obj->state = yo_bro_yoyo_throw;
        sound_stop_song(0x89);
    }
}

void yoyo_return(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        actor_release(obj->child);
        actor_release(obj);
    }
}

void koopaling_whirl_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->u.dx = WHIRL_RIGHT - WHIRL_LEFT;
        obj->dy = 0;
        path_set_end(obj, 96 - obj->u.dx / 2, WHIRL_Y, 0, 0x100);
        path_set_speed(obj, 0x300);
        sprite_set_action(obj, 0xA, 0, 0);
        effect_spawn_at(0x2669, BASE_PX(obj), obj);
        obj->state = koopaling_whirl_arrive;
    }
}

void koopaling_whirl_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = koopaling_whirl_on_touch;
        obj->handlers[CONTACT_HAMMER] = koopaling_whirl_on_hammer;
        obj->ground = 0;
        obj->dhStep =
            gKoopalingWhirlSpeeds[obj->work.whirl.level].step[0] * (obj->work.whirl.clockwise * 2 - 1);
        obj->dy = 0;
        obj->motionSpeed = 0;
        obj->timer = 0;
        obj->state = koopaling_whirl_circle;
        if (gKoopalingWhirlSounds[0] != 0)
            play_sound(gKoopalingWhirlSounds[0], -1);
    }
}

/* Goes on to the next speed after `way`, the laps so far in 1/0x10000. */
static inline void koopaling_whirl_change_speed(struct Actor *obj, s32 way)
{
    if (way > (gKoopalingWhirlSpeedChanges[obj->work.whirl.level][obj->dy] << 8))
    {
        if (gKoopalingWhirlSounds[obj->dy] != 0)
        {
            sound_stop_song(gKoopalingWhirlSounds[obj->dy]);
        }
        obj->dy++;
        if (gKoopalingWhirlSounds[obj->dy] != 0)
        {
            play_sound(gKoopalingWhirlSounds[obj->dy], -1);
        }
        obj->dhStep =
            gKoopalingWhirlSpeeds[obj->work.whirl.level].step[obj->dy] * (obj->work.whirl.clockwise * 2 - 1);
    }
}

/* After the last lap it is too late for the hammer. */
void koopaling_whirl_circle(struct Actor *obj)
{
    koopaling_whirl_move(obj);
    if (obj->work.whirl.clockwise != 0)
    {
        if (obj->dy <= 2)
            koopaling_whirl_change_speed(obj, (obj->timer << 16) + obj->ground);
    }
    else if (obj->dy <= 2)
        koopaling_whirl_change_speed(obj, (obj->timer << 16) - obj->ground);
    if ((obj->ground >= 0x10000 || obj->ground <= -0x10000))
    {
        obj->ground %= 0x10000;
        if (++obj->timer >= WHIRL_LAPS)
        {
            effect_spawn_at(0x2697, obj->u.dx / 2 + 0x19, 0x6C, 0, NULL);
            contact_list_remove(obj);
            obj->work.whirl.flags = 0;
            obj->timer = 0;
            obj->dhStep = (obj->work.whirl.clockwise * 2 - 1) * 0x300;
            gWorld->turnFlags.bits.canDodge = 0;
            obj->state = koopaling_whirl_carry_bros;
            play_sound(0x116, -1);
        }
    }
    if (obj->motionSpeed == 0)
    {
        effect_spawn_at(((obj->ground / 0x100) & 0xFF) < 0x80 ? EFFECT_DUST_LEFT : EFFECT_DUST_RIGHT,
                        BASE_PX(obj), obj);
        obj->motionSpeed = 4;
    }
    obj->motionSpeed--;
}

void koopaling_whirl_carry_bros(struct Actor *obj)
{
    koopaling_whirl_move(obj);
    if ((obj->ground >= 0x10000 || obj->ground <= -0x10000))
    {
        obj->ground %= 0x10000;
        if (++obj->timer >= WHIRL_LAPS_WITH_BROS)
            obj->state = koopaling_whirl_go_home;
        if (gKoopalingWhirlSounds[obj->dy] != 0)
            sound_stop_song(gKoopalingWhirlSounds[obj->dy]);
    }
    if (obj->work.whirl.flags == 0)
    {
        koopaling_whirl_set_bros_state(koopaling_whirl_bro_is_carried);
        obj->work.whirl.flags = WHIRL_BROS_REACTED;
    }
    if (obj->motionSpeed == 0)
    {
        effect_spawn_at(((obj->ground / 0x100) & 0xFF) < 0x80 ? EFFECT_DUST_LEFT : EFFECT_DUST_RIGHT,
                        BASE_PX(obj), obj);
        obj->motionSpeed = 6; /* effect countdown */
    }
    obj->motionSpeed--;
}

/* The middle of the ellipse goes to and fro between the bros as well. */
void koopaling_whirl_move(struct Actor *obj)
{
    s32 angle;
    s32 centerX;

    angle = (obj->ground / 0x100) & 0xFF;
    centerX = (angle - 0x40) & 0xFF;
    if (centerX <= 0x7F)
        centerX = (obj->u.dx * (centerX & 0xFF)) / 0x80 + WHIRL_LEFT;
    else
        centerX = WHIRL_RIGHT - (obj->u.dx * ((centerX - 0x80) & 0xFF)) / 0x80;
    obj->posX = (gCosineTable[angle] / 0x40) * WHIRL_RADIUS_X + (centerX << 8);
    obj->posY = (gSineTable[angle] / 0x40) * WHIRL_RADIUS_Y + (WHIRL_Y << 8);
    obj->ground += obj->dhStep;
}

/* He bounces the ball on the ground before he serves. */
void larry_tennis_bounce_ball(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->work.tennis.count != 0)
        {
            if (obj->timer == 0)
            {
                effect_spawn_at(0x2700, BASE_PX(obj), obj);
                obj->timer = 999;
            }
            obj->timer--;
        }
        else
        {
            PLAY_ONCE(obj, 5);
            obj->state = larry_tennis_serve;
        }
    }
}

void larry_tennis_serve(struct Actor *obj)
{
    struct Actor *ball;

    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(obj, 6);
        effect_spawn_at(0x270E, BASE_PX(obj), obj);
        ball = actor_spawn_child(obj, 0x4040, NULL);
        MOVE_BY(ball, -4, 1, 20);
        BALL_SHADOW(ball, obj->work.tennis.count);
        contact_list_add_enemy(ball);
        ball->handlers[CONTACT_HAMMER] = tennis_ball_on_hammer;
        ball->state = tennis_ball_start;
        obj->state = larry_tennis_follow_through;
        play_sound(0x85, -1);
    }
}

/* Decides shortly before the ball arrives if he gets it (gLarryTennisChances). Without a ball he is done. */
void larry_tennis_wait_for_ball(struct Actor *obj)
{
    struct Actor *ball = obj->child;

    if (ball == NULL)
    {
        obj->state = larry_tennis_go_home;
        return;
    }
    if (ball->baseX > ball->posX)
        return;
    /* still more than four frames to go */
    if (0x4000 - ball->progress > ball->motionStart * ball->motionSpeed / 0x100 * 4)
        return;
    if ((u32)rand_below(100, mt19937_next()) < gLarryTennisChances[obj->work.tennis.count])
    {
        PLAY_ONCE(obj, 0xF);
        obj->state = larry_tennis_hit_back;
        obj->work.tennis.count++;
    }
    else
        obj->state = larry_tennis_miss;
}

void larry_tennis_hit_back(struct Actor *obj)
{
    struct Actor *ball;

    PLAY_ONCE(obj, 0x10);
    ball = obj->child;
    if (ball == NULL)
    {
        ball = actor_spawn_child(obj, 0x4040, NULL);
        MOVE_BY(ball, 4, 1, 40);
        BALL_SHADOW(ball, obj->work.tennis.count);
    }
    contact_list_add_enemy(ball);
    ball->handlers[CONTACT_HAMMER] = tennis_ball_on_hammer;
    effect_spawn_at(0x2716, BASE_PX(obj), obj);
    ball->state = tennis_ball_start;
    obj->state = larry_tennis_follow_through;
    play_sound(0x6A, -1);
}

void tennis_ball_start(struct Actor *ball)
{
    struct ActorPart *bro = ball->target->part;
    u32 stroke = ball->part->body.work.tennis.count;

    path_set_end(ball, bro->homeX / 0x100 - 8, bro->homeY / 0x100, bro->homeZ / 0x100 + 16, -1);
    path_set_jump(ball, gTennisBallFrames[stroke], 80);
    ball->part->onceScale = gTennisBallDamage[stroke];
    ball->sprite->scaleX = ball->sprite->scaleY = gTennisBallSizes[stroke];
    ball->sprite->oam.bits.flipX = 1;
    ball->work.tennis.count = 0;
    ball->state = tennis_ball_fly;
}

/* It flies back to Larry. */
s32 tennis_ball_on_hammer(struct Actor *ball, struct Actor *bro, s32 kind)
{
    u32 result;

    result = hammer_contact_check(ball, bro, kind);
    if (result == 0)
    {
        struct ActorPart *larry = ball->part;
        struct Actor *thrower = &larry->body;

        path_set_end(ball, thrower->baseX / 0x100 + 4, thrower->baseY / 0x100 + 1,
                     thrower->baseZ / 0x100 + 40, -1);
        path_set_jump(ball, gTennisBallFrames[larry->body.work.tennis.count], 80);
        effect_spawn_at(0x2661, BASE_PX(bro), bro);
        ball->sprite->oam.bits.flipX = 0;
        ball->work.tennis.count = 0;
        ball->state = tennis_ball_fly;
    }
    return result;
}

/* When there are two rings, one flies in front of the bros and one behind them. */
void wendy_rings_throw(struct Actor *obj)
{
    struct ActorPart *mario;
    struct ActorPart *luigi;

    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(obj, 0xC);
        mario = gWorld->heroes[PARTY_MARIO];
        luigi = gWorld->heroes[PARTY_LUIGI];
        if (mario->body.mode.bits.side == SIDE_HERO)
        {
            if (luigi->body.mode.bits.side == SIDE_HERO)
            {
                wendy_ring_spawn(obj, &mario->body, -8, -2, 10, 2, wendy_ring_start_behind);
                wendy_ring_spawn(obj, &luigi->body, 8, 2, 10, 2, wendy_ring_start_front);
            }
            else
                wendy_ring_spawn(obj, &mario->body, 8, 2, 10, 2, wendy_ring_start_front);
        }
        else
            wendy_ring_spawn(obj, &luigi->body, -8, -2, 10, 2, wendy_ring_start_behind);
        obj->timer = 0;
        obj->state = wendy_rings_give_signal;
        play_sound(0x10E, -1);
    }
}

void wendy_ring_fly(struct Actor *obj)
{
    s32 broDepth;
    s32 depth;

    if (obj->sprite->flags.bits.mode == ANIM_HOLD_LAST && obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 1, 0, 0);
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_JUMP] = enemy_attack_hit;
    }
    broDepth = (s8)obj->target->drawDepth;
    if (obj->work.wendyRing.behind != 0)
        depth = broDepth - 2;
    else
        depth = broDepth + 2;
    obj->drawDepth = depth;
    if (wendy_ring_step_curve(obj) == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        contact_list_remove(obj);
        obj->part->enemyState--;
        obj->state = wendy_ring_wait_for_others;
    }
}

/* Wendy's timer is 0 while the rings are not ready, 1 when they are, 2 after her signal. */
void wendy_ring_wait_for_wendy(struct Actor *obj)
{
    if (obj->part->body.timer == 1)
        return;
    if (obj->part->body.timer == 0)
    {
        obj->timer--;
        if (obj->timer == 0)
            obj->part->body.timer = 1;
    }
    else
    {
        PLAY_ONCE(obj, 3);
        obj->state = wendy_ring_threaten;
        play_sound(0x88, -1);
    }
}

/* A ring has a half behind the bro and one in front of him. ActorPart.enemyState counts the halves that are
 * still flying. */
void wendy_ring_spawn(struct Actor *obj, struct Actor *bro, s16 dx, s16 dy, s16 dz, u16 shadow,
                      void (*state)(struct Actor *))
{
    struct Actor *back;
    struct Actor *front;
    struct Sprite *spriteB;

    back = actor_spawn_child(obj, 0x4041, NULL);
    front = actor_spawn_child(obj, 0x4042, NULL);
    front->posX = back->posX = front->baseX = back->baseX = back->baseX + (dx << 8);
    front->posY = back->posY = front->baseY = back->baseY = back->baseY + (dy << 8);
    front->posZ = back->posZ = front->baseZ = back->baseZ = back->baseZ + (dz << 8);
    back->target = bro;
    front->target = bro;
    spriteB = front->sprite;
    back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    spriteB->flags.bits.mode = ANIM_HOLD_LAST;
    back->state = state;
    front->state = state;
    front->drawDepth = obj->drawDepth + 1;
    back->drawDepth = obj->drawDepth - 1;
    front->work.wendyRing.behind = 0;
    back->work.wendyRing.behind = 1;
    obj->part->enemyState += 2;
    if (shadow != 0)
        front->showFlags.bits.shadow = shadow - 1;
    else
        front->flags.bits.noShadow = 1;
    front->flags.bits.noShadow = 1;
}

/* path_set_jump on the ground: y goes up to `peak` on its way, not the height. */
void wendy_ring_set_curve(struct Actor *obj, u32 speed, u32 peak)
{
    s32 toPeak;
    s32 fromPeak;
    s32 x;
    s32 y;
    u32 height;
    s32 spanX;
    s32 spanZ;
    s32 spanY;
    s32 len;

    x = (s16)obj->targetY << 8;
    y = (s16)(obj->targetY >> 16) << 8;
    height = arc_through_peak(&toPeak, &fromPeak, x, y, peak << 8);
    obj->arcHeight = height;
    peak = (s16)height;
    PATH_SPAN(spanX, obj->targetX);
    PATH_SPAN(spanZ, obj->targetZ);
    spanY = DIV(((toPeak * ((s32)peak - (s16)obj->targetY)) / 0x40) * toPeak, fromPeak * (fromPeak / 0x40));
    len = SQRT(spanX * spanX + spanY * spanY + spanZ * spanZ);
    obj->motionStart = len != 0 ? DIV((speed << 6) + len / 2, len) : 0x4000;
    obj->flags.bits.absTarget = 0;
    obj->dhStep = toPeak;
    obj->ground = fromPeak;
}

/* path_step for such a curve. */
u8 wendy_ring_step_curve(struct Actor *obj)
{
    s32 progress = obj->progress + (obj->motionStart * obj->motionSpeed) / 0x100;

    obj->timer = obj->progress;
    obj->progress = progress;
    if (progress < PATH_END)
    {
        obj->posX =
            (PATH_TO(obj->targetX) * progress + PATH_FROM(obj->targetX) * (PATH_END - progress)) / 0x40;
        obj->posZ =
            (PATH_TO(obj->targetZ) * progress + PATH_FROM(obj->targetZ) * (PATH_END - progress)) / 0x40;
        if (obj->ground == 0)
            obj->posY =
                (PATH_TO(obj->targetY) * progress + PATH_FROM(obj->targetY) * (PATH_END - progress)) / 0x40;
        else
            obj->posY = parabola_height(progress, obj->dhStep, obj->ground, obj->arcHeight << 8);
        return 1;
    }
    obj->posX = PATH_TO(obj->targetX) << 8;
    obj->posY = PATH_TO(obj->targetY) << 8;
    obj->posZ = PATH_TO(obj->targetZ) << 8;
    obj->flags.bits.absTarget = 1;
    return 0;
}

void wendy_ring_threaten(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 0x20;
        obj->state = wendy_ring_rise;
    }
}

void wendy_ring_wait_for_others(struct Actor *obj)
{
    if (obj->part->enemyState == 0)
    {
        obj->timer = 0x10;
        obj->state = wendy_ring_wait_for_wendy;
    }
}

void wendy_ring_start_front(struct Actor *obj)
{
    path_set_end(obj, obj->target->part->homeX / 0x100, obj->target->part->homeY / 0x100, obj->baseZ / 0x100,
                 0x100);
    wendy_ring_set_curve(obj, 0x380, 0xA4);
    obj->state = wendy_ring_fly;
}

void wendy_ring_start_behind(struct Actor *obj)
{
    path_set_end(obj, obj->target->part->homeX / 0x100, obj->target->part->homeY / 0x100, obj->baseZ / 0x100,
                 0x100);
    wendy_ring_set_curve(obj, 0x280, 0x3C);
    obj->state = wendy_ring_fly;
}

void wendy_rings_give_signal(struct Actor *obj)
{
    if (obj->timer != 0)
    {
        PLAY_ONCE(obj, 0xD);
        obj->state = wendy_rings_signal_end;
    }
}

/* Leaves sparks behind. */
void tennis_ball_fly(struct Actor *obj)
{
    if (obj->work.tennis.count == 0)
    {
        effect_spawn_at(0x264C, obj->baseX / 0x100, obj->baseY / 0x100 - 1, obj->baseZ / 0x100 - 1, obj);
        obj->work.tennis.count = 4;
    }
    obj->work.tennis.count--;
    path_step(obj);
    if (obj->flags.motion.done)
    {
        actor_release(obj);
        obj->state = NULL;
    }
}

void larry_tennis_go_home(struct Actor *obj)
{
    if (gWorld->blockingTasks == NULL)
    {
        GO_HOME(obj, 0x400);
        sprite_set_action(obj, 2, 0, 0);
        obj->state = larry_tennis_end;
        play_sound(SOUND_WALK, -1);
    }
}

/* The ball hits him. */
void larry_tennis_miss(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        bro_attack_hit(obj->target, obj, obj->posX / 0x100, obj->posZ / 0x100,
                       HIT_BY(obj->target) | HIT_HAMMER | HIT_COUNTER);
        obj->jumpInit = 0x1B45;
        obj->state = larry_tennis_go_home;
        play_sound(0xAD, -1);
    }
}

void larry_tennis_follow_through(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(obj, 0xD);
        obj->state = larry_tennis_get_ready;
    }
}

/* State of a bro: he turns round and round. */
void koopaling_whirl_bro_is_carried(struct Actor *bro)
{
    if (-bro->part->id != -PART_ID_MARIO)
        sprite_set_action(bro, 1, 0x2057, 0);
    else
        sprite_set_action(bro, 1, 0x2028, 0);
    bro->state = koopaling_whirl_bro_waits;
}

/* Gives the bros that are still in the battle a state. */
void koopaling_whirl_set_bros_state(void (*state)(struct Actor *obj))
{
    struct ActorPart *bro = gWorld->heroes[PARTY_MARIO];

    if (bro->body.mode.bits.side == SIDE_HERO)
        bro->body.state = state;
    bro = gWorld->heroes[PARTY_LUIGI];
    if (bro != NULL && bro->body.mode.bits.side == SIDE_HERO)
        bro->body.state = state;
}

s32 koopaling_whirl_on_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 hit = enemy_hit_by_hammer(obj, partner, kind);

    if (hit != 0)
        return hit;
    obj->state = koopaling_whirl_break_off;
    return 0;
}

/* It does not hurt anybody yet. */
s32 koopaling_whirl_on_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    return 0;
}

void koopaling_whirl_go_home(struct Actor *obj)
{
    GO_HOME(obj, 0x300);
    obj->work.whirl.flags = 0;
    obj->state = koopaling_whirl_come_out;
}

/* Wendy throws a ring around each bro. When she gives the signal they close, and the bros have to jump out
 * of them. */
u32 wendy_rings_start(struct Actor *obj)
{
    obj->state = wendy_rings_approach;
    obj->part->enemyState = 0;
    return 1;
}

/* Larry plays tennis with the bro, who has to hit the ball back with the hammer. The ball gets faster and
 * stronger with every stroke, until one of them misses it. */
u32 larry_tennis_start(struct Actor *obj)
{
    /* Step handler: hands the object over to larry_tennis_approach at normal speed (0x100). */
    obj->state = larry_tennis_approach;
    obj->motionSpeed = 0x100;
    return 1;
}

/* The Koopaling goes into the shell and circles the bros faster and faster until they are carried along; the
 * hammer stops it. */
u32 koopaling_whirl_start(struct Actor *obj)
{
    obj->state = koopaling_whirl_hide;
    return 1;
}

void wendy_ring_rise(struct Actor *obj)
{
    obj->timer--;
    if (obj->timer == 0)
    {
        PLAY_ONCE(obj, 5);
        obj->state = wendy_ring_close;
        play_sound(0xA3, -1);
    }
}

void wendy_rings_signal_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->timer++;
        sprite_set_action(obj, -1, -1, 0);
        obj->state = wendy_rings_go_home;
    }
}

void wendy_rings_approach(struct Actor *obj)
{
    path_set_end(obj, 0x8A, 0x6C, 0, 0x100);
    path_set_speed(obj, 0x380);
    sprite_set_action(obj, 0xA, 0, 0);
    obj->state = wendy_rings_wind_up;
    play_sound(SOUND_WALK, -1);
}

void larry_tennis_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        ATTACK_OVER(obj);
        sound_stop_song(SOUND_WALK);
    }
}

void larry_tennis_get_ready(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xE, 0, 0);
        obj->state = larry_tennis_wait_for_ball;
    }
}

void larry_tennis_approach(struct Actor *obj)
{
    path_set_end(obj, obj->work.tennis.x, obj->work.tennis.y, 0, 0x100);
    path_set_speed(obj, 0x300);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = larry_tennis_arrive;
    play_sound(SOUND_WALK, -1);
}

void koopaling_whirl_bro_waits(struct Actor *obj)
{
}

void koopaling_whirl_break_off(struct Actor *obj)
{
    GO_HOME(obj, 0x300);
    sprite_set_action(obj, 0xC, 0, 0);
    obj->state = koopaling_whirl_break_off_end;
}

void koopaling_whirl_come_out(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 0xB);
        if (gWorld->blockingTasks == NULL && obj->work.whirl.flags == 0)
        {
            koopaling_whirl_set_bros_state(koopaling_whirl_bro_is_hurt);
            obj->work.whirl.flags = WHIRL_BROS_REACTED;
        }
        effect_spawn_at(0x2689, BASE_PX(obj), obj);
        obj->state = koopaling_whirl_end;
    }
}

void koopaling_whirl_hide(struct Actor *obj)
{
    sprite_set_action(obj, 9, 0, 0);
    obj->state = koopaling_whirl_approach;
    play_sound(0x86, -1);
}

/* A bro who is down is not hit. */
void wendy_ring_close(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct Actor *bro;

        PLAY_ONCE(obj, 6);
        bro = obj->target;
        bro->mode.bits.hurt = bro->part->hp == 0;
        obj->state = wendy_ring_hurt;
    }
}

/* Waits until all rings are gone. */
void wendy_rings_go_home(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        GO_HOME(obj, 0x400);
        sprite_set_action(obj, 0xA, 0, 0);
        obj->state = wendy_rings_end;
        play_sound(SOUND_WALK, -1);
    }
}

void wendy_rings_wind_up(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 0xB);
        obj->state = wendy_rings_throw;
        sound_stop_song(SOUND_WALK);
    }
}

void larry_tennis_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 3);
        obj->state = larry_tennis_take_ball;
        sound_stop_song(SOUND_WALK);
    }
}

/* State of a bro when the Koopaling is back in its place. */
void koopaling_whirl_bro_is_hurt(struct Actor *obj)
{
    ATTACK_OVER(obj);
    enemy_attack_hit(&gWorld->slots[0]->body, obj, 0xFF);
}

void koopaling_whirl_break_off_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        ATTACK_OVER(obj);
    }
}

/* Waits for the bros to be free, to hurt them, and for its own animation. */
void koopaling_whirl_end(struct Actor *obj)
{
    if (gWorld->blockingTasks == NULL &&
        ((u8)obj->work.whirl.flags ^ WHIRL_BROS_REACTED) & WHIRL_BROS_REACTED)
    {
        koopaling_whirl_set_bros_state(koopaling_whirl_bro_is_hurt);
        obj->work.whirl.flags |= WHIRL_BROS_REACTED;
    }
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->work.whirl.flags |= WHIRL_STANDS_UP;
    }
    if (obj->work.whirl.flags >= (WHIRL_BROS_REACTED | WHIRL_STANDS_UP))
        obj->state = NULL;
}

/* Hits the bro unless he is above it. */
void wendy_ring_hurt(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (!target->mode.bits.hurt && target->baseZ <= obj->baseZ)
        enemy_attack_hit(obj, target, 0xFF);
    if (obj->sprite->flags.bits.animDone)
    {
        effect_spawn_at(0x2764, BASE_PX(obj), obj);
        actor_release(obj);
        play_sound(0x88, -1);
        play_sound(0xA3, -1);
    }
}

void wendy_rings_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        ATTACK_OVER(obj);
        sound_stop_song(SOUND_WALK);
    }
}

void larry_tennis_take_ball(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        effect_spawn_at(0x2700, BASE_PX(obj), obj);
        obj->timer = 0;
        obj->work.tennis.count = 4;
        obj->state = larry_tennis_bounce_ball;
        play_sound(0x116, -1);
    }
}

void queen_bean_punch_approach(struct Actor *obj)
{
    struct ActorPart *bro = obj->target->part;

    if (obj->part->enemyState != 0)
    {
        obj->u.dx = bro->homeX / 0x100 + 46;
        path_set_end(obj, bro->homeX / 0x100 + 46, bro->homeY / 0x100 - 2, bro->homeZ / 0x100, 0x100);
    }
    else
    {
        obj->u.dx = bro->homeX / 0x100 + 64;
        path_set_end(obj, bro->homeX / 0x100 + 64, bro->homeY / 0x100, bro->homeZ / 0x100, 0x100);
    }
    path_set_speed(obj, 0x100);
    sprite_set_action(obj, 0x19, 0, 0);
    obj->work.punch.dustTimer = 0;
    obj->state = queen_bean_punch_walk;
}

void queen_bean_punch_walk(struct Actor *obj)
{
    if ((obj->targetX & 0xFFFFFF00) != (obj->baseX & 0xFFFFFF00))
    {
        if (obj->work.punch.dustTimer == 0)
        {
            effect_spawn_at(obj->baseX / 0x100 < obj->u.dx ? EFFECT_BEAN_DUST_RIGHT : EFFECT_BEAN_DUST_LEFT,
                            BASE_PX(obj), obj);
            obj->work.punch.dustTimer = 10;
        }
        obj->work.punch.dustTimer--;
    }
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, obj->part->enemyState + 4);
        obj->state = queen_bean_punch_wind_up;
    }
}

void queen_bean_punch_strike(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->timer--;
        if (obj->timer == 0)
        {
            PLAY_ONCE(obj, obj->part->enemyState + 6);
            obj->sprite->animSpeed = 6;
            actor_spawn_hitbox(obj, obj->part->enemyState != 0 ? 0x18BA : 0x18A6);
            obj->handlers[CONTACT_HAMMER] = queen_bean_punch_on_hammer;
            obj->state = queen_bean_punch_land;
            sound_stop_song(0x8A);
            play_sound(0x119, -1);
        }
    }
}

void queen_bean_punch_land(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(obj, obj->part->enemyState + 7);
        obj->sprite->animSpeed = 0x10;
        effect_spawn_at(obj->part->enemyState != 0 ? 0x2803 : 0x27F5, BASE_PX(obj), obj);
        obj->state = queen_bean_punch_go_home;
        play_sound(0x55, -1);
    }
}

/* Or stays, when she attacks once more. */
void queen_bean_punch_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.punch.goesHome != 0)
        {
            GO_HOME(obj, 0x200);
            sprite_set_action(obj, 0x19, 0, 0);
            obj->work.punch.dustTimer = 0;
            obj->state = queen_bean_punch_end;
        }
        else
        {
            ATTACK_OVER(obj);
        }
    }
}

void queen_bean_throw_bean(struct Actor *obj)
{
    struct Actor *bean;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x18, 0, 0);
        bean = actor_spawn_child(obj, 0x403E, NULL);
        MOVE_BY(bean, -12, 2, 48);
        bean->motionSpeed = 0x100;
        bean->state = beanie_bean_start;
        bean->showFlags.bits.shadow = 2;
        contact_list_add_enemy(bean);
        bean->handlers[CONTACT_JUMP] = beanie_bean_on_jump;
        effect_spawn_at(0x28F8, BASE_PX(obj), obj);
        obj->state = queen_bean_throw_end;
        play_sound(0xA0, -1);
    }
}

void beanie_bean_start(struct Actor *bean)
{
    struct ActorPart *bro = bean->part->body.target->part;

    bean->targetX = bro->homeX;
    bean->targetY = bro->homeY;
    bean->targetZ = 8 << 8;
    bean->vx = bean->baseX / 0x100;
    bean->vy = bean->baseY / 0x100;
    bean->vz = bean->baseZ / 0x100;
    BEAN_FLY(bean, 0x1CC);
    bean->arcHeight = 0x400;
    bean->drawDepth = bro->body.drawDepth - 10;
    bean->state = beanie_bean_bounce;
}

/* It is gone when it has left the screen on the left. */
void beanie_bean_bounce(struct Actor *bean)
{
    bean->posX = ((bean->u.dx * bean->timer) << 8) / bean->dh + (bean->vx << 8);
    bean->posY = ((bean->dy * bean->timer) << 8) / bean->dh + (bean->vy << 8);
    bean->posZ += bean->arcHeight;
    bean->arcHeight -= 0xCC;
    bean->sprite->rotation += 0xB4C;
    bean->timer++;
    if (bean->posZ <= 8 << 8)
    {
        bean->posZ = 8 << 8;
        bean->arcHeight = -(bean->arcHeight << 8) / 0x180;
        play_sound(0x2F, -1);
    }
    if (bean->posX / 0x100 <= -32)
        actor_release(bean);
}

void beanie_bean_fly_back(struct Actor *bean)
{
    bean->posX = ((bean->u.dx * bean->timer) << 8) / bean->dh + (bean->vx << 8);
    bean->posY = ((bean->dy * bean->timer) << 8) / bean->dh + (bean->vy << 8);
    bean->sprite->rotation -= 0xB4C;
    bean->timer++;
    if (bean->dh <= bean->timer)
    {
        bean->posX = bean->targetX;
        bean->posY = bean->targetY;
        bean->state = beanie_bean_hatch;
    }
}

void beanie_bean_hatch(struct Actor *bean)
{
    struct ActorPart *beanie;
    struct Actor *body;

    beanie = gWorld->slots[bean->work.bean.slot];
    body = &beanie->body;
    beanie->sprite->oam.bits.flipX = beanie->attackFlags.bits.flip;
    body->posX = beanie->homeX;
    body->posY = beanie->homeY;
    body->posZ = beanie->homeZ;
    sprite_set_action(body, -1, -1, 0);
    sprite_show(body->sprite);
    effect_spawn_at(0x2900, BASE_PX(bean), bean);
    actor_release(bean);
    bean->state = NULL;
    play_sound(0xAD, -1);
}

s32 beanie_bean_on_jump(struct Actor *bean, struct Actor *bro, s32 kind)
{
    struct ActorPart *part;
    const struct BattleEntry *battle;
    const struct MotionEntry *place;
    s32 slot;
    s32 hit = jump_contact_check(bean, bro, kind);

    if (hit != 0)
        return hit;
    bean->posZ = 8 << 8;
    bean->arcHeight = 0;
    slot = bean->work.bean.slot;
    if (slot > 2)
    {
        battle = gWorld->pickedBattle;
        place = &gBattleLayouts[battle->layout][slot];
        part =
            place_part_in_slot(slot, battle->enemies[slot].id, place->x, place->y, place->z, place->flag, 0);
        part->body.mode.bits.side = SIDE_OUT;
        gWorld->enemiesLeft--;
        bean->targetX = part->homeX;
        bean->targetY = part->homeY;
        bean->targetZ = part->homeZ;
        bean->vx = bean->baseX / 0x100;
        bean->vy = bean->baseY / 0x100;
        BEAN_FLY(bean, 0x280);
        bean->part->enemyState = 1;
        bean->state = beanie_bean_fly_back;
    }
    return 0;
}

void queen_bean_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        ATTACK_OVER(obj);
    }
}

/* She does not hurt him any more. */
s32 queen_bean_punch_on_hammer(struct Actor *obj, struct Actor *bro, s32 kind)
{
    s32 hit = enemy_hit_by_hammer(obj, bro, kind);

    if (hit == 0)
    {
        struct ActorPart *part = bro->part;

        part->body.mode.bits.hurt = 1;
        part->body.touchFlags.bits.skipHurt = 1;
        obj->state = queen_bean_punch_go_home;
        obj->sprite->animSpeed = 0x10;
        return 0;
    }
    return hit;
}

void queen_bean_punch_end(struct Actor *obj)
{
    if (obj->work.punch.dustTimer == 0)
    {
        effect_spawn_at(EFFECT_BEAN_DUST_RIGHT, BASE_PX(obj), obj);
        obj->work.punch.dustTimer = 10;
    }
    obj->work.punch.dustTimer -= 1;
    if (path_step(obj) == 0)
    {
        ATTACK_OVER(obj);
    }
}

void queen_bean_punch_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, obj->part->enemyState + 5, 0, 0);
        obj->timer = 3;
        obj->state = queen_bean_punch_strike;
        play_sound(0x8A, -1);
    }
}

/* Queen Bean spits a bean that bounces towards the bro. When he jumps on it, it flies behind her and a
 * Beanie hatches from it. */
u32 queen_bean_throw_start(struct Actor *obj)
{
    obj->state = queen_bean_throw_aim;
    obj->part->enemyState = 0;
    return 1;
}

/* The same with the other arm. */
u32 queen_bean_punch_start_near(struct Actor *obj)
{
    obj->state = queen_bean_punch_approach;
    obj->part->enemyState = 4;
    return 1;
}

/* Queen Bean walks up to the bro and punches with one arm; he can hit the fist with the hammer.
 * ActorPart.enemyState is added to the actions: 0 or 4 for the other arm. */
u32 queen_bean_punch_start_far(struct Actor *obj)
{
    obj->state = queen_bean_punch_approach;
    obj->part->enemyState = 0;
    return 1;
}

void queen_bean_throw_aim(struct Actor *obj)
{
    sprite_set_action(obj, (u16)~obj->target->part->id != 0 ? 0x16 : 0x15, 0, 0);
    obj->timer = 2;
    obj->state = queen_bean_throw_wind_up;
}

void queen_bean_throw_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->timer != 0)
            obj->timer--;
        else
        {
            PLAY_ONCE(obj, 0x17);
            obj->state = queen_bean_throw_bean;
        }
    }
}
