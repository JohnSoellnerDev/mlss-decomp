#ifndef GUARD_BATTLE_ENEMIES_KOOPALINGS_H
#define GUARD_BATTLE_ENEMIES_KOOPALINGS_H

#include "global.h"
#include "battle/actor.h"
#include "struct/actor_part.h"

struct Actor;

enum KoopalingSprite
{
    SPRITE_IGGY = 0x4018,
    SPRITE_MORTON = 0x4019,
    SPRITE_LEMMY = 0x401A,
    SPRITE_LUDWIG = 0x401B,
    SPRITE_ROY = 0x401C,
    SPRITE_WENDY = 0x401D,
    SPRITE_LARRY = 0x401E,
    SPRITE_WENDY_RING_FRONT = 0x4041, /* the half in front of the bro */
    SPRITE_WENDY_RING_BACK = 0x4042
};

/* The actions all of them have; what comes after these is different for each one */
enum KoopalingAction
{
    KOOPALING_STANDS = 0,
    KOOPALING_WALKS = 2,
    KOOPALING_STANDS_STILL = 3, /* one picture */
    KOOPALING_GATHERS_FIRE = 4,
    KOOPALING_DRAWS_BREATH = 5,
    KOOPALING_SPITS_FIRE = 6,
    KOOPALING_STANDS_AGAIN = 7
};

#define GO_HOME(obj, speed)                                \
    {                                                      \
        path_set_end(obj, HOME_PX((obj)->part), FIXED(1)); \
        path_set_speed(obj, speed);                        \
    }

/* Moves an object from where it appeared, in pixels. */
#define MOVE_BY(obj, dx, dy, dz)                  \
    {                                             \
        (obj)->posX = (obj)->baseX += PIXELS(dx); \
        (obj)->posY = (obj)->baseY += PIXELS(dy); \
        (obj)->posZ = (obj)->baseZ += PIXELS(dz); \
    }

void koopaling_whirl_approach(struct Actor *obj);
void koopaling_whirl_arrive(struct Actor *obj);
void koopaling_whirl_circle(struct Actor *obj);
void koopaling_whirl_carry_bros(struct Actor *obj);
void koopaling_whirl_move(struct Actor *obj);

void larry_tennis_gather_fire(struct Actor *obj);
void larry_tennis_serve(struct Actor *obj);
void larry_tennis_wait_for_ball(struct Actor *obj);
void larry_tennis_hit_back(struct Actor *obj);
void tennis_ball_start(struct Actor *ball);
s32 tennis_ball_on_hammer(struct Actor *ball, struct Actor *bro, s32 face);

void wendy_rings_throw(struct Actor *obj);
void wendy_ring_fly(struct Actor *obj);
void wendy_ring_wait_for_wendy(struct Actor *obj);
void wendy_ring_spawn(struct Actor *obj, struct Actor *bro, s16 dx, s16 dy, s16 dz, u16 shadow,
                      void (*state)(struct Actor *));
void wendy_ring_set_curve(struct Actor *obj, u32 speed, u32 peak);
bool wendy_ring_step_curve(struct Actor *obj);
void wendy_ring_threaten(struct Actor *obj);
void wendy_ring_wait_for_others(struct Actor *obj);
void wendy_ring_start_front(struct Actor *obj);
void wendy_ring_start_behind(struct Actor *obj);
void wendy_rings_give_signal(struct Actor *obj);

void tennis_ball_fly(struct Actor *obj);
void larry_tennis_go_home(struct Actor *obj);
void larry_tennis_miss(struct Actor *obj);
void larry_tennis_follow_through(struct Actor *obj);
void koopaling_whirl_bro_is_carried(struct Actor *bro);
void koopaling_whirl_set_bros_state(void (*state)(struct Actor *obj));
s32 koopaling_whirl_on_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 koopaling_whirl_on_touch(struct Actor *obj, struct Actor *partner, s32 face);
void koopaling_whirl_go_home(struct Actor *obj);

u32 wendy_rings_start(struct Actor *obj);
u32 larry_tennis_start(struct Actor *obj);
u32 koopaling_whirl_start(struct Actor *obj);
void wendy_ring_rise(struct Actor *obj);
void wendy_rings_signal_end(struct Actor *obj);
void wendy_rings_approach(struct Actor *obj);
void larry_tennis_end(struct Actor *obj);
void larry_tennis_get_ready(struct Actor *obj);
void larry_tennis_approach(struct Actor *obj);

void koopaling_whirl_bro_waits(struct Actor *obj);
void koopaling_whirl_break_off(struct Actor *obj);
void koopaling_whirl_come_out(struct Actor *obj);
void koopaling_whirl_hide(struct Actor *obj);
void wendy_ring_close(struct Actor *obj);
void wendy_rings_go_home(struct Actor *obj);
void wendy_rings_wind_up(struct Actor *obj);
void larry_tennis_arrive(struct Actor *obj);

void koopaling_whirl_bro_is_hurt(struct Actor *obj);
void koopaling_whirl_break_off_end(struct Actor *obj);
void koopaling_whirl_end(struct Actor *obj);
void wendy_ring_hurt(struct Actor *obj);
void wendy_rings_end(struct Actor *obj);
void larry_tennis_start_fire(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_KOOPALINGS_H */
