#ifndef GUARD_STRUCT_BROS_ATTACK_H
#define GUARD_STRUCT_BROS_ATTACK_H

#include "global.h"
#include "struct/part_template.h"

/* A Bros Attack: gMarioBrosAttacks (Mario) and gLuigiBrosAttacks (Luigi), indexed by World.brosAttack */
struct BrosAttack
{
    struct Attack attack;
    u32 **text;   /* per language: the entry's text block (text[lang][1] is its name) */
    u8 costEarly; /* its cost in BP at level 0-1 */
    u8 cost;
    u8 filler12[0x18 - 0x12];
};

extern const u16 gHeroPoseSprites[2][6][3];
extern const struct Attack gMarioSoloAttacks[];
extern const struct Attack gLuigiSoloAttacks[];

#endif /* GUARD_STRUCT_BROS_ATTACK_H */
