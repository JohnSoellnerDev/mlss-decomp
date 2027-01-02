#ifndef GUARD_MINIGAME_CHUCKOLA_BOUNCE_H
#define GUARD_MINIGAME_CHUCKOLA_BOUNCE_H

#include "global.h"

#include "struct/task.h"
class ChuckolaBro;
class ChuckolaGame;
class ChuckolaPair;
class ChuckolaRock;
class Chuckorok;
class ChuckolaDrawTask;
class MiniObj;
class MiniObjList;
class TimeBar;
struct Vec3;

void chuckola_trail_step(MiniObj *trail, MiniObjList *list);

/* Draws the sprites of "Chuckola Bounce" each frame, whatever the game itself does; the game is its parent. */
class ChuckolaDrawTask : public Task
{
public:
    s32 scrollX;
    s32 scrollY;

    ChuckolaDrawTask(u8 prio, const char *tag);
    virtual ~ChuckolaDrawTask();
    virtual void run();
};

/* What is said in the game, in each language */
extern u8 *const gTextChuckolaWelcome[]; /* "Welcome to Winkle Colosseum." */
extern u8 *const gTextChuckolaRules[];
extern u8 *const gTextChuckolaChuckoroks[]; /* "These are Chuckoroks." */
extern u8 *const gTextChuckolaRock[];       /* "One shot out a rock." */
extern u8 *const gTextChuckolaColor[];      /* "Chuckola Rocks change color." */
extern u8 *const gTextChuckolaMushroom[];   /* "This is a Barrier Mushroom." */
extern u8 *const gTextChuckolaBarrier[];    /* "You're wrapped in a barrier." */
extern u8 *const gTextChuckolaBarrierOff[]; /* the buttons that turn it off */
extern u8 *const gTextChuckolaHowMany[];    /* "how many Chuckoroks can you beat" */
extern u8 *const gTextChuckolaGoodbye[];
extern u8 *const gTextChuckolaFirstRecord[]; /* "Incredible! You did it!" */
extern u8 *const gTextChuckolaRecord[];
extern u8 *const gTextChuckolaFirstAsk[]; /* "Ready to try Chuckola Bounce?" */
extern u8 *const gTextChuckolaAsk[];
extern u8 *const gTextChuckolaAskAgain[];

#endif /* GUARD_MINIGAME_CHUCKOLA_BOUNCE_H */
