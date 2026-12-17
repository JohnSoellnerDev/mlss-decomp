/* agbcc: -fno-builtin */
#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite_flags12.h"
#include "struct/task.h"
#include "struct/obj_flags76.h"
#include "struct/sprite_bits1_f.h"
#include "struct/figure.h"
#include "struct/level_up_buf.h"
#include "struct/display_entry.h"
#include "struct/sprite.h"
#include "battle/battle_display.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/tile_slots.h"
#include "menu/result_screen.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "struct/world.h"

extern struct World *gWorld;

extern struct Sys gSys;

struct Owner;

struct PartyHero
{
    u8 filler0[4];
    u32 exp : 24;   /* experience points */
    u32 hi4 : 8;
    u8 filler8[0x10 - 8];
    u16 c10;
    u8 filler12[0x16 - 0x12];
    u16 c16;
    u8 filler18[0x1A - 0x18];
    u16 c1A;
    u8 filler1C[0x1E - 0x1C];
    u16 c1E;
    u8 filler20[0x22 - 0x20];
    u16 c22;
    u8 filler24[0x26 - 0x24];
    u16 c26;
    u8 filler28[0x30 - 0x28];
    u8 level;
};

struct LevelRec
{
    u8 inc[6];
    u16 lo6;
    u8 hi8;
    u8 filler9[3];
};

/* A LevelRec's experience: 24 bits at byte 6. */
struct LevelExp
{
    u8 filler0[6];
    u32 exp : 24;
    u8 filler9[3];
} __attribute__((packed, aligned(2)));

struct TaskSprite
{
    u8 filler0[8];
    struct Sprite *sprite8;
};

struct Widget
{
    u16 unk0;
    u8 filler2[0x12 - 0x2];
    u16 unk12;
};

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


/* The gGlyphIndexTable entries used here (indices into gMapTable) */
struct ResultGlyphIndex
{
    u16 filler0[0x24];
    u16 resultMapA; /* result panel map when the figure's anim is -1 */
    u16 resultMapB; /* otherwise */
    u16 unk4C;
};
extern u16 gMapIndexCell; /* gMapTable index of the stat row highlight */

extern struct ResultGlyphIndex gGlyphIndexTable;
extern u32 gMapTable[]; /* offsets from its own start to the map data */

extern u8 *gParty;
extern u8 *gWorkBuf;

#define PARTY_HERO_SIZE 0x3C        /* one hero's record in gParty: Mario's at 0, Luigi's at 0x3C */
#define SPRITE_FLAG_ANIM_DONE 0x08  /* Sprite.flags: the current animation has finished */

/* gWorkBuf + LEVELUP_STATS / LEVELUP_GAINS: u16 per stat row (6), the stat after the level-up and its gain */
#define LEVELUP_STATS 0x8E1C
#define LEVELUP_GAINS 0x8E28

/* gWorkBuf + HERO_PANEL_DIGITS: the 10 bonus digits the hero panel's roulette cycles through */
#define HERO_PANEL_DIGITS 0x8E34
#define HERO_PANEL_DIGIT_COUNT 10

/* Owner->timer of the digit roulette: frame within the current digit (low 11 bits), digit index above */
#define ROULETTE_FRAME_MASK 0x7FF
#define ROULETTE_DIGIT_SHIFT 11

extern const u8 gLevelExpTable[];
struct DisplayEntry *create_display_entry(struct Owner *owner, s32 value, u32 stat, u32 c, s32 s0, s32 s1, s32 s2, s32 s3, s32 s4, s32 s5, s32 s6, s32 s7, s32 s8);
extern const u8 gStatTable[];
void *memcpy(void *dst, const void *src, unsigned long n);
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

static inline void fig_sprite_action_4(struct Figure *fig, u32 action)
{
    sprite_set_action((struct SpriteObj *)((u8 *)fig + 8), 4, action, 0);
}

static inline void fig_sprite_action_5(struct Figure *fig, u32 action)
{
    sprite_set_action((struct SpriteObj *)((u8 *)fig + 8), 5, action, 0);
}


/* The figure lands: it eases down by its acceleration until it reaches its target height, then
   snaps to the target and shows the result panel. The panel's title label depends on the game
   language, and a countdown task counts up the figure's points in BCD. The owner then moves on
   to the tally state. */
void state_figure_land(struct Owner *owner)
{
    struct Figure *fig;
    struct Sprite *widget;
    struct Task *task;
    s32 langOffset = 0x8C0;
    u32 labelId;
    u8 language;
    s32 points;

    fig = owner->fig;
    fig->stepZ += fig->jumpTime;
    fig->x += fig->dx;
    fig->posY += fig->dy;
    fig->z += (s16)fig->stepZ;
    if ((s16)fig->stepZ <= 0 && fig->targetZ >= fig->z)
    {
        fig->x = fig->targetX;
        fig->posY = fig->targetY;
        fig->z = fig->targetZ;
        if (fig != 0 && (fig->ctrl & 6) == 2)
        {
            if (fig->anim == -1)
                fig_sprite_action_4(fig, 0x2003);
            else
                fig_sprite_action_4(fig, 0x2050);
            fig->link->flags.bits.bit4 = 0;
            fig->link->flags.bits.mode = 0;
        }
        fig->link->flags.bits.mode = 1;
        widget = (struct Sprite *)spawn_obj_by_id(0x7003, fig->anim != -1, 0, 1);
        ((struct WorldView *)gWorld)->menuObj = (struct Widget *)widget;
        sprite_entry_update((struct SpriteEnt *)widget);
        widget->x = 0x78;
        widget->y = 0x1C;
        language = ((u8 *)&gSys)[langOffset];
        if (language <= 4)
        {
            switch (language)
            {
            case 0:
                labelId = 0x7004;
                break;
            case 1:
                labelId = 0x7005;
                break;
            case 2:
                labelId = 0x7006;
                break;
            case 3:
                labelId = 0x7007;
                break;
            case 4:
                labelId = 0x7008;
                break;
            }
        }
        widget = (struct Sprite *)spawn_obj_by_id((u16)labelId, 0, 0, 1);
        gWorld->obj36C = (struct Widget *)widget;
        sprite_entry_update((struct SpriteEnt *)widget);
        widget->x = 0x78;
        widget->y = 0x40;
        widget->flags.bits.bit4 = 1;
        {
            s32 raw = (s8)*(volatile u8 *)&fig->points;
            points = raw;
        }
        task = (struct Task *)list_add_task((void *)&gWorld->taskList, task_countdown_digits);
        task->unk12 = 0x78;
        if (points <= 9)
            task->unk12 = 0x74;
        task->unk14 = 0x3A;
        task->unk16 = to_bcd(points);
        task->timer = 0;
        ((struct WorldView *)gWorld)->digitObj = (struct Widget *)task;
        owner->state = state_tally_hero_stats;
    }
}

// Level-up tally for one hero, one step per frame: counts owner->timer down, then, once the hero's
// exp reaches the next threshold, raises its level, adds the gains to the six stats in the work
// buffer (capped at 999), starts the sprite park and the digit roulette, and goes to state_slide_back.
void state_tally_hero_stats(struct Owner *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        s32 partyIdx = owner->posX;
        struct PartyHero *hero = (struct PartyHero *)(gParty + partyIdx * PARTY_HERO_SIZE);
        u8 level = hero->level;
        const struct LevelRec *levelRec = (const struct LevelRec *)(gLevelExpTable + partyIdx * 0x4A4) + level;
        const struct LevelRec *prevRec = levelRec - 1;
        s32 newLevel = level;
        s32 hp = *(u16 *)(gWorkBuf + 0x8E10);
        s32 bp = *(u16 *)(gWorkBuf + 0x8E12);
        s32 pow = *(u16 *)(gWorkBuf + 0x8E14);
        s32 def = *(u16 *)(gWorkBuf + 0x8E16);
        s32 speed = *(u16 *)(gWorkBuf + 0x8E18);
        s32 stache = *(u16 *)(gWorkBuf + 0x8E1A);
        u32 threshold = ((const struct LevelExp *)prevRec)->exp;
        struct Owner *task;
        u8 *wb;

        if (threshold <= hero->exp && (newLevel == 1 || ((const struct LevelExp *)(levelRec - 2))->exp <= threshold))
        {
            prevRec = levelRec;
            newLevel++;
            hp += prevRec->inc[0];
            bp += prevRec->inc[1];
            pow += prevRec->inc[2];
            def += prevRec->inc[5];
            speed += prevRec->inc[3];
            stache += prevRec->inc[4];
            if (hp > 999)
                hp = 999;
            if (bp > 999)
                bp = 999;
            if (pow > 999)
                pow = 999;
            if (def > 999)
                def = 999;
            if (speed > 999)
                speed = 999;
            if (stache > 999)
                stache = 999;
        }
        hero->level = newLevel;
        wb = gWorkBuf;
        *(u16 *)(wb + LEVELUP_STATS) = hp;
        *(u16 *)(wb + LEVELUP_STATS + 2) = bp;
        *(u16 *)(wb + LEVELUP_STATS + 4) = pow;
        *(u16 *)(wb + LEVELUP_STATS + 6) = def;
        *(u16 *)(wb + LEVELUP_STATS + 8) = speed;
        *(u16 *)(wb + LEVELUP_STATS + 10) = stache;
        task = (struct Owner *)task_create_list_4c(state_sprite_park, gWorld->obj36C);
        task->timer = 0x46;
        if (partyIdx != 0)
            set_slot_value(0x7B, -1);
        else
            set_slot_value(0x7A, -1);
        task = (struct Owner *)task_create_list_4c(state_draw_pose_digits, 0);
        task->posX = owner->posX;
        task->fig = owner->fig;
        task->timer = 0x1E;
        owner->timer = 0x96;
        owner->state = state_slide_back;
    }
}

/* Result panel slide-out, one step per frame. While owner->timer is running it counts down; once
 * it reaches zero, the figure and the panel's three widgets move back by 3 units, the timer is
 * reset for the next step, and the owner goes to state_create_result_entries. */
void state_slide_back(struct Owner *owner)
{
    u16 remaining = owner->timer;
    s16 signedTimer = owner->timer;

    if (signedTimer > 0)
    {
        owner->timer = remaining - 1;
    }
    else
    {
        struct WorldView *world;

        owner->timer = 0x40;
        owner->fig->x += -0x300;
        world = (struct WorldView *)gWorld;
        world->menuObj->unk0 -= 3;
        world->digitObj->unk12 -= 3;
        world->obj36C->unk0 -= 3;
        owner->timer -= 3;
        owner->state = state_create_result_entries;
    }
}

extern u16 gUnk_0200001C[]; /* BG3 scroll shadow (x, y) */
/* Level-up results, the step that builds the stat list: slides the panel and its digits in while the timer runs,
 * then, once it's done, draws the result map and creates one display entry per stat (new value, gain since
 * before the level-up), and moves on to state_map_copy_and_list. */
void state_create_result_entries(struct Owner *owner)
{
    struct Figure *fig = owner->fig;
    struct WorldView *world;
    s32 overshoot;
    s32 i;
    s32 gain_x;
    s32 stat_x;
    s32 row_y;
    s32 row_y2;
    s32 width;

    fig->x += -0x300;
    world = (struct WorldView *)gWorld;
    world->menuObj->unk0 -= 3;
    world->digitObj->unk12 -= 3;
    world->obj36C->unk0 -= 3;
    gUnk_0200001C[0] += 3;
    owner->timer -= 3;
    overshoot = owner->timer - 0x18;
    if (overshoot > 0)
        return;
    if (overshoot != 0)
    {
        fig->x -= overshoot << 8;
        world->menuObj->unk0 -= overshoot;
        world->digitObj->unk12 -= overshoot;
        world->obj36C->unk0 -= overshoot;
        gUnk_0200001C[0] += overshoot;
        owner->timer -= overshoot;
    }
    owner->timer = 0;
    gUnk_0200001C[0] = 0;
    clear_map_rect(gWorld->slot4, 1, 8, 4, 0xE, 0xD);
    if (fig->anim == -1)
        copy_map_rect_add(gWorld->slot4, 1, 3, 4, 0xE, 0xD,
                          (void *)(*(u32 *)(((u32)gGlyphIndexTable.resultMapA << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8000);
    else
        copy_map_rect_add(gWorld->slot4, 1, 3, 4, 0xE, 0xD,
                          (void *)(*(u32 *)(((u32)gGlyphIndexTable.resultMapB << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8000);
    width = 0xA8;
    i = 0;
    gain_x = 0x2A;
    stat_x = 0x28;
    row_y = 0x5D;
    row_y2 = 0x20;
    for (; i < 6; i++)
    {
        ((struct WorldView *)gWorld)->entry380[i] = create_display_entry(owner,
            ((struct LevelUpBuf *)gWorkBuf)->stats[i] - ((struct LevelUpBuf *)gWorkBuf)->before.list[i],
            ((struct LevelUpBuf *)gWorkBuf)->before.list[i], 0x999,
            row_y2, row_y, row_y, 0xC, 0xC0, stat_x, width, gain_x, width);
        gain_x += 0x10;
        stat_x += 0x10;
        row_y += 0xC;
        row_y2 += 0xC;
    }
    owner->timer = 0;
    owner->state = state_map_copy_and_list;
}

/* Draws a row of seven markers from the owner's position up to its sprite, while gWorld->obj278 is
 * set (otherwise the owner's state is cleared). Each marker sits at the sprite's x - 4 (9 bits) and
 * the row's y positions are spread evenly from the owner's position; the row stops 0x12 short of
 * the sprite's y, or 0xE short when the sprite's action is 4. The markers go into the OAM buffer,
 * which the owner's cursor then moves past. */
void task_draw_sprite_row(struct Owner *owner)
{
    struct Sprite *sprite;
    u16 *oam;
    s32 x;
    s32 y;
    s32 rowLen;
    s32 i;

    if (gWorld->obj278 == NULL)
    {
        owner->state = NULL;
        return;
    }
    sprite = owner->sprite;
    x = ((s16)sprite->x - 4) & 0x1FF;
    rowLen = sprite->y - owner->posY - 0x12;
    if (sprite->anim == 4)
        rowLen = sprite->y - owner->posY - 0xE;
    oam = gSys.oamCur;
    for (i = 0; i < 7; i++)
    {
        y = owner->posY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(i * rowLen, 6);
        oam[0] = (y & 0xFF) | 0x8000;
        oam[1] = x;
        oam[2] = 0xB0A5;
        oam += 4;
    }
    gSys.oamCur = oam;
}

void state_hero_entry_timeline(struct Owner *owner)
{
    s32 i;
    u16 *cell;
    s32 layer;
    u32 row;
    u32 *map;
    u32 next;
    u16 timer;
    s16 signedTimer;

    i = 0;
    cell = &gMapIndexCell;
    layer = 5;
    row = (u32)gMapTable;
    map = gMapTable;
    for (; i < 6; i++)
    {
        if (((struct Owner *)((struct DisplayEntry *)gWorld->entry380[i])->sub)->timer == owner->timer + 1)
            copy_map_rect_add(gWorld->slot4, 0, 0xC, layer, 6, 2, (void *)(map[*cell] + row), 0x8200);
        layer += 2;
        next = row + 0x80;
        row = next;
    }
    timer = owner->timer;
    signedTimer = owner->timer;
    if (signedTimer <= 0x5B)
    {
        owner->timer = timer + 1;
        if (gSys.keys[1].pressed & 1)
        {
            owner->timer = 0x5C;
            copy_map_rect_add(gWorld->slot4, 0, 0xC, 5, 6, 0xC,
                              (void *)(*(u32 *)(((u32)gGlyphIndexTable.unk4C << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8200);
        }
    }
    else if (signedTimer == 0x5C)
    {
        sound_stop_song(0x36);
        if (gSys.keys[1].pressed & 1)
        {
            set_slot_value(0x79, -1);
            owner->timer++;
        }
    }
    else if (signedTimer <= 0xA4)
    {
        owner->timer = timer + 1;
        if (gSys.keys[1].pressed & 1)
            owner->timer = 0xA5;
    }
    else
    {
        s32 partyIdx = owner->posX;
        struct PartyHero *hero = (struct PartyHero *)(gParty + partyIdx * PARTY_HERO_SIZE);
        u8 *wb = gWorkBuf;
        struct Owner *arrows;
        struct Owner *cursor;
        struct Sprite *sprite;
        s16 rowY;
        struct Owner *task;
        struct Figure *fig;

        hero->c10 = *(u16 *)(wb + LEVELUP_STATS);
        hero->c16 = *(u16 *)(wb + LEVELUP_STATS + 2);
        hero->c1A = *(u16 *)(wb + LEVELUP_STATS + 4);
        hero->c22 = *(u16 *)(wb + LEVELUP_STATS + 6);
        hero->c1E = *(u16 *)(wb + LEVELUP_STATS + 8);
        hero->c26 = *(u16 *)(wb + LEVELUP_STATS + 10);
        arrows = (struct Owner *)obj_spawn(0, 0x401F, (s16)obj_last_x(gWorld->focus24C) + 0x104,
                           (s16)obj_last_y(gWorld->focus24C) + 0xA0, 0x84, 1, 1);
        gWorld->scrollObj37C = (struct Scroll *)arrows;
        ((struct SpriteBits1F *)arrows->sprite)->a = 0;
        ((struct SpriteBits1F *)arrows->sprite)->b = 0;
        ((struct SpriteBits1F *)arrows->sprite)->c = 0;
        ((struct SpriteBits1F *)arrows->sprite)->d = 0;
        ((struct ObjFlags76 *)arrows)->bit6 = 1;
        ((struct ObjFlags76 *)arrows)->mode = 3;
        ((struct WorldView *)gWorld)->curObj = 0;
        place_world_object(arrows->baseX / 0x100, arrows->baseY / 0x100, 0x70 - (s16)obj_last_y(gWorld->focus24C), 3, 0x7003);
        cursor = gWorld->obj278;
        rowY = 0x1C;
        sprite = cursor->sprite;
        task = (struct Owner *)list_add_task((struct TaskNode **)(&gWorld->taskList), task_draw_sprite_row);
        task->posY = rowY;
        task->sprite = sprite;
        ((struct ObjFlags76 *)arrows)->mode = 3;
        fig = owner->fig;
        sound_stop_song(0x79);
        if (fig != NULL && (fig->ctrl & 6) == 2)
        {
            if (fig->anim == -1)
                fig_sprite_action_5(fig, 0x2003);
            else
                fig_sprite_action_5(fig, 0x2050);
            fig->link->flags.bits.bit4 = 0;
            fig->link->flags.bits.mode = 0;
        }
        owner->state = state_scroll_entry_to_focus;
        set_slot_value(0x162, -1);
    }
}

/*
 * State: slides the scroll arrows and the stat row cursor in from the right, a pixel a frame, until
 * they are at screen x 0xD0. Then puts both exactly there, starts the cursor's action 4 on row 0
 * and hands over to state_obj_anim_5_when_active.
 */
void state_scroll_entry_to_focus(struct Owner *owner)
{
    struct WorldView *world = (struct WorldView *)gWorld;
    struct Scroll *arrows = world->scrollObj37C;
    struct Owner *cursor = world->obj278;
    s32 x;
    s32 screenX;
    s32 screenY;
    s32 screenZ;
    s32 stopX;

    x = arrows->pos10 - 0x100;
    arrows->pos10 = x;
    ((struct Scroll *)cursor)->pos10 = x;
    x = arrows->pos10;
    if (x < 0)
    {
        x += 0xFF;
    }
    screenX = x >> 8;
    screenY = 0;
    screenZ = 0;
    offset_three_words(world->focus24C, &screenX, &screenY, &screenZ, 0);
    if (screenX <= 0xD0)
    {
        /* the camera's x plus 0xD0, in 8.8 fixed point */
        stopX = (s32)(obj_last_x(gWorld->focus24C) << 16) >> 8;
        stopX += 0xD000;
        arrows->pos10 = stopX;
        ((struct Scroll *)cursor)->pos10 = stopX;
        sprite_set_action((struct SpriteObj *)cursor, 4, 0, 0);
        gWorld->cursor342 = 0;
        owner->state = state_obj_anim_5_when_active;
    }
}

/*
 * State: picking the stat row for the level-up bonus (gWorld->pose342, rows 0-5). Up/down (with
 * key repeat) move the cursor one row, wrapping round; the scroll arrows animate while up/down
 * are held. A confirms the row: the cursor plays action 6 and state_show_hero_panel starts the
 * bonus roulette.
 */
void state_select_pose(struct Owner *owner)
{
    struct Owner *cursor = gWorld->obj278;
    struct Scroll *arrows = (struct Scroll *)gWorld->scrollObj37C;
    s32 row = gWorld->cursor342 & 0x7F;
    struct Sys *sys;
    u16 *repeatKeys;

    /* gSys + 0x3E: keys pressed this frame, + 0x40: released, + 0x42: pressed or repeating */
    sys = &gSys;
    repeatKeys = (u16 *)&sys->keys[1].fired;
    if (*repeatKeys & DPAD_UP)
    {
        set_slot_value(0x5F, -1);
        row--;
    }
    if (*repeatKeys & DPAD_DOWN)
    {
        set_slot_value(0x5F, -1);
        row++;
    }
    if (row < 0)
    {
        s32 x;
        s32 y;

        row = 5;
        x = cursor->baseX / 0x100;
        y = cursor->baseY / 0x100;
        set_marker_position(x, y, 0x20 - (s16)obj_last_y(gWorld->focus24C));
    }
    if (row > 5)
    {
        s32 x;
        s32 y;

        row = 0;
        x = cursor->baseX / 0x100;
        y = cursor->baseY / 0x100;
        set_marker_position(x, y, 0x70 - (s16)obj_last_y(gWorld->focus24C));
    }
    if (row != gWorld->cursor342)
    {
        s32 z;
        s32 x;
        s32 y;
        s32 cameraY;
        s32 rowY;

        /* the cursor slides to the new row, 16 pixels per row from y 0x30 */
        gWorld->cursor342 = row;
        cameraY = (s16)obj_last_y(gWorld->focus24C);
        rowY = row << 4;
        rowY += 0x30;
        z = 0xA0 - (cameraY + rowY);
        x = cursor->baseX / 0x100;
        y = cursor->baseY / 0x100;
        place_world_object(x, y, z, 5, 0x7001);
    }
    if (gSys.keys[1].pressed & DPAD_UP)
        sprite_set_action((struct SpriteObj *)arrows, 1, 0, 0);
    else if (gSys.keys[1].pressed & DPAD_DOWN)
        sprite_set_action((struct SpriteObj *)arrows, 2, 0, 0);
    else if (gSys.keys[1].released & (DPAD_UP | DPAD_DOWN))
        sprite_set_action((struct SpriteObj *)arrows, 0, 0, 0);
    if (gSys.keys[1].pressed & A_BUTTON)
    {
        if (arrows->sprite8->anim != 0)
            sprite_set_action((struct SpriteObj *)arrows, 0, 0, 0);
        sprite_set_action((struct SpriteObj *)cursor, 6, 0, 0);
        set_slot_value(0x60, -1);
        owner->state = state_show_hero_panel;
    }
}

struct HeroPanelStack
{
    s32 table[4][20]; /* [tier][pick * 5 + i] */
    s32 stats[3];
    s32 ctx;
    s32 valueA;
    s32 scale;
    double fRow;
    double fScale;
};

static inline u32 panel_digit_store(u8 *cell, s32 word, s32 scale, s32 ctx)
{
    s32 value = scale * word;
    s32 limit;
    u32 changed = 0;

    if (value < 0)
        value += 0x3FF;
    *cell = (value >> 10) + 1;
    limit = ctx / 10 + 3;
    if ((s32)*cell > limit || *cell > 5)
    {
        changed = 1;
        if ((s32)*cell > limit)
            *cell = limit;
        if (*cell > 5)
            *cell = 5;
    }
    return changed;
}

void hero_panel_digits(u8 *digits, u32 heroCtx, u8 *tblA, u8 *tblB, u32 pose, s32 hero)
{
    s32 table[4][20];
    s32 stats[3];
    s32 valueA;
    s32 scale;
    double fRow;
    double fScale;
    s32 row;
    s32 classScale;
    s32 adjusted;
    s32 acc;
    s32 j;
    s32 quotient;
    s32 pick;
    s32 prev;
    s32 i;
    s32 limit;
    s32 *st;

    valueA = ((u16 *)tblA)[pose];
    row = ((u16 *)tblB)[pose];
    adjusted = 0;
    memcpy(table, gStatTable, sizeof(table));

    if (hero == 0)
    {
        switch (pose)
        {
        case 0:
            classScale = 0x14C;
            scale = 0x133;
            break;
        case 1:
            classScale = scale = 0x133;
            break;
        case 2:
            classScale = scale = 0x133;
            break;
        case 3:
            classScale = scale = 0x133;
            break;
        case 4:
            classScale = scale = 0x133;
            break;
        case 5:
            classScale = scale = 0x14C;
            break;
        }
    }
    else
    {
        switch (pose)
        {
        case 0:
            classScale = 0x119;
            scale = 0x133;
            break;
        case 1:
            classScale = scale = 0x133;
            break;
        case 2:
            classScale = scale = 0x133;
            break;
        case 3:
            classScale = scale = 0x119;
            break;
        case 4:
            classScale = scale = 0x133;
            break;
        case 5:
            classScale = scale = 0x14C;
            break;
        }
    }

    st = stats;
    fRow = (double)row;
    acc = (s32)(fRow * 0.75 * 256.0);
    fScale = (double)(classScale * ((s32)heroCtx + row));
    st[0] = acc + (s32)(fScale * 0.25);
    st[1] = (s32)(fRow * 0.5 * 256.0) + (s32)(fScale * 0.5);
    st[2] = (s32)(fRow * 0.25 * 256.0) + (s32)(fScale * 0.75);

    for (j = 0; j < 3; j++)
    {
        if ((valueA << 8) < stats[j])
            break;
    }

    quotient = (s32)(heroCtx << 8) / 5;
    if (quotient <= 0xFF)
        quotient = 0x100;
    scale = (scale * quotient) / 256;
    if (j == 1)
        scale = (((scale - 0x100) * 2) / 3) + 0x100;
    if (j == 2)
        scale = ((scale - 0x100) / 3) + 0x100;
    if (j == 3)
        scale = 0x100;

    pick = rand_below(4, mt19937_next()) * 5;
    for (i = 0; i < 5; i++)
    {
        digits[i] = (table[j][pick + i] * scale) / 1024 + 1;
        if (digits[i] > (s32)heroCtx / 10 + 3 || digits[i] > 5)
        {
            adjusted++;
            if (digits[i] > (s32)heroCtx / 10 + 3)
                digits[i] = (s32)heroCtx / 10 + 3;
            if (digits[i] > 5)
                digits[i] = 5;
        }
    }

    prev = pick;
    pick = rand_below(4, mt19937_next()) * 5;
    if (prev == pick)
        pick = rand_below(4, mt19937_next()) * 5;
    for (i = 0; i < 5; i++)
    {
        digits[5 + i] = (table[j][pick + i] * scale) / 1024 + 1;
        if (digits[5 + i] > (s32)heroCtx / 10 + 3 || digits[5 + i] > 5)
        {
            adjusted++;
            if (digits[5 + i] > (s32)heroCtx / 10 + 3)
                digits[5 + i] = (s32)heroCtx / 10 + 3;
            if (digits[5 + i] > 5)
                digits[5 + i] = 5;
        }
    }

    if (adjusted > 3)
    {
        adjusted /= 2;
        if (adjusted > 0)
        {
            limit = (s32)heroCtx / 10 + 3;
            do
            {
                j = 0;
                do
                {
                    j++;
                    i = rand_below(10, mt19937_next());
                    if (digits[i] == 5 || digits[i] == limit)
                    {
                        digits[i] /= 2;
                        j = 100;
                    }
                } while (j <= 31);
                adjusted--;
            } while (adjusted > 0);
        }
    }
}

/*
 * Level-up state: once the stat cursor's confirm animation has finished, rolls the 10 bonus digits
 * for the chosen stat row (from the hero's level and that row's new stat and gain), plays the
 * cursor's action 7, starts the roulette sound 0x123 and lets state_digit_input_wait spin the
 * roulette.
 */
void state_show_hero_panel(struct Owner *owner)
{
    struct WorldView *world = (struct WorldView *)gWorld;
    struct Owner *cursor = world->obj278;

    if (cursor->sprite->flags.byte & SPRITE_FLAG_ANIM_DONE)
    {
        s32 heroIdx = owner->posX;
        struct PartyHero *hero = (struct PartyHero *)(gParty + heroIdx * PARTY_HERO_SIZE);
        u8 *workBuf = gWorkBuf;
        u8 *bonusDigits = workBuf + HERO_PANEL_DIGITS;
        u8 level = hero->level;

        hero_panel_digits(bonusDigits, level, workBuf + LEVELUP_STATS, workBuf + LEVELUP_GAINS,
                          world->pose342, heroIdx);
        sprite_set_action((struct SpriteObj *)cursor, 7, 0, 0);
        owner->timer = 0;
        owner->state = state_digit_input_wait;
        set_slot_value(0x123, -1);
    }
}

/*
 * One frame of the hero panel's bonus roulette: each of the 10 digits stays for
 * framesPerDigit frames while it rolls in over the previous one. owner->timer packs
 * the frame and the digit index; owner->index holds the current digit as BCD.
 * Returns the new packed timer.
 */
u32 draw_digit_cycle(struct Owner *owner, s32 framesPerDigit)
{
    u32 frame;
    s32 digit;
    u32 prevBcd;
    u32 angle;
    u32 rowY;
    u8 *digits;

    frame = owner->timer & ROULETTE_FRAME_MASK;
    digit = owner->timer >> ROULETTE_DIGIT_SHIFT;
    if (frame == 0)
    {
        digit++;
        if (digit == HERO_PANEL_DIGIT_COUNT)
        {
            digit = 0;
        }
        digits = gWorkBuf + HERO_PANEL_DIGITS;
        owner->index = to_bcd(digits[digit]);
    }
    frame++;
    if (frame == framesPerDigit)
    {
        frame = 0;
    }
    if (digit != 0)
    {
        prevBcd = to_bcd(*(gWorkBuf + digit + (HERO_PANEL_DIGITS - 1)));
    }
    else
    {
        prevBcd = to_bcd(*(gWorkBuf + (HERO_PANEL_DIGITS + HERO_PANEL_DIGIT_COUNT - 1)));
    }
    rowY = gWorld->cursor342 * 0x10 + 0x28;
    /* roll progress: 0..63 is a quarter turn of the sine table */
    angle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(frame << 6, framesPerDigit);
    draw_number_rotated(owner->index, prevBcd, number_right_edge(owner->index, 0xB8), rowY, angle);
    return frame | digit << ROULETTE_DIGIT_SHIFT;
}

/* Digit input: the digit keeps spinning (draw_digit_cycle). A locks it in and moves on to the
   next column (state_fx_step_counter); B sets the stat row cursor's action and hands over to
   state_obj_anim_5_when_active. */
void state_digit_input_wait(struct Owner *owner)
{
    struct Owner *cursor;

    owner->timer = draw_digit_cycle(owner, 3);
    cursor = gWorld->obj278;
    if (gSys.keys[1].pressed & A_BUTTON)
    {
        owner->posY = 1;
        set_slot_value(0x60, -1);
        owner->state = state_fx_step_counter;
    }
    else if (gSys.keys[1].pressed & B_BUTTON)
    {
        sprite_set_action((struct SpriteObj *)cursor, 6, 0, 0xB);
        cursor->sprite->animSpeed = 0xF0;
        set_slot_value(0x61, -1);
        owner->state = state_obj_anim_5_when_active;
        sound_stop_song(0x123);
    }
}

/* Draws the owner's value as digits in its row, one frame at a time. After 10 frames it spawns the
 * sprite that goes next to the digits, stops the song and moves to the free-draw state. */
void state_draw_value_step(struct Owner *owner)
{
    s32 rowY = ((gWorld->cursor342 << 1) + 5) << 3;
    s32 value = owner->index;
    s32 rightEdge = number_right_edge(value, 0xB8);
    struct Sprite *sprite;

    draw_digits_c0_p11(value, rightEdge, rowY, 0);
    owner->timer++;
    if (owner->timer > 9)
    {
        sprite = (struct Sprite *)spawn_obj_by_id(0x7003, 8, 0, 1);
        sprite_entry_update((struct SpriteEnt *)sprite);
        sprite->x = 0xB8;
        sprite->y = rowY + 0xA;
        sprite->unkE = 0;
        owner->sprite = sprite;
        owner->timer = 0;
        owner->state = state_pose_draw_free;
        sound_stop_song(0x123);
    }
}

/* Owner state for the level-up bonus: draws the points waiting in owner->index (BCD) beside
 * the stat row picked in gWorld->pose342. After ten frames it converts them to decimal, shows
 * them as a display entry next to that row, adds them to the hero's stat (capped at 999) and
 * moves on to state_entry_countdown. */
void state_add_points_to_hero(struct Owner *owner)
{
    u8 statRow = gWorld->cursor342;
    s32 statRowX2 = statRow << 1;
    s32 rowSlot = (statRowX2 + 5) << 3;
    s32 points = owner->index;
    s32 rightEdge = number_right_edge(points, 0xB8);
    s32 timer;

    draw_digits_c0_p11(points, rightEdge, rowSlot, 0);
    timer = (u16)owner->timer + 1;
    owner->timer = timer;
    if ((s16)timer > 9)
    {
        u16 bcd = owner->index;
        struct DisplayEntry *entry;
        struct PartyHero *hero;
        u16 statValue;
        u8 *stats;
        s32 decimal;

        owner->index = (bcd & 0xF) + ((s16)bcd >> 4) * 10;
        ((struct DisplayEntry *)gWorld->entry380[statRow])->state = 0;
        decimal = owner->index;
        stats = (u8 *)gWorkBuf + LEVELUP_STATS;
        statValue = *(u16 *)(stats + statRowX2);
        entry = create_display_entry(owner, decimal, statValue, 0x999, 0, 0, 0x20, 0xC,
                                     (owner->index <= 9) ? 0xBC : 0xC0, rowSlot, 0xA8,
                                     (statRow << 4) + 0x2A, 0xA8);
        ((struct WorldView *)gWorld)->entry380[statRow] = entry;
        hero = (struct PartyHero *)(gParty + owner->posX * PARTY_HERO_SIZE);
        switch (gWorld->cursor342)
        {
        case 0:
            hero->c10 += owner->index;
            if (hero->c10 > 0x3E7)
                hero->c10 = 0x3E7;
            break;
        case 1:
            hero->c16 += owner->index;
            if (hero->c16 > 0x3E7)
                hero->c16 = 0x3E7;
            break;
        case 2:
            hero->c1A += owner->index;
            if (hero->c1A > 0x3E7)
                hero->c1A = 0x3E7;
            break;
        case 3:
            hero->c22 += owner->index;
            if (hero->c22 > 0x3E7)
                hero->c22 = 0x3E7;
            break;
        case 4:
            hero->c1E += owner->index;
            if (hero->c1E > 0x3E7)
                hero->c1E = 0x3E7;
            break;
        case 5:
            hero->c26 += owner->index;
            if (hero->c26 > 0x3E7)
                hero->c26 = 0x3E7;
            break;
        }
        owner->timer = 1;
        owner->state = state_entry_countdown;
    }
}

static inline void fig_sprite_action(struct Figure *fig, u32 action)
{
    sprite_set_action((struct SpriteObj *)((u8 *)fig + 8), 6, action, 0);
}

/* Owner state after the points are tallied: counts owner->timer up to 0x2C, starting song 0x79
 * (set_slot_value queues a song at a volume) at 0x20. Then stops the song, puts the figure (if
 * it is idle) back into its standing action, makes its sprite visible again and waits for the
 * object to go active (state_wait_obj_active). */
void state_entry_countdown(struct Owner *owner)
{
    struct Figure *fig;

    if (owner->timer <= 0x2B)
    {
        if (owner->timer == 0x20)
            set_slot_value(0x79, -1);
        owner->timer++;
    }
    else
    {
        sound_stop_song(0x79);
        fig = owner->fig;
        if (fig != NULL && (fig->ctrl & 6) == 2)
        {
            if (fig->anim == -1)
                fig_sprite_action(fig, 0x2003);
            else
                fig_sprite_action(fig, 0x2050);
            fig->link->flags.bits.bit4 = 0;
            fig->link->flags.bits.mode = 0;
        }
        fig->link->flags.bits.mode = 1;
        owner->state = state_wait_obj_active;
    }
}
