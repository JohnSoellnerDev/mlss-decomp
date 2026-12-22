#ifndef GUARD_SCENE_SCENE_OBJ_STATES_H
#define GUARD_SCENE_SCENE_OBJ_STATES_H

#include "global.h"

struct Actor;

/* Attacks of enemies: Yo Bro's yo-yo (yo_bro_yoyo_*, yoyo_*), the Koopalings Larry and Ludwig whirling round
 * the bros (koopaling_whirl_*), Larry's tennis (larry_tennis_*, tennis_ball_*), Wendy's rings
 * (wendy_rings_*, wendy_ring_*), and Queen Bean's punches and the beans she throws (queen_bean_punch_*,
 * queen_bean_throw_*, beanie_bean_*). The functions of one attack do not stand together. */

void yo_bro_yoyo_throw(struct Actor *obj);
void yoyo_string_update(struct Actor *obj);
void yoyo_start(struct Actor *obj);
void yo_bro_yoyo_catch(struct Actor *obj);
u32 yo_bro_yoyo_start(struct Actor *obj);
s32 yoyo_on_jump(struct Actor *obj, struct Actor *partner, s32 kind);
void yoyo_fly(struct Actor *obj);
void yo_bro_yoyo_feint(struct Actor *obj);
void yo_bro_yoyo_end(struct Actor *obj);
void yo_bro_yoyo_wind_up(struct Actor *obj);
void yoyo_turn(struct Actor *obj);
void yo_bro_yoyo_feint_end(struct Actor *obj);
void yo_bro_yoyo_swing(struct Actor *obj);
void yoyo_return(struct Actor *obj);
void koopaling_whirl_approach(struct Actor *obj);
void koopaling_whirl_arrive(struct Actor *obj);
void koopaling_whirl_circle(struct Actor *obj);
void koopaling_whirl_carry_bros(struct Actor *obj);
void koopaling_whirl_move(struct Actor *obj);
void larry_tennis_bounce_ball(struct Actor *obj);
void larry_tennis_serve(struct Actor *obj);
void larry_tennis_wait_for_ball(struct Actor *obj);
void larry_tennis_hit_back(struct Actor *obj);
void tennis_ball_start(struct Actor *ball);
s32 tennis_ball_on_hammer(struct Actor *ball, struct Actor *bro, s32 kind);
void wendy_rings_throw(struct Actor *obj);
void wendy_ring_fly(struct Actor *obj);
void wendy_ring_wait_for_wendy(struct Actor *obj);
void wendy_ring_spawn(struct Actor *obj, struct Actor *bro, s16 dx, s16 dy, s16 dz, u16 shadow,
                      void (*state)(struct Actor *));
void wendy_ring_set_curve(struct Actor *obj, u32 speed, u32 peak);
u8 wendy_ring_step_curve(struct Actor *obj);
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
s32 koopaling_whirl_on_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 koopaling_whirl_on_touch(struct Actor *obj, struct Actor *partner, s32 kind);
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
void larry_tennis_take_ball(struct Actor *obj);
void queen_bean_punch_approach(struct Actor *obj);
void queen_bean_punch_walk(struct Actor *obj);
void queen_bean_punch_strike(struct Actor *obj);
void queen_bean_punch_land(struct Actor *obj);
void queen_bean_punch_go_home(struct Actor *obj);
void queen_bean_throw_bean(struct Actor *obj);
void beanie_bean_start(struct Actor *bean);
void beanie_bean_bounce(struct Actor *bean);
void beanie_bean_fly_back(struct Actor *bean);
void beanie_bean_hatch(struct Actor *bean);
s32 beanie_bean_on_jump(struct Actor *bean, struct Actor *bro, s32 kind);
void queen_bean_throw_end(struct Actor *obj);
s32 queen_bean_punch_on_hammer(struct Actor *obj, struct Actor *bro, s32 kind);
void queen_bean_punch_end(struct Actor *obj);
void queen_bean_punch_wind_up(struct Actor *obj);
u32 queen_bean_throw_start(struct Actor *obj);
u32 queen_bean_punch_start_near(struct Actor *obj);
u32 queen_bean_punch_start_far(struct Actor *obj);
void queen_bean_throw_aim(struct Actor *obj);
void queen_bean_throw_wind_up(struct Actor *obj);

#endif /* GUARD_SCENE_SCENE_OBJ_STATES_H */
