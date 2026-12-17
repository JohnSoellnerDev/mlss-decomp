#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/party_member.h"
#include "struct/entry.h"
#include "struct/item_entry.h"
#include "struct/menu.h"
#include "struct/work.h"
#include "actor/actor_candidates.h"
#include "battle/battle_display.h"
#include "battle/battle_end.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_parts.h"
#include "gfx/tile_slots.h"
#include "menu/result_screen.h"
#include "script/party_rewards.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "gfx/screen_wipe.h"
#include "struct/sys.h"
#include "struct/world.h"

extern struct World *gWorld;

extern struct Sys gSys;

struct Owner
{
    u32 unk0;
    void (*state)(struct Owner *);
    struct Sprite *sprite;
    struct Figure *fig;
    s16 timer;
    s16 posX;
    s16 posY;
    s16 index;
    s16 scrollStep;
    u8 filler1A[0x38 - 0x1A];
    s32 baseX;
    s32 baseY;
    u8 filler40[0x6C - 0x40];
    struct ModeBlock *block;
};

struct MsBits
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 rest : 3;
};

struct PoseTail
{
    u8 filler0[0xC4];
    s8 unkC4; /* aim point offset Y (pixels), as Obj.unkCC */
    s8 unkC5; /* aim point offset height, as Obj.unkCD */
};

struct Sprite
{
    s16 x;
    s16 y;
    u8 filler4[0x8 - 0x4];
    u32 unk8;
    u8 filler0C[0xE - 0xC];
    u16 unk0E;
    u16 unk10;
    u8 flags;
    u8 filler13[0x14 - 0x13];
    u16 unk14;
    u8 filler16[0x1F - 0x16];
    u8 unk1F;
    u8 unk20;
};

struct Obj
{
    u8 filler0[0x10];
    struct Sprite *link;
    u8 filler14[0x18 - 0x14];
    s32 posX;   /* position, 1/0x100 pixels */
    s32 posY;
    s32 posH;
    u8 filler24[0x7E - 0x24];
    u8 unk7E;
    u8 filler7F[0xCC - 0x7F];
    s8 unkCC;
    s8 unkCD;
    u8 filler0CE[0xD8 - 0xCE];
    s32 destX;  /* where state_move_to_target takes it */
    s32 destY;
    s32 destH;
    u8 filler0E4[0xF5 - 0xE4];
    u8 level;   // battle copies of the hero's PartyMember stats
    u16 hp;
    u16 maxHp;
    u8 filler0FA[0xFC - 0xFA];
    u16 bp;
    u16 maxBp;
    u8 filler100[0x102 - 0x100];
    u16 unk102; // PartyMember stat1C
    u16 unk104; // PartyMember stat24
    u16 unk106; // PartyMember stat20
    u16 unk108; // PartyMember stat28
    u8 filler10A[0x111 - 0x10A];
    u8 unk111;
    u8 filler112[0x12B - 0x112];
    u8 unk12B; // PartyMember unk35 + 1
    u8 unk12C; // PartyMember unk37 + 1
    u8 unk12D; // PartyMember unk38 + 1
};

struct CurObj
{
    u8 filler0[0xEC];
    s16 notPartyIndex; // ~index of the hero's record in gParty
};

struct Pos38
{
    u8 filler0[0x38];
    s32 x;
    s32 y;
    s32 z;
};

struct OrbitNode
{
    struct OrbitNode *next;
    s32 x;
    u8 filler8[0x4];
    s32 y;
};

/* what sprite_node_take hands out: draws the root's sprite at each node of its chain */
struct OrbitLink
{
    u32 unk0;
    struct Sprite *sprite;
    struct OrbitNode *slot;
};

struct OrbitRoot
{
    u8 filler0[0x4];
    struct OrbitLink *link;
    struct Sprite *sprite;
    struct OrbitNode head;
    u8 filler1C[0x38 - 0x1C];
    s32 posX;
    s32 posY;
    s32 posH;
    u8 filler44[0x9C - 0x44];
    s32 scale;
};

struct SpriteNode;
struct SpriteNode *sprite_node_take(void);
struct SpriteNode;
struct SpriteNode *sprite_node_alloc(u32 x, u32 y, u32 z);
struct MapObj;
s32 obj_last_x(struct MapObj *obj);
s32 obj_last_y(struct MapObj *obj);

struct Scene;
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
    struct Obj *list58[8];
    struct WorldObj *chain;
    u8 *curObj;
    struct Obj *fig80[2];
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

extern u8 *gParty;
#define SYS_LANGUAGE 0x8C0 /* gSys[SYS_LANGUAGE]: language index 0-4 */
extern u16 gGlyphIndexTable[];
extern u32 gMapTable[];
/* gMapTable entry `id` (an offset from gMapTable), plus `frame` words */
#define MAP_TABLE_FRAME(id, frame) ({                                       \
    u32 _off = (u32)(id) << 2;                                              \
    u8 *_map = (u8 *)gMapTable;                                             \
    (u8 *)(*(u32 *)(_map + _off) + (u32)(_map + ((s32)(frame) << 2)));      \
})

extern const u8 gClaimKindTable[];
extern const u32 gLangTextA[];
extern const u32 gLangTextB[];
extern const u32 *gHeroEntryTextTable[][3];

struct SpriteObj;
void obj_setup_load(struct SpriteObj *obj, u32 spriteId);
/* gWorkBuf + WORK_WIPE_POINT: three s16 (x, y, size) a wipe is centred on */
#define WORK_WIPE_POINT 0x8E10
/* gWorkBuf + WORK_STATUS_ICONS: gWorld->status.bits.count u16 entries, kind << 7 | index */
#define WORK_STATUS_ICONS 0x8E4E

extern u8 gSceneTable0820218c[];
extern u8 *gWorkBuf;
u32 is_state_busy(void);
u8 sub_obj_running(void *menu);
struct MenuTable;
u32 menu_entry_refresh(struct MenuTable *obj, u8 slotIndex, u8 restorePalette);
void draw_sprite_block(u32 a, u32 b, u32 c, u32 d, u32 e);
struct TaskNode;
struct TaskNode *list_add_task(struct TaskNode **list, void *fn);
void display_finish(u32 a, s32 b);

void obj_detach_active(void *obj);
struct SpriteObj;
void obj_release_node(struct SpriteObj *obj);
void sprite_set_action(struct SpriteObj *obj, s32 mode, s32 image, s32 flags);

/* Level-up screen, once A is pressed: recalculates the shown hero's stats and gives its figure the new
 * level, then state_assign_figure looks for a hero with another level up. If it's the other hero, a
 * task moves this figure back (state_move_to_target) and the screen goes on to state_spawn_list_entry;
 * the same hero again goes to state_figure_jump_start. No more level ups: state_apply_hero_stats. */
void state_hero_select_confirm(struct Owner *owner)
{
    struct PartyMember *member;
    struct Obj *figure;
    struct Entry *task;
    s32 partyIndex;

    if ((gSys.keys[1].pressed ^ A_BUTTON) & A_BUTTON)
    {
        return;
    }
    partyIndex = owner->posX;
    member = (struct PartyMember *)(gParty + partyIndex * 0x3C);
    recalc_char_stats(partyIndex);
    figure = (struct Obj *)owner->fig;
    figure->level = member->level;
    state_assign_figure(owner);
    if (owner->state != state_apply_hero_stats)
    {
        if ((struct Obj *)owner->fig != figure)
        {
            task = (struct Entry *)list_add_task((struct TaskNode **)(&gWorld->list4C), state_move_to_target);
            task->target = figure;
            display_finish(1, -1);
            gWorld->menu248->unk34 = 0x20;
            gWorld->menu248->unk4A = 0xC;
            owner->state = state_spawn_list_entry;
        }
        else
        {
            owner->state = state_figure_jump_start;
        }
    }
}

/* Draws frame 0 of the animated border strip (gMapTable entry gGlyphIndexTable[0x27], an offset
 * from gMapTable) as the 30x2-cell top (row 0) and bottom (row 18) of tilemap 1 with palette 8
 * (+0x8000), then lets state_toggle_map_tiles flip between its two frames (posX), timer from 0. */
void state_init_map_tiles(struct Owner *owner)
{
    copy_map_rect_add(gWorld->slot4, 1, 0, 0, 0x1E, 2,
                      (u16 *)(*(u32 *)(((u32)gGlyphIndexTable[0x27] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8000);
    copy_map_rect_add(gWorld->slot4, 1, 0, 0x12, 0x1E, 2,
                      (u16 *)(*(u32 *)(((u32)gGlyphIndexTable[0x27] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8000);
    owner->posX = 0; /* border frame */
    owner->timer = 0;
    owner->state = state_toggle_map_tiles;
}

/* Task state for the map border: every 13 frames it swaps the border strip between its two frames
 * (owner->posX, 0 or 1) and redraws the top and bottom rows of tilemap 1 with it. */
void state_toggle_map_tiles(struct Owner *owner)
{
    u16 timer = owner->timer;
    s32 ticks = timer + 1;

    owner->timer = ticks;
    if ((s16)ticks > 12)
    {
        owner->timer = 0;
        owner->posX = (u16)owner->posX ^ 1;
        copy_map_rect_add(gWorld->slot4, 1, 0, 0, 0x1E, 2, (u16 *)(MAP_TABLE_FRAME(gGlyphIndexTable[0x27], owner->posX)), 0x8000);
        copy_map_rect_add(gWorld->slot4, 1, 0, 0x12, 0x1E, 2, (u16 *)(MAP_TABLE_FRAME(gGlyphIndexTable[0x27], owner->posX)), 0x8000);
    }
}

/* Task state: moves the owner's figure toward its destination at 4 pixels a frame (move_step). Once
 * it is within 18 pixels it snaps onto the destination, sets all four 2-bit fields of its sprite's
 * byte 0x1F to 2 and ends the task. */
void state_move_to_target(struct Owner *owner)
{
    struct Obj *obj;
    s8 *flags;
    u8 *ufl;
    s16 stepX;
    s16 stepY;
    s16 stepH;

    obj = (struct Obj *)owner->fig;
    if (move_step(&stepX, &stepY, &stepH, obj->destX - obj->posX, obj->destY - obj->posY, obj->destH - obj->posH, 0x400) > 0x480)
    {
        obj->posX += stepX;
        obj->posY += stepY;
        obj->posH += stepH;
    }
    else
    {
        flags = (s8 *)&obj->link->unk1F;
        *flags = (*flags & ~0x03) | 0x02;
        flags = (s8 *)&obj->link->unk1F;
        *flags = (*flags & ~0x0C) | 0x08;
        flags = (s8 *)&obj->link->unk1F;
        *flags = (*flags & ~0x30) | 0x20;
        ufl = &obj->link->unk1F;
        *ufl = (*ufl & 0x3F) | 0x80;
        obj->posX = obj->destX;
        obj->posY = obj->destY;
        obj->posH = obj->destH;
        owner->state = 0;
    }
}

/* Counts the owner's timer down; when it runs out, shows the hero's byte 0x30 as two BCD
 * digits (the tens digit only when non-zero) in VRAM tile rows 0x49/0x4A, after clearing the
 * digit tile area, and moves the owner on to state_build_hero_sprites. */
void state_draw_pose_digits(struct Owner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;
    u32 digits;
    u32 vramBase;
    u8 **memRoutines;
    s32 heroIdx;
    u8 *hero;

    if (signedTimer > 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        heroIdx = owner->posX;
        hero = gParty + heroIdx * 0x3C;
        digits = to_bcd(hero[0x30]);
        ((struct Sprite *)gWorld->digitObj)->unk8 = digits;
        ((struct Sprite *)gWorld->digitObj)->unk10 = 0x1E;
        memRoutines = &gMemRoutines;
        vramBase = 0x06010000;
        ((void (*)(u32, void *, u32))*memRoutines)(0, (void *)0x06017200, 0x400);
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)((u8 *)((((digits & 0xF) * 2 + 0x49) << 5) + vramBase), (u8 *)(vramBase + 0x72C0), 0x20);
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)((u8 *)((((digits & 0xF) * 2 + 0x4A) << 5) + vramBase), (u8 *)(vramBase + 0x7340), 0x20);
        digits >>= 4;
        if (digits != 0)
        {
            MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)((u8 *)((((digits & 0xF) * 2 + 0x49) << 5) + vramBase), (u8 *)(vramBase + 0x74A0), 0x20);
            MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)((u8 *)((((digits & 0xF) * 2 + 0x4A) << 5) + vramBase), (u8 *)(vramBase + 0x7520), 0x20);
        }
        owner->state = state_build_hero_sprites;
    }
}
/* Battle state that builds the hero's orbiting sprites: copies the picture for the hero (the party's
 * or a non-party one) into the map source, spawns the orbit root (0x7003) at the point of gWorld->obj24C,
 * and links 12 sprite nodes to it, the others spaced evenly on a circle 0x30 pixels out. Then it
 * hands over to state_orbit_sprites. */
void state_build_hero_sprites(struct Owner *owner)
{
    struct OrbitRoot *orbit;
    struct OrbitLink *orbitLink;
    struct OrbitNode *node;
    s8 *flags;
    s32 i;
    u32 angle;
    s32 x;
    s32 y;

    if ((s16)((struct Sprite *)gWorld->digitObj)->unk10 > 0)
    {
        return;
    }
    if (((struct CurObj *)owner->fig)->notPartyIndex == -1)
    {
        copy_map_rect_add(gWorld->slot4, 1, 8, 4, 0xE, 0xD,
                          (u16 *)(*(u32 *)(((u32)gGlyphIndexTable[0x24] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8000);
    }
    else
    {
        copy_map_rect_add(gWorld->slot4, 1, 8, 4, 0xE, 0xD,
                          (u16 *)(*(u32 *)(((u32)gGlyphIndexTable[0x25] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8000);
    }
    x = (s16)obj_last_x((struct MapObj *)(struct Obj *)gWorld->focus24C) + 0x78;
    y = (s16)obj_last_y((struct MapObj *)(struct Obj *)gWorld->focus24C) + 0xA0;
    orbit = (struct OrbitRoot *)obj_spawn(0, 0x7003, x, y, 0x50, 0, 1);
    sprite_set_action((struct SpriteObj *)orbit, 2, 0, 0);
    flags = (s8 *)&orbit->sprite->unk1F;
    *flags &= ~0x03;
    flags = (s8 *)&orbit->sprite->unk1F;
    *flags &= ~0x0C;
    flags = (s8 *)&orbit->sprite->unk1F;
    *flags &= ~0x30;
    orbit->sprite->unk1F &= 0x3F;
    orbit->scale = 0x30;
    orbit->head.x += (gCosineTable[0] / 0x40) * orbit->scale;
    orbit->head.y += (gSineTable[0] / 0x40) * orbit->scale;
    orbitLink = (struct OrbitLink *)sprite_node_take();
    orbit->link = orbitLink;
    orbitLink->sprite = orbit->sprite;
    orbitLink->slot = &orbit->head;
    for (i = 1; i < 12; i++)
    {
        angle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(i << 8, 0xC);
        node = (struct OrbitNode *)sprite_node_alloc(orbit->posX + (gCosineTable[angle & 0xFF] / 0x40) * orbit->scale, orbit->posY,
                                 orbit->posH + (gSineTable[angle & 0xFF] / 0x40) * orbit->scale);
        node->next = orbit->head.next;
        orbit->head.next = node;
    }
    gWorld->spriteChain = orbit;
    owner->state = state_orbit_sprites;
    set_slot_value(0x3E, -1);
}


/* Spreads the chain's twelve nodes on a circle around the focus object; the radius grows by 6
   per call, and at 160 the chain is released and the owner waits 0x28 frames. */
void state_orbit_sprites(struct Owner *owner)
{
    struct OrbitRoot *chain;
    struct OrbitNode *node;
    s32 *scale;
    s32 i;
    u32 angle;
    s32 centerX;

    chain = (struct OrbitRoot *)gWorld->spriteChain;
    chain->scale += 6;
    for (node = &chain->head, i = 0; i < 12; i++)
    {
        angle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(i << 8, 0xC);
        scale = &chain->scale;
        centerX = ((s32)(obj_last_x((struct MapObj *)(struct Obj *)gWorld->focus24C) << 16) >> 8) + 0x7800;
        node->x = centerX + (gCosineTable[angle & 0xFF] / 0x40) * *scale;
        node->y = (gSineTable[angle & 0xFF] / 0x40) * *scale + 0x5000;
        node = node->next;
    }
    if (chain->scale > 159)
    {
        obj_release((struct PoolObj *)chain);
        gWorld->spriteChain = 0;
        owner->timer = 0x28;
        owner->state = 0;
    }
}

// Copies each hero's level, HP, BP and stats from its gParty record into its battle figure
// (an HP of 0 becomes 1), raises the pending flag 0x10 and moves on to state_menu_open_wait.
void state_apply_hero_stats(struct Owner *owner)
{
    u8 *recordEnd;
    struct PartyMember *member;
    struct Obj *fig;
    u16 hp;
    u16 partyHp;

    // The figure keeps ~index, so -notPartyIndex records in is the end of the hero's record.
    fig = (struct Obj *)gWorld->fig[0];
    recordEnd = gParty - ((struct CurObj *)fig)->notPartyIndex * 0x3C;
    member = (struct PartyMember *)(recordEnd - 0x3C);
    ((struct MsBits *)&fig->unk7E)->mode = 1;
    fig->level = ((struct PartyMember *)recordEnd)[-1].level;
    partyHp = member->hp;
    hp = 1;
    if (partyHp != 0)
    {
        hp = partyHp;
    }
    fig->hp = hp;
    fig->maxHp = member->hpMax;
    fig->unk106 = member->stat20;
    fig->unk102 = member->unk1C;
    fig->unk104 = member->unk24;
    fig->unk108 = member->stat28;
    fig->bp = member->bp;
    fig->maxBp = member->bpMax;
    fig->unk12B = ((struct PartyMember *)recordEnd)[-1].unk35 + 1;
    fig->unk12C = ((struct PartyMember *)recordEnd)[-1].unk37 + 1;
    fig->unk12D = ((struct PartyMember *)recordEnd)[-1].unk38 + 1;

    fig = (struct Obj *)gWorld->fig[1];
    if (fig != 0)
    {
        recordEnd = gParty - ((struct CurObj *)fig)->notPartyIndex * 0x3C;
        member = (struct PartyMember *)(recordEnd - 0x3C);
        ((struct MsBits *)&fig->unk7E)->mode = 1;
        fig->level = ((struct PartyMember *)recordEnd)[-1].level;
        partyHp = member->hp;
        hp = 1;
        if (partyHp != 0)
        {
            hp = partyHp;
        }
        fig->hp = hp;
        fig->maxHp = member->hpMax;
        fig->unk106 = member->stat20;
        fig->unk102 = member->unk1C;
        fig->unk104 = member->unk24;
        fig->unk108 = member->stat28;
        fig->bp = member->bp;
        fig->maxBp = member->bpMax;
        fig->unk12B = ((struct PartyMember *)recordEnd)[-1].unk35 + 1;
        fig->unk12C = ((struct PartyMember *)recordEnd)[-1].unk37 + 1;
        fig->unk12D = ((struct PartyMember *)recordEnd)[-1].unk38 + 1;
    }
    set_cur_flags_pending(0x10);
    owner->timer = 1;
    owner->state = state_menu_open_wait;
}

// Waits out owner->timer, then for flag 2 of gWorld->flags2BF.byte with the menu no longer running. Then
// it either opens the menu (gWorld->unk4 is 0 and figMode2C0 bit 0x20 is clear) or, unless flag 0x20
// is set, copies each hero figure's HP and BP back into its gParty record (an HP of 0 becomes 1),
// turns the serial link off and ends the task. The counterpart of state_apply_hero_stats.
void state_menu_open_wait(struct Owner *owner)
{
    s32 partyIndex;
    struct PartyMember *member;

    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if ((gWorld->flags2BF.byte & 2) != 0 && sub_obj_running(gWorld->menu248) == 0)
    {
        if (gWorld->unk4 == 0 && (gWorld->figMode2C0.byte & 0x20) == 0)
        {
            menu_open_setup();
            return;
        }
        if ((gWorld->flags2BF.byte & 0x20) == 0)
        {
            slot_reset(1);
            partyIndex = ~((struct CurObj *)((struct Obj *)gWorld->fig[0]))->notPartyIndex;
            member = (struct PartyMember *)(gParty + partyIndex * 0x3C);
            member->hp = ((struct Obj *)gWorld->slots[partyIndex + 6])->hp;
            member->bp = ((struct Obj *)gWorld->slots[partyIndex + 6])->bp;
            if (member->hp == 0)
            {
                member->hp = 1;
            }
            if ((struct Obj *)gWorld->fig[1] != 0)
            {
                partyIndex = ~((struct CurObj *)((struct Obj *)gWorld->fig[1]))->notPartyIndex;
                member = (struct PartyMember *)(gParty + partyIndex * 0x3C);
                member->hp = ((struct Obj *)gWorld->slots[partyIndex + 6])->hp;
                member->bp = ((struct Obj *)gWorld->slots[partyIndex + 6])->bp;
                if (member->hp == 0)
                {
                    member->hp = 1;
                }
            }
            serial_link_disable();
            owner->state = 0;
        }
    }
}

/* Loads the three texts next_text_id cycles through (unk398) from entry `entry` of
 * gHeroEntryTextTable in the current language (0 where the entry has none), restarting the
 * cycle (state3A4) first when unk290 is set. */
void set_text_ptrs(u32 entry)
{
    if (((struct WorldView *)gWorld)->unk290 != 0)
    {
        gWorld->state3A4 = 0;
    }
    gWorld->unk398[0] = gHeroEntryTextTable[entry][0] != NULL ? gHeroEntryTextTable[entry][0][gSys.lang] : 0;
    gWorld->unk398[1] = gHeroEntryTextTable[entry][1] != NULL ? gHeroEntryTextTable[entry][1][gSys.lang] : 0;
    gWorld->unk398[2] = gHeroEntryTextTable[entry][2] != NULL ? gHeroEntryTextTable[entry][2][gSys.lang] : 0;
}

/* Returns the next non-zero text of the three set_text_ptrs loaded, cycling state3A4 through
 * 0, 1, 2. The second text is a table of 8 texts per hero: it is resolved with unk3A5, taking
 * hero 1's half when the current object is party member 1 (notPartyIndex ~1), and is first swapped
 * for gLangTextB when it is gLangTextA and unk33E is at most 1. */
u32 next_text_id(void)
{
    u32 text;
    u8 index;

    do
    {
        index = gWorld->state3A4;
        text = gWorld->unk398[index];
        if (index == 2)
        {
            gWorld->state3A4 = 0;
        }
        else
        {
            gWorld->state3A4 = index + 1;
        }
    } while (text == 0);

    /* the text just taken was the second one */
    if (gWorld->state3A4 == 2)
    {
        if (gWorld->cursorB33E <= 1)
        {
            if (text == gLangTextA[gSys.lang])
            {
                text = gLangTextB[gSys.lang];
            }
        }
        if (((struct CurObj *)gWorld->active)->notPartyIndex == ~1)
        {
            text = ((u32 *)text)[gWorld->unk3A5 + 8];
        }
        else
        {
            text = ((u32 *)text)[gWorld->unk3A5];
        }
    }
    return text;
}

/* Returns 1 when the battle is idle, so a state may go on: gWorld->unk40 and unk44 are clear and
   none of the 8 slot objects has unk111 bit 0 or any of unk7E bits 3-5 set. If flags0B bit 1 is
   set, it clears it and returns 0, so the caller waits one more frame. Returns 0 otherwise. */
u8 world_list_idle(void)
{
    struct Obj **slot;
    s32 flags;
    s32 mask;
    s32 i;

    if (gWorld->unk40 != 0)
    {
        return 0;
    }
    if (gWorld->unk44 != 0)
    {
        return 0;
    }
    flags = gWorld->flags0B.byte;
    if (flags & 2)
    {
        mask = ~2;
        mask &= flags;
        gWorld->flags0B.byte = mask;
        return 0;
    }
    /* the slot table, four slots per pass */
    i = 0;
    slot = &((struct WorldView *)gWorld)->list58[0];
    for (; i < 8; i += 4)
    {
        if (slot[0]->unk111 & 1)
        {
            return 0;
        }
        if (slot[0]->unk7E & 0x38)
        {
            return 0;
        }
        if (slot[1]->unk111 & 1)
        {
            return 0;
        }
        if (slot[1]->unk7E & 0x38)
        {
            return 0;
        }
        if (slot[2]->unk111 & 1)
        {
            return 0;
        }
        if (slot[2]->unk7E & 0x38)
        {
            return 0;
        }
        if (slot[3]->unk111 & 1)
        {
            return 0;
        }
        if (slot[3]->unk7E & 0x38)
        {
            return 0;
        }
        slot += 4;
    }
    return 1;
}

/* Adds amount to the status icon `icon` (values capped at 9). The icons are kept sorted; a new
 * icon goes in at its sorted place if there are fewer than 4 of them. */
void symbol_add(s32 icon, s32 amount)
{
    s32 i;
    s32 j;

    for (i = 0; i < gWorld->status.bits.count; i++)
    {
        if (((struct Work *)gWorkBuf)->statusIcons[i] > icon)
        {
            break;
        }
        if (((struct Work *)gWorkBuf)->statusIcons[i] == icon)
        {
            ((struct Work *)gWorkBuf)->statusValue[i] += amount;
            if (((struct Work *)gWorkBuf)->statusValue[i] > 9)
            {
                ((struct Work *)gWorkBuf)->statusValue[i] = 9;
            }
            return;
        }
    }
    if (gWorld->status.bits.count > 3)
    {
        return;
    }
    for (j = gWorld->status.bits.count; j > i; j--)
    {
        ((struct Work *)gWorkBuf)->statusValue[j] = ((struct Work *)gWorkBuf)->statusValue[j - 1];
        ((struct Work *)gWorkBuf)->statusIcons[j] = ((struct Work *)gWorkBuf)->statusIcons[j - 1];
    }
    ((struct Work *)gWorkBuf)->statusValue[j] = amount;
    ((struct Work *)gWorkBuf)->statusIcons[j] = icon;
    gWorld->status.bits.count++;
}

extern const u8 gRowTable[];
extern u8 gItemTable[];
void oam_add_status_icons(void)
{
    struct Sys *sys;
    struct Sys *sys2;
    u16 *dst;
    s32 i;
    s32 count;
    u32 icon;

    sys = &gSys;
    dst = sys->oamCur;
    count = gWorld->status.bits.count;
    for (i = 0, sys2 = &gSys; i < count; i++)
    {
        switch (((struct Work *)gWorkBuf)->statusIcons[i] >> 7)
        {
        case 1:
            icon = 0xC;
            break;
        case 2:
            icon = ((const struct RowEntry *)gRowTable)[((struct Work *)gWorkBuf)->statusIcons[i] & 0x7F].icon + 0xC;
            break;
        case 3:
            icon = (((struct Work *)gWorkBuf)->statusIcons[i] & 0x7F) + 8;
            break;
        case 4:
            icon = ((struct ItemEntry *)gItemTable)[((struct Work *)gWorkBuf)->statusIcons[i] & 0x7F].icon;
            break;
        }
        *dst++ = (i * 11 + 0x32) & 0xFF;
        *dst++ = 0x77;
        *dst = (icon + 0xA8) | (((icon == 5 || icon == 7 || icon == 8 || icon == 9) + 0xB) << 12);
        dst += 2;
    }
    sys2->oamCur = dst;
}

/* Marker sequence, first step: once the timer runs out and no state is busy, hero hero33F takes
 * action 0 (sprite 0x2067 or 0x2038), a new marker sprite 0x8004 appears at that hero's aim point
 * (animation mode 1), and its sound (0xFD or 0xEF) plays. After gClaimKindTable[3] frames
 * state_marker_reset follows. */
void state_marker_show(struct Owner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else if (!(u8)is_state_busy())
    {
        struct Obj *hero = (struct Obj *)gWorld->slots[gWorld->hero33F + 6];
        /* the hero's body, at Obj + 8 */
        struct Pos38 *pose = (struct Pos38 *)((u8 *)hero + 8);
        struct Sprite *marker;
        s32 x;
        s32 y;
        s32 groundY;
        s32 flags;
        s32 mask;

        sprite_set_action((struct SpriteObj *)((u8 *)hero + 8), 0, gWorld->hero33F ? 0x2067 : 0x2038, 0);
        marker = (struct Sprite *)spawn_obj_by_id(0x8004, 3, 2, 0);
        owner->sprite = marker;
        sprite_entry_update((struct SpriteEnt *)marker);
        /* positions are in 1/256 pixels; the screen y is y - z */
        x = pose->x;
        if (x < 0)
        {
            x += 0xFF;
        }
        marker->x = x >> 8;
        groundY = pose->y - pose->z;
        if (groundY < 0)
        {
            groundY += 0xFF;
        }
        y = groundY >> 8;
        marker->y = hero->unkCC + y - hero->unkCD;
        /* MsBits mode (bits 1-2) = 1 */
        flags = marker->flags;
        mask = ~6;
        mask &= flags;
        mask |= 2;
        marker->flags = mask;
        owner->timer = gClaimKindTable[3];
        owner->state = state_marker_reset;
        set_slot_value(gWorld->hero33F ? 0xFD : 0xEF, -1);
    }
}

/* Marker state: counts owner->timer down one frame at a time. At zero it detaches the sprite and plays the
   hero's marker action (1 with 0x204E when hero340 is set, else 4 with 0x2001), restarts the timer at 16
   frames and switches to state_marker_place_hero. */
void state_marker_reset(struct Owner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        obj_detach_active(owner->sprite);
        sprite_set_action((struct SpriteObj *)((u8 *)((struct Obj *)gWorld->slots[gWorld->hero340 + 6]) + 8),
                          gWorld->hero340 ? 1 : 4, gWorld->hero340 ? 0x204E : 0x2001, 0);
        owner->timer = 0x10;
        owner->state = state_marker_place_hero;
        owner->state(owner);
    }
}

/* Marker sequence: once the timer runs out, restarts the marker sprite on animation 1 and places it
 * at hero hero340's aim point (animation mode 1). Plays sound 0x29, then
 * state_marker_reset_then_text follows after gClaimKindTable[1] frames. */
void state_marker_place_hero(struct Owner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct Obj *hero = (struct Obj *)gWorld->slots[gWorld->hero340 + 6];
        /* the hero's body, at Obj + 8 */
        struct Pos38 *pose = (struct Pos38 *)((u8 *)hero + 8);
        struct Sprite *marker = owner->sprite;
        s32 x;
        s32 y;
        s32 flags;
        s32 mask;

        /* signedTimer is 0 here */
        obj_load_record((struct RecObj *)marker, 1, -1, (void (*)(void *, s32))0, signedTimer);
        sprite_entry_update((struct SpriteEnt *)marker);
        /* positions are in 1/256 pixels; the screen y is y - z */
        x = pose->x;
        if (x < 0)
        {
            x += 0xFF;
        }
        marker->x = x >> 8;
        y = pose->y - pose->z;
        if (y < 0)
        {
            y += 0xFF;
        }
        y >>= 8;
        marker->y = hero->unkCC + y - hero->unkCD;
        /* MsBits mode (bits 1-2) = 1 */
        flags = marker->flags;
        mask = ~6;
        mask &= flags;
        mask |= 2;
        marker->flags = mask;
        owner->timer = gClaimKindTable[1];
        owner->state = state_marker_reset_then_text;
        set_slot_value(0x29, -1);
    }
}

/* Marker sequence: once the timer runs out, plays action 1 on hero hero33F's body and turns the
   marker sprite into the text graphic for the current language (anim 6), placed at the hero's
   aim point. Plays sound 0x155 and goes straight on to state_marker_reset_then_anim with a
   0x40-frame timer. */
void state_marker_text_place(struct Owner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        /* the hero's body, at Obj + 8 */
        struct Owner *body = (struct Owner *)((u8 *)((struct Obj *)gWorld->slots[gWorld->hero33F + 6]) + 8);
        struct Sprite *marker = owner->sprite;
        s32 keep;
        s32 x;
        s32 y;

        sprite_set_action((struct SpriteObj *)body, 1, 0, 0);
        ((struct MsBits *)&body->sprite->flags)->mode = 1;
        switch (gSys.lang)
        {
        case 0:
            obj_setup_load((struct SpriteObj *)marker, 0x2088);
            break;
        case 1:
            obj_setup_load((struct SpriteObj *)marker, 0x20A2);
            break;
        case 2:
            obj_setup_load((struct SpriteObj *)marker, 0x209E);
            break;
        case 3:
            obj_setup_load((struct SpriteObj *)marker, 0x209A);
            break;
        case 4:
            obj_setup_load((struct SpriteObj *)marker, 0x20A6);
            break;
        }
        keep = -1;
        obj_load_record((struct RecObj *)marker, 6, keep, (void (*)(void *, s32))0, 0);
        sprite_entry_update((struct SpriteEnt *)marker);
        x = ((struct Pos38 *)body)->x;
        if (x < 0)
        {
            x += 0xFF;
        }
        marker->x = x >> 8;
        y = ((struct Pos38 *)body)->y - ((struct Pos38 *)body)->z;
        if (y < 0)
        {
            y += 0xFF;
        }
        y >>= 8;
        marker->y = ((struct PoseTail *)body)->unkC4 + y - ((struct PoseTail *)body)->unkC5;
        ((struct MsBits *)&marker->flags)->mode = 1;
        set_slot_value(0x155, keep);
        owner->timer = 0x40;
        owner->state = state_marker_reset_then_anim;
        owner->state(owner);
    }
}

/* Marker sequence: once the timer runs out, turns the marker sprite back into graphic 0x8004
 * (animation 0) and places it at hero hero340's aim point (animation mode 1). Plays sound 0x28,
 * then state_hero_anim_notify follows after gClaimKindTable[0] frames. */
void state_marker_gfx_place(struct Owner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct Obj *hero = (struct Obj *)gWorld->slots[gWorld->hero340 + 6];
        /* the hero's body, at Obj + 8 */
        struct Pos38 *pose = (struct Pos38 *)((u8 *)hero + 8);
        struct Sprite *marker = owner->sprite;
        s32 x;
        s32 y;
        s32 flags;
        s32 mask;

        obj_setup_load((struct SpriteObj *)marker, 0x8004);
        /* signedTimer is 0 here */
        obj_load_record((struct RecObj *)marker, 0, -1, (void (*)(void *, s32))0, signedTimer);
        sprite_entry_update((struct SpriteEnt *)marker);
        /* positions are in 1/256 pixels; the screen y is y - z */
        x = pose->x;
        if (x < 0)
        {
            x += 0xFF;
        }
        marker->x = x >> 8;
        y = pose->y - pose->z;
        if (y < 0)
        {
            y += 0xFF;
        }
        y >>= 8;
        marker->y = hero->unkCC + y - hero->unkCD;
        /* MsBits mode (bits 1-2) = 1 */
        flags = marker->flags;
        mask = ~6;
        mask &= flags;
        mask |= 2;
        marker->flags = mask;
        owner->timer = gClaimKindTable[0];
        owner->state = state_hero_anim_notify;
        set_slot_value(0x28, -1);
    }
}

/* Hero animation wait: counts owner->timer down to 0. Then it releases the owner's sprite,
 * sets the other hero's sprite to action 3 (0x2067 or 0x2038 by which hero is in front),
 * makes that sprite's flags 1-2 read as just bit 1, moves the owner to
 * state_hero_anim_when_active, and plays the hero's sound slot (0x102 or 0xE9). */
void state_hero_anim_notify(struct Owner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct Owner *hero;
        s32 spriteFlags;
        s32 newFlags;

        obj_release_node((struct SpriteObj *)owner->sprite);
        hero = (struct Owner *)((u8 *)((struct Obj *)gWorld->slots[gWorld->hero340 + 6]) + 8);
        sprite_set_action((struct SpriteObj *)hero, 3, gWorld->hero340 ? 0x2067 : 0x2038, 0);
        spriteFlags = hero->sprite->flags;
        newFlags = ~6;
        newFlags &= spriteFlags;
        newFlags |= 2;
        hero->sprite->flags = newFlags;
        owner->state = state_hero_anim_when_active;
        set_slot_value(gWorld->hero340 ? 0x102 : 0xE9, -1);
    }
}

/* Marker sequence, after state_hero_anim_notify: once hero hero340's action 3 has finished (sprite flag 8),
 * that hero goes back to its standing action (action 4, sprite 0x2001 for hero A; action 1, 0x204E for
 * hero B) and hero hero33F's body takes action 3 in animation mode 1. Sound 0x53 plays and
 * state_hero_sprite_check follows. */
void state_hero_anim_when_active(struct Owner *owner)
{
    u8 heroIndex;
    struct Owner *body;

    heroIndex = gWorld->hero340;
    body = (struct Owner *)((u8 *)((struct Obj *)gWorld->slots[heroIndex + 6]) + 8);
    if ((body->sprite->flags & 8) != 0)
    {
        sprite_set_action((struct SpriteObj *)body, gWorld->hero340 ? 1 : 4, gWorld->hero340 ? 0x204E : 0x2001, 0);
        body = (struct Owner *)((u8 *)((struct Obj *)gWorld->slots[gWorld->hero33F + 6]) + 8);
        sprite_set_action((struct SpriteObj *)body, 3, 0, 0);
        ((struct MsBits *)&body->sprite->flags)->mode = 1;
        owner->state = state_hero_sprite_check;
        set_slot_value(0x53, -1);
    }
}

/* Waits out the owner's timer, then stops both heroes' animations (sprite action -1 on each hero's
   body, looked up through the hero's list slot) and clears bit 0 of flags0B. The owner then moves
   on to state_check_slots. */
void state_heroes_anim_stop(struct Owner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        s32 flags;
        s32 mask;

        sprite_set_action((struct SpriteObj *)((u8 *)((struct Obj *)gWorld->slots[gWorld->hero33F + 6]) + 8), -1, -1, 0);
        sprite_set_action((struct SpriteObj *)((u8 *)((struct Obj *)gWorld->slots[gWorld->hero340 + 6]) + 8), -1, -1, 0);
        flags = gWorld->flags0B.byte;
        mask = ~1;
        mask &= flags;
        gWorld->flags0B.byte = mask;
        owner->state = (void (*)(struct Owner *))state_check_slots;
    }
}

static inline struct Menu *menu_root(void)
{
    return gWorld->menu248;
}

/* Owner state: after owner->timer runs out and nothing else is busy, refreshes the 8 entries of
 * the menu (menu248), spawns the menu sprite 0x7009 (in the current language) above the screen at
 * x 0x78, starts display effect 4 (level 0x40) on every palette except the ones the heroes'
 * figures and the menu sprite use (their unk14 masks), sets the mark callbacks and waits 16
 * frames in state_wait_menu_clear. */
void state_menu_build(struct Owner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;
    s32 i;
    s32 entry;
    struct Sprite *menu;
    u32 heroMask;
    u32 menuMask;
    s32 objMask;
    u32 bgMask;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else if (!(u8)is_state_busy())
    {
        i = 0;
        do
        {
            menu_entry_refresh((struct MenuTable *)menu_root(), (u8)i, 0);
            entry = i + 1;
            menu_entry_refresh((struct MenuTable *)menu_root(), (u8)entry, 0);
            entry = i + 2;
            menu_entry_refresh((struct MenuTable *)menu_root(), (u8)entry, 0);
            entry = i + 3;
            menu_entry_refresh((struct MenuTable *)menu_root(), (u8)entry, 0);
            i += 4;
            if (i > 7)
            {
                break;
            }
        } while (1);

        menu = (struct Sprite *)spawn_obj_by_id(0x7009, gSys.lang, 0, 1);
        ((struct WorldView *)gWorld)->menuObj = (struct Widget *)menu;
        sprite_entry_update((struct SpriteEnt *)menu);
        menu->x = 0x78;
        menu->y = 0xFFF0; /* -16: just above the screen, state_menu_slide_in brings it down */
        menu->unk0E = 0;
        ((struct MsBits *)&menu->flags)->b4 = 1;
        bgMask = 0xFFFF;
        heroMask = ((struct Obj *)gWorld->fig[0])->link->unk14;
        menuMask = menu->unk14;
        if ((struct Obj *)gWorld->fig[1] != 0)
        {
            objMask = ~(((struct Obj *)gWorld->fig[1])->link->unk14 | heroMask | menuMask);
        }
        else
        {
            objMask = ~(heroMask | menuMask);
        }
        draw_sprite_block(4, 0, 0x40, bgMask, (u16)objMask);
        set_mark_callbacks();
        owner->timer = 0x10;
        owner->state = state_wait_menu_clear;
    }
}

/* Owner state: counts the owner's timer down, then slides the menu (placed at y -16) down 16 pixels
   a frame. Once it passes y 0x5F it is pinned at 0x60, its b4 bit is cleared and mode set to 1, the
   owner waits 0x60 frames, and it moves on to state_menu_alloc_scene (switch 0x8B is set). */
void state_menu_slide_in(struct Owner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct Sprite *menu = (struct Sprite *)gWorld->marker368;
        s32 newY;

        newY = *(u16 *)&menu->y + 0x10;
        *(u16 *)&menu->y = newY;
        if ((s16)newY > 0x5F)
        {
            menu->y = 0x60;
            ((struct MsBits *)&menu->flags)->b4 = 0;
            ((struct MsBits *)&menu->flags)->mode = 1;
            owner->timer = 0x60;
            owner->state = state_menu_alloc_scene;
            set_slot_value(0x8B, -1);
        }
    }
}

/* Owner state: once owner->timer runs out, starts a 360-frame screen wipe (shape 15) centred
 * 8 pixels above the leading hero's figure (the second one when it exists and figMode2C0 bit 2
 * is set) that calls menu_init_clear when it ends, then moves on to state_menu_clear_vram. */
void state_menu_alloc_scene(struct Owner *owner)
{
    u16 timer = owner->timer;
    s32 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct WorldView *world = (struct WorldView *)gWorld;
        u32 heroIdx;
        struct Obj *hero;
        struct Pos38 *pose;
        u8 *work;
        void *task;
        s32 screenX;
        s32 screenY;
        s32 height;
        u8 second;

        heroIdx = 0;
        if (world->fig80[1] != 0)
        {
            second = world->figMode2C0 & 4;
            heroIdx = second != 0;
        }
        hero = world->fig80[heroIdx];
        pose = (struct Pos38 *)((u8 *)hero + 8);
        work = gWorkBuf;
        screenX = pose->x;
        if (screenX < 0)
        {
            screenX += 0xFF;
        }
        screenX >>= 8;
        *(s16 *)(work + WORK_WIPE_POINT) = screenX;
        height = pose->y - pose->z;
        if (height < 0)
        {
            height += 0xFF;
        }
        screenY = height >> 8;
        screenY -= 8;
        *(s16 *)(work + WORK_WIPE_POINT + 2) = screenY;
        *(s16 *)(work + WORK_WIPE_POINT + 4) = 0xF0;
        task = heap_alloc2(0x44, 0, gSceneTable0820218c, 0);
        world->scene = (struct Scene *)spawn_kind_sprite(task, 7, (u8 *)gSceneTable0820218c, 15, 360,
                                         (u32)(gWorkBuf + WORK_WIPE_POINT), signedTimer, 0x37, (void (*)(u32))menu_init_clear);
        owner->state = state_menu_clear_vram;
    }
}
