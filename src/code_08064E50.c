#include "global.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/pose_bits.h"

struct ActorPart
{
    u8 filler0[0xB4];
    u16 unkB4;
    u8 filler1[0xD8 - 0xB6];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler2[0xEC - 0xE4];
    s16 slot;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void set_slot_value(u32 id, s32 value);
void obj_release(struct ActorObj *obj);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 h, struct ActorObj *owner);
u32 effect_from_table_obj(struct ActorObj *obj, u32 id);
u32 is_state_busy(struct ActorObj *obj);
u32 lookup_slot(struct ActorObj *obj);
u32 lookup_part(struct ActorObj *obj);
void start_motion(struct ActorObj *obj);
void sound_stop_song(u32 song);
void wait_for_index(struct ActorObj *obj);
void obj_query_part_action3(struct ActorObj *obj);
void obj_pose_active_effect_c(struct ActorObj *obj);
extern u32 gUnk_03000E3C;
extern u32 gUnk_03000E18;
extern s32 gUnk_03000E60;
extern s32 gUnk_03000E64;
u32 poll_spline_path(u32 buf, s32 *x, s32 *h);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
void heap_free_b(u32 ptr);
void set_targets_from_record(struct ActorObj *obj);
void obj_motion_from_owner(struct ActorObj *obj);
void obj_place_sprite_finish_b(struct ActorObj *obj);
u32 query_contact(struct ActorObj *obj);

void obj_timer_effect_b(struct ActorObj *obj);
void obj_action7_wait(struct ActorObj *obj);
void obj_wait_ready_action3(struct ActorObj *obj);
u32 obj_query_effect(struct ActorObj *obj);
void obj_effect_action_c(struct ActorObj *obj);
void obj_drift_left(struct ActorObj *obj);
void obj_countdown_then_action1(struct ActorObj *obj);
void obj_pose_active_action0_ext(struct ActorObj *obj);
void parts_obj_pose_active_timer_action_d(struct ActorObj *obj);
void obj_spawn_part_sprite(struct ActorObj *obj);
void obj_slide_step_then_cull(struct ActorObj *obj);
void parts_obj_spawn_child_launch(struct ActorObj *obj);
void obj_update_position_timer(struct ActorObj *obj);
u32 obj_slot_check_action1(struct ActorObj *obj);
void obj_pose_active_stop(struct ActorObj *obj);
u32 obj_query_part_then_state(struct ActorObj *obj);
u32 obj_lookup_slot_then_state(struct ActorObj *obj);
void obj_pose_active_action0_next(struct ActorObj *obj);
u32 parts_obj_start_wait_place_sprite(struct ActorObj *obj);
u32 obj_start_choose_zero(struct ActorObj *obj);
u32 obj_start_restart_action6(struct ActorObj *obj);
u32 obj_start_choose_one(struct ActorObj *obj);
u32 obj_start_action3_zero(struct ActorObj *obj);
void obj_move_xh_then_cull(struct ActorObj *obj);
void obj_restart_action6(struct ActorObj *obj);
void parts_obj_wait_ready_place_sprite(struct ActorObj *obj);
void parts_obj_fall_step(struct ActorObj *obj);
void obj_place_sprite_and_finish(struct ActorObj *obj);
void actor_parts_steps(struct ActorObj *obj);
void obj_action3_restart_spawn(struct ActorObj *obj);
void obj_wait_ready_choose_state(struct ActorObj *obj);
void obj_timer_up_then_idle(struct ActorObj *obj);
void obj_pose_active_action3(struct ActorObj *obj);
void parts_obj_pose_active_clear_state(struct ActorObj *obj);
void obj_active_place_then_wait(struct ActorObj *obj);
void parts_obj_spawn_child_b(struct ActorObj *obj);
void unknown_code_08065044(struct ActorObj *obj);
void obj_poll_buffer_or_free(struct ActorObj *obj);
void obj_timer_start_motion(struct ActorObj *obj);
void obj_wait_then_slide_and_finish(struct ActorObj *obj);
void obj_move_step_c(struct ActorObj *obj);
void obj_move_step_d(struct ActorObj *obj);
void obj_glide_step_finish(struct ActorObj *obj);
void obj_wait_flag_then_cull(struct ActorObj *obj);
void obj_wait_then_state_5619(struct ActorObj *obj);
void obj_pose_active_action5_or_9(struct ActorObj *obj);
u32 obj_check_flag_a0_zero(struct ActorObj *obj);
u32 obj_check_flag_a0_one(struct ActorObj *obj);
void parts_obj_pose_active_idle(struct ActorObj *obj);
void parts_obj_wait_ready_action2(struct ActorObj *obj);
void obj_pose_active_place_sprite_a(struct ActorObj *obj);
void obj_timer_spawn_child_a(struct ActorObj *obj);
void obj_timer_spawn_child_b(struct ActorObj *obj);
void obj_timer_spawn_effect_place(struct ActorObj *obj);
u32 obj_lookup_place_cull(struct ActorObj *obj);
void obj_pose_active_finish(struct ActorObj *obj);
void obj_pose_active_effect_b(struct ActorObj *obj);
u32 obj_lookup_slot_then_state_bc0(struct ActorObj *obj);
void obj_move_place_cull(struct ActorObj *obj);
void obj_no_sprite_idle(struct ActorObj *obj);

struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void on_arrive(struct ActorObj *obj);
void obj_list_push_default(struct ActorObj *obj);

/*
 * Once the object's current animation has finished: play its throw action (6, or 0xA when
 * paramA0 is set), spawn the projectile sprite 0x40F6 in front of it, which inherits the
 * object's flags, owner and tag, and send it flying along a line (dx, dy is its slope):
 * towards the owner's target position with a wait first (paramA0 == 0), or towards
 * X = 0x40 at speed 0x480 otherwise. Plays sound 0x117 (set_slot_value queues the song).
 */
void parts_obj_spawn_child_b(struct ActorObj *obj)
{
    struct ActorObj *shot;
    s32 variant;

    if (obj->pose->flags & 8)
    {
        if (obj->paramA0 == 0)
        {
            sprite_set_action(obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xA, 0, 0);
        }
        ((struct PoseBits *)&obj->pose->flags)->mode = 1;
        obj->timer = 0;
        shot = obj_spawn(obj->part, 0x40F6, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                         obj->baseH / 0x100 + 0x20, ((u32)obj->pose->unk11 << 25) >> 31, 1);
        obj->child = shot;
        ((struct Flags78Bits *)&shot->dir)->kind = 1;
        ((struct ObjFlags77 *)shot)->bit6 = ((struct ObjFlags77 *)obj)->bit6;
        ((struct ObjFlags77 *)shot)->bit5 = ((struct ObjFlags77 *)obj)->bit5;
        shot->handler68 = on_arrive;
        shot->unk6C = (u32)obj->unk6C;
        shot->owner = obj->owner;
        obj_list_push_default(shot);
        shot->byte74 = obj->byte74;
        variant = obj->paramA0;
        if (variant == 0)
        {
            shot->dx = (shot->baseX - obj->owner->part->targetX) / 0x100;
            shot->dy = (shot->baseY - obj->owner->part->targetY) / 0x100;
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;
            shot->param9C = 0x500;
            shot->timer = variant;
            shot->paramA0 = 0x500;
            shot->state = obj_wait_then_slide_and_finish;
            set_slot_value(0x117, -1);
        }
        else
        {
            sprite_set_action(shot, 1, 0, 0);
            shot->dx = (shot->baseX - 0x4000) / 0x100;
            shot->dy = (shot->baseY - obj->owner->part->targetY) / 0x100;
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;
            shot->param9C = 0x480;
            shot->state = obj_move_step_c;
            set_slot_value(0x117, -1);
        }
        obj->state = obj_wait_then_state_5619;
    }
}

extern s16 gUnk_03000E68[][2];
extern const s16 gUnk_083BA0B0[][2];
extern const u8 gTagBtsl[];
void *heap_alloc2(u32 size, u32 a, const void *tag, u32 c);
void *clear_anim_record(void *block);
void init_anim_record(u32 rec, void *points, u16 count, s16 c);

/* Starts the object's animation like obj_alloc_anim: a new anim record (gUnk_03000E18) with five points,
 * the base position and four points offset from the owner's part target along gUnk_083BA0B0, at speed
 * 0x300. The object then polls it in obj_poll_buffer_or_free. */
void unknown_code_08065044(struct ActorObj *obj)
{
    s32 i;

    gUnk_03000E18 = (u32)clear_anim_record(heap_alloc2(0x10, 0, gTagBtsl, 0));
    gUnk_03000E68[0][0] = obj->baseX / 0x100;
    gUnk_03000E68[0][1] = obj->baseH / 0x100;
    for (i = 1; i <= 4; i++)
    {
        gUnk_03000E68[i][0] = obj->owner->part->targetX / 0x100 + gUnk_083BA0B0[i - 1][0];
        gUnk_03000E68[i][1] = obj->owner->part->targetH / 0x100 + gUnk_083BA0B0[i - 1][1];
    }
    init_anim_record(gUnk_03000E18, gUnk_03000E68, 5, 0x300);
    obj->state = obj_poll_buffer_or_free;
}
