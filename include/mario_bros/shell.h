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

extern const s32 gShellBumpSpeed[2]; /* when a hit from below throws it to the left or to the right */

void mb_shell_init(struct MbActor *actor);
u16 mb_slot_spawn_from_rec(struct MbPlayer *player);

#endif /* GUARD_MARIO_BROS_SHELL_H */
