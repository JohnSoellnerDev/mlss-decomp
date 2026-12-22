#ifndef GUARD_SYSTEM_AGB_MAIN_H
#define GUARD_SYSTEM_AGB_MAIN_H

#include "global.h"

struct GbPlayerLogoTask;
struct Task;
struct UnpackJob;

/* The entries of the interrupt handler table, for set_irq_callback */
enum IrqSlot
{
    IRQ_SLOT_TIMER3,
    IRQ_SLOT_SERIAL,
    IRQ_SLOT_VBLANK,
    IRQ_SLOT_VCOUNT,
    IRQ_SLOT_HBLANK,
};

void agb_main(void);
void frame_update(void);
void vblank_irq_callback(void);
void flush_palette_blocks(void);
u32 dma_copy_or_queue(const void *src, void *dst, u32 len, u32 unit, u32 flags);
u32 dma_fill_or_queue(u32 value, void *dst, u32 len, u32 unit, u32 flags);
u32 dma_cancel_request(u32 dst);
void dma_queue_drain(void);
void copy_shadow_to_io(void);
void poll_keys(void);
void update_key_state(u32 keys, u32 slot);
void restart_game(void);
void sys_unused_nop(void);
void start_play_time(u32 frames);
void sleep_until_key(void);
void oam_affine_identity_init(void);
void irq_nop(void);
void set_irq_callback(u32 kind, void *handler);
void init_heaps(void);
void heap_free(void *p);
void *heap_alloc_block(u32 pool, u32 size, const u8 *tag);
void heap_delete_array(void *block);
void heap_delete(void *block);
void *heap_new_array(u32 size, u32 pool, const u8 *tag, u8 clear);
void *heap_new(u32 size, u32 pool, const u8 *tag, u8 clear);
/* dest = object, a new heap block or object; the address of dest is taken before object is made. */
#define STORE_NEW(dest, object)          \
    {                                    \
        void **slot_ = (void **)&(dest); \
        *slot_ = object;                 \
    }
void sound_init(void);
void set_vcount_mode(u32 mode, u32 line);
void sound_step_fades(void);
void music_play(u32 slot, u32 song, s32 volume);
void music_set_volume(u32 slot, u8 level, u8 frames);
void music_set_tick_length(u32 slot, u8 level, u8 period);
void sound_set_volume(u8 level, u8 period);
u8 sound_is_playing(u32 kind);
void sound_stop_all(void);
void sound_stop_song(u32 song);
void play_sound(u32 id, s32 volume); /* volume -1: as set before */
u32 music_is_playing(u32 slot);
u32 music_current_song(u32 slot);
void music_stop(u32 slot);
void music_resume(u32 slot, u32 volume, u8 frames);
void sound_update(void);
void sound_flip_buffer(void);
void sound_dma_reset(void);
void sound_turn_off(void);
s16 recip_fixed16(s16 x);
s16 fixed_div_8_8(s16 num, s16 den);
s16 fixed_mul_8_8(s16 a, s16 b);
u32 decimal_digits(s32 x);
void unpack_reset(void);
u32 submit_unpack_job(struct UnpackJob *job);
u32 read_packed_length(const u8 *src);
void unpack_init(void);
struct Task *task_insert(struct Task *task, u8 prio, const u8 *tag);
void run_tasks(void);
u8 task_is_linked(struct Task *task);
void tasks_resume_all(void);
void tasks_pause_all(void);
void task_resume(struct Task *task);
void task_pause(struct Task *task);
void task_remove(struct Task *task, u32 flags);
void multi_link_open(void);
void multi_link_close(void);
void multi_link_frame(void);
void multi_link_build_packet(void);
u8 multi_link_receive(u8 *base);
void multi_link_vblank(void);
void multi_link_request_send(void);
struct GbPlayerLogoTask *gbplayer_logo_create(struct GbPlayerLogoTask *obj, u8 kind, const u8 *tag,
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
u8 gbplayer_checksum_wrong(void);
void gbplayer_logo_destroy(struct Task *task, u32 kind);

#endif /* GUARD_SYSTEM_AGB_MAIN_H */
