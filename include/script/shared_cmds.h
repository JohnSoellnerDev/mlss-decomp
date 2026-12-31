#ifndef GUARD_SCRIPT_SHARED_CMDS_H
#define GUARD_SCRIPT_SHARED_CMDS_H

#include "global.h"

struct Emotes;
struct ScriptThread;
struct Sprite;
struct TextLayer;

u32 cmd_none(void);
u32 cmd_none_2(void);

u32 cmd_text_box_raw(void *ctx, struct TextLayer *text, void *unused, s32 *args);

#endif /* GUARD_SCRIPT_SHARED_CMDS_H */
