#ifndef GUARD_MARIO_BROS_PIPE_H
#define GUARD_MARIO_BROS_PIPE_H

#include "global.h"

struct MbActor;

/* A picture of a pipe's mouth in map entries; the pipe on the right is the mirror image */
#define PIPE_COLUMNS 4
#define PIPE_ROWS    3

void mb_pipe_draw_upper(struct MbActor *pipe);
void mb_pipe_draw_lower(struct MbActor *pipe);
u8 mb_pipe_open_upper(struct MbActor *actor);
void mb_pipe_open_lower(struct MbActor *actor);
void mb_pipe_wait(struct MbActor *pipe);
void mb_pipe_bulge(struct MbActor *pipe);
void mb_pipe_rest(struct MbActor *pipe);
void mb_pipe_update(struct MbActor *pipe);

#endif /* GUARD_MARIO_BROS_PIPE_H */
