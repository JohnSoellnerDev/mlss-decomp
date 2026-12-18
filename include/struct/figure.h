#ifndef GUARD_STRUCT_FIGURE_H
#define GUARD_STRUCT_FIGURE_H

#include "global.h"

struct Actor;

/* A hero or enemy figure in battle */
struct Figure
{
    u8 filler0[0x8 - 0x0];
    u8 sprite[8];
    struct Sprite *link;
    u8 filler14[0x18 - 0x14];
    s32 x; /* position, 1/0x100 pixels */
    s32 posY;
    s32 z;
    u8 filler24[0x54 - 0x24];
    void (*linkCallback)(struct Actor *); /* set by world_set_link_callback while ctrl bits 1-2 are 2 */
    u8 filler58[0x7E - 0x58];
    u8 ctrl;
    u8 filler7F[0x81 - 0x7F];
    u8 flags81;
    u8 filler82[0x8C - 0x82];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler98[0xA4 - 0x98];
    u32 jumpTime;
    u8 fillerA8[0xB6 - 0xA8];
    s16 dx;
    s16 dy;
    u16 stepZ;
    u8 fillerBC[0xCC - 0xBC];
    s8 aimY; /* aim point offset Y (pixels) */
    s8 aimH; /* aim point offset height */
    u8 fillerCE[0xD8 - 0xCE];
    s32 destX; /* where state_move_to_target takes it */
    s32 destY;
    s32 destZ;
    u8 fillerE4[0xEC - 0xE4];
    s16 anim;
    u8 fillerEE[0xF5 - 0xEE];
    u8 level; /* battle copies of the hero's BroStats */
    u16 hp;
    u16 maxHp;
    u8 fillerFA[0xFC - 0xFA];
    u16 bp;
    u16 maxBp;
    u8 filler100[0x102 - 0x100];
    u16 stat102; /* BroStats pow */
    u16 stat104; /* BroStats speed */
    u16 stat106; /* BroStats def */
    u16 stat108; /* BroStats stache */
    u8 filler10A[0x111 - 0x10A];
    u8 unk111;
    u8 filler112[0x12B - 0x112];
    u8 unk12B; /* BroStats gearStat[1] + 1 */
    u8 unk12C; /* BroStats gearStat[3] + 1 */
    u8 unk12D; /* BroStats gearStat[4] + 1 */
};

#endif // GUARD_STRUCT_FIGURE_H
