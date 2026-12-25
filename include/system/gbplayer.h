#ifndef GUARD_SYSTEM_GBPLAYER_H
#define GUARD_SYSTEM_GBPLAYER_H

#include "global.h"

struct GbPlayerLogoTask;
struct Task;

struct GbPlayerLogoTask *gbplayer_logo_create(struct GbPlayerLogoTask *obj, u8 prio, const u8 *tag,
                                              void (*onDone)(void));
void gbplayer_logo_update(struct GbPlayerLogoTask *task);

void gbplayer_link_open(void);
void gbplayer_link_close(void);
void gbplayer_serial_irq(void);
u32 gbplayer_check_packet(u8 phase);
u32 gbplayer_make_packet(u8 phase);

void rumble_start(u16 delay, u16 frames, u32 brake);
void rumble_tick(void);
void rumble_brake(void);
void rumble_stop(void);
void rumble_start_endless(void);
void rumble_reset(void);

void gbplayer_timeout_irq(void);
u32 gbplayer_rumble_bits(u32 state);
bool gbplayer_checksum_wrong(void);
void gbplayer_logo_destroy(struct Task *task, u32 flags);

#endif /* GUARD_SYSTEM_GBPLAYER_H */
