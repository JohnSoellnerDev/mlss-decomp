#include "global.h"
#include "struct/sprite_flags12.h"
#include "struct/part_template.h"
#include "struct/state_owner.h"
#include "struct/world_obj.h"
#include "actor/actor_motion.h"
#include "battle/battle_display.h"
#include "battle/battle_end.h"
#include "battle/turn_states.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "gfx/tile_slots.h"
#include "hero/bros_orbit.h"
#include "menu/result_screen.h"
#include "script/part_cmds.h"
#include "script/party_rewards.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "text/text_window.h"

struct ChooseBit0
{
    u8 b0 : 1;
    u8 rest : 7;
};

struct ChooseBit4
{
    u8 lo : 4;
    u8 b4 : 1;
    u8 rest : 3;
};

struct SysInput
{
    u8 filler0[0x2A];
    u16 keys2A;
    u8 filler2C[0x3E - 0x2C];
    u16 keys3E;
};

#define KEY_A 1
#define KEY_B 2
#define KEY_R 0x100
#define KEY_L 0x200

/* sound played when a hero marker can't be used (the buzzer) */
#define SE_KEY_BLOCKED 0x15F

/* sprite resources of the heroes' figures (MARIO_ANIM_BASE + 3, LUIGI_ANIM_BASE + 3) */
#define MARIO_FIG_SPRITE 0x2003
#define LUIGI_FIG_SPRITE 0x2050

/* hero selection value meaning "no hero selected" */
#define HERO_SEL_NONE 0xFF

/* figure flags11E: the bits cleared when a figure's busy state is reset (bits 10-11) */
#define FIG_BITS11E_CLEAR_MASK 0xF3FF

struct FlagBit3
{
    u8 lo : 3;
    u8 b3 : 1;
    u8 rest : 4;
};

struct ChainBit5
{
    u8 lo : 5;
    u8 b5 : 1;
    u8 rest : 2;
};

/* The bit for the object's mode (mode76 bits 1-2), for the masks of busy modes. */
static inline u32 obj_mode_bit(struct WorldObj *obj)
{
    return 1 << (((u32)obj->mode76 << 29) >> 30);
}

/* the actor part of a world object, at +8 */
struct HeroActor
{
    u8 filler0[0x08];
    u8 *pose;
    u8 filler0C[0x28 - 0x0C];
    struct WorldObj *owner28;
    struct HeroActor *target2C;
    u8 filler30[0x77 - 0x30];
    u8 flags77;
};

struct World
{
    u8 filler0[4];
    u8 unk4;
    u8 unk5;
    u8 filler6[2];
    u8 phase8 : 4;
    u8 phase8Hi : 4;
    u8 unk9;
    u8 filler0A;
    u8 flags0B;
    u8 flags0C;
    u8 filler0D[0x16 - 0x0D];
    u16 unk16;
    u16 unk18;
    u8 filler1A[0x58 - 0x1A];
    struct WorldObj *list58[8];
    struct WorldObj *chain;
    struct WorldObj *curObj;
    struct WorldObj *fig1;
    struct WorldObj *fig2;
    u8 filler88[0x1B8 - 0x88];
    u8 *table1B8;
    u8 filler1BC[0x244 - 0x1BC];
    void *unk244;
    u8 filler248[0x24C - 0x248];
    void *focus24C;
    void *slot4;
    u8 filler254[0x278 - 0x254];
    struct HeroActor *leader278;
    u8 filler27C[0x2BD - 0x27C];
    u8 mode2BD;
    u8 flags2BE;
    u8 level2BF;
    u8 figMode;
    u8 flags2C1;
    u8 filler2C2[0x2C4 - 0x2C2];
    u8 slot2C4[2][3];
    u8 slot2CA[2][3];
    u8 slot2D0[2][3];
    s16 timer2D6;
    u8 filler2D8[0x2F9 - 0x2D8];
    u8 unk2F9;
    u8 filler2FA[0x310 - 0x2FA];
    void *status310;
    u8 filler314[0x31C - 0x314];
    u8 entry31C[0x33E - 0x31C];
    u8 entry33E;
    u8 heroSel33F;
    u8 heroSel340;
    u8 filler341;
    u8 flags342;
    u8 filler343[0x345 - 0x343];
    u8 entry345;
    u8 menuMode;
    u8 counter347;
    u8 heroSel;
    u8 order349[5];
    u8 order34E[2];
    u8 filler350[0x368 - 0x350];
    u8 *marker368;
    u8 filler36C[0x3A6 - 0x36C];
    u8 unk3A6;
};

struct FigInner
{
    u8 filler0[0x14];
    u16 unk14;
};

struct FigSlot
{
    u8 filler0[4];
    struct FigInner *inner;
};

struct PartyHero
{
    u8 filler0[0x0E];
    u16 hp;
    u8 filler10[0x14 - 0x10];
    u16 unk14; /* gets the battle object's unkFC */
    u8 filler16[0x3C - 0x16];
};

struct FlagBits56
{
    u8 lo5 : 5;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 rest : 1;
};

struct WorldPart
{
    u8 filler0[0xFC];
    s16 fc;
};

extern struct World *gWorld;
extern u8 *gWorkBuf;

extern const struct PartTemplate gPartTemplates[];

/* gWorkBuf at the end of a battle */
struct WorkResults
{
    u8 filler0[0x8E3E];
    u16 enemyIds[4];   /* gPartTemplates index of each kind of enemy beaten (gWorld->unk3A6 kinds) */
    u8 enemyCounts[4]; /* how many of that kind */
    u8 rewardFlags[4]; /* give_reward's flag for rewards[i] */
    u16 rewards[4];    /* kind << 7 | index; gWorld flags2BE bits 3-5 of them */
};


static inline void hero_actor_walk(struct HeroActor *actor)
{
    if (actor->pose[0x21] == 0)
        sprite_set_action((struct SpriteObj *)actor, 1, 0, 0);
    if (actor->pose[0x21] == 0xE)
        sprite_set_action((struct SpriteObj *)actor, 1, 0, 0);
}

static inline void hero_actor_stand(struct HeroActor *actor)
{
    if (actor->pose[0x21] == 1)
    {
        sprite_set_action((struct SpriteObj *)actor, 0, 0, 0);
        if (actor->pose[0x21] == 1)
            sprite_set_action((struct SpriteObj *)actor, 0xE, 0, 0);
    }
}
extern u8 *gParty;
extern u16 gGlyphIndexTable[];
extern u32 gMapTable[];

extern const u16 gEffectCodeTable[];

extern u8 **gHeroMenuTextA[];
extern u8 **gStatusTextTable[];
extern u8 gSys[];

/* gWorld->flags2BE as bitfields */
struct WorldBits2BE
{
    u8 filler0[0x2BE];
    u8 lo : 3;
    u8 mid : 3;
    u8 hi : 2;
};

static inline void fig_sprite_action_0(struct WorldObj *fig, u32 action)
{
    sprite_set_action((struct SpriteObj *)&fig->sprite8, 0, action, 0);
}


extern u8 *gUnk_03000FC0;

void state_heroes_walk_to_end(struct StateOwner *owner)
{
    struct World *world;
    struct WorldObj *fig;
    s32 walking;
    s32 i;
    s32 n;
    s16 anim;

    /* Walk end: each figure that is still walking slides left (x18 is in 1/256 px) until it reaches
     * the focus character's last x plus 0x20 px. When none is left walking, the walk-end map
     * rects are drawn into slot4 (language-dependent glyph tiles), the figures switch to their
     * stand sprite, and the owner moves on to state_draw_rows. */
    walking = 0;
    for (i = 0; i < 2; i++)
    {
        world = gWorld;
        fig = (&world->fig1)[i];
        if (fig != NULL && (fig->ctrl7E & 6) == 2)
        {
            fig->x18 += -0x300;
            if (fig->x18 < ((s16)obj_last_x(world->focus24C) << 8) + 0x2000)
                fig->xD8 = fig->x18 = ((s16)obj_last_x(gWorld->focus24C) << 8) + 0x2000;
            else
                walking = 1;
        }
    }
    if (walking)
        return;

    if (gWorld->fig2 != NULL)
    {
        if ((gWorld->fig1->ctrl7E & 6) == 2)
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                (u16 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys[0x8C0] == 2 ? 0x21 : gSys[0x8C0] == 3 ? 0x22 : gSys[0x8C0] == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x9000);
        if ((gWorld->fig2->ctrl7E & 6) == 2)
            copy_map_rect_add(gWorld->slot4, 1, 7, 0xB, 7, 6,
                (u16 *)((u8 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys[0x8C0] == 2 ? 0x21 : gSys[0x8C0] == 3 ? 0x22 : gSys[0x8C0] == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable) + 0x180), 0x9000);
    }
    else
    {
        anim = gWorld->fig1->animIndex;
        if (anim == -1)
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                (u16 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys[0x8C0] == 2 ? 0x21 : gSys[0x8C0] == 3 ? 0x22 : gSys[0x8C0] == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x9000);
        else if (anim == -2)
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                (u16 *)((u8 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys[0x8C0] == 2 ? 0x21 : gSys[0x8C0] == 3 ? 0x22 : gSys[0x8C0] == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable) + 0x180), 0x9000);
    }

    /* Portrait and text rows; n is the number of rows, from the world's mid count (WorldBits2BE). */
    n = 3;
    if (((struct WorldBits2BE *)gWorld)->mid != 0)
        n = (((struct WorldBits2BE *)gWorld)->mid * 11 + 1) / 8 + 2;
    copy_map_rect_add(gWorld->slot4, 1, 0xE, 5, 0x10, n - 1,
        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys[0x8C0] == 2 ? 0x21 : gSys[0x8C0] == 3 ? 0x22 : gSys[0x8C0] == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0xE), 0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0xE, n + 4, 0x10, 1,
        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys[0x8C0] == 2 ? 0x21 : gSys[0x8C0] == 3 ? 0x22 : gSys[0x8C0] == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x18E), 0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0xE, n + 5, 0x10, 1,
        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys[0x8C0] == 2 ? 0x21 : gSys[0x8C0] == 3 ? 0x22 : gSys[0x8C0] == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x1CE), 0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0xE, 0xD, 7, 4,
        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys[0x8C0] == 2 ? 0x21 : gSys[0x8C0] == 3 ? 0x22 : gSys[0x8C0] == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x20E), 0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0x15, 0xD, 7, 4,
        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys[0x8C0] == 2 ? 0x21 : gSys[0x8C0] == 3 ? 0x22 : gSys[0x8C0] == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x21C), 0x9000);
    set_tile_slot(gWorld->slot4, 2, 0, 0xF, 6, 0xF, 0xB);
    fill_slot(gWorld->slot4, 2, 0x90);

    /* Each walking-stopped figure switches to its stand sprite (Mario's when animIndex is -1, else Luigi's)
     * and gets its sprite flags cleared. */
    fig = gWorld->fig1;
    if (fig != NULL && (fig->ctrl7E & 6) == 2)
    {
        if (fig->animIndex == -1)
            fig_sprite_action_0(fig, MARIO_FIG_SPRITE);
        else
            fig_sprite_action_0(fig, LUIGI_FIG_SPRITE);
        ((struct SpriteFlags12 *)(((struct HeroActor *)&fig->sprite8)->pose + 0x12))->bit4 = 0;
        ((struct SpriteFlags12 *)(((struct HeroActor *)&fig->sprite8)->pose + 0x12))->mode = 0;
    }
    fig = gWorld->fig2;
    if (fig != NULL && (fig->ctrl7E & 6) == 2)
    {
        if (fig->animIndex == -1)
            fig_sprite_action_0(fig, MARIO_FIG_SPRITE);
        else
            fig_sprite_action_0(fig, LUIGI_FIG_SPRITE);
        ((struct SpriteFlags12 *)(((struct HeroActor *)&fig->sprite8)->pose + 0x12))->bit4 = 0;
        ((struct SpriteFlags12 *)(((struct HeroActor *)&fig->sprite8)->pose + 0x12))->mode = 0;
    }
    owner->unk10 = 0;
    owner->callback = (u32)state_draw_rows;
}
