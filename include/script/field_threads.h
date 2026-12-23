#ifndef GUARD_SCRIPT_FIELD_THREADS_H
#define GUARD_SCRIPT_FIELD_THREADS_H

#include "global.h"

struct FieldObj;
struct ScriptTask;
struct ScriptThread;

void field_script_update_objects(struct ScriptTask *script);
void field_script_count_anim(void *ctx, struct FieldObj *obj, struct ScriptThread *thread);
void field_script_start_on_free(struct ScriptTask *script, struct FieldObj *obj, u8 mode, u32 pc);
bool field_script_next_command(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread);
s8 field_script_run_command(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                            u32 *args);
s8 cmd_start_object_script(struct ScriptTask *script, struct FieldObj *own, struct ScriptThread *thread,
                           u32 *args, u8 caller);

#endif /* GUARD_SCRIPT_FIELD_THREADS_H */
