#ifndef GUARD_SYSTEM_AGB_MAIN_H
#define GUARD_SYSTEM_AGB_MAIN_H

#include "global.h"

struct PictureTask;
struct Task;
struct UnpackJob;

/* Boot entry agb_main, the frame and VBlank loop, DMA, keys, heap, sound defaults, task list and serial
 * link setup. */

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
void dma_stop_and_reset(void);
void stub_nop_08018A5C(void);
void set_sys24_request(u32 frames);
void sleep_until_key(void);
void oam_affine_identity_init(void);
void irq_nop(void);
void set_irq_callback(u32 kind, void *handler);
void init_heaps(void);
void heap_free(void *p);
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void heap_free_a(void *block);
void heap_free_b(void *block);
void *heap_alloc(u32 size, u32 pool, const u8 *tag, u8 clear);
void *heap_alloc2(u32 size, u32 pool, const u8 *tag, u8 clear);
/* dest = object, a new heap block or object; the address of dest is taken before object is made. */
#define STORE_NEW(dest, object)          \
    {                                    \
        void **slot_ = (void **)&(dest); \
        *slot_ = object;                 \
    }
void init_sys_defaults(void);
void set_vcount_mode(u32 mode, u32 line);
void update_meter_ramps(void);
void set_slot_target(u32 slot, u32 song, s32 volume);
void set_slot_fields(u32 slot, u8 level, u8 frames);
void set_slot_fields_45(u32 slot, u8 level, u8 period);
void set_ramp0_target(u8 level, u8 period);
u8 sound_is_playing(u32 kind);
void sound_stop_all(void);
void sound_stop_song(u32 song);
void set_slot_value(u32 id, s32 volume); /* plays sound/song id (queue_song_play); -1 keeps the volume */
u32 slot_bit_test(u32 slot);
u32 sys_table_898(u32 slot);
void slot_reset(u32 slot);
void slot_set_mode(u32 slot, u32 volume, u8 frames);
void flag_88c_handler_a(void);
void flag_88c_handler_b(void);
void sound_dma_reset(void);
void sound_stop_all_reset(void);
s16 recip_fixed16(s16 x);
s16 fixed_div_8_8(s16 num, s16 den);
s16 fixed_mul_8_8(s16 a, s16 b);
u32 decimal_digits(s32 x);
void reset_state_0c28(void);
/* queues a copy request for the interrupt handler, or runs it at once when none is installed */
u32 table_register(struct UnpackJob *job);
u32 read_varlen_plus1(const u8 *src);
void load_rom_table(void);
struct Task *task_insert(struct Task *task, u8 prio, const u8 *tag);
void run_tasks(void);
u8 task_is_linked(struct Task *task);
void obj_list_set_flags_3(void);
void obj_list_update_flags(void);
void set_flags_2_3(struct Task *task); /* resumes a task */
void set_flag_2_2(struct Task *task);  /* pauses it */
void task_remove(struct Task *task, u32 flags);
void serial_link_init(void);
void serial_link_shutdown(void);
void serial_frame(void);
void serial_packet_checksum_write(void);
u8 move_complete_records(u8 *base);
void serial_link_update(void);
void serial_flag6_if_active(void);
struct PictureTask *obj_init_gfx(struct PictureTask *obj, u8 kind, const u8 *tag, void (*onDone)(void));
void anim_state_step(struct PictureTask *task);
void serial_link_enable(void);
void serial_link_disable(void);
void serial_irq_handler(void);
u32 serial_check_packet(u8 phase);
u32 serial_make_packet(u8 phase);
void serial_schedule(u16 delay, u16 frames, u32 brake);
void serial_timer_tick(void);
void serial_enter_phase_1(void);
void serial_clear_phase(void);
void serial_start_phase_2(void);
void serial_clear_timer(void);
void serial_timeout(void);
u32 serial_slot_bits(u32 state);
u8 serial_rx_error(void);
void init_vt_08cdd748_reset(struct Task *task, u32 kind);

#endif /* GUARD_SYSTEM_AGB_MAIN_H */
