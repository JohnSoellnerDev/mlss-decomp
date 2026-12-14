/* agbcc: -fno-builtin */
#include "global.h"
#include "ram_routines.h"

struct Sprite
{
    s16 x;
    s16 y;
    u8 filler4[0xE - 0x4];
    u16 unkE;
    u8 filler10[0x12 - 0x10];
    u8 flags;
    u8 filler13[0x1F - 0x13];
    u8 bits1F;
    u8 frame;
    u8 action;
};

struct Owner;

struct DisplayEntry
{
    u8 filler0[4];
    u32 unk4;
    u8 filler8[4];
    struct Owner *owner;
};

struct Hero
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

struct Task
{
    u8 filler0[0x10];
    u16 timer;
    u16 unk12;
    u16 unk14;
    u16 unk16;
};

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

struct Figure
{
    u8 filler0[0x10];
    struct Sprite *link;
    u8 filler14[0x18 - 0x14];
    s32 x;
    s32 y;
    s32 z;
    u8 filler24[0x7E - 0x24];
    u8 ctrl;
    u8 filler7F[0x8C - 0x7F];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler98[0xA4 - 0x98];
    s32 accel;
    u8 fillerA8[0xB6 - 0xA8];
    s16 stepX;
    s16 stepY;
    u16 stepZ;
    u8 fillerBC[0xEC - 0xBC];
    s16 anim;
    u8 fillerEE[0xF5 - 0xEE];
    s8 points;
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
    void *block;
};

struct Scroll
{
    u8 filler0[0x8];
    struct Sprite *sprite8;
    u8 filler0C[0x10 - 0xC];
    s32 pos10; /* x position, 8.8 fixed point */
};

struct World
{
    u8 filler0[0x48];
    void *taskList48;
    u8 filler4C[0x7C - 0x4C];
    u32 unk7C;
    u8 filler80[0x24C - 0x80];
    void *focus24C;                  /* the camera: offset_three_words makes positions screen-relative to it */
    void *mapSrc250;
    u8 filler254[0x278 - 0x254];
    struct Owner *obj278;            /* the stat row cursor */
    u8 filler27C[0x342 - 0x27C];
    u8 pose342;                      /* stat row picked for the level-up bonus (0-5) */
    u8 filler343[0x368 - 0x343];
    struct Widget *menuObj;
    struct Widget *obj36C;
    struct Widget *digitObj;
    u8 filler374[0x37C - 0x374];
    struct Scroll *scrollObj37C;     /* the up/down scroll arrows beside the stat rows */
    struct DisplayEntry *entry380[6];
};

extern struct World *gWorld;
extern u16 gSys[];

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

/* gSys + 0x880: the next free OAM entry of the buffer being filled */
struct SysOam
{
    u8 filler0[0x880];
    u16 *oamPtr;
};
extern u8 *gParty;
extern u8 *gWorkBuf;

#define PARTY_HERO_SIZE 0x3C        /* one hero's record in gParty: Mario's at 0, Luigi's at 0x3C */
#define SPRITE_FLAG_ANIM_DONE 0x08  /* Sprite.flags: the current animation has finished */

/* gWorkBuf + LEVELUP_STATS / LEVELUP_GAINS: u16 per stat row (6), the stat after the level-up and its gain */
#define LEVELUP_STATS 0x8E1C
#define LEVELUP_GAINS 0x8E28

/* gWorkBuf during the level-up screens: the six stats before the level-up, after it and the gains */
struct LevelUpBuf
{
    u8 filler0[0x8E10];
    u16 before[6];
    u16 stats[6];   /* LEVELUP_STATS */
    u16 gains[6];   /* LEVELUP_GAINS */
};

/* gWorkBuf + HERO_PANEL_DIGITS: the 10 bonus digits the hero panel's roulette cycles through */
#define HERO_PANEL_DIGITS 0x8E34
#define HERO_PANEL_DIGIT_COUNT 10

/* Owner->timer of the digit roulette: frame within the current digit (low 11 bits), digit index above */
#define ROULETTE_FRAME_MASK 0x7FF
#define ROULETTE_DIGIT_SHIFT 11

void state_create_result_entries(struct Owner *owner);
void state_fx_step_counter(struct Owner *owner);
void state_digit_input_wait(struct Owner *owner);
void state_wait_obj_active(struct Owner *owner);
void state_show_hero_panel(struct Owner *owner);
void state_sprite_park(struct Owner *owner);
void state_draw_pose_digits(struct Owner *owner);
void state_slide_back(struct Owner *owner);
void state_entry_countdown(struct Owner *owner);
void task_countdown_digits(struct Owner *owner);
struct Task *list_add_task(void *list, void (*state)(struct Owner *));
struct Owner *task_create_list_4c(void (*state)(struct Owner *), u32 arg);
extern const u8 gLevelExpTable[];
void offset_three_words(void *a, s32 *x, s32 *y, s32 *z, u32 w);
s32 obj_last_x(void *obj);
s32 obj_last_y(void *obj);
void set_marker_position(s32 x, s32 y, s32 z);
void place_world_object(s32 x, s32 y, s32 z, s32 w, u32 e);
void hero_panel_digits(u8 *digits, u32 heroCtx, u8 *tblA, u8 *tblB, u32 pose, s32 hero);
u32 to_bcd(s32 value);
struct DisplayEntry *create_display_entry(struct Owner *owner, s32 value, u32 stat, u32 c, s32 s0, s32 s1, s32 s2, s32 s3, s32 s4, s32 s5, s32 s6, s32 s7, s32 s8);
void draw_number_rotated(s32 value, u32 digit, s32 rightEdge, s32 rowY, u32 scaled);
void state_obj_anim_5_when_active(struct Owner *owner);
void sprite_set_action(struct Owner *obj, u32 action, u32 a2, u32 a3);
void set_slot_value(u32 slot, s32 value);
void sound_stop_song(u32 song);
u32 draw_digit_cycle(struct Owner *owner, s32 n);
void state_pose_draw_free(struct Owner *owner);
s32 number_right_edge(s32 a, s32 b);
void draw_digits_c0_p11(s32 a, s32 b, s32 c, s32 d);
struct Sprite *spawn_obj_by_id(s32 id, u32 a, u32 b, u32 c);
void sprite_entry_update(void *obj);
extern const u8 gStatTable[];
void *memcpy(void *dst, const void *src, unsigned long n);
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

void state_tally_hero_stats(struct Owner *owner);
struct SpriteFlags12
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 lo4 : 1;
    u8 bit4 : 1;
    u8 hi : 3;
};

static inline void fig_sprite_action_4(struct Figure *fig, u32 action)
{
    sprite_set_action((struct Owner *)((u8 *)fig + 8), 4, action, 0);
}

static inline void fig_sprite_action_5(struct Figure *fig, u32 action)
{
    sprite_set_action((struct Owner *)((u8 *)fig + 8), 5, action, 0);
}

/* The four 2-bit fields of a sprite's byte 0x1F. */
struct SpriteBits1F
{
    u8 filler0[0x1F];
    u8 a : 2;
    u8 b : 2;
    u8 c : 2;
    u8 d : 2;
};

struct ObjFlags76
{
    u8 filler0[0x76];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 mid : 3;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Owner *obj_spawn(void *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);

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
    fig->stepZ += fig->accel;
    fig->x += fig->stepX;
    fig->y += fig->stepY;
    fig->z += (s16)fig->stepZ;
    if ((s16)fig->stepZ <= 0 && fig->targetZ >= fig->z)
    {
        fig->x = fig->targetX;
        fig->y = fig->targetY;
        fig->z = fig->targetZ;
        if (fig != 0 && (fig->ctrl & 6) == 2)
        {
            if (fig->anim == -1)
                fig_sprite_action_4(fig, 0x2003);
            else
                fig_sprite_action_4(fig, 0x2050);
            ((struct SpriteFlags12 *)&fig->link->flags)->bit4 = 0;
            ((struct SpriteFlags12 *)&fig->link->flags)->mode = 0;
        }
        ((struct SpriteFlags12 *)&fig->link->flags)->mode = 1;
        widget = spawn_obj_by_id(0x7003, fig->anim != -1, 0, 1);
        gWorld->menuObj = (struct Widget *)widget;
        sprite_entry_update(widget);
        widget->x = 0x78;
        widget->y = 0x1C;
        language = ((u8 *)gSys)[langOffset];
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
        widget = spawn_obj_by_id((u16)labelId, 0, 0, 1);
        gWorld->obj36C = (struct Widget *)widget;
        sprite_entry_update(widget);
        widget->x = 0x78;
        widget->y = 0x40;
        ((struct SpriteFlags12 *)&widget->flags)->bit4 = 1;
        {
            s32 raw = (s8)*(volatile u8 *)&fig->points;
            points = raw;
        }
        task = list_add_task((void *)&gWorld->taskList48, task_countdown_digits);
        task->unk12 = 0x78;
        if (points <= 9)
            task->unk12 = 0x74;
        task->unk14 = 0x3A;
        task->unk16 = to_bcd(points);
        task->timer = 0;
        gWorld->digitObj = (struct Widget *)task;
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
        struct Hero *hero = (struct Hero *)(gParty + partyIdx * PARTY_HERO_SIZE);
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
        task = task_create_list_4c(state_sprite_park, (u32)gWorld->obj36C);
        task->timer = 0x46;
        if (partyIdx != 0)
            set_slot_value(0x7B, -1);
        else
            set_slot_value(0x7A, -1);
        task = task_create_list_4c(state_draw_pose_digits, 0);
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
        struct World *world;

        owner->timer = 0x40;
        owner->fig->x += -0x300;
        world = gWorld;
        world->menuObj->unk0 -= 3;
        world->digitObj->unk12 -= 3;
        world->obj36C->unk0 -= 3;
        owner->timer -= 3;
        owner->state = state_create_result_entries;
    }
}

extern u16 gUnk_0200001C[]; /* BG3 scroll shadow (x, y) */
void clear_map_rect(void *map, u32 y, u32 x, u32 layer, s32 w, s32 h);
void copy_map_rect_add(void *map, u32 y, u32 x, u32 layer, s32 w, s32 h, void *src, u32 add);
void state_map_copy_and_list(struct Owner *owner);
/* Level-up results, the step that builds the stat list: slides the panel and its digits in while the timer runs,
 * then, once it's done, draws the result map and creates one display entry per stat (new value, gain since
 * before the level-up), and moves on to state_map_copy_and_list. */
void state_create_result_entries(struct Owner *owner)
{
    struct Figure *fig = owner->fig;
    struct World *world;
    s32 overshoot;
    s32 i;
    s32 gain_x;
    s32 stat_x;
    s32 row_y;
    s32 row_y2;
    s32 width;

    fig->x += -0x300;
    world = gWorld;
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
    clear_map_rect(gWorld->mapSrc250, 1, 8, 4, 0xE, 0xD);
    if (fig->anim == -1)
        copy_map_rect_add(gWorld->mapSrc250, 1, 3, 4, 0xE, 0xD,
                          (void *)(*(u32 *)(((u32)gGlyphIndexTable.resultMapA << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8000);
    else
        copy_map_rect_add(gWorld->mapSrc250, 1, 3, 4, 0xE, 0xD,
                          (void *)(*(u32 *)(((u32)gGlyphIndexTable.resultMapB << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8000);
    width = 0xA8;
    i = 0;
    gain_x = 0x2A;
    stat_x = 0x28;
    row_y = 0x5D;
    row_y2 = 0x20;
    for (; i < 6; i++)
    {
        gWorld->entry380[i] = create_display_entry(owner,
            ((struct LevelUpBuf *)gWorkBuf)->stats[i] - ((struct LevelUpBuf *)gWorkBuf)->before[i],
            ((struct LevelUpBuf *)gWorkBuf)->before[i], 0x999,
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
    x = (sprite->x - 4) & 0x1FF;
    rowLen = sprite->y - owner->posY - 0x12;
    if (sprite->action == 4)
        rowLen = sprite->y - owner->posY - 0xE;
    oam = ((struct SysOam *)gSys)->oamPtr;
    for (i = 0; i < 7; i++)
    {
        y = owner->posY + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(i * rowLen, 6);
        oam[0] = (y & 0xFF) | 0x8000;
        oam[1] = x;
        oam[2] = 0xB0A5;
        oam += 4;
    }
    ((struct SysOam *)gSys)->oamPtr = oam;
}

void state_scroll_entry_to_focus(struct Owner *owner);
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
        if (gWorld->entry380[i]->owner->timer == owner->timer + 1)
            copy_map_rect_add(gWorld->mapSrc250, 0, 0xC, layer, 6, 2, (void *)(map[*cell] + row), 0x8200);
        layer += 2;
        next = row + 0x80;
        row = next;
    }
    timer = owner->timer;
    signedTimer = owner->timer;
    if (signedTimer <= 0x5B)
    {
        owner->timer = timer + 1;
        if (gSys[0x1F] & 1)
        {
            owner->timer = 0x5C;
            copy_map_rect_add(gWorld->mapSrc250, 0, 0xC, 5, 6, 0xC,
                              (void *)(*(u32 *)(((u32)gGlyphIndexTable.unk4C << 2) + (u32)gMapTable) + (u32)gMapTable), 0x8200);
        }
    }
    else if (signedTimer == 0x5C)
    {
        sound_stop_song(0x36);
        if (gSys[0x1F] & 1)
        {
            set_slot_value(0x79, -1);
            owner->timer++;
        }
    }
    else if (signedTimer <= 0xA4)
    {
        owner->timer = timer + 1;
        if (gSys[0x1F] & 1)
            owner->timer = 0xA5;
    }
    else
    {
        s32 partyIdx = owner->posX;
        struct Hero *hero = (struct Hero *)(gParty + partyIdx * PARTY_HERO_SIZE);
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
        arrows = obj_spawn(0, 0x401F, (s16)obj_last_x(gWorld->focus24C) + 0x104,
                           (s16)obj_last_y(gWorld->focus24C) + 0xA0, 0x84, 1, 1);
        gWorld->scrollObj37C = (struct Scroll *)arrows;
        ((struct SpriteBits1F *)arrows->sprite)->a = 0;
        ((struct SpriteBits1F *)arrows->sprite)->b = 0;
        ((struct SpriteBits1F *)arrows->sprite)->c = 0;
        ((struct SpriteBits1F *)arrows->sprite)->d = 0;
        ((struct ObjFlags76 *)arrows)->bit6 = 1;
        ((struct ObjFlags76 *)arrows)->mode = 3;
        gWorld->unk7C = 0;
        place_world_object(arrows->baseX / 0x100, arrows->baseY / 0x100, 0x70 - (s16)obj_last_y(gWorld->focus24C), 3, 0x7003);
        cursor = gWorld->obj278;
        rowY = 0x1C;
        sprite = cursor->sprite;
        task = (struct Owner *)list_add_task(&gWorld->taskList48, task_draw_sprite_row);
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
            ((struct SpriteFlags12 *)&fig->link->flags)->bit4 = 0;
            ((struct SpriteFlags12 *)&fig->link->flags)->mode = 0;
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
    struct World *world = gWorld;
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
        sprite_set_action(cursor, 4, 0, 0);
        gWorld->pose342 = 0;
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
    struct Scroll *arrows = gWorld->scrollObj37C;
    s32 row = gWorld->pose342 & 0x7F;
    u8 *sys;
    u16 *repeatKeys;

    /* gSys + 0x3E: keys pressed this frame, + 0x40: released, + 0x42: pressed or repeating */
    sys = (u8 *)gSys;
    repeatKeys = (u16 *)(sys + 0x42);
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
    if (row != gWorld->pose342)
    {
        s32 z;
        s32 x;
        s32 y;
        s32 cameraY;
        s32 rowY;

        /* the cursor slides to the new row, 16 pixels per row from y 0x30 */
        gWorld->pose342 = row;
        cameraY = (s16)obj_last_y(gWorld->focus24C);
        rowY = row << 4;
        rowY += 0x30;
        z = 0xA0 - (cameraY + rowY);
        x = cursor->baseX / 0x100;
        y = cursor->baseY / 0x100;
        place_world_object(x, y, z, 5, 0x7001);
    }
    if (gSys[0x1F] & DPAD_UP)
        sprite_set_action((struct Owner *)arrows, 1, 0, 0);
    else if (gSys[0x1F] & DPAD_DOWN)
        sprite_set_action((struct Owner *)arrows, 2, 0, 0);
    else if (gSys[0x20] & (DPAD_UP | DPAD_DOWN))
        sprite_set_action((struct Owner *)arrows, 0, 0, 0);
    if (gSys[0x1F] & A_BUTTON)
    {
        if (arrows->sprite8->action != 0)
            sprite_set_action((struct Owner *)arrows, 0, 0, 0);
        sprite_set_action(cursor, 6, 0, 0);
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

/* Remaining differences: the original computes the table row offset (j * 80) inside each
   digit loop's setup, after pick * 4, where it is hoisted here; in the second loop the original
   advances the digit pointer before the literal pool, this one after it; and the original reads
   digits[i] again before halving it in the final loop. */
NONMATCH("asm/code_081041E4/hero_panel_digits.s", void hero_panel_digits(u8 *digits, u32 heroCtx, u8 *tblA, u8 *tblB, u32 pose, s32 hero))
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
    s32 max;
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
        u8 v;

        digits[i] = (table[j][pick + i] * scale) / 1024 + 1;
        v = digits[i];
        max = (s32)heroCtx / 10;
        max += 3;
        if (v > max || v > 5)
        {
            adjusted++;
            if (v > max)
                digits[i] = max;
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
        u8 v;

        digits[5 + i] = (table[j][pick + i] * scale) / 1024 + 1;
        v = digits[5 + i];
        max = (s32)heroCtx / 10;
        max += 3;
        if (v > max || v > 5)
        {
            adjusted++;
            if (v > max)
                digits[5 + i] = max;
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
                    s32 val;

                    j++;
                    i = rand_below(10, mt19937_next());
                    val = digits[i];
                    if (val == 5 || val == limit)
                    {
                        digits[i] >>= 1;
                        j = 100;
                    }
                } while (j <= 31);
                adjusted--;
            } while (adjusted > 0);
        }
    }
}
END_NONMATCH

/*
 * Level-up state: once the stat cursor's confirm animation has finished, rolls the 10 bonus digits
 * for the chosen stat row (from the hero's level and that row's new stat and gain), plays the
 * cursor's action 7, starts the roulette sound 0x123 and lets state_digit_input_wait spin the
 * roulette.
 */
void state_show_hero_panel(struct Owner *owner)
{
    struct World *world = gWorld;
    struct Owner *cursor = world->obj278;

    if (cursor->sprite->flags & SPRITE_FLAG_ANIM_DONE)
    {
        s32 heroIdx = owner->posX;
        struct Hero *hero = (struct Hero *)(gParty + heroIdx * PARTY_HERO_SIZE);
        u8 *workBuf = gWorkBuf;
        u8 *bonusDigits = workBuf + HERO_PANEL_DIGITS;
        u8 level = hero->level;

        hero_panel_digits(bonusDigits, level, workBuf + LEVELUP_STATS, workBuf + LEVELUP_GAINS,
                          world->pose342, heroIdx);
        sprite_set_action(cursor, 7, 0, 0);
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
    rowY = gWorld->pose342 * 0x10 + 0x28;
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
    if (gSys[0x1F] & A_BUTTON)
    {
        owner->posY = 1;
        set_slot_value(0x60, -1);
        owner->state = state_fx_step_counter;
    }
    else if (gSys[0x1F] & B_BUTTON)
    {
        sprite_set_action(cursor, 6, 0, 0xB);
        cursor->sprite->frame = 0xF0;
        set_slot_value(0x61, -1);
        owner->state = state_obj_anim_5_when_active;
        sound_stop_song(0x123);
    }
}

/* Draws the owner's value as digits in its row, one frame at a time. After 10 frames it spawns the
 * sprite that goes next to the digits, stops the song and moves to the free-draw state. */
void state_draw_value_step(struct Owner *owner)
{
    s32 rowY = ((gWorld->pose342 << 1) + 5) << 3;
    s32 value = owner->index;
    s32 rightEdge = number_right_edge(value, 0xB8);
    struct Sprite *sprite;

    draw_digits_c0_p11(value, rightEdge, rowY, 0);
    owner->timer++;
    if (owner->timer > 9)
    {
        sprite = spawn_obj_by_id(0x7003, 8, 0, 1);
        sprite_entry_update(sprite);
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
    u8 statRow = gWorld->pose342;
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
        struct Hero *hero;
        u16 statValue;
        u8 *stats;
        s32 decimal;

        owner->index = (bcd & 0xF) + ((s16)bcd >> 4) * 10;
        gWorld->entry380[statRow]->unk4 = 0;
        decimal = owner->index;
        stats = (u8 *)gWorkBuf + LEVELUP_STATS;
        statValue = *(u16 *)(stats + statRowX2);
        entry = create_display_entry(owner, decimal, statValue, 0x999, 0, 0, 0x20, 0xC,
                                     (owner->index <= 9) ? 0xBC : 0xC0, rowSlot, 0xA8,
                                     (statRow << 4) + 0x2A, 0xA8);
        gWorld->entry380[statRow] = entry;
        hero = (struct Hero *)(gParty + owner->posX * PARTY_HERO_SIZE);
        switch (gWorld->pose342)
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
    sprite_set_action((struct Owner *)((u8 *)fig + 8), 6, action, 0);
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
            ((struct SpriteFlags12 *)&fig->link->flags)->bit4 = 0;
            ((struct SpriteFlags12 *)&fig->link->flags)->mode = 0;
        }
        ((struct SpriteFlags12 *)&fig->link->flags)->mode = 1;
        owner->state = state_wait_obj_active;
    }
}
