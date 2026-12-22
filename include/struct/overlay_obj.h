#ifndef GUARD_STRUCT_OVERLAY_OBJ_H
#define GUARD_STRUCT_OVERLAY_OBJ_H

#include "global.h"
#include "struct/room_exit.h"
#include "struct/task.h"

/* One choice of a Game Over style (gStyleRecordPtrs[style], 16 bytes each). */
struct OverlayChoice
{
    struct RoomExit exit; /* where it goes on */
    u8 **text; /* one per language */
};

/* The Game Over screen; overlay_update and overlay_free are in scene/scene_overlay.c. */
struct OverlayObj
{
    struct Task task;
    u16 timer1C; /* 0x1C */
    u8 filler1E[0x20 - 0x1E];
    void *heap20; /* 0x20 */
    void *tiles24; /* 0x24: heap20 aligned to 32 bytes */
    void *heap28; /* 0x28 */
    void *heap2C; /* 0x2C: the text voice */
    void *task30; /* 0x30 */

    union
    {
        u8 byte;

        struct
        {
            u8 hasSave : 1;
            u8 notFirst : 1; /* a choice other than the first is selected */
            u8 rest : 6;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) flags34; /* 0x34 */

    u8 style35; /* 0x35 */
    s8 sel36; /* 0x36: selected choice */
    u8 selMin37; /* 0x37 */
    u8 selMax38; /* 0x38 */
    u8 unk39[4]; /* 0x39 */
    u8 filler3D[0x40 - 0x3D];
    struct SaveRoom *save40; /* 0x40: of the save slot in use, or NULL */
    struct Sprite *cursor44; /* 0x44 */
    struct Sprite *sprites48[4];
    struct Sprite *sprites58[4];
};

#endif // GUARD_STRUCT_OVERLAY_OBJ_H
