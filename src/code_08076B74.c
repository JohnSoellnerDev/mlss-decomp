#include "global.h"
#include "structs.h"
#include "struct/actor_pose.h"
#include "struct/actor_obj.h"
#include "struct/actor_flags77.h"
#include "actor/actor_candidates.h"
#include "actor/anim_sets.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"

/* ActorPose.flags: the current animation has finished. */
#define POSE_ANIM_DONE 0x08

/* Object type of the number sprite that counts down once a second (its action is the digit shown). */
#define OBJ_COUNTDOWN_DIGIT 0x8031

struct ActorPart
{
    u8 filler0[0xB4];
    u8 flagB4;
    u8 fillerB5[0xBA - 0xB5];
    s16 valueBA;
    u8 fillerBC[0xD8 - 0xBC];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler1[0xEC - 0xE4];
    s16 slot;
    u8 filler2[0xF6 - 0xEE];
    s16 cursorX;
    s16 cursorY;
};


/* Once the actor's animation is done: plays action 5 and spawns a countdown digit 0x40 above its part's
 * target, starting at obj->paramA0 and linked into obj's children; it counts down once a second
 * (step_timer_anim_then_remove). The actor then waits in step_countdown_place_then_wait until paramA4 is
 * cleared. */
void spawn_child_8031(struct ActorObj *obj)
{
    s32 digitType = OBJ_COUNTDOWN_DIGIT;
    struct ActorPart *part;
    struct ActorObj *digit;
    s32 x;
    s32 y;
    s32 h;

    if ((obj->pose->flags & POSE_ANIM_DONE) != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        part = obj->part;
        x = part->targetX / 0x100;
        y = part->targetY / 0x100;
        h = part->targetH / 0x100;
        digit = (struct ActorObj *)obj_spawn((struct PoolObj *)part, digitType, x, y, h + 0x40, 0, 1);
        sprite_set_action((struct SpriteObj *)digit, obj->paramA0, 0, 0);
        digit->child = obj->child;
        obj->child = digit;
        ((struct ActorFlags79 *)&digit->flags)->bit0 = 1;
        ((struct ActorFlags77 *)&digit->flags77)->bit6 = 0;
        ((struct ActorFlags77 *)&digit->flags77)->bit5 = 0;
        digit->handler68 = (void (*)(struct ActorObj *))on_arrive;
        digit->unk6C = obj->unk6C;
        digit->owner = obj->owner;
        digit->timer = obj->paramA0;
        digit->param9C = 60;
        digit->state = step_timer_anim_then_remove;
        obj->paramA4 = 1;
        obj->state = step_countdown_place_then_wait;
        obj->paramA8 = 10;
    }
}
