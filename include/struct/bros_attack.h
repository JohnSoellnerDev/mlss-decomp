#ifndef GUARD_STRUCT_BROS_ATTACK_H
#define GUARD_STRUCT_BROS_ATTACK_H

#include "global.h"
#include "struct/part_template.h"

/* A Bros Attack: gMarioBrosAttacks (Mario) and gLuigiBrosAttacks (Luigi), indexed by World.brosAttack */
struct BrosAttack
{
    Attack attack;
    u8 ***text;   /* per language: the entry's text block (text[lang][1] is its name) */
    u8 costEarly; /* its cost in BP at level 0-1 */
    u8 cost;
    u8 filler12[0x18 - 0x12]; /* unknown */
};

extern u16 gHeroPoseSprites[2][6][3];
extern Attack gMarioSoloAttacks[];
extern Attack gLuigiSoloAttacks[];
extern BrosAttack gMarioBrosAttacks[];
extern BrosAttack gLuigiBrosAttacks[];

#endif /* GUARD_STRUCT_BROS_ATTACK_H */
