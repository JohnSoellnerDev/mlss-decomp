#ifndef GUARD_STRUCT_PART_TEMPLATE_H
#define GUARD_STRUCT_PART_TEMPLATE_H

#include "global.h"

struct Actor;
struct ActorPart;

/* What a battler's sprite needs: gPartSetupB (Mario), gPartSetupA (Luigi) or an enemy template's */
struct PartSetup
{
    u16 spriteId; /* for obj_setup_load; 0: no sprite of its own */
    u16 tileBlockList; /* its list in the tile-block list table (load_table_entries) */
    s8 ofsX; /* copied to the body's ofsX/Y/Z: the point others aim at, in pixels */
    s8 ofsY;
    s8 ofsZ;
    u8 shadow; /* one of World.shadows, 1-based; 0: none */
    s8 mode8;
    u8 filler9;
    u8 drawDepth;
    s8 markX; /* where the marks of raised and lowered stats are, from the sprite's position */
    s8 markY;
};

/* How the heroes get out of an attack's way; both heroes' marks show the button (update_slot_markers) */
enum DodgeKind
{
    DODGE_NONE = 0,
    DODGE_JUMP = 1,
    DODGE_HAMMER = 2
};

/* What every attack starts with (Actor.attack). The heroes' solo attacks are just this: gAnim278 (Mario) and
 * gAnim374 (Luigi), indexed by World.soloAttack. */
struct Attack
{
    const u16 *codes; /* the reaction codes of a target that is hit, [0]: the kind of the attack */
    void (*routine)(struct Actor *); /* the attacker's first state */
    u8 flags8; /* bits 5, 6: cleared ones set the actor's flags77 bits 6, 5; bit 7: a hit runs handler54 */
    u8 flags9; /* bit 7: the heroes can hit the enemy during it */
    u8 dodge; /* enum DodgeKind */
    u8 fillerB;
};

/* An attack in an enemy's list; the enemy runs its routine once it is attached to it (obj_attach). */
struct EnemyAttack
{
    struct Attack attack;
    u16 power;
    s16 offE;
    s16 off10;
    u16 unk12;
};

/* PartTemplate.flags1C */
#define PART_MAIN 0x80 /* the main part of an enemy made of several parts */
/* PartTemplate.flags1D */
#define PART_NO_KNOCKBACK 0x10

/* An enemy (gPartTemplates, indexed by ActorPart.id); place_part_in_slot copies it to
 * BattleWork.templates. */
struct PartTemplate
{
    u32 **names; /* one string per language */
    u8 level;
    u8 filler5;
    u16 hp;
    struct PartSetup *setup;
    struct EnemyAttack *attacks;
    void (*init)(struct ActorPart *); /* run once the part is in its slot, if any */
    u16 *sequence; /* run_sequence: three id groups, the first two 0xFFFF-ended, the last 0-ended */
    s16 def;
    s16 speed;
    /* how well it resists, a 2-bit class each: bits 0-1 lowered stats (gPoseKindPct), 2-3 status bits
     * 0-1 (gPoseChancePct), 4-5 status bit 8 (gAnimPhaseBasePct) */
    u8 flags1C;
    u8 flags1D;
    u8 flags1E;
    u8 filler1F;
    u32 unk20; /* ActorPart.unkE8 */
    u16 exp; /* added to gWorld->expGain when it is beaten */
    u16 coins; /* added to gWorld->coinGain */
    /* the two items it may drop: chance weight and item (kind << 7 | index) */
    u16 dropWeight0 : 5;
    u16 dropItem0 : 11;
    u16 dropWeight1 : 5;
    u16 dropItem1 : 11;
};

#endif // GUARD_STRUCT_PART_TEMPLATE_H
