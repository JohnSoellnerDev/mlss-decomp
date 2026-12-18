#ifndef GUARD_SCENE_SCENE_OVERLAY_H
#define GUARD_SCENE_SCENE_OVERLAY_H

#include "global.h"

struct DigitsObj;
struct MapObj;
struct MapScene;
struct OverlayObj;
struct LogoScene;
struct SceneObj;
struct TextBoxObj;

/* Overlay menu and scene objects: their create, step and free functions, the map scene update, and the serial link setup at its end. */

struct OverlayObj *overlay_init(struct OverlayObj *obj, u8 kind, const void *tag, u8 style);
void overlay_update(struct OverlayObj *obj);
void textbox_draw_oam(struct TextBoxObj *obj);
void overlay_free(struct OverlayObj *obj, u32 flags);
struct OverlayObj *overlay_child_init(struct OverlayObj *obj, u8 kind, u8 *data);
struct LogoScene *scene_create(struct LogoScene *obj, u32 prio, const void *tag);
void scene_step(struct LogoScene *obj);
struct MapScene *scene_start_task(struct MapScene *obj, u32 prio, u8 *tag, u32 mode);
void scene_reset_sprites(struct MapScene *obj);
void map_obj_draw_obj_setup_sprites(struct MapScene *obj, u32 count);
void hblank_scroll_table_dma(void);
void map_scene_update(struct MapScene *obj);
void oam_draw_unit_markers(struct DigitsObj *obj);
u8 *set_obj_digits(u8 *obj, u8 kind, u8 *unusedTag, u32 value, u8 small);
void map_scene_free(struct MapObj *obj, u32 kind);
void flip_oam_buffer(void);
void scene_step_free(struct LogoScene *scene, u32 kind);
struct LogoScene *scene_child_init(struct LogoScene *obj, u8 prio, u8 *data);
void sio_send_callback(void);
void sio_reset_and_ack(void);
void sio_multi_setup(void);
u32 check_warm_reset_counter(void);

#endif /* GUARD_SCENE_SCENE_OVERLAY_H */
