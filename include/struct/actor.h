#ifndef GUARD_STRUCT_ACTOR_H
#define GUARD_STRUCT_ACTOR_H

#include "global.h"
#include "struct/actor_flags77_byte.h"

/* Actor.cc as bits */
struct ActorCcBits
{
    u8 low : 7;
    u8 bit7 : 1;
} __attribute__((packed));

union ActorCcByte
{
    u8 byte;
    struct ActorCcBits bits;
} __attribute__((packed));

/* Actor.flags: step_motion has reached the end of the move (the same bit is ActorFlagsBits.absTarget
 * while a move is being set up) */
#define ACTOR_MOTION_DONE 0x20

/* Actor.mode bits 1-2: 2 or 4 means that the actor is in play */
#define MODE_IS_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)
#define ACTOR_ACTIVE(actor) MODE_IS_ACTIVE((actor)->mode)

/* Actor.flags as bits */
struct ActorFlagsBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 b4 : 1;
    /* start_motion's target is absolute, not relative to the position (start_motion clears it) */
    u8 absTarget : 1;
    u8 unused6 : 2;
} __attribute__((packed));

union ActorFlagsByte
{
    u8 byte;
    struct ActorFlagsBits bits;
} __attribute__((packed));

struct OamNode;

/* A battle object (0xD0 bytes): positions are 8.8 fixed point, Z is the height. */
struct Actor
{
    struct Actor *next; /* next entry when listed in World.nodes */
    /* its entry in the draw list; actors placed by place_part_sprite keep their routine here */
    struct DrawNode *node;
    struct Sprite *sprite;
    /* list of extra sprite parts (each node starts with its next pointer); given back on release */
    struct SpriteNode *nodes;
    s32 posX;
    s32 posY;
    s32 posZ; /* drawn height: baseZ + dh while an arc runs */
    s16 rate;
    u16 unk1E;
    s16 subTimer;
    s16 fxLife;
    u16 count;
    u16 timer2;
    struct ActorPart *part; /* pool objects: obj_spawn's parent; the owner's own object sits at part + 8 */
    struct Actor *owner;
    /* pool objects: the next object of the same owner, chained from the owner's object */
    struct Actor *child;

    union
    {
        /* next object on the world's active list (gWorld->objs, obj_list_push_default) */
        struct Actor *activeNext;
        /* hero bodies: the sprite they carry; companion children: their pose record */
        struct HeroNode *heroNode;
        /* pool objects (obj_spawn): the first OAM node draw_sprite_nodes fills for it */
        struct OamNode *oamStart;
    } link;

    s32 baseX;
    s32 baseY;
    s32 baseZ; /* height the current jump arc started from */
    s8 boxMinX; /* box around the position, in pixels */
    s8 boxMaxX;
    s8 boxMinZ;
    s8 boxMaxZ;
    s8 boxMinY;
    s8 boxMaxY;
    u8 filler4A[0x4C - 0x4A];
    void (*state)(struct Actor *);
    void (*savedState)(struct Actor *);
    void *handler54;
    /* contact handlers: [0] runs on every contact (the link handler), [1..3] are picked by the touching
     * part's index (obj_run_part) */
    void *handlers[4];
    void (*handler68)(struct Actor *); /* pool objects: run with the object when it is released (0: none) */
    const u8 *anim;
    u16 unk70;
    u16 unk72;
    u8 drawGroup;
    u8 drawDepth; /* within the group */
    u8 mode;
    union ActorFlags77Byte flags77;
    u8 flags78;
    union ActorFlagsByte flags; /* pool objects: 8 = released together with its owner's object */
    s16 motionStart; /* start_motion: frames of the move, or 0 to work them out from motionSpeed */
    s16 motionSpeed; /* start_motion: speed when motionStart is 0 */
    s16 progress; /* how much of motionLeft one frame of motion_step covers */
    s32 motionLeft; /* time of the move left, 8.8 frames (0: arrived) */
    s32 targetX; /* where start_motion moves the actor */
    s32 targetY;
    s32 targetZ;
    u16 unk90;
    s16 arcHeight; /* height of a jump arc set up by place_targets / set_motion_offsets */
    s32 dhStep; /* vertical velocity, added to dh every step */
    s32 ground;
    s32 param9C; /* arc flight: height curve (negative); else a mode / spin value */
    s32 paramA0; /* arc flight: its length in frames */
    s32 paramA4; /* arc flight: x distance to the target (8.8) */
    s32 paramA8; /* arc flight: y distance to the target (8.8) */
    u16 timer; /* frames in the current state (arc flight: frames flown) */
    s16 dx; /* arc flight: start x, y, z in whole units */
    s16 dy;
    s16 dh; /* height offset above baseZ; negative once the arc is falling */
    struct Actor *attacker; /* 0xB4: object that last hit this actor */
    u16 jumpInit;
    u16 damage; /* 0xBA: hit/popup value */
    u16 unkBC;
    u8 popupShown; /* 1 while number_popup shows this object's number */
    u8 fillerBF;
    u16 unkC0;
    u8 unkC2;
    s8 ofsX; /* offset (pixels) of the point others aim at */
    s8 ofsY;
    s8 ofsZ; /* height of its top above posZ: number popups and markers are raised by it */
    u8 defMode; /* the mode sprite_set_action uses when it is given none */
    s8 biasX;
    u16 unkC8; /* unkC8-cc: copied from the owner's object by obj_spawn */
    u16 scale;
    union ActorCcByte cc;
    u8 fillerCD[0xD0 - 0xCD];
};

#endif // GUARD_STRUCT_ACTOR_H
