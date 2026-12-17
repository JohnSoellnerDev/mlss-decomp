/* Three-digit counter sprites that shake or count down. */

#include "global.h"
#include "struct/sprite.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/digit_counter.h"
#include "scene/transition_states.h"

/* A three-digit counter on screen (obj_create_digits, obj_add_value, obj_update_digits). */
struct DigitObj {
    struct Sprite *unk00; /* hundreds digit */
    struct Sprite *unk04; /* tens digit */
    struct Sprite *unk08; /* ones digit */
    u32 unk0C;
    u32 unk10;
    u32 unk14;
    u32 unk18;
    u32 unk1C; /* the value shown */
    u32 unk20; /* 0 still, 1 shaking (value went down), 2 blinking (value went up) */
    u32 unk24; /* frames left of the shake or blink */
    u32 unk28; /* shake: x offset, 0 or 4 */
    u32 unk2C;
    u32 unk30; /* first digit record: 0, or 10 for the other colour while blinking */
    u32 unk34; /* blink: frames until the colour flips */
};


/* Sets up a three-digit counter at 0: clears its state and creates one sprite per digit, 8 pixels
 * apart from (0xD8, 0x10), then shows the value. */
struct DigitObj *obj_create_digits(struct DigitObj *obj)
{
    s32 i;
    struct Sprite **digit;

    obj->unk1C = 0;
    obj->unk08 = 0;
    obj->unk04 = 0;
    obj->unk00 = 0;
    obj->unk20 = 0;
    obj->unk24 = 0;
    obj->unk28 = 0;
    obj->unk2C = 0;
    obj->unk14 = 0xE800;
    obj->unk18 = 0x1400;
    obj->unk30 = 0;
    obj->unk34 = 0;

    for (i = 0; i < 3; i++) {
        digit = (struct Sprite **)obj + i; /* unk00, unk04, unk08 */
        *digit = (struct Sprite *)create_obj_de4(4, 0x500C, 0, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)(*digit), 0xA, -1, (void (*)(void *, s32))0, 0);
        sprite_update_cd0((struct ObjNode *)(*digit));
        (*digit)->unk00 = 0xD8 + i * 8;
        (*digit)->y = 0x10;
    }

    obj_update_digits((struct TransObj *)obj);
    return obj;
}

/*
 * Runs one frame of a digit counter. While shaking (state 1), the three digit sprites move by 2 pixels
 * back and forth, for the frames left in unk24; then it's idle. While blinking (state 2), the first
 * digit record flips colour every 6 frames, and the counter returns to idle when its time runs out.
 */
void obj_shake_or_countdown(struct DigitObj *obj)
{
    if (obj->unk20 != 1) {
        if ((s32)obj->unk20 <= 1)
            return;
        if (obj->unk20 == 2)
            goto blink;
        return;
    }
    obj->unk24 -= 1;
    if ((s32)obj->unk24 <= 0) {
        obj->unk20 = 0;
    } else {
        obj->unk28 = 4 - obj->unk28;
        {
            s32 x = obj->unk00->unk00 - 2;
            obj->unk00->unk00 = obj->unk28 + x;
        }
        {
            s32 x = obj->unk04->unk00 - 2;
            obj->unk04->unk00 = obj->unk28 + x;
        }
        {
            s32 x = obj->unk08->unk00 - 2;
            obj->unk08->unk00 = obj->unk28 + x;
        }
    }
    return;
blink:
    obj->unk24 -= 1;
    if ((s32)obj->unk24 <= 0) {
        obj->unk34 = 0;
        obj->unk30 = 0;
        obj->unk20 = 0;
        obj_update_digits((struct TransObj *)obj);
    } else {
        obj->unk34 -= 1;
        if ((s32)obj->unk34 < 0) {
            obj->unk30 = 0xA - obj->unk30;
            obj->unk34 = 5;
            obj_update_digits((struct TransObj *)obj);
        }
        obj->unk2C += 1;
    }
}

/* The same object as FallObj, seen from obj_create_sprite_record. */
struct RecObj {
    u8 filler0[4];
    struct Sprite *unk04; /* its sprite */
    u16 unk08;            /* state of obj_anim_fall_step, 1: moving */
    u8 filler0A[2];
    u32 unk0C;            /* x (8.8) */
    u32 unk10;            /* y (8.8) */
};
