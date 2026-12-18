#ifndef GUARD_STRUCT_OWNER_H
#define GUARD_STRUCT_OWNER_H

#include "global.h"

struct Enemy;

/* A script owner (struct Owner in scene/script_owner.c): the object list, the slot table of the
 * text box's sprites (aux), the script state and the text entry. */
struct Owner
{
    u32 unk0;
    void (*state)(struct Owner *);
    struct Sprite *sprite;
    struct Figure *fig;
    s16 timer;
    s16 posX;
    struct ObjList *list;
    u32 type; /* gOwnerTypeCreateDestroy while it is set up (scene/script_owner.c) */
    u8 unk1C[4]; /* handed to tick_obj_timer, which ignores it */
    u32 aux;
    struct OwnerState *unk24;
    void *entries[0];
    struct Scene *entry;
    struct OwnerState *unk2C;
    u8 filler30[0x38 - 0x30];
    s32 baseX;
    s32 baseY;
    u8 filler40[0x6C - 0x40];
    struct ModeBlock *block;
    u8 filler70[0x75 - 0x70];
    u8 level;
    u8 filler76[0xA8 - 0x76];
    u32 unkA8;
    u8 fillerAC[0x10B - 0xAC];
    u8 unk10B;
    u8 filler10C[0x116 - 0x10C];
    u8 kind5First; /* entries[] of kind 5 (scene_entries): index of the first one */
    u8 kind5Count; /* and how many there are */
    u8 filler118[0x124 - 0x118];
    u16 unk124; /* map id? (0x81, 0x83, 0x157, ... pick per-map edge rules) */
    u8 filler126[0x200 - 0x126];
    void *unk200;
    struct Enemy *tgtB;
    u8 flags208;
    u8 filler209[0x246 - 0x209];
    u8 unk246;
    u8 filler247;
};

#endif // GUARD_STRUCT_OWNER_H
