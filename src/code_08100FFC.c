#include "global.h"
#include "struct/sprite_ref.h"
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

struct HeroActor
{
    u8 filler0[0x8 - 0x0];
    struct SpriteRef *ref;
    u8 fillerC[0x28 - 0xC];
    struct Fig *owner28;
    struct HeroActor *target2C;
    u8 filler30[0x77 - 0x30];
    u8 flags77;
    u8 filler78[0x80 - 0x78];
    u32 marker80;
};

struct WorldView
{
    u8 filler0[0x4 - 0x0];
    u8 unk4;
    u8 unk5;
    u8 filler6[0x8 - 0x6];
    u8 phase8 : 4;
    u8 phase8Hi : 4;
    u8 unk9;
    u8 fillerA;
    u8 flags0B;
    u8 flagsC;
    u8 fillerD[0x16 - 0xD];
    u16 unk16;
    u16 unk18;
    u8 filler1A[0x24 - 0x1A];
    void (*fn24)(struct MenuOwner *);
    u8 filler28[0x58 - 0x28];
    struct Fig *list[8];
    struct WorldObj *chain;
    struct Fig *active;
    struct Fig *heroes80[2];
    u8 filler88[0x1B8 - 0x88];
    u32 unk1B8;
    u8 *target1BC;
    u8 filler1C0[0x244 - 0x1C0];
    void *unk244;
    u8 filler248[0x24C - 0x248];
    void *focus24C;
    void *slot4;
    u8 filler254[0x278 - 0x254];
    struct HeroActor *hero278;
    u8 filler27C[0x2BD - 0x27C];
    u8 mode2BD;
    u8 b2BE; /* bit 6: the command was confirmed */
    u8 b2BF; /* bits 6-7: the level picked for sel348 (struct LevelBits) */
    u8 b2C0;
    u8 flags2C1;
    u8 cmd2C2[2][3]; /* the command being chosen, per mode346 column */
    u8 filler2C8[0x2CA - 0x2C8];
    u8 slot2CA[2][3];
    u8 slot2D0[2][3];
    s16 timer2D6;
    u8 filler2D8[0x2DC - 0x2D8];
    u8 *rowPtr2DC;
    u8 filler2E0[0x2F9 - 0x2E0];
    u8 unk2F9;
    u8 filler2FA[0x310 - 0x2FA];
    struct Panel *panel310;
    u8 filler314[0x318 - 0x314];
    u32 levels318; /* 2 bits per entry of table323: its level (0-2) */
    u8 entry31C[34];
    u8 cursorB33E;
    u8 unk33F;
    u8 count340; /* entries in table323 */
    u8 count341; /* entries in table32C */
    u8 cursor342;
    u8 count343;
    u8 cursor344; /* the same for table323 (hero_select_pick_step) */
    u8 unk345;
    u8 mode346;
    u8 sel347;
    u8 sel348;
    u8 item349;
    u8 pick34A[3][2]; /* sel347 / sel348 / item349 chosen for each bro, by mode346 */
    u8 slot350[2];
    s8 cursor352;
    u8 filler353[0x364 - 0x353];
    struct Node *node364;
    struct SpriteRef *marker368;
    u8 filler36C[0x3A6 - 0x36C];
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
    if (actor->ref->b21 == 0)
        sprite_set_action((struct SpriteObj *)actor, 1, 0, 0);
    if (actor->ref->b21 == 0xE)
        sprite_set_action((struct SpriteObj *)actor, 1, 0, 0);
}

static inline void hero_actor_stand(struct HeroActor *actor)
{
    if (actor->ref->b21 == 1)
    {
        sprite_set_action((struct SpriteObj *)actor, 0, 0, 0);
        if (actor->ref->b21 == 1)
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

/*
 * Battle state: the acting bro picks the target of a command that acts on both
 * bros (gWorld->marker368 is the cursor sprite over the partner). The d-pad moves
 * the target; once one is picked, confirming stores the command for this bro and
 * starts it (or buzzes when neither bro could use it: both at full HP); the cancel
 * block or R/L goes back to the command blocks.
 */
void state_hero_menu_marker(struct StateOwner *owner)
{
    struct WorldObj *bro;
    struct HeroActor *target;
    struct HeroActor *broActor;
    struct WorldObj *bro1;
    struct WorldObj *bro2;
    s32 broIndex;
    s32 blockResult;
    u8 locked;
    s32 i;

    bro = (struct WorldObj *)gWorld->active;
    target = bro->target34;
    pick_target_by_input((struct Fig *)bro, gWorld->mode2BD);
    if (target != bro->target34)
    {
        /* the target changed: update the help text, the cursor and the marker */
        target = bro->target34;
        if (target == NULL)
        {
            show_slot4_text_centered(gHeroMenuTextA[gSys.lang][0]);
            place_at_active((struct Obj *)0xF);
            ((struct FlagBit3 *)&((struct WorldObj *)gWorld->active)->flags7F)->b3 = 0;
            if (gWorld->marker368 != NULL)
                obj_detach_active(gWorld->marker368);
        }
        else
        {
            show_slot4_text_centered(gStatusTextTable[gSys.lang][2]);
            refresh_world_object((struct WorldObj *)target->owner28, 0x11);
            ((struct FlagBit3 *)&((struct WorldObj *)gWorld->active)->flags7F)->b3 = 1;
            if (gWorld->marker368 != NULL)
            {
                sprite_entry_update((struct SpriteEnt *)gWorld->marker368);
                gWorld->marker368[0x23] = 0;
                /* draw the marker just above the leader's sprite */
                *(u16 *)(gWorld->marker368 + 0x2A) = ((struct HeroActor *)gWorld->obj278)->ref->h2A + 1;
            }
        }
        hero_marker_sync();
        set_slot_value(0x5F, -1);
    }
    if (target == NULL)
        hero_actor_walk((struct HeroActor *)&bro->sprite8);
    else
        hero_actor_stand((struct HeroActor *)&bro->sprite8);
    broActor = (struct HeroActor *)&bro->sprite8;
    if ((gWorld->status.byte & 0x40) && target != NULL)
    {
        /* confirmed: remember the chosen command for this bro */
        broIndex = ~((struct WorldObj *)gWorld->active)->animIndex;
        gWorld->pick34A[2][broIndex] = gWorld->item349;
        ((struct WorldView *)gWorld)->slot2CA[broIndex][0] = gWorld->cmd2C2[0][2];
        ((struct WorldView *)gWorld)->slot2D0[broIndex][0] = gWorld->cmd2C2[1][2];
        if (gWorld->marker368 != NULL)
        {
            obj_release_node((struct SpriteObj *)gWorld->marker368);
            gWorld->marker368 = NULL;
        }
        bro1 = (struct WorldObj *)gWorld->fig[0];
        bro2 = (struct WorldObj *)gWorld->fig[1];
        /* only useful if a bro still standing is below max HP */
        if (!(((bro1->ctrl7E & 6) == 2 && (s16)bro1->hp < bro1->maxHp)
            || (bro2 != NULL && (bro2->ctrl7E & 6) == 2 && (s16)bro2->hp < bro2->maxHp)))
        {
            set_slot_value(0x47, -1);
        }
        else
        {
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)state_stop_menu_obj;
            owner->callback = (u32)state_free_saved_list;
            for (i = 0; i < 8; i++)
                ((struct FlagBits56 *)&((struct WorldObj *)gWorld->slots[i])->flags122)->b6 = 0;
            gWorld->figMode2C0.bits.bit3 = 1;
            state_status_release(gWorld->statusObj);
            release_marker_object();
            spawn_linked_children();
            spawn_timer_child();
            sprite_refresh_display();
        }
    }
    else
    {
        hero_select_input();
        blockResult = slot_marker_step(0);
        locked = gWorld->flags2BF.byte & 0x10;
        if (locked == 0 && (blockResult < 0 || (gSys.keys[1].pressed & (KEY_R | KEY_L))))
        {
            /* back out to the command blocks */
            if (gWorld->marker368 != NULL)
            {
                obj_release_node((struct SpriteObj *)gWorld->marker368);
                gWorld->marker368 = NULL;
            }
            hero_actor_stand(broActor);
            broActor->target2C = NULL;
            ((struct FlagBit3 *)&broActor->flags77)->b3 = 1;
            gWorld->unk345 |= 0x80;
            set_world_mode_byte(6);
            set_world_effect(2);
            status_anim_wait();
            set_status_entry(gWorld->cursorB33E, (struct Obj *)((struct WorldView *)gWorld)->entry31C, 0);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_frame;
            owner->callback = (u32)state_free_saved_list;
            if (gWorld->cursor342 & 0x80)
                setup_status_panel();
            set_slot_value(0x61, -1);
        }
    }
}


extern u8 *gUnk_03000FC0;
