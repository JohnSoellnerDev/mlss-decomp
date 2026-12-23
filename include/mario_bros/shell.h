#ifndef GUARD_MARIO_BROS_SHELL_H
#define GUARD_MARIO_BROS_SHELL_H

#include "global.h"
#include "mario_bros/actor.h"

/* MbActor.state of a shell: index into gShellStateTable */
enum MbShellState
{
    SHELL_SETUP = 0,
    SHELL_WAIT_PIPE = 1,
    SHELL_LEAVE_PIPE = 2,
    SHELL_CARRIED = 3,
    SHELL_SLIDE = 4,
    SHELL_ENTER_PIPE = 5
};

#define SHELL_FRAMES 4

extern const u16 gShellTiles[SHELL_FRAMES];
extern const u8 gShellFlips[SHELL_FRAMES];
extern const s32 gShellBumpSpeed[2]; /* the speed to the left and to the right */
extern const u8 gShellFrameTimes[6]; /* enum MbShellState */
extern MbActorFn *const gShellStateTable[6];

void mb_shell_init(struct MbActor *actor);
u16 mb_shell_spawn_carried(struct MbPlayer *player);
void mb_shell_on_bump(struct MbActor *actor);
void mb_shell_setup(struct MbActor *actor);
void mb_shell_leave_pipe(struct MbActor *actor);
void mb_shell_carried(struct MbActor *actor);
void mb_shell_slide(struct MbActor *actor);
void mb_shell_enter_pipe(struct MbActor *actor);
void mb_shell_animate(struct MbActor *actor);
void mb_shell_update(struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_SHELL_H */
