#ifndef GUARD_SYSTEM_GBPLAYER_H
#define GUARD_SYSTEM_GBPLAYER_H

#include "global.h"

struct GbPlayerLogoTask;
struct Task;

void gbplayer_link_open(void);
void gbplayer_link_close(void);

void rumble_start(u16 delay, u16 frames, u32 brake);
void rumble_tick(void);
void rumble_brake(void);
void rumble_stop(void);
void rumble_start_endless(void);

#endif /* GUARD_SYSTEM_GBPLAYER_H */
