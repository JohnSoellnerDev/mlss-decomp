#ifndef GUARD_STRUCT_ACTOR_PART_H
#define GUARD_STRUCT_ACTOR_PART_H

#include "global.h"
#include "struct/actor.h"
#include "struct/part_template.h"

/* ActorPart.id of the two heroes: the bitwise NOT of their index in gParty. An enemy's id is its index
 * in gPartTemplates. */
#define PART_ID_MARIO -1
#define PART_ID_LUIGI -2

/* The heroes' own sprites (sprite_set_action) */
enum HeroSprite
{
    SPRITE_MARIO = 0x2000,
    SPRITE_MARIO_REST = 0x2002,
    SPRITE_LUIGI = 0x204D,
    SPRITE_LUIGI_REST = 0x204F
};

/* Actions of SPRITE_MARIO and SPRITE_LUIGI */
enum HeroAction
{
    HERO_STAND = 0,
    HERO_WIND_UP = 4, /* crouches before a jump */
    HERO_JUMP = 5,
    HERO_FALL = 6,
    HERO_LAND = 8
};

/* ActorPart.attackFlags as bits */
struct ActorPartAttackFlagsBits
{
    u8 attack : 5; /* entry of template->attacks it was attached to last (obj_attach) */
    u8 untargetable : 1; /* can't be picked as a target */
    u8 flip : 1; /* the sprite is mirrored (place_part_in_slot) */
    u8 hadTurn : 1; /* has had its turn in this round (state_select_target) */
} __attribute__((packed));

union ActorPartAttackFlagsByte
{
    u8 byte;
    struct ActorPartAttackFlagsBits bits;
} __attribute__((packed));

/* ActorPart.battleFlags as bits */
struct ActorPartBattleFlagsBits
{
    u8 goingDown : 1; /* defeated, on its way out */
    u8 staysUp : 1; /* a hit that would defeat it doesn't stop it yet */
    u8 locked : 1; /* taking part in a Bros action */
    u8 bit3 : 1;
    u8 unused4 : 4;
} __attribute__((packed));

union ActorPartBattleFlagsByte
{
    u8 byte;
    struct ActorPartBattleFlagsBits bits;
} __attribute__((packed));

/* The turns the statuses of ActorPart.status have left, and three flags */
struct ActorPartTurns
{
    u32 status0 : 3; /* status bit 0 */
    u32 pow : 3; /* status bits 2-3 */
    u32 def : 3; /* status bits 4-5 */
    u32 speed : 3; /* status bits 6-7 */
    u32 status8 : 3; /* status bits 8-9 */
    u32 status10 : 3; /* status bits 10-11 */
    u32 status12 : 3; /* status bits 12-15 */
    u32 statusEnds : 1; /* a task plays the end of a status (anim_bit100_release, anim_stop_mode) */
    u32 poseCached : 1; /* lowestPose is set */
    u32 dropState : 2; /* not 0: the item drop roll is done */
    u32 unused25 : 7;
};

/* the second and the third byte of ActorPart.turns */
struct ActorPartTurnsByte1
{
    u8 defHi : 1;
    u8 speed : 3;
    u8 status8 : 3;
    u8 status10Lo : 1;
} __attribute__((packed));

union ActorPartTurnsByte1Byte
{
    u8 byte;
    struct ActorPartTurnsByte1 bits;
} __attribute__((packed));

struct ActorPartTurnFlags
{
    u8 status10Hi : 2;
    u8 status12 : 3;
    u8 statusEnds : 1;
    u8 poseCached : 1;
    u8 dropStateLo : 1;
} __attribute__((packed));

union ActorPartTurnFlagsByte
{
    u8 byte;
    struct ActorPartTurnFlags bits;
} __attribute__((packed));

union ActorPartTurnsWord
{
    u32 word;
    struct ActorPartTurns bits;

    struct
    {
        u16 lo;
        s16 hi;
    } half;

    struct
    {
        u8 byte0;
        union ActorPartTurnsByte1Byte byte1;
        union ActorPartTurnFlagsByte flags;
        u8 byte3;
    } b;
};

/* A battler, one of gWorld->slots: a hero or a part of an enemy. Its own object is body; more objects
 * (Actor.part points back here) can belong to it. */
struct ActorPart
{
    struct ActorPart *link; /* ring of the parts of a multi-part enemy */
    struct Sprite *sprite; /* the sprite it owns (body.sprite points to it while it is in play) */
    struct Actor body;
    s32 homeX; /* where place_part_in_slot put it, 8.8; it goes back there after an action */
    s32 homeY;
    s32 homeZ;
    struct PartSetup *setup;
    u32 turnScript; /* enemies: PartTemplate.unk20 */
    s16 id; /* PART_ID_MARIO, PART_ID_LUIGI or an index in gPartTemplates */
    u8 fillerEE[0xF0 - 0xEE];
    struct PartTemplate *template; /* enemies: their copy of it (BattleWork.templates) */
    u8 slot; /* its index in gWorld->slots */
    s8 level;
    s16 hp; /* 0 once the actor is finished (obj_stop_a stops it then) */
    s16 maxHp;
    s16 shownHp; /* what the counter on the screen shows while it rolls (draw_panel_values) */
    s16 bp;
    s16 maxBp;
    s16 shownBp;
    s16 pow;
    s16 def;
    s16 speed;
    s16 stache; /* enemies: half the sum of both heroes' values up to its level */
    u16 powScale; /* 8.8 multipliers set by status bits 2-3, 4-5 */
    u16 defScale;
    u16 turnCount; /* turns it has had */
    union ActorPartAttackFlagsByte attackFlags;
    union ActorPartBattleFlagsByte battleFlags;
    u8 shakeFrame; /* frames into gAnimStepTable, the shaking of status bit 8 */
    /* a byte for the routines of the enemy: a phase or a count its objects share, or what it stole
     * (obj_random_slot_link_then_next: 0x80 | item, 0xFF nothing) */
    u8 enemyState;
    s32 damageScale; /* 8.8 multiplier on the damage dealt, used only above 1.0 */
    struct Sprite *lowestPose; /* the sprite of the ring drawn lowest (find_lowest_order_pose) */
    u16 speedScale; /* 8.8 multiplier set by status bits 6-7 */
    u16 status; /* enum ActorPartStatus */
    union ActorPartTurnsWord turns;
    u16 onceScale; /* 8.8 damage multiplier for the next hit only; a pair shot sets it to 0x100 - 51 per hit */
    u16 markTimer; /* its status mark (update_world_objects): frames until the next picture */
    s8 markFrame;
    s8 statMark; /* which of the raised and lowered stats (status bits 2-7) is shown, -1: none */
    u8 unk12A;
    /* heroes: the special effects of the worn gear, 0 for none (BroStats.gearStat[1], [3], [4] + 1) */
    u8 gearEffect[3];
    u8 filler12E[0x130 - 0x12E];
};

#endif /* GUARD_STRUCT_ACTOR_PART_H */
