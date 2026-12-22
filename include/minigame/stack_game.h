#ifndef GUARD_MINIGAME_STACK_GAME_H
#define GUARD_MINIGAME_STACK_GAME_H

#include "global.h"

struct StacheStar;
struct StacheBar;
struct StacheBarEnd;
struct StacheMouth;
struct StacheClock;
struct MiniDrawTask;
struct MiniObj;
struct MiniObjList;
struct StacheScores;
struct StacheGame;

/* "The Star 'Stache Smash": the machine in the arcade of Little Fungitown. A and B thrust up the ends of a
   mustache that stars bounce off; the mouth that is open at the left or right border has to catch them. */

void stache_clock_step(struct StacheClock *clock, u8 snap, u8 tick);
struct StacheScores *stache_scores_init(struct StacheScores *scores, struct MiniObjList *list, u32 best);
void stache_scores_step(struct StacheScores *scores, u8 snap);
struct StacheBar *stache_bar_init(struct StacheBar *bar, struct MiniObjList *list);
void stache_bar_step(struct StacheBar *bar);
void stache_bar_place(struct StacheBar *bar);
struct StacheMouth *stache_mouth_init(struct StacheMouth *mouth, struct MiniObjList *list, s32 x, s32 y,
                                      s32 yStep);
void stache_mouth_step(struct StacheMouth *mouth);
void stache_mouth_place(struct StacheMouth *mouth);
s32 stache_star_step(struct StacheStar *star, struct MiniObjList *list, struct StacheBar *bar,
                     struct StacheMouth *left, struct StacheMouth *right);
struct StacheGame *stache_game_init(struct StacheGame *game, u8 prio, const u8 *tag);
void stache_game_step(struct StacheGame *game);
void stache_game_step_objs(struct StacheGame *game);
void stache_game_intro(struct StacheGame *game);
void stache_game_play(struct StacheGame *game);
void stache_game_results(struct StacheGame *game);
void stache_game_paused(struct StacheGame *game);
void stache_draw_task_step(void);
void stache_game_destroy(struct StacheGame *game, u32 flags);
void stache_star_destroy(struct MiniObj *obj, u32 flags);
struct StacheStar *stache_star_init(struct StacheStar *star, u32 kind);
u32 stache_mouth_is_closed(struct StacheMouth *mouth);
u32 stache_mouth_is_open(struct StacheMouth *mouth);
void stache_mouth_destroy(struct MiniObj *obj, u32 flags);
void stache_bar_stop_sound(struct StacheBar *bar);
void stache_bar_start_sound(struct StacheBar *bar);
void stache_bar_destroy(struct MiniObj *obj, u32 flags);
void stache_bar_end_place(struct StacheBarEnd *end);
void stache_bar_end_move(struct StacheBarEnd *end);
void stache_bar_end_rise(struct StacheBarEnd *end);
void stache_bar_end_fall(struct StacheBarEnd *end);
void stache_bar_end_destroy(struct MiniObj *obj, u32 flags);
struct StacheBarEnd *stache_bar_end_init(struct StacheBarEnd *end, u32 anim, u32 x);
void stache_scores_reset(struct StacheScores *scores);
void stache_scores_add(struct StacheScores *scores, s32 points);
void stache_scores_destroy(void *obj, u32 flags);
u32 stache_clock_is_done(struct StacheClock *clock);
void stache_clock_wind_up(struct StacheClock *clock);
void stache_clock_destroy(void *p, u32 flags);
struct StacheClock *stache_clock_init(struct StacheClock *clock, struct MiniObjList *list);
void stache_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags);
struct MiniDrawTask *stache_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag);

#endif /* GUARD_MINIGAME_STACK_GAME_H */
