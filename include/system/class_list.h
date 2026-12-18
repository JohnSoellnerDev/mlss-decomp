#ifndef GUARD_SYSTEM_CLASS_LIST_H
#define GUARD_SYSTEM_CLASS_LIST_H

#include "global.h"

struct BigClassObj;
struct ClassObj4;
struct ObjList;

/* Class runtime helpers: destructors that reset an object's class pointer and free it when asked
   (flags bit 0), and a doubly linked list of class objects. */

void sub_081DE684(struct BigClassObj *obj, u32 flags);
void sub_081DE6A8(struct BigClassObj *obj, u32 flags);
void sub_081DE6CC(struct BigClassObj *obj, u32 flags);
void sub_081DE6F0(struct BigClassObj *obj, u32 flags);
void noop_methods_e400(void);
void sub_081DE718(void);
void sub_081DE71C(struct ClassObj4 *obj, u32 flags);
void noop_methods_e920(void);
void sub_081DE740(void);
void sub_081DE744(struct ClassObj4 *obj, u32 flags);
void sub_081DE764(void *obj, u32 flags);
struct ObjList *obj_list_init(struct ObjList *list);
void obj_list_append(struct ObjList *list, void *obj);
void obj_list_clear(struct ObjList *list, u32 flags);

#endif /* GUARD_SYSTEM_CLASS_LIST_H */
