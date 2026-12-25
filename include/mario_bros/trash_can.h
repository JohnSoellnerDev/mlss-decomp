#ifndef GUARD_MARIO_BROS_TRASH_CAN_H
#define GUARD_MARIO_BROS_TRASH_CAN_H

#include "global.h"
#include "mario_bros/actor.h"

struct MbPlayer;

/* MbActor.state of a trash can: index into gTrashCanStateTable */
enum MbCanState
{
    CAN_SETUP = 0,
    CAN_WAIT = 1,  /* its lid opens and closes */
    CAN_CATCH = 2, /* a player falls into it */
    CAN_OCCUPIED = 3,
    CAN_LET_OUT = 4 /* the player jumps out */
};

/* MbActor.tile of a trash can: index into gTrashCanPictures */
enum MbCanPicture
{
    CAN_CLOSED = 0,
    CAN_OPEN = 1,
    CAN_LID_UP = 2,
    CAN_LEANS_LEFT = 3,
    CAN_LEANS_RIGHT = 4,
    CAN_WITH_HEAD = 5 /* the player looks out while it falls */
};

/* MbCanWork.wobble: what the player inside does; index + 1 into gTrashCanWobbles */
enum MbCanWobble
{
    WOBBLE_NONE = 0,
    WOBBLE_LEFT = 1,
    WOBBLE_RIGHT = 2,
    WOBBLE_LID = 3 /* throws off the player who stands on the lid */
};

/* What a player finds in a trash can: index into gTrashCanGiveTable */
enum MbCanItem
{
    CAN_NOTHING = 0,
    CAN_COIN_EGG = 1,
    CAN_STAR_EGG = 2,
    CAN_HEART_EGG = 3,
    CAN_POW = 4,
    CAN_SHELL = 5,
    CAN_FISH_BONE = 6
};

typedef void MbCanGiveFn(struct MbActor *actor, struct MbPlayer *player);

extern const struct MbOam *const gTrashCanPictures[6]; /* sprite lists: enum MbCanPicture */
extern const u16 gTrashCanWobbles[3][4];               /* enum MbCanPicture */

/* enum MbCanItem: for a small and a super player; when he has more coins than the other one, as many or
 * fewer; chosen by the frame counter */
extern const u8 gTrashCanItems[2][3][10];
extern MbCanGiveFn *const gTrashCanGiveTable[7];
extern MbActorFn *const gTrashCanStateTable[5];

void mb_trash_can_bounce(struct MbActor *actor);
void mb_trash_can_init(struct MbActor *actor);
void mb_trash_can_fall(struct MbActor *actor);
void mb_trash_can_wait(struct MbActor *actor);
void mb_trash_can_catch(struct MbActor *actor);

void mb_can_give_fish_bone(struct MbActor *actor, struct MbPlayer *player);
void mb_can_give_nothing(struct MbActor *actor, struct MbPlayer *player);
void mb_can_give_coin_egg(struct MbActor *actor, struct MbPlayer *player);
void mb_can_give_star_egg(struct MbActor *actor, struct MbPlayer *player);
void mb_can_give_heart_egg(struct MbActor *actor, struct MbPlayer *player);
void mb_can_give_pow(struct MbActor *actor, struct MbPlayer *player);
void mb_can_give_shell(struct MbActor *actor, struct MbPlayer *player);
void mb_can_give_item(struct MbActor *actor, struct MbPlayer *player);

void mb_trash_can_occupied(struct MbActor *actor);
void mb_trash_can_let_out(struct MbActor *actor);
void mb_trash_can_animate(struct MbActor *actor);
void mb_trash_can_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_TRASH_CAN_H */
