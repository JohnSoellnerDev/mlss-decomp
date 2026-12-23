#ifndef GUARD_SCRIPT_TEXT_CMDS_H
#define GUARD_SCRIPT_TEXT_CMDS_H

#include "global.h"

struct TextLayer;

u32 cmd_text_box(void *ctx, struct TextLayer *text, void *unused, s32 *args);
u32 cmd_screen_timer(void *unused0, void *unused1, s32 *args);
u32 cmd_change_bro_stats(void *unused0, void *unused1, s32 *args);

#endif /* GUARD_SCRIPT_TEXT_CMDS_H */
