#ifndef GUARD_BATTLE_LEVEL_UP_H
#define GUARD_BATTLE_LEVEL_UP_H

#include "global.h"
#include "battle/battle_draw.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"

struct TaskNode;

/* Actions of SPRITE_LEVEL_UP */
enum LevelUpAction
{
    LEVEL_UP_MARIO = 0, /* the bro's name */
    LEVEL_UP_LUIGI = 1,
    LEVEL_UP_STAR = 2,
    LEVEL_UP_CURSOR_COMES = 3, /* the hand that picks the stat of the bonus */
    LEVEL_UP_CURSOR_TURNS = 4,
    LEVEL_UP_CURSOR_POINTS = 5,
    LEVEL_UP_CURSOR_GRABS = 6,
    LEVEL_UP_CURSOR_WAITS = 7,
    LEVEL_UP_BURST = 8
};

/* The sounds of the result screen */
enum ResultSound
{
    SE_LEVEL_UP_STARS = 0x3E,
    SE_STATS_COUNT = 0x36,
    SE_COUNT = 0x79,
    SE_MARIO_LEVEL_UP = 0x7A,
    SE_LUIGI_LEVEL_UP = 0x7B,
    SE_BONUS_ROULETTE = 0x123,
    SE_BONUS_CURSOR = 0x162
};

/* The bro shows an action of his standing sprite. */
static inline void bro_stand(struct ActorPart *bro, u32 action)
{
    if (bro != NULL && bro->body.mode.bits.side == SIDE_HERO)
    {
        if (bro->id == PART_ID_MARIO)
            sprite_set_action(&bro->body, action, SPRITE_MARIO_STAND, 0);
        else
            sprite_set_action(&bro->body, action, SPRITE_LUIGI_STAND, 0);
        bro->body.sprite->flags.bits.hold = 0;
        bro->body.sprite->flags.bits.mode = ANIM_LOOP;
    }
}

void level_up_find_bro(struct TaskNode *owner);
void level_up_load_gfx(struct TaskNode *owner);
void level_up_bro_jumps(struct TaskNode *owner);
void level_number_draw_big(struct TaskNode *obj);
void level_number_shrink(struct TaskNode *obj);
void level_up_bro_lands(struct TaskNode *owner);
void level_up_raise_level(struct TaskNode *owner);
void level_up_slide_start(struct TaskNode *owner);
void level_up_slide_left(struct TaskNode *owner);
void bonus_cursor_draw_rope(struct TaskNode *owner);
void level_up_count_stats(struct TaskNode *owner);
void bonus_cursor_slide_in(struct TaskNode *owner);
void bonus_choose_stat(struct TaskNode *owner);
void bonus_digits_roll(u8 *digits, u32 level, u16 *statList, u16 *gains, u32 stat, s32 hero);
void bonus_roulette_start(struct TaskNode *owner);
u32 bonus_roulette_draw(struct TaskNode *owner, s32 framesPerDigit);
void bonus_roulette_run(struct TaskNode *owner);
void bonus_roulette_stop(struct TaskNode *owner);
void bonus_add_points(struct TaskNode *owner);
void bonus_count_up(struct TaskNode *owner);
void level_up_wait_key(struct TaskNode *owner);
void level_up_border_start(struct TaskNode *owner);
void level_up_border_anim(struct TaskNode *owner);
void level_up_bro_returns(struct TaskNode *owner);
void level_up_new_number(struct TaskNode *owner);
void level_up_ring_start(struct TaskNode *owner);
void level_up_ring_grow(struct TaskNode *owner);

#endif /* GUARD_BATTLE_LEVEL_UP_H */
