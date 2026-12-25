#ifndef GUARD_MINIGAME_BORDER_JUMP_H
#define GUARD_MINIGAME_BORDER_JUMP_H

#include "global.h"

struct BorderBro;
struct BorderFlagpole;
struct BorderJump;
struct MiniDrawTask;
struct MiniObj;
struct MiniObjList;
struct Rope;

void border_bro_draw(struct BorderBro *bro, s32 ropeY);
void border_turner_draw(struct MiniObj *turner);
struct BorderFlagpole *border_flagpole_init(struct BorderFlagpole *flagpole, struct MiniObjList *list);
struct BorderJump *border_jump_init(struct BorderJump *game, u8 prio, const u8 *tag);

void border_jump_destroy(struct BorderJump *game, u32 flags);
void border_jump_step(struct BorderJump *game);
void border_jump_step_objs(struct BorderJump *game);
void border_jump_menu(struct BorderJump *game);
void border_jump_tutorial(struct BorderJump *game);
void border_jump_play(struct BorderJump *game);
void border_jump_draw_rope(struct BorderJump *game);
void border_draw_task_step(struct MiniDrawTask *drawTask);
void border_jump_face(struct BorderJump *game, struct MiniObj *obj, s32 x, s32 z);
void border_jump_move_rope(struct BorderJump *game);
void border_jump_paused(struct BorderJump *game);
void border_jump_start_turners(struct BorderJump *game, const void *script0, const void *script1);
void border_jump_start_bros(struct BorderJump *game, const void *marioScript, const void *luigiScript);

void border_flagpole_show_score(struct BorderFlagpole *flagpole, u32 score);
void border_flagpole_destroy(struct BorderFlagpole *flagpole, u32 flags);
void border_turner_destroy(struct MiniObj *turner, u32 flags);
struct MiniObj *border_turner_init(struct MiniObj *turner, const void *script);

void border_bro_reset(struct BorderBro *bro);
void border_bro_destroy(struct BorderBro *bro, u32 flags);
struct BorderBro *border_bro_init(struct BorderBro *bro, u32 sprite, const void *script);
void border_emote_step(struct MiniObj *emote, struct MiniObjList *list);
void border_emote_destroy(struct MiniObj *emote, u32 flags);
struct MiniObj *border_emote_init(struct MiniObj *emote, u32 anim, u32 x, u32 y, u32 z);

s32 rope_middle_z(struct Rope *rope);
s32 rope_middle_x(struct Rope *rope);
bool rope_touches(struct Rope *rope, u32 x, u32 y, u32 z, u32 dist);
void rope_step(struct Rope *rope);
void rope_destroy(struct Rope *rope, u32 flags);
struct Rope *rope_init(struct Rope *rope, u32 gravity, u32 damping, u32 segmentLength);

void border_draw_task_destroy(struct MiniDrawTask *drawTask, u32 flags);
struct MiniDrawTask *border_draw_task_init(struct MiniDrawTask *drawTask, u8 prio, const u8 *tag);

#endif /* GUARD_MINIGAME_BORDER_JUMP_H */
