#ifndef GUARD_MINIGAME_SLOT_PUZZLE_H
#define GUARD_MINIGAME_SLOT_PUZZLE_H

#include "global.h"
#include "struct/group_obj.h"

struct EffectObj;
struct HudCounter;
struct HudObj;
struct HudScene;
struct OwnerSlots;
struct SlideHud;
struct SlotObj;
struct SlotOwner;
struct StageSwitch;

struct HudSprite
{
    struct GroupObj base;
    u32 unk68;
    s32 unk6C;      /* cursor: row/column (0-5); counter: seconds left; sprite pair: child A */
    s32 unk70;      /* cursor: move count; counter: frames into second; sprite pair: child B */
    u16 unk74;      /* cursor/parts: bit 0 no shifting, bit 1 no moving; counter: nonzero = drawn */
};

/* Slot puzzle minigame: the 6x6 grid of sliding tiles, its HUD counters, cursor, bonus phase and
 * countdown. */

void obj_draw_counter(struct EffectObj *obj);
void obj_restore_counter_tiles(struct EffectObj *obj);
struct HudCounter *obj_create_hud_counter(struct HudCounter *obj, void *list);
void obj_build_jitter_table(struct HudCounter *obj, const u8 *src, u8 shuffle, u8 reset);
void obj_setup_slots_6x3(struct HudCounter *counter);
void obj_fill_row_shuffled(struct HudCounter *obj, s32 row);
void obj_fill_col_shuffled(struct HudCounter *obj, s32 col);
void owner_update_children(struct HudCounter *obj, void *list);
void obj_setup_row_slots_a(struct SlotObj *obj, s32 group);
void obj_setup_row_slots_b(struct SlotObj *obj, s32 group);
void obj_setup_row_slots_c(struct SlotObj *obj, s32 group);
void obj_fill_slot_group(struct SlotObj *obj, s32 group);
void draw_two_numbers(struct SlotObj *obj);
void hud_update_tiles(struct SlotObj *obj);
void obj_reset_hud_tiles(struct SlotObj *obj);
void obj_update_slot(struct HudSprite *cursor, struct SlotObj *board);
void obj_update_slot_2(struct HudSprite *cursor, struct SlotObj *board);
struct SlotObj *obj_init_sprite_pair(struct SlotObj *obj, void *list);
void obj_update_sprite_mode(struct SlotObj *obj, struct SlotOwner *owner, u32 x, u32 y);
struct HudScene *scene_build_hud(struct HudScene *scene, u8 prio, u8 *taskArg);
void slot_hud_obj_run_state(struct SlotObj *obj);
void slot_hud_obj_run_stage(struct SlotObj *obj);
void obj_phase_slide_a(struct SlideHud *obj);
void obj_phase_count_b(struct SlideHud *obj);
void slot_hud_obj_list_pass_store(void);
void slot_hud_obj_state4_if_flag8(struct HudObj *obj);
void obj_destroy_task(struct HudObj *obj, u32 flag);
void obj_release_child_sprites(struct HudSprite *obj);
void obj_update_sprites_6c_70(struct HudSprite *obj);
void obj_destroy_ec78(struct HudSprite *obj, u32 flags);
void slide_part_c_setup(struct HudSprite *obj);
void obj_destroy_ec88(struct HudSprite *obj, u32 flags);
struct HudSprite *init_vt_08cdec88(struct HudSprite *obj);
void slide_part_b_setup(struct HudSprite *obj);
void obj_destroy_ec98(struct HudSprite *obj, u32 flags);
struct HudSprite *init_vt_08cdec98(struct HudSprite *obj);
void obj_release_slot_97(struct HudObj *obj);
void obj_claim_slot_97(struct HudObj *obj);
void obj_clear_bit8_e8(struct HudObj *obj);
u8 owner_has_children(struct OwnerSlots *owner);
s32 stage_class_e0(struct HudObj *obj);
void stage_switch_2fa0(u32 unused, struct StageSwitch *sw, u32 mode);
void free_if_bit0_c(void *ptr, u32 flags);
void obj_init_counters(struct HudSprite *obj);
void obj_frame_timer_step(struct HudSprite *counter);
void obj_destroy_eca8(struct HudSprite *obj, u32 flags);
struct HudSprite *init_vt_08cdeca8(struct HudSprite *obj);
void obj_set_ec60_remove(struct HudObj *obj, u32 kind);
struct HudObj *init_vt_08cdec60(struct HudObj *obj, u8 kind, u8 *data);

#endif /* GUARD_MINIGAME_SLOT_PUZZLE_H */
