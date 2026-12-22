#ifndef GUARD_SCENE_SCENE_OVERLAY_H
#define GUARD_SCENE_SCENE_OVERLAY_H

#include "global.h"

struct GameOver;
struct LogoScene;
struct Task;
struct TitleRecord;
struct TitleScreen;

/* The Game Over screen, the logos at the start, the title screen, and the set-up of the serial link for
 * Mario Bros. */

struct GameOver *overlay_init(struct GameOver *obj, u8 kind, const u8 *tag, u8 style);
void overlay_update(struct GameOver *obj);
void textbox_draw_oam(struct Task *task);
void overlay_free(struct GameOver *obj, u32 flags);
struct Task *overlay_child_init(struct Task *obj, u8 kind, const u8 *tag);
struct LogoScene *scene_create(struct LogoScene *obj, u32 prio, const u8 *tag);
void scene_step(struct LogoScene *obj);
struct TitleScreen *scene_start_task(struct TitleScreen *obj, u32 prio, const u8 *tag, u32 mode);
void scene_reset_sprites(struct TitleScreen *obj);
void map_obj_draw_obj_setup_sprites(struct TitleScreen *obj, u32 count);
void hblank_scroll_table_dma(void);
void map_scene_update(struct TitleScreen *obj);
void oam_draw_unit_markers(struct TitleRecord *obj);
struct TitleRecord *set_obj_digits(struct TitleRecord *obj, u8 kind, const u8 *tag, u32 score, u8 phase);
void map_scene_free(struct TitleScreen *obj, u32 kind);
void flip_oam_buffer(void);
void scene_step_free(struct LogoScene *scene, u32 kind);
struct Task *scene_child_init(struct Task *obj, u8 prio, const u8 *tag);
void sio_send_callback(void);
void sio_reset_and_ack(void);
void sio_multi_setup(void);
u32 check_warm_reset_counter(void);

#endif /* GUARD_SCENE_SCENE_OVERLAY_H */
