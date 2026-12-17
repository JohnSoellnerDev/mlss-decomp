#include "global.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "struct/obj_flags77.h"
#include "struct/flags78_bits.h"
#include "struct/pose_bits.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/chain.h"
#include "actor/parts.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "struct/actor_part.h"

extern u32 gUnk_03000E18;
extern s32 gUnk_03000E60;
extern s32 gUnk_03000E64;
u32 poll_spline_path(u32 buf, s32 *x, s32 *h);



/*
 * Once the object's current animation has finished: play its throw action (6, or 0xA when
 * paramA0 is set), spawn the projectile sprite 0x40F6 in front of it, which inherits the
 * object's flags, owner and tag, and send it flying along a line (dx, dy is its slope):
 * towards the owner's target position with a wait first (paramA0 == 0), or towards
 * X = 0x40 at speed 0x480 otherwise. Plays sound 0x117 (set_slot_value queues the song).
 */
void parts_obj_spawn_child_b(struct Actor *obj)
{
    struct Actor *shot;
    s32 variant;

    if (obj->sprite->flags.byte & 8)
    {
        if (obj->paramA0 == 0)
        {
            sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 0xA, 0, 0);
        }
        obj->sprite->flags.bits.mode = 1;
        obj->timer = 0;
        shot = (struct Actor *)obj_spawn((struct PoolObj *)obj->part, 0x40F6, obj->baseX / 0x100 - 0x10, obj->baseY / 0x100 + 2,
                         obj->baseZ / 0x100 + 0x20, ((u32)obj->sprite->mirror << 25) >> 31, 1);
        obj->child = shot;
        ((struct Flags78Bits *)&shot->flags78)->kind = 1;
        shot->flags77.bits.unk77_6 = obj->flags77.bits.unk77_6;
        shot->flags77.bits.unk77_5 = obj->flags77.bits.unk77_5;
        shot->handler68 = (void (*)(struct Actor *))(void (*)(struct Actor *))on_arrive;
        shot->anim = (const u8 *)(s32)obj->anim;
        shot->owner = obj->owner;
        obj_list_push_default((struct SpriteObj *)shot);
        shot->drawGroup = obj->drawGroup;
        variant = obj->paramA0;
        if (variant == 0)
        {
            shot->dx = (shot->baseX - (obj->owner)->part->targetX) / 0x100;
            shot->dy = (shot->baseY - (obj->owner)->part->targetY) / 0x100;
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;
            shot->param9C = 0x500;
            shot->timer = variant;
            shot->paramA0 = 0x500;
            shot->state = (void (*)(struct Actor *))obj_wait_then_slide_and_finish;
            set_slot_value(0x117, -1);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)shot, 1, 0, 0);
            shot->dx = (shot->baseX - 0x4000) / 0x100;
            shot->dy = (shot->baseY - (obj->owner)->part->targetY) / 0x100;
            shot->targetX = shot->baseX;
            shot->targetY = shot->baseY;
            shot->param9C = 0x480;
            shot->state = (void (*)(struct Actor *))obj_move_step_c;
            set_slot_value(0x117, -1);
        }
        obj->state = (void (*)(struct Actor *))obj_wait_then_state_5619;
    }
}

extern s16 gUnk_03000E68[][2];
extern const s16 gUnk_083BA0B0[][2];
extern const u8 gTagBtsl[];
void *clear_anim_record(void *block);
void init_anim_record(u32 rec, void *points, u16 count, s16 c);

/* Starts the object's animation like obj_alloc_anim: a new anim record (gUnk_03000E18) with five points,
 * the base position and four points offset from the owner's part target along gUnk_083BA0B0, at speed
 * 0x300. The object then polls it in obj_poll_buffer_or_free. */
void unknown_code_08065044(struct Actor *obj)
{
    s32 i;

    gUnk_03000E18 = (u32)clear_anim_record(heap_alloc2(0x10, 0, gTagBtsl, 0));
    gUnk_03000E68[0][0] = obj->baseX / 0x100;
    gUnk_03000E68[0][1] = obj->baseZ / 0x100;
    for (i = 1; i <= 4; i++)
    {
        gUnk_03000E68[i][0] = (obj->owner)->part->targetX / 0x100 + gUnk_083BA0B0[i - 1][0];
        gUnk_03000E68[i][1] = (obj->owner)->part->targetH / 0x100 + gUnk_083BA0B0[i - 1][1];
    }
    init_anim_record(gUnk_03000E18, gUnk_03000E68, 5, 0x300);
    obj->state = (void (*)(struct Actor *))obj_poll_buffer_or_free;
}
