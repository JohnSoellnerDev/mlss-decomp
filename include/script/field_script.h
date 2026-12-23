#ifndef GUARD_SCRIPT_FIELD_SCRIPT_H
#define GUARD_SCRIPT_FIELD_SCRIPT_H

#include "global.h"
#include "struct/room.h"
#include "struct/script.h"

/* Tests one kind of condition for a watch */
typedef u32 (*ScriptCondition)(struct Room *room, struct ScriptWatch *watch);

extern const ScriptCondition gScriptConditions[];

void side_script_update(struct FieldScript *script);
struct FieldScript *field_script_init(struct FieldScript *script, u32 inCharge, u32 kind, const u8 *tag);
void field_script_update(struct FieldScript *script);
void field_script_show_window(u32 unused, u16 y, u8 *text, u16 width);
void field_script_update_sprites(struct FieldScript *script);
void field_script_start_room(struct FieldScript *script, u32 pc);
void field_script_start_object_event(struct FieldScript *script, u8 index, u32 pc, u8 stage, u8 varArg,
                                     u8 stageMask, u16 scriptId);
void field_script_init_text(struct FieldScript *script, u16 screenOfs, u16 charOfs);
void field_script_reset(struct FieldScript *script);
void field_script_update_waits(struct FieldScript *script);
void field_script_step_shake(struct FieldScript *script);
void field_script_step_motions(struct FieldScript *script);
void field_script_free_text(struct FieldScript *script);
void field_script_init_sprites(struct FieldScript *script, u16 timerTile, u8 timerPalette);
void field_script_restart_object(struct FieldScript *script, u8 idx, u32 pc);
void field_script_start_event(struct FieldScript *script, u32 pc, u8 arg, u16 scriptId);
void field_script_clear_text_box(struct FieldScript *script);
void field_script_destroy(struct FieldScript *script, u32 flags);
void side_script_update_waits(struct FieldScript *script);
void side_script_destroy(struct FieldScript *script, u32 flags);
struct FieldScript *side_script_init(struct FieldScript *script, u32 inCharge, u32 kind, const u8 *tag);

#endif /* GUARD_SCRIPT_FIELD_SCRIPT_H */
