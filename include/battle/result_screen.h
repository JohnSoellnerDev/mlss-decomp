#ifndef GUARD_BATTLE_RESULT_SCREEN_H
#define GUARD_BATTLE_RESULT_SCREEN_H

#include "global.h"
#include "struct/stack_arg.h"
#include "struct/task.h"

struct ActorPart;

/* The first half of a ResultCount: the number that is added */
struct ResultGain
{
    u8 filler0[4];
    u32 gainBcd;
    u32 total; /* without the gain */
    u32 totalBcd;

    s16 until; /* ResultCount.until for this number */
    s16 start; /* of the count, by the owner's timer */
    s16 frames;
    s16 gain;
    s16 y;
    u16 x     : 12;
    u16 restX : 4;
};

/* A number of the result screen that counts up by a gain (result_count_add), a task of
 * World.drawTasks. */
#define RESULT_UNTIL_MASK 0xFFF /* the frame in ResultCount.until */

/* The highest number that is shown (BCD) */
#define LIMIT_3_DIGITS 0x999
#define LIMIT_4_DIGITS 0x9999
#define LIMIT_6_DIGITS 0x999999

/* ResultCount.limit of the ones that do not fit there */
#define LIMIT_IS_4_DIGITS -2
#define LIMIT_IS_6_DIGITS -1

struct ResultCount
{
    struct ResultCount *next;
    void (*fn)(struct ResultCount *);
    struct TaskNode *owner; /* its timer is the clock */

    union
    {
        struct ResultGain *gain; /* a node of the sprite nodes' pool */
        s32 total;               /* with the gain, once it has been added */
    } u;

    s16 until; /* bits 0-11: it is drawn in palette 12 until then; bit 12: x is its left edge */
    s16 x;
    s16 y;
    s16 arrowX;
    s16 limit; /* LIMIT_3_DIGITS, or LIMIT_IS_4_DIGITS, LIMIT_IS_6_DIGITS */
    u8 filler1A[2];
};

void result_bros_walk_up(struct TaskNode *owner);
void result_draw_rewards(struct TaskNode *owner);
struct ResultCount *result_count_add(struct TaskNode *owner, u32 gain, u32 total, u32 limit,
                                     HalfArg gainUntil, HalfArg totalUntil, HalfArg start, HalfArg frames,
                                     u32 gainX, u32 gainY, u32 totalX, u32 totalY, s32 arrowX);
void result_count_draw(struct ResultCount *count);
void result_counts_start(struct TaskNode *owner);
void result_bro_pose(struct ActorPart *bro);
void result_count_up(struct TaskNode *owner);

#endif /* GUARD_BATTLE_RESULT_SCREEN_H */
