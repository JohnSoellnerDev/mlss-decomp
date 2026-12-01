#include "global.h"

extern u8 *gEffectState;

void reset_obj_params_b(u8 *dst, u8 *obj, u32 a, u32 b, u32 c, u32 d);
void apply_key_filter(u8 *list, u32 mask);
void obj_step_index(u8 *obj, u8 *entry, u32 value);
void flags_obj_set_mode(u8 *obj, s32 mode);
void set_half_23e(u8 *obj, s32 v);

struct CmdFlags20C
{
    u8 unk0 : 1;
    u8 mode : 3;
    u8 unk4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

struct CmdFlags20D
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 rest : 6;
} __attribute__((packed));

struct EntryKindFC
{
    u32 kind : 8;
    u32 rest : 24;
} __attribute__((packed));

/* One of the 4 script threads at the start of gEffectState (0xA8 bytes each) */
struct ScriptThread
{
    u8 *start;                  /* the thread's script */
    u8 *pc;                     /* where it reads next; NULL while unused */
    u8 filler8[0xA0 - 0x8];
    u16 flags;                  /* bit 0: running */
    u8 fillerA2[0xA4 - 0xA2];
    u8 kind;
    u8 fillerA5[0xA7 - 0xA5];
    u8 command;                 /* the command obj_command_dispatch runs */
};

/* a u8 argument passed in a byte stack slot */
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));

/* the scene object's halfword +0x20A, bits 7-8 */
struct SceneObjList {
    u8 filler0[0x28];
    u8 *objs[4];
};

struct SceneBits20A {
    u8 filler0[0x20A];
    u16 lo7 : 7;
    u16 mode : 2;
    u16 hi7 : 7;
};

struct CmdFlags55A
{
    u8 lo6 : 6;
    u8 hi2 : 2;
} __attribute__((packed));

/* the object's flag bytes +0x20C..+0x217 as seen by apply_object_command */
struct ObjCmdBits
{
    u8 filler0[0x20C];
    u32 b20C_0 : 4;
    u32 b20C_4 : 1;
    u32 b20C_5 : 1;
    u32 b20C_6 : 1;
    u32 b20C_7 : 1;
    u32 b20D_0 : 1;
    u32 b20D_1 : 1;
    u32 b20D_2 : 1;
    u32 b20D_3 : 1;
    u32 b20D_4 : 1;
    u32 b20D_5 : 1;
    u32 b20D_6 : 1;
    u32 b20D_7 : 1;
    u32 b20E_0 : 2;
    u32 b20E_2 : 1;
    u32 b20E_3 : 5;
    u32 b20F_0 : 1;
    u32 b20F_1 : 1;
    u32 b20F_2 : 1;
    u32 b20F_3 : 5;
    u32 b210_0 : 1;
    u32 b210_1 : 2;
    u32 b210_3 : 1;
    u32 b210_4 : 1;
    u32 b210_5 : 3;
    u32 b211_0 : 1;
    u32 b211_1 : 7;
    u32 b212 : 16;
    u32 b214_0 : 13;
    u32 b214_13 : 4;
    u32 b214_17 : 15;
};

struct SpriteBits10
{
    u8 filler0[0x10];
    u32 lo10 : 10;
    u32 prio : 2;
    u32 hi20 : 20;
};

extern u8 *gRecordPtrTable[];
void obj_set_active(u8 *obj, s32 value);
void obj_set_sprite_link(u8 *obj, s32 value);

/* obj_command_dispatch's command handlers */
extern u8 *gUnk_03000FC0;
extern u8 *gUnk_03000FC8;
extern u8 *gUnk_03000FCC;
extern u16 gUnk_02000050;
extern u16 gUnk_02000052;
u32 effect_entry_step(u8 *owner, u8 *ent, struct ScriptThread *rec, u32 *args, u8 cur);
u32 register_effect_slot(u8 *owner, u32 unused, u32 *args);
u32 reset_state_slot_kind(u8 *owner, struct ScriptThread *thread, s32 *args);
u32 apply_object_command(u8 *owner, u8 *obj, u32 unused, s32 *args);
u32 dispatch_object_command(u8 *owner, u8 *obj, u32 unused, u32 *args);
void obj_apply_state_a(void *obj);
void draw_desc_with_offset(void *a0, void *p1, u32 p2, ByteArg p3, s32 p5, ByteArg p6);
u32 reset_cursor();
u32 restore_obj_word0();
u32 set_obj_word0_saved();
u32 set_obj_word9c_flag();
u32 cmd_set_clear_flag4();
u32 cmd_find_slot();
u32 cmd_stop_move();
u32 cmd_set_global_flag();
u32 cmd_copy_if_flag();
u32 cmd_set_var_from_flag();
u32 unpack_and_set_flags();
u32 probe_object_entry_plain();
u32 place_object_track();
u32 cmd_set_obj_state();
u32 obj_state_read_command();
u32 obj_state_entry_plain();
u32 obj_reset_command();
u32 reset_host_entry();
u32 draw_text_item_raw();
u32 place_list_text();
u32 draw_text_item();
u32 branch_if_state_bit();
u32 map_rects_cmd();
u32 bump_or_branch_record();
u32 set_text_window_32();
u32 set_box_and_flags();
u32 slot_target_cmd();
u32 set_slot_param();
u32 slot_value_cmd();
u32 set_ramp0_if_zero();
u32 copy_if_slot_bit();
u32 store_if_text_byte();
u32 set_var_from_text_byte();
u32 clear_list_entry();
u32 claim_effect_slot();
u32 branch_if_list_entry();
u32 cur_obj_bbf8();
u32 set_cur_obj_29();
u32 set_cur_obj_26_27();
u32 apply_obj_mode();
u32 store_obj_byte_to_var();
u32 obj_display_command();
u32 set_object_mode_limit();
u32 set_object_mode_block();
u32 obj_mode_check_copy();
u32 obj_fc_state_command();
u32 update_obj_counters();
u32 set_obj_flag();
u32 cmd_store_obj_field();
u32 cmd_update_and_store();
u32 cmd_read_store();
u32 binary_op_and_set_var();
u32 set_shadow_bits();
u32 set_var_from_key_group();
u32 set_var_from_keys();
u32 copy_on_key_match_b();
u32 copy_on_key_match_a();
u32 set_key_mode_bits();
u32 call_b0c0();
u32 copy_if_cmp_match();
u32 random_obj_placement();
u32 pick_random_entry();
u32 push_obj_entry();
u32 set_obj_word_98();
u32 pop_obj_entry();
u32 counter_step_and_branch();
u32 set_obj_if_cmp();
u32 dispatch_obj_mode_call();
u32 request_if_idle();
u32 cmd_set_var_lang();
u32 cmd_copy_if_equal();
u32 copy_word();
u32 command_on_list_entry();
u32 set_obj_flags_cmd();
u32 cmd_set_obj_bit();
u32 cmd_set_sprite_slot();
u32 cmd_toggle_flag();
u32 obj_set_part_sizes();
u32 cmd_commit_or_activate();
u32 obj_set_sub_1f_bits();
u32 obj_mark_dirty();
u32 free_slot_and_call_1588();
u32 obj_set_state();
u32 obj_sub_pair_command();
u32 set_host_flags();
u32 cmd_set_obj_state_b();
u32 cmd_place_object_toggle();
u32 cmd_place_list_entry();
u32 obj_routine_entry();
u32 cmd_apply_list_entry();
u32 obj_set_state_entry();
u32 obj_state_direct();
u32 obj_state_entry();
u32 set_obj_via_ptr();
u32 set_list_obj_state();
u32 set_record_from_args();
u32 obj_request_halfword();
u32 obj_entry_mode();
u32 obj_request_command();
u32 obj_entry_command();
u32 set_effect_key();
u32 cmd_test_and_store();
u32 scale_and_probe_block();
u32 cmd_move_toward();
u32 cmd_move_slot();
u32 place_object_scaled();
u32 probe_object_entry();
u32 obj_motion_command();
u32 obj_top_bit_store();
u32 obj_top_bit_check();
u32 apply_stage_command();
u32 set_motion_channels();
u32 set_move_params_block();
u32 obj_flags_command();
u32 set_entity_box();
u32 step_entity_track();
u32 store_scaled_pair();
u32 set_quad_coords();
u32 set_entity_field();
u32 set_box_fields();
u32 store_param_block();
u32 set_entity_mode();
u32 set_entity_mode_and_link();
u32 reinit_object_block_scaled();
u32 reinit_object_block();
u32 start_move_params();
u32 start_track_move();
u32 write_packed_entry();
u32 start_move_to_target();
u32 set_motion_slot();
u32 find_motion_slot();
u32 call_table_half_b();
u32 call_table_half_a();
u32 call_table_byte();
u32 call_table_two_bytes();
u32 set_effect_flags();
u32 effect_flag_55f_set();
u32 effect_idle_copy_word();
u32 set_flag_from_row();
u32 obj_set_bit2_f9();
u32 obj_set_draw_attrs();
u32 set_scene_slot();
u32 set_obj_flags_12c_bit1();
u32 obj_12c_command();
u32 scene_mode_command();
u32 obj_status_check_copy();
u32 set_scene_state();
u32 obj_set_bit0_208();
u32 apply_anchor_command();
u32 obj_bit4_copy_word();
u32 obj_mode_dispatch();
u32 obj_list_command();
u32 obj_mode_notify();
u32 check_object_condition();
u32 obj_fc_command();
u32 list_probe_copy_word();
u32 apply_record_setting();
u32 obj_anim_tick_queue_tiles();
u32 pair_kind8_step();
u32 call_faf8_pair();
u32 list_query_copy_word();
u32 entity_setup_set_flag_bit();
u32 process_list_if_idle();
u32 set_var_from_entry();
u32 set_var_from_source();
u32 cmd_set_var_direction();
u32 set_var_from_point();
u32 set_var_from_halfwords();
u32 setup_effect_record();
u32 set_state_rect();
u32 set_state_rect_ext();
u32 set_state_slot();
u32 clear_effect_bit_54a();
u32 dispatch_kind_handler();

NONMATCH("asm/code_080EC304/obj_command_dispatch.s", u32 obj_command_dispatch(u8 *owner, u8 *ent, struct ScriptThread *thread, u32 *args))
{
    switch (thread->command)
    {
    case 0:
        return (s8)reset_cursor(owner + 0x1C, thread);
    case 1:
        return (s8)restore_obj_word0(owner + 0x1C, thread);
    case 2:
        return (s8)set_obj_word0_saved(owner + 0x1C, thread, args);
    case 3:
        return (s8)set_obj_word9c_flag(owner + 0x1C, thread, args);
    case 4:
        return (s8)effect_entry_step(owner, ent, thread, args, gEffectState[0x548]);
    case 5:
        return (s8)cmd_set_clear_flag4(owner, thread, args);
    case 6:
        return (s8)cmd_find_slot(owner, ent, thread, args, gEffectState[0x548], (*(u8 **)(owner + 0x14))[0x10B]);
    case 7:
        return (s8)cmd_stop_move(owner, thread, args);
    case 8:
        return (s8)cmd_set_global_flag(owner, thread, args);
    case 9:
        return (s8)register_effect_slot(owner, (u32)thread, args);
    case 10:
        return (s8)reset_state_slot_kind(owner, thread, (s32 *)args);
    case 11:
        return (s8)cmd_copy_if_flag(owner, thread, args);
    case 12:
        return (s8)cmd_set_var_from_flag(owner, thread, args, gEffectState + 0x4B0);
    case 13:
        return (s8)unpack_and_set_flags(owner, ent, thread, args);
    case 14:
        return (s8)probe_object_entry_plain(owner, ent, thread, args);
    case 15:
        return (s8)place_object_track(owner, ent, thread, args);
    case 16:
        return (s8)cmd_set_obj_state(owner, ent, thread, args);
    case 17:
        return (s8)obj_state_read_command(owner, ent, thread, args);
    case 18:
        return (s8)obj_state_entry_plain(owner, thread, args);
    case 19:
        return (s8)obj_reset_command(owner, thread, args);
    case 20:
        return (s8)reset_host_entry(owner, thread, args);
    case 21:
        return (s8)draw_text_item_raw(owner + 0x1C, gUnk_03000FCC, thread, args);
    case 23:
        return (s8)place_list_text(owner, thread, args);
    case 22:
        return (s8)draw_text_item(owner + 0x1C, gUnk_03000FCC, thread, args);
    case 24:
        return (s8)branch_if_state_bit(owner + 0x1C, gUnk_03000FCC, thread, args);
    case 25:
        return (s8)map_rects_cmd(owner + 0x1C, gUnk_03000FCC, thread, args);
    case 26:
        return (s8)bump_or_branch_record(owner + 0x1C, gUnk_03000FCC, thread, args);
    case 31:
        return (s8)set_text_window_32(owner + 0x1C, gUnk_03000FCC, args);
    case 27:
        set_box_and_flags(gUnk_03000FCC, (u8)args[0], (s16)args[1], (s16)args[2], (s16)args[3]);
        break;
    case 35:
        return (s8)slot_target_cmd(owner + 0x1C, thread, args);
    case 36:
        return (s8)set_slot_param(owner + 0x1C, thread, args);
    case 37:
        return (s8)slot_value_cmd(owner + 0x1C, thread, args);
    case 38:
        return (s8)set_ramp0_if_zero(owner + 0x1C, thread, args);
    case 28:
        return (s8)copy_if_slot_bit(owner + 0x1C, gUnk_03000FCC, thread, args);
    case 29:
        return (s8)store_if_text_byte(owner + 0x1C, thread, args);
    case 30:
        return (s8)set_var_from_text_byte(owner + 0x1C, thread, args, gEffectState + 0x4B0);
    case 32:
        return (s8)clear_list_entry(owner + 0x1C, gUnk_03000FC8, thread, args);
    case 33:
        return (s8)claim_effect_slot(owner, thread, args);
    case 34:
        return (s8)branch_if_list_entry(owner + 0x1C, gUnk_03000FC8, thread, args);
    case 39:
        return (s8)cur_obj_bbf8(owner + 0x1C, thread, args);
    case 40:
        return (s8)set_cur_obj_29(owner + 0x1C, thread, args);
    case 41:
        return (s8)set_cur_obj_26_27(owner + 0x1C, thread, args);
    case 42:
        return (s8)apply_obj_mode(owner + 0x1C, thread, args);
    case 43:
        return (s8)store_obj_byte_to_var(owner + 0x1C, thread, args, gEffectState + 0x4B0);
    case 44:
        return (s8)obj_display_command(owner, thread, args);
    case 45:
        return (s8)set_object_mode_limit(owner, thread, args);
    case 46:
        return (s8)set_object_mode_block(owner, thread, args);
    case 47:
        return (s8)obj_mode_check_copy(owner, thread);
    case 48:
        return (s8)obj_fc_state_command(owner, thread, args);
    case 49:
        return (s8)update_obj_counters(owner + 0x1C, thread, args);
    case 50:
        return (s8)set_obj_flag(owner + 0x1C, thread, args);
    case 51:
        return (s8)cmd_store_obj_field(owner + 0x1C, thread, args, gEffectState + 0x4B0);
    case 52:
        return (s8)cmd_update_and_store(owner + 0x1C, thread, args, gEffectState + 0x4B0);
    case 53:
        return (s8)cmd_read_store(owner + 0x1C, thread, args, gEffectState + 0x4B0);
    case 54:
        return (s8)binary_op_and_set_var(owner + 0x1C, thread, args, gEffectState + 0x4B0, gUnk_03000FC0 + 0x38C, 0);
    case 55:
        return (s8)set_shadow_bits(owner + 0x1C, thread, args);
    case 57:
        return (s8)set_var_from_key_group(owner + 0x1C, thread, args, gEffectState + 0x4B0);
    case 58:
        return (s8)set_var_from_keys(owner + 0x1C, thread, args, gEffectState + 0x4B0);
    case 59:
        return (s8)copy_on_key_match_b(owner + 0x1C, thread, args);
    case 60:
        return (s8)copy_on_key_match_a(owner + 0x1C, thread, args);
    case 56:
        return (s8)set_key_mode_bits(owner + 0x1C, thread, args);
    case 61:
        return (s8)call_b0c0(owner + 0x1C, thread, args);
    case 63:
        return (s8)copy_if_cmp_match(owner + 0x1C, thread, args);
    case 65:
        return (s8)random_obj_placement(owner + 0x1C, thread, args, gEffectState + 0x4B0);
    case 66:
        return (s8)pick_random_entry(owner + 0x1C, thread, args);
    case 67:
        return (s8)push_obj_entry(owner + 0x1C, thread, args);
    case 70:
        return (s8)set_obj_word_98(owner + 0x1C, thread, args);
    case 68:
        return (s8)pop_obj_entry(owner + 0x1C, thread);
    case 69:
        return (s8)counter_step_and_branch(owner + 0x1C, thread, args);
    case 71:
        return (s8)set_obj_if_cmp(owner + 0x1C, thread, args);
    case 72:
        return (s8)dispatch_obj_mode_call(owner + 0x1C, thread, args);
    case 73:
        return (s8)request_if_idle(owner + 0x1C, thread, args);
    case 74:
        return (s8)cmd_set_var_lang(owner + 0x1C, thread, args, gEffectState + 0x4B0);
    case 75:
        return (s8)cmd_copy_if_equal(owner, thread, args);
    case 76:
        return (s8)copy_word(owner, thread, args);
    case 80:
        return (s8)apply_object_command(owner, ent, (u32)thread, (s32 *)args);
    case 81:
        return (s8)dispatch_object_command(owner, ent, (u32)thread, args);
    case 82:
        return (s8)command_on_list_entry(owner, thread, args);
    case 83:
        return (s8)set_obj_flags_cmd(owner, thread, args);
    case 84:
        return (s8)cmd_set_obj_bit(owner, ent, thread, args);
    case 88:
        return (s8)cmd_set_sprite_slot(owner, ent, thread, args);
    case 89:
        return (s8)cmd_toggle_flag(owner, ent, thread, args);
    case 90:
        obj_set_part_sizes(ent, args[0], (u8)args[1], (u8)args[3], (u8)args[2]);
        break;
    case 91:
        return (s8)cmd_commit_or_activate(owner, ent, thread, args);
    case 92:
    {
        struct SceneObjList *scene = *(struct SceneObjList **)(owner + 0x14);

        draw_desc_with_offset(scene, scene->objs[args[0]], args[1], (u8)(args[2] != 0), args[3], (ByteArg)(u8)0);
        break;
    }
    case 85:
        obj_set_sub_1f_bits(ent, args[0], args[1]);
        break;
    case 86:
        obj_mark_dirty(ent);
        break;
    case 87:
        free_slot_and_call_1588(*(u8 **)(owner + 0x14), 0, args[0], args[1]);
        break;
    case 109:
        obj_apply_state_a(ent);
        break;
    case 110:
        obj_set_state(ent, (u8)args[0]);
        break;
    case 111:
        return (s8)obj_sub_pair_command(owner, thread, args);
    case 112:
        return (s8)set_host_flags(owner, thread, args);
    case 105:
        return (s8)cmd_set_obj_state_b(owner, ent, thread, args);
    case 106:
        return (s8)cmd_place_object_toggle(owner, ent, thread, args);
    case 107:
        return (s8)cmd_place_list_entry(owner, thread, args);
    case 108:
        return (s8)obj_routine_entry(owner, thread, args);
    case 113:
        return (s8)cmd_apply_list_entry(owner, thread, args);
    case 114:
        return (s8)obj_set_state_entry(owner, thread, args);
    case 115:
        return (s8)obj_state_direct(owner, ent, thread, args);
    case 116:
        return (s8)obj_state_entry(owner, thread, args);
    case 117:
        return (s8)set_obj_via_ptr(owner, ent, thread, args);
    case 118:
        return (s8)set_list_obj_state(owner, thread, args);
    case 119:
        return (s8)set_record_from_args(owner, thread, args);
    case 120:
        return (s8)obj_request_halfword(owner, ent, thread, args);
    case 121:
        return (s8)obj_entry_mode(owner, ent, thread, args);
    case 122:
        return (s8)obj_request_command(owner, thread, args);
    case 123:
        return (s8)obj_entry_command(owner, thread, args);
    case 124:
        return (s8)set_effect_key(owner, ent, thread, args);
    case 125:
        return (s8)cmd_test_and_store(owner, thread, args);
    case 93:
        return (s8)scale_and_probe_block(owner, ent, thread, args);
    case 94:
        return (s8)cmd_move_toward(owner, ent, thread, args);
    case 95:
        return (s8)cmd_move_slot(owner, ent, thread, args);
    case 96:
        return (s8)place_object_scaled(owner, ent, thread, args);
    case 97:
        return (s8)probe_object_entry(owner, ent, thread, args);
    case 98:
        return (s8)obj_motion_command(owner, ent, thread, args);
    case 99:
        return (s8)obj_top_bit_store(owner, ent, thread, args);
    case 100:
        return (s8)obj_top_bit_check(owner, thread, args);
    case 101:
        return (s8)apply_stage_command(owner, ent, thread, args);
    case 102:
        return (s8)set_motion_channels(owner, ent, thread, args);
    case 103:
        return (s8)set_move_params_block(owner, ent, thread, args);
    case 104:
        return (s8)obj_flags_command(owner, ent, thread, args);
    case 126:
        return (s8)set_entity_box(owner, ent, thread, args);
    case 127:
        return (s8)step_entity_track(owner, ent, thread, args);
    case 128:
        return (s8)store_scaled_pair(owner, ent, thread, args);
    case 129:
        return (s8)set_quad_coords(owner, ent, thread, args);
    case 130:
        return (s8)set_entity_field(owner, ent, thread, args);
    case 131:
        return (s8)set_box_fields(owner, ent, thread, args);
    case 132:
        return (s8)store_param_block(owner, ent, thread, args);
    case 133:
        return (s8)set_entity_mode(owner, ent, thread, args);
    case 134:
        return (s8)set_entity_mode_and_link(owner, ent, thread, args);
    case 135:
        return (s8)reinit_object_block_scaled(owner, thread, args);
    case 136:
        return (s8)reinit_object_block(owner, thread, args);
    case 137:
        return (s8)start_move_params(owner, thread, args);
    case 138:
        return (s8)start_track_move(owner, thread, args);
    case 139:
        return (s8)write_packed_entry(owner, thread, args);
    case 140:
        return (s8)start_move_to_target(owner, thread, args);
    case 141:
        return (s8)set_motion_slot(owner, ent, thread, args);
    case 142:
        return (s8)find_motion_slot(owner, ent);
    case 143:
        return (s8)call_table_half_b(owner, thread, args);
    case 144:
        return (s8)call_table_half_a(owner, thread, args);
    case 145:
        return (s8)call_table_byte(owner, thread, args);
    case 146:
        return (s8)call_table_two_bytes(owner, thread, args);
    case 147:
        return (s8)set_effect_flags(owner, thread, args);
    case 148:
        return (s8)effect_flag_55f_set(owner, thread, args);
    case 149:
        return (s8)effect_idle_copy_word(owner, thread, args);
    case 150:
        return (s8)set_flag_from_row(owner, thread, args);
    case 151:
        return (s8)obj_set_bit2_f9(owner, thread, args);
    case 152:
    {
        u8 *scene = *(u8 **)(owner + 0x14);
        u32 id = args[0];
        u8 index;

        if (args[1] != 0x3F)
            index = args[1];
        else
            index = gEffectState[0x52C];
        obj_set_draw_attrs(scene, id, index, 0, args[2], args[3], args[4], args[5] & 1, ((s32)args[5] >> 1) & 1,
            ((s32)args[5] >> 2) & 1, args[6]);
        return 0;
    }
    case 153:
        set_scene_slot(*(u8 **)(owner + 0x14), args[0]);
        return 0;
    case 156:
        set_obj_flags_12c_bit1(*(u8 **)(owner + 0x14));
        return 0;
    case 154:
        return (s8)obj_12c_command(owner, thread, args);
    case 157:
        return (s8)scene_mode_command(owner, thread, args);
    case 158:
        return (s8)obj_status_check_copy(owner, thread, args);
    case 155:
        set_scene_state(*(u8 **)(owner + 0x14), args[0], args[1]);
        return 0;
    case 159:
        return (s8)obj_set_bit0_208(owner, thread, args);
    case 160:
        return (s8)apply_anchor_command(owner, thread, args);
    case 161:
        return (s8)obj_bit4_copy_word(owner, thread, args);
    case 163:
        return (s8)obj_mode_dispatch(owner, thread, args);
    case 164:
        return (s8)obj_list_command(owner, thread, args);
    case 165:
        return (s8)obj_mode_notify(owner, thread, args);
    case 78:
    case 166:
        return (s8)check_object_condition(owner, thread, args);
    case 167:
        return (s8)obj_fc_command(owner, thread, args);
    case 168:
        return (s8)list_probe_copy_word(owner, thread);
    case 169:
        return (s8)apply_record_setting(owner, thread, args);
    case 170:
        obj_anim_tick_queue_tiles(*(u8 **)(owner + 0x14), args[0], args[1]);
        break;
    case 162:
        ((struct SceneBits20A *)*(u8 **)(owner + 0x14))->mode = args[0];
        break;
    case 171:
        pair_kind8_step(*(u8 **)(owner + 0x14), args[0], 0);
        break;
    case 172:
        call_faf8_pair(*(u8 **)(owner + 0x14), args[0]);
        break;
    case 173:
        return (s8)list_query_copy_word(owner, thread);
    case 174:
        return (s8)entity_setup_set_flag_bit(owner, thread, args);
    case 175:
        return (s8)process_list_if_idle(owner, thread, args);
    case 176:
        gUnk_02000052 = (args[1] << 8) | args[0];
        return 1;
    case 177:
    {
        u32 bld = (args[1] << 8) | args[0];

        if (args[1] != 0x10 && args[0] != 0x10)
            bld |= 0x40;
        gUnk_02000050 = bld;
        break;
    }
    case 178:
        return (s8)set_var_from_entry(owner, thread, args, gEffectState + 0x4B0);
    case 179:
        return (s8)set_var_from_source(owner, thread, args, gEffectState + 0x4B0);
    case 180:
        return (s8)cmd_set_var_direction(owner, thread, args, gEffectState + 0x4B0);
    case 181:
        return (s8)set_var_from_point(owner, thread, args, gEffectState + 0x4B0);
    case 182:
        return (s8)set_var_from_halfwords(owner, thread, args, gEffectState + 0x4B0);
    case 183:
        return (s8)setup_effect_record(owner, thread, args);
    case 184:
        return (s8)set_state_rect(owner, thread, args);
    case 185:
        return (s8)set_state_rect_ext(owner, thread, args);
    case 186:
        return (s8)set_state_slot(owner, ent, thread, args);
    case 187:
        return (s8)clear_effect_bit_54a(owner, ent, thread, args);
    case 188:
        return (s8)dispatch_kind_handler(owner, ent, thread, args);
    }
    return 1;
}
END_NONMATCH

void reset_obj_params_a(u8 *dst, u8 *obj, u32 a, u32 b, u32 c, u32 d);
void obj_finish_move_step(void *obj);
void obj_stop_motion(void *obj);
void obj_apply_state_a(void *obj);
NONMATCH("asm/code_080EC304/effect_entry_step.s", u32 effect_entry_step(u8 *owner, u8 *ent, struct ScriptThread *rec, u32 *args, u8 cur))
{
    u8 *obj = *(u8 **)(*(u8 **)(owner + 0x14) + args[1] * 4 + 0x28);
    u8 *slot = obj + 0x58;
    u32 mode = 1;

    if (ent != NULL)
        cur = ent[0x54] + 4;
    if (args[0] & 1)
    {
        rec->flags |= 4;
        mode = 9;
    }
    switch (args[0])
    {
    case 0:
    case 1:
        if (*(u16 *)(slot + 0xA0) & 2)
            obj_finish_move_step(obj);
        if (*(u16 *)(slot + 0xA0) & 0x40)
            obj_stop_motion(obj);
        if (*(u16 *)(slot + 0xA0) & 0x20)
            obj_apply_state_a(obj);
        reset_obj_params_b(owner + 0x1C, slot, (u32)rec->start, args[2], mode, cur);
        rec->start = (u8 *)args[2];
        break;
    case 2:
    case 3:
        if (*(u16 *)(slot + 0xA0) & 2)
            obj_finish_move_step(obj);
        if (*(u16 *)(slot + 0xA0) & 0x40)
            obj_stop_motion(obj);
        if (*(u16 *)(slot + 0xA0) & 0x20)
            obj_apply_state_a(obj);
        reset_obj_params_b(owner + 0x1C, slot, args[2], 0, mode, cur);
        break;
    case 4:
    case 5:
        if ((s32)((1 ^ *(u16 *)(slot + 0xA0))) & 1)
        {
            if (*(u16 *)(slot + 0xA0) & 2)
                obj_finish_move_step(obj);
            if (*(u16 *)(slot + 0xA0) & 0x40)
                obj_stop_motion(obj);
            if (*(u16 *)(slot + 0xA0) & 0x20)
                obj_apply_state_a(obj);
            reset_obj_params_b(owner + 0x1C, slot, (u32)rec->start, args[2], mode, cur);
        }
        else
            reset_obj_params_a(owner + 0x1C, slot, (u32)rec->start, args[2], mode, cur);
        rec->start = (u8 *)args[2];
        break;
    case 6:
    case 7:
        if ((s32)((1 ^ *(u16 *)(slot + 0xA0))) & 1)
        {
            if (*(u16 *)(slot + 0xA0) & 2)
                obj_finish_move_step(obj);
            if (*(u16 *)(slot + 0xA0) & 0x40)
                obj_stop_motion(obj);
            if (*(u16 *)(slot + 0xA0) & 0x20)
                obj_apply_state_a(obj);
            reset_obj_params_b(owner + 0x1C, slot, args[2], 0, mode, cur);
        }
        else
            reset_obj_params_a(owner + 0x1C, slot, args[2], 0, mode, cur);
        break;
    }
    return !(rec->flags & 4);
}
END_NONMATCH

struct FlagBit0
{
    u8 bit0 : 1;
    u8 rest : 7;
};

/* Starts an effect slot from args: args[0] is the slot kind, args[1] the value its object takes.
   Kind 0 and 1 use the first two script threads; kind 2 uses the thread at +0xA8 when it's free,
   clears the bro flags of both owner entries and the mask bit of the bro that was running; kind 3
   uses the thread at +0x150 when no other effect blocks it. */
u32 register_effect_slot(u8 *owner, u32 unused, u32 *args)
{
    s32 kind = *args++;
    u8 *slot;

    switch (kind)
    {
    case 0:
        slot = gEffectState;
        reset_obj_params_b(owner + 0x1C, slot, *args, 0, 1, 0xFF);
        break;
    case 1:
        slot = gEffectState + 0x1F8;
        reset_obj_params_b(owner + 0x1C, slot, *args, 0, kind, 0xFF);
        break;
    case 2:
    {
        u8 *state = gEffectState;
        slot = state + 0xA8;
        if ((state[0x148] ^ 1) & 1)
        {
            u8 *list;
            reset_obj_params_b(owner + 0x1C, slot, *args, 0, 1, 0xFF);
            list = *(u8 **)(owner + 0x14);
            if (((u8 *)*(u8 **)(list + 0x28))[0x20D] & 1)
            {
                {
                    u8 *broMask = gEffectState + 0x55A;
                    u32 bro = *broMask >> 6;
                    bro &= 0xFFFE;
                    bro <<= 6;
                    *broMask = (*broMask & 0x3F) | bro;
                }
                ((struct FlagBit0 *)((u8 *)*(u8 **)(list + 0x28) + 0x20D))->bit0 = 0;
            }
            if (((u8 *)*(u8 **)(list + 0x2C))[0x20D] & 1)
            {
                {
                    u8 *broMask = gEffectState + 0x55A;
                    u32 bro = *broMask >> 6;
                    bro &= 0xFFFD;
                    bro <<= 6;
                    *broMask = (*broMask & 0x3F) | bro;
                }
                ((struct FlagBit0 *)((u8 *)*(u8 **)(list + 0x2C) + 0x20D))->bit0 = 0;
            }
            kind &= gEffectState[0x55A];
            if (kind == 0)
            {
                apply_key_filter(*(u8 **)(owner + 0x14), 0x3FF);
            }
            break;
        }
        /* fall through */
    }
    case 3:
    {
        u8 *state = gEffectState;
        u8 *cur = state + 0x150;
        if (((state[0x1F0] ^ 1) & 1) && (state[0x55A] & 1))
        {
            reset_obj_params_b(owner + 0x1C, cur, *args, 0, 1, 0xFF);
        }
        break;
    }
    }
    return 1;
}

/*
 * Script command: restarts script thread args[0] (0, 1, 2, 3 are threads 0, 3, 1, 2) from the start
 * of its script and sets it running, rewinds every other active thread of the same kind, and unbinds
 * the owner's entries bound to that kind (kind 0xFF, flag bit 3 of +0xF8 cleared). Always returns 1.
 */
u32 reset_state_slot_kind(u8 *owner, struct ScriptThread *thread, s32 *args)
{
    struct ScriptThread *other;
    u8 *list;
    u8 **entries;
    u8 kind;
    s16 i;

    switch (*args)
    {
    case 0:
        kind = 0;
        thread = (struct ScriptThread *)gEffectState;
        break;
    case 1:
        kind = 3;
        thread = (struct ScriptThread *)gEffectState + 3;
        break;
    case 2:
        kind = 1;
        thread = (struct ScriptThread *)gEffectState + 1;
        break;
    case 3:
        kind = 2;
        thread = (struct ScriptThread *)gEffectState + 2;
        break;
    }
    thread->pc = thread->start;
    thread->flags = 1;
    other = (struct ScriptThread *)gEffectState;
    for (i = 4; i > 0; i--)
    {
        if (other->kind == kind && other->pc != 0)
            other->pc = other->start;
        other++;
    }
    /* the owner's entry list: count at +0x10B, entry pointers from +0x28 */
    list = *(u8 **)(owner + 0x14);
    i = list[0x10B];
    entries = (u8 **)(list + 0x28);
    for (; i > 0; i--, entries++)
    {
        u32 mask = 0xFFF7;
        u8 *entry = *entries;
        if (entry[0xFC] == kind)
        {
            ((struct EntryKindFC *)(entry + 0xFC))->kind = 0xFF;
            *(u16 *)(entry + 0xF8) &= mask;
        }
    }
    return 1;
}

/*
 * Script command: args[0] picks one of the object's settings and args[1] is the value to give it
 * (mostly single flag bits at obj+0x20C..+0x217). Objects 0 and 1 (obj[0x54], the bros) also mark
 * themselves in the two-bit mask at gEffectState[0x55A] when their visibility flags change.
 * Always returns 1 (the script goes on).
 */
u32 apply_object_command(u8 *owner, u8 *obj, u32 unused, s32 *args)
{
    switch (*args++)
    {
    case 1: /* set active, then the sprite link */
        obj_set_active(obj, *args);
    case 0: /* set the sprite link */
        obj_set_sprite_link(obj, *args);
        break;
    case 2:
        ((struct ObjCmdBits *)obj)->b20D_3 = *args;
        break;
    case 3: /* 0: index 0xE, 1/2: step the index with that value - 1 */
        switch (*args)
        {
        case 0:
            ((struct ObjCmdBits *)obj)->b214_13 = 0xE;
            break;
        case 1:
            obj_step_index(obj, 0, 0);
            break;
        case 2:
            obj_step_index(obj, 0, 1);
            break;
        }
        break;
    case 4: /* turn the flags on as the object's record has them, or all off */
    {
        u8 *table = *(gRecordPtrTable + *(u16 *)(*(u8 **)(owner + 0x14) + 0x126));
        u8 *record = table - ((table[7] << 8) | table[6]) + obj[0x54] * 0x14;

        if (obj[0x54] <= 1)
        {
            {
                u8 *broMask = gEffectState + 0x55A;
                u32 bros = *broMask >> 6;
                bros |= 1 << obj[0x54];
                bros <<= 6;
                *broMask = (*broMask & 0x3F) | bros;
            }
            ((struct ObjCmdBits *)obj)->b20C_5 = 0;
            ((struct ObjCmdBits *)obj)->b20C_6 = 0;
            ((struct ObjCmdBits *)obj)->b20C_7 = 0;
        }
        else
        {
            ((struct ObjCmdBits *)obj)->b20C_5 = *args ? (record[0x10] >> 5) & 1 : 0;
            ((struct ObjCmdBits *)obj)->b20C_6 = *args ? (record[0x10] >> 6) & 1 : 0;
            ((struct ObjCmdBits *)obj)->b20C_7 = *args ? (record[0x10] >> 7) & 1 : 0;
        }
        ((struct ObjCmdBits *)obj)->b20D_0 = *args ? record[0x11] & 1 : 0;
        ((struct ObjCmdBits *)obj)->b20D_1 = *args ? (record[0x11] >> 1) & 1 : 0;
        break;
    }
    case 5: /* set the same flags to the value */
        if (obj[0x54] <= 1)
        {
            u8 *broMask = gEffectState + 0x55A;
            u32 bros = *broMask >> 6;
            bros |= 1 << obj[0x54];
            bros <<= 6;
            *broMask = (*broMask & 0x3F) | bros;
        }
        ((struct ObjCmdBits *)obj)->b20C_6 = *args;
        ((struct ObjCmdBits *)obj)->b20C_7 = *args;
        ((struct ObjCmdBits *)obj)->b20D_0 = *args;
        ((struct ObjCmdBits *)obj)->b20D_1 = *args;
        break;
    case 6:
        ((struct ObjCmdBits *)obj)->b20F_0 = *args;
        break;
    case 7:
        ((struct ObjCmdBits *)obj)->b20D_6 = *args;
        break;
    case 8:
        ((struct ObjCmdBits *)obj)->b20D_5 = *args;
        break;
    case 9:
        ((struct ObjCmdBits *)obj)->b20F_2 = *args;
        break;
    case 10:
        ((struct ObjCmdBits *)obj)->b20E_2 = *args;
        break;
    case 11:
        obj_set_active(obj, *args);
        break;
    case 12: /* the sprite's priority */
        ((struct SpriteBits10 *)*(u8 **)(obj + 0x294))->prio = *args;
        break;
    case 13:
        ((struct ObjCmdBits *)obj)->b210_0 = *args;
        break;
    case 14:
        ((struct ObjCmdBits *)obj)->b210_4 = *args;
        break;
    case 15:
        ((struct ObjCmdBits *)obj)->b20C_4 = *args;
        break;
    case 16:
        ((struct ObjCmdBits *)obj)->b210_3 = *args;
        break;
    case 17:
        ((struct ObjCmdBits *)obj)->b211_0 = *args;
        break;
    case 18: /* bit 4 of obj+0x33D */
        if (*args != 0)
        {
            u8 *flags = obj + 0x33D;
            u32 hi = *flags >> 4;
            hi |= 1;
            hi <<= 4;
            *flags = (*flags & 0xF) | hi;
        }
        else
        {
            u8 *flags = obj + 0x33D;
            u32 hi = *flags >> 4;
            hi &= ~1;
            hi <<= 4;
            *flags = (*flags & 0xF) | hi;
        }
        break;
    }
    return 1;
}

/*
 * Script command on an object: args[0] picks what to do, args[2] is the main operand
 * and args[1] a second one. 0: step the object's index toward the owner's object number
 * args[2] (value args[1]); 1: set its mode (args[1] != 0) or the half at +0x23E from
 * args[2] (bit 6 set: the low 4 bits as they are, else the signed low bits scaled up);
 * 2: set the flags args[2] selects (bits 4..0: +0x20C bits 5-7, +0x20D bits 0-1) to
 * args[1]; 3: the mode bits of +0x20C; 4: the half at +0x270.
 * Always returns 1 (the script goes on).
 */
u32 dispatch_object_command(u8 *owner, u8 *obj, u32 unused, u32 *args)
{
    s32 operand = args[2];

    switch (*args++)
    {
    case 0:
        obj_step_index(obj, ((u8 **)(*(u8 **)(owner + 0x14) + 0x28))[operand], args[0]);
        break;
    case 1:
        if (*args++ != 0)
        {
            s32 mode = args[0];
            if ((args[0] & 0x40) != 0)
                mode &= 0xF;
            else
            {
                mode <<= 28;
                mode >>= 24;
            }
            flags_obj_set_mode(obj, mode);
        }
        else
        {
            s32 half = args[0];
            if ((args[0] & 0x40) != 0)
            {
                half &= 0xF;
                half <<= 4;
            }
            else
            {
                half <<= 24;
                half >>= 16;
            }
            set_half_23e(obj, half);
        }
        break;
    case 2:
        /* objects 0 and 1 (the bros) mark themselves in gEffectState[0x55A] bits 6-7 */
        if (obj[0x54] <= 1)
        {
            {
                u8 *broMask = gEffectState + 0x55A;
                u32 bros = *broMask >> 6;
                bros |= 1 << obj[0x54];
                bros <<= 6;
                *broMask = (*broMask & 0x3F) | bros;
            }
        }
        if ((operand >> 4) & 1)
        {
            {
                u32 on = args[0];
                ((struct CmdFlags20C *)(obj + 0x20C))->bit5 = on & 1;
            }
        }
        if ((operand >> 3) & 1)
        {
            {
                u32 on = args[0];
                ((struct CmdFlags20C *)(obj + 0x20C))->bit6 = on & 1;
            }
        }
        if ((operand >> 2) & 1)
        {
            {
                u32 on = args[0];
                u8 *flags = obj + 0x20C;
                on <<= 7;
                *flags = (*flags & 0x7F) | on;
            }
        }
        if ((operand >> 1) & 1)
        {
            {
                u32 on = args[0];
                ((struct CmdFlags20D *)(obj + 0x20D))->bit0 = on & 1;
            }
        }
        if (operand & 1)
        {
            {
                u32 on = args[0];
                ((struct CmdFlags20D *)(obj + 0x20D))->bit1 = on & 1;
            }
        }
        break;
    case 3:
        ((struct CmdFlags20C *)(obj + 0x20C))->mode = operand & 7;
        break;
    case 4:
        *(u16 *)(obj + 0x270) = operand;
        break;
    }
    return 1;
}
