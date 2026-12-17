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
#include "battle/battle_inline.h"
#include "struct/sys.h"
#include "struct/world.h"

extern struct World *gWorld;

extern struct Sys gSys;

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

struct WorldView
{
    struct Scene *scene;
    u8 unk4;
    u8 unk5;
    u8 filler6;
    u8 digitCtr;
    u8 spriteMode;
    u8 unk9;
    u8 fillerA;
    u8 flags0B;
    u8 flags0C;
    u8 fillerD[0x16 - 0xD];
    u16 unk16;
    u16 unk18;
    u8 filler1A[0x40 - 0x1A];
    u32 unk40;
    u32 unk44;
    u8 list48[16];
    struct Figure *list58[8];
    struct WorldObj *chain;
    u8 *curObj;
    struct Figure *fig80[2];
    u8 filler88[0x1B8 - 0x88];
    u8 *table1B8;
    u8 filler1BC[0x1F0 - 0x1BC];
    u8 *tileBank;
    u8 filler1F4[0x244 - 0x1F4];
    u32 unk244;
    struct Menu *menu248;
    void *focus24C; /* the camera: offset_three_words makes positions screen-relative to it */
    void *mapSrc250;
    u8 filler254[0x278 - 0x254];
    struct Owner *obj278; /* the stat row cursor */
    u32 unk27C;
    u32 unk280;
    u8 filler284[0x290 - 0x284];
    u32 unk290;
    u8 filler294[0x2B0 - 0x294];
    u32 word2B0;
    u8 filler2B4[0x2BD - 0x2B4];
    u8 mode2BD;
    u8 unk2BE_0 : 3;
    u8 statusCount : 3; /* status icons in gWorkBuf + 0x8E4E */
    u8 unk2BE_6 : 2;
    u8 flags2BF; /* bit 5 (0x20): menu flag, cleared when a menu state ends */
    u8 figMode2C0;
    u8 flags2C1;
    u8 filler2C2[0x2C4 - 0x2C2];
    u8 slot2C4[2][3];
    u8 slot2CA[2][3];
    u8 slot2D0[2][3];
    s16 timer2D6;
    struct Effect *oldEffect;
    u8 filler2DC[0x2F9 - 0x2DC];
    u8 unk2F9;
    u8 filler2FA[0x310 - 0x2FA];
    void *task310;
    u8 filler314[0x31C - 0x314];
    u8 entry31C[34];
    u8 entry33E;
    u8 hero33F;
    u8 heroSel340;
    u8 filler341;
    u8 pose342; /* stat row picked for the level-up bonus (0-5) */
    u8 filler343[0x345 - 0x343];
    u8 entry345;
    u8 menuMode346;
    u8 counter347;
    u8 heroSel;
    u8 unk349;
    u8 filler34A[0x34E - 0x34A];
    u8 order34E[2];
    u8 filler350[0x364 - 0x350];
    void *savedList;
    struct Widget *menuObj;
    struct Widget *obj36C;
    struct Widget *digitObj;
    void *listOut374;
    void *spriteChain;
    struct Scroll *scrollObj37C; /* the up/down scroll arrows beside the stat rows */
    struct DisplayEntry *entry380[6];
    u32 unk398[3];
    u8 state3A4;
    u8 unk3A5;
    u8 unk3A6;
    u8 filler3A7;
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

static inline void fig_sprite_action_0(struct WorldObj *fig, u32 action)
{
    sprite_set_action((struct SpriteObj *)&fig->sprite8, 0, action, 0);
}


extern u8 *gUnk_03000FC0;

void state_heroes_walk_to_end(struct StateOwner *owner)
{
    struct WorldView *world;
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
        world = (struct WorldView *)gWorld;
        fig = (struct WorldObj *)world->fig80[i];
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

    if ((struct WorldObj *)gWorld->fig[1] != NULL)
    {
        if ((((struct WorldObj *)gWorld->fig[0])->ctrl7E & 6) == 2)
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                (u16 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x9000);
        if ((((struct WorldObj *)gWorld->fig[1])->ctrl7E & 6) == 2)
            copy_map_rect_add(gWorld->slot4, 1, 7, 0xB, 7, 6,
                (u16 *)((u8 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable) + 0x180), 0x9000);
    }
    else
    {
        anim = ((struct WorldObj *)gWorld->fig[0])->animIndex;
        if (anim == -1)
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                (u16 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x9000);
        else if (anim == -2)
            copy_map_rect_add(gWorld->slot4, 1, 7, 5, 7, 6,
                (u16 *)((u8 *)(*(u32 *)(((u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2) + (u32)gMapTable) + (u32)gMapTable) + 0x180), 0x9000);
    }

    /* Portrait and text rows; n is the number of rows, from the world's mid count (WorldBits2BE). */
    n = 3;
    if (gWorld->status.bits.count != 0)
        n = (gWorld->status.bits.count * 11 + 1) / 8 + 2;
    copy_map_rect_add(gWorld->slot4, 1, 0xE, 5, 0x10, n - 1,
        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0xE), 0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0xE, n + 4, 0x10, 1,
        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x18E), 0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0xE, n + 5, 0x10, 1,
        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x1CE), 0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0xE, 0xD, 7, 4,
        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x20E), 0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0x15, 0xD, 7, 4,
        (u16 *)(({ u32 gi = (u32)gGlyphIndexTable[gSys.lang == 2 ? 0x21 : gSys.lang == 3 ? 0x22 : gSys.lang == 4 ? 0x23 : 0x20] << 2; register u32 m asm("r1") = (u32)gMapTable; (u8 *)(m + *(u32 *)(gi + m)); }) + 0x21C), 0x9000);
    set_tile_slot(gWorld->slot4, 2, 0, 0xF, 6, 0xF, 0xB);
    fill_slot(gWorld->slot4, 2, 0x90);

    /* Each walking-stopped figure switches to its stand sprite (Mario's when animIndex is -1, else Luigi's)
     * and gets its sprite flags cleared. */
    fig = (struct WorldObj *)gWorld->fig[0];
    if (fig != NULL && (fig->ctrl7E & 6) == 2)
    {
        if (fig->animIndex == -1)
            fig_sprite_action_0(fig, MARIO_FIG_SPRITE);
        else
            fig_sprite_action_0(fig, LUIGI_FIG_SPRITE);
        ((struct SpriteFlags12 *)(((struct HeroActor *)&fig->sprite8)->pose + 0x12))->bit4 = 0;
        ((struct SpriteFlags12 *)(((struct HeroActor *)&fig->sprite8)->pose + 0x12))->mode = 0;
    }
    fig = (struct WorldObj *)gWorld->fig[1];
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
