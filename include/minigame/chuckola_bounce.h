#ifndef GUARD_MINIGAME_CHUCKOLA_BOUNCE_H
#define GUARD_MINIGAME_CHUCKOLA_BOUNCE_H

#include "global.h"

struct ChuckolaBro;
struct ChuckolaGame;
struct ChuckolaPair;
struct ChuckolaRock;
struct Chuckorok;
struct MiniDrawTask;
struct MiniObj;
struct MiniObjList;
struct TimeBar;
struct Vec3;

void chuckola_bro_place(struct ChuckolaBro *bro, u32 moved, u32 angle, struct Vec3 *center, u32 anim);

struct ChuckolaPair *chuckola_pair_init(struct ChuckolaPair *pair, struct MiniObjList *objList, s32 x, s32 y,
                                        s32 z);
void chuckola_pair_place(struct ChuckolaPair *pair, u32 moved);
void chuckola_pair_step(struct ChuckolaPair *pair, void *region, struct MiniObjList *list);
struct ChuckolaRock *chuckola_rock_init(struct ChuckolaRock *rock, struct Vec3 *src, struct Vec3 *dst,
                                        u32 kind);
void chuckola_rock_step(struct ChuckolaRock *rock, struct ChuckolaPair *pair, struct MiniObjList *objs);
bool chuckola_rock_touches(struct ChuckolaRock *rock, struct ChuckolaBro *bro);

struct Chuckorok *chuckorok_init(struct Chuckorok *chuckorok, s32 centerX, s32 centerZ, s32 angle,
                                 u32 radiusX, u32 radiusZ, s32 moveTime);
bool chuckorok_step(struct Chuckorok *chuckorok, struct ChuckolaPair *pair, u32 turn,
                    struct MiniObjList *list);
struct TimeBar *time_bar_init(struct TimeBar *bar);
void time_bar_step(struct TimeBar *bar);
void chuckola_field_keep_inside(void *unused, struct Vec3 *pos, struct Vec3 *vel);

struct ChuckolaGame *chuckola_game_init(struct ChuckolaGame *game, u8 prio, const u8 *tag);
void chuckola_game_destroy(struct ChuckolaGame *game, u32 flags);
void chuckola_game_step(struct ChuckolaGame *game);
void chuckola_game_menu(struct ChuckolaGame *game);
void chuckola_game_tutorial(struct ChuckolaGame *game);
void chuckola_game_play(struct ChuckolaGame *game);
void chuckola_game_draw(struct ChuckolaGame *game);
void chuckola_draw_task_step(void);
void chuckola_game_hide_score(struct ChuckolaGame *game);
void chuckola_game_show_score(struct ChuckolaGame *game);
void chuckola_game_paused(struct ChuckolaGame *game);
void chuckola_field_destroy(void *field, u32 flags);
void chuckola_field_init(void);

void time_bar_boost(struct TimeBar *bar, s32 frames);
bool time_bar_is_over(struct TimeBar *bar);
void time_bar_reset(struct TimeBar *bar);
void time_bar_destroy(struct TimeBar *bar, u32 flags);
void chuckola_trail_step(struct MiniObj *trail, struct MiniObjList *list);
void chuckola_trail_destroy(struct MiniObj *trail, u32 flags);
struct MiniObj *chuckola_trail_init(struct MiniObj *trail, struct Vec3 *pos, s32 offX, s32 offZ);

void chuckorok_start_throw(struct Chuckorok *chuckorok, struct Vec3 *target, u16 rockKind);
void chuckorok_orbit(struct Chuckorok *chuckorok);
void chuckorok_destroy(struct MiniObj *chuckorok, u32 flags);
bool chuckola_rock_try_catch(struct ChuckolaRock *rock, struct ChuckolaBro *bro);
void chuckola_rock_fire(struct ChuckolaRock *rock, struct ChuckolaBro *bro);
void chuckola_rock_destroy(struct MiniObj *rock, u32 flags);

void chuckola_pair_reset(struct ChuckolaPair *pair);
void chuckola_pair_destroy(struct ChuckolaPair *pair, u32 flags);
void chuckola_bro_destroy(struct MiniObj *bro, u32 flags);
struct ChuckolaBro *chuckola_bro_init(struct ChuckolaBro *bro, u32 kind, s32 distance, u32 index);

void start_hblank_scroll_dma(void);
void chuckola_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags);
struct MiniDrawTask *chuckola_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag);

bool chuckorok_has_flag(struct Chuckorok *chuckorok, u32 mask);
void chuckorok_clear_flag(struct Chuckorok *chuckorok, u16 mask);
void chuckorok_set_flag(struct Chuckorok *chuckorok, u16 mask);
bool chuckola_bro_has_flag(struct ChuckolaBro *bro, u32 mask);
void chuckola_bro_clear_flag(struct ChuckolaBro *bro, u16 mask);
void chuckola_bro_set_flag(struct ChuckolaBro *bro, u16 mask);

#endif /* GUARD_MINIGAME_CHUCKOLA_BOUNCE_H */
