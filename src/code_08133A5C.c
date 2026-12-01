#include "global.h"

struct PartSprite
{
    u8 filler0[0xC];
    u16 anim;
    u8 filler0E[0x11 - 0x0E];
    u8 flags11;
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 frame20;
    u8 filler21[0x2C - 0x21];
    s16 unk2C;
};

struct Part
{
    u32 unk4;
    u8 filler8[0x8 - 0x4];
    struct PartSprite *sprite;
    struct SpriteNode *spriteNodes;
    s32 posA;
    s32 posB;
    s32 height;
    u8 filler1C[0x28 - 0x1C];
    struct Part *owner;
    struct Part *link;
    struct Part *next;
    u8 filler34[0x38 - 0x34];
    s32 baseA;
    s32 baseB;
    s32 baseH;
    s32 unk44;
    s32 unk48;
    void (*state)(struct Part *);
    u8 filler50[0x54 - 0x50];
    void (*ownerState)(struct Part *);
    u8 filler58[0x5C - 0x58];
    void *handler5C;
    void *handler60;
    void *handler64;
    void (*callback68)(struct Part *);
    u32 link6C;
    u8 filler70[0x74 - 0x70];
    u8 kind74;
    u8 filler75[0x76 - 0x75];
    u8 flags76;
    u8 flags77;
    u8 flags78;
    u8 flags79;
    u16 step7A;
    u16 size7C;
    struct Part *cand80;
    s32 targetA;
    s32 targetB;
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 stepH;
    u8 filler98[0x9C - 0x98];
    s32 flag9C;
    s32 limA0;
    s32 limA4;
    s32 countA8;
    u16 timer;
    s16 velA;
    s16 velB;
    u16 velH;
    u8 fillerB4[0xD8 - 0xB4];
    s32 unkD8;
    s32 unkDC;
    s32 unkE0;
    u8 fillerE4[0xEC - 0xE4];
    s16 unkEC;
    u8 fillerEE[0x113 - 0xEE];
    u8 flag113;
};

struct SpriteNode
{
    struct SpriteNode *next;
};

void set_slot_value(u32 id, s32 value);
void sprite_set_action(void *obj, u32 action, u32 arg, u32 extra);
void obj_release(struct Part *obj);
void part_rest_idle(struct Part *obj);

struct Flags11Bits
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

/* Sinks a part one frame: animates its sprite, steps its velocities and height, and once posA reaches the owner's
   base height + 0x1700 it plays sound 0xAE, sets the owner's sprite to action 0xD, clears bit 6 of the flags at 0x11
   of the record at owner->posA, makes the owner rest (part_rest_idle) and releases the part. */
void part_sink(struct Part *part)
{
    part->sprite->anim += 0x1000;
    part->velH += part->stepH;
    part->posA += part->velA;
    part->posB += part->velB;
    part->height += (s16)part->velH;
    if (part->posA <= part->owner->baseH + 0x1700)
    {
        set_slot_value(0xAE, -1);
        sprite_set_action((u8 *)part->owner + 8, 0xD, 0, 0);
        ((struct Flags11Bits *)((u8 *)part->owner->posA + 0x11))->bit6 = 0;
        part->owner->ownerState = part_rest_idle;
        obj_release(part);
    }
}
