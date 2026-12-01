#include "global.h"

struct ActorPose
{
    u8 filler0[0x04];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x0C - 0x08];
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 unk11;
    u8 flags;
};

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

struct ActorObj
{
    u8 filler0[0x08];
    struct ActorPose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler1C[0x28 - 0x1C];
    struct ActorPart *part;
    struct ActorObj *owner;
    struct ActorObj *child;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct ActorObj *);
    u8 filler50[0x58 - 0x50];
    s32 (*handler58)(struct ActorObj *, u32);
    s32 (*handler5C)(struct ActorObj *, u32, u32);
    s32 (*handler60)(struct ActorObj *);
    u8 filler64[0x68 - 0x64];
    void (*callback)(struct ActorObj *);
    s32 link;
    u8 filler70[0x77 - 0x70];
    u8 flags77;
    u8 filler78;
    u8 flags79;
    s16 motionStart;
    s16 motionSpeed;
    u8 filler7E[0x80 - 0x7E];
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x9C - 0x90];
    s32 timer;
    s32 paramA0;
    s32 paramA4;
    s32 paramA8;
    s16 wait;
    s16 phase;
    s16 linkB0;
    u16 linkB2;
};

struct ActorFlags79
{
    u8 bit0 : 1;
    u8 unk1 : 4;
    u8 bit5 : 1;
    u8 unk6 : 2;
};

struct ActorFlags77
{
    u8 unk0 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 unk7 : 1;
};

void sprite_set_action(struct ActorObj *obj, u32 action, u32 a2, u32 a3);
void on_arrive(struct ActorObj *obj);
struct ActorObj *obj_spawn(struct ActorPart *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void step_timer_anim_then_remove(struct ActorObj *obj);
void step_countdown_place_then_wait(struct ActorObj *obj);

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
        sprite_set_action(obj, 5, 0, 0);
        part = obj->part;
        x = part->targetX / 0x100;
        y = part->targetY / 0x100;
        h = part->targetH / 0x100;
        digit = obj_spawn(part, digitType, x, y, h + 0x40, 0, 1);
        sprite_set_action(digit, obj->paramA0, 0, 0);
        digit->child = obj->child;
        obj->child = digit;
        ((struct ActorFlags79 *)&digit->flags79)->bit0 = 1;
        ((struct ActorFlags77 *)&digit->flags77)->bit6 = 0;
        ((struct ActorFlags77 *)&digit->flags77)->bit5 = 0;
        digit->callback = on_arrive;
        digit->link = obj->link;
        digit->owner = obj->owner;
        digit->wait = obj->paramA0;
        digit->timer = 60;
        digit->state = step_timer_anim_then_remove;
        obj->paramA4 = 1;
        obj->state = step_countdown_place_then_wait;
        obj->paramA8 = 10;
    }
}
