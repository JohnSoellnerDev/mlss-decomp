#include "global.h"

struct FigSub
{
    u8 filler0[4];
    s8 unk4;
    s8 unk5;
    s8 unk6;
};

struct Marker
{
    struct Marker *link;
    u32 x;
    u32 y;
    u32 z;
    u8 filler10[0x1B - 0x10];
    u8 flags1B;
};

/* Marker.flags1B as bits */
struct MarkerBits
{
    u8 filler0[0x1B];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct Fig
{
    u8 filler0[0x10];
    struct SpriteRef *sprite10;
    u8 filler14[0x34 - 0x14];
    u8 *target34;
    u8 filler38[0x40 - 0x38];
    s32 x40;
    s32 y44;
    s32 z48;
    u8 filler4C[0x74 - 0x4C];
    const u8 *row74;
    u8 filler78[0x7E - 0x78];
    u8 ctrl7E;
    u8 flags7F;
    u8 filler80[0xE0 - 0x80];
    s32 unkE0;
    struct FigSub *sub;
    u8 fillerE8[0xEC - 0xE8];
    s16 heroEC;  /* ~heroEC: the bro's record in gParty */
    u8 fillerEE[0xF0 - 0xEE];
    u32 *tableF0;
    u8 slotF4;
    u8 fillerF5;
    s16 hpF6;
    s16 hpMaxF8;
    u8 fillerFA[0xFC - 0xFA];
    s16 spFC;    /* points left to spend on bros attacks */
    s16 spMaxFE;
    u8 filler100[0x110 - 0x100];
    u8 flags110;
    u8 filler111[0x11E - 0x111];
    u16 h11E;
    u32 status120;
    u8 filler124[0x12C - 0x124];
    u8 status12C;
};

/* One entry (16 bytes) of gItemTable. */
struct ItemData
{
    u8 kind;
    u8 filler1[4];
    u8 b5;
    u8 filler6[0xC - 6];
    u32 **names; /* per language: the item's text block (names[lang][1] is its description) */
};

struct MenuOwner
{
    u8 filler0[4];
    void (*state)(struct MenuOwner *);
    void (*state2)(struct MenuOwner *);
};

struct SpriteRef
{
    u16 h0;
    u16 h2;
    u8 filler4[0x1F - 4];
    u8 b1F;
    u8 filler20;
    u8 b21;
    u8 filler22;
    u8 b23;
    u8 filler24[0x2A - 0x24];
    u16 h2A;
};

struct Node
{
    u32 unk0;
    struct SpriteRef *sprite;
    struct Node *next;
};

struct HeroRef
{
    u8 filler0[8];
    struct SpriteRef *ref;
    u8 filler0C[0x28 - 0x0C];
    struct Fig *owner28;
    u8 *target2C;
    u8 filler30[0x80 - 0x30];
    u32 marker80;
};

struct Panel
{
    u8 filler0[0x10];
    u16 a10;
    u8 filler12[0x18 - 0x12];
    u16 a18;
};

struct World
{
    u8 filler0[0xC];
    u8 flagsC;
    u8 filler0D[0x24 - 0xD];
    void (*fn24)(struct MenuOwner *);
    u8 filler28[0x58 - 0x28];
    struct Fig *list[8];
    u8 filler78[0x7C - 0x78];
    struct Fig *active;
    struct Fig *heroes80[2];
    u8 filler88[0x1B8 - 0x88];
    u32 unk1B8;
    u8 *target1BC;
    u8 filler1C0[0x278 - 0x1C0];
    struct HeroRef *hero278;
    u8 filler27C[0x2BD - 0x27C];
    u8 mode2BD;
    u8 b2BE; /* bit 6: the command was confirmed */
    u8 b2BF; /* bits 6-7: the level picked for sel348 (struct LevelBits) */
    u8 b2C0;
    u8 flags2C1;
    u8 cmd2C2[2][3]; /* the command being chosen, per mode346 column */
    u8 cmdA2C8[2][3]; /* the commands chosen for each bro */
    u8 cmdB2CE[2][3];
    u8 filler2D4[0x2DC - 0x2D4];
    u8 *rowPtr2DC;
    u8 filler2E0[0x310 - 0x2E0];
    struct Panel *panel310;
    u8 filler314[0x318 - 0x314];
    u32 levels318; /* 2 bits per entry of table323: its level (0-2) */
    u8 table31C[4];
    u8 table320[3];
    u8 table323[0x32C - 0x323];
    u8 table32C[0x33E - 0x32C]; /* the items hero_select_frame offers */
    u8 cursorB33E;
    u8 unk33F;
    u8 count340; /* entries in table323 */
    u8 count341; /* entries in table32C */
    u8 cursor342;
    u8 count343; /* the hero cursor (bits 0-6, an index into table320 below unk33F), bit 7 set
                    while the command cursor (cursor342) is being moved */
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
};

/* Fig.ctrl7E bits 1-2: the side a figure is on (hero_select_target picks from side 2). */
#define FIG_SIDE(fig) (((u32)(fig)->ctrl7E << 29) >> 30)

/* Fig.flags110 bit of a figure that can't be picked as a target. */
#define FIG_UNTARGETABLE 0x20

/* Fig.flags110 bits 0-4: the figure's row of gAnim278 / gAnim374 (12 bytes each). */
struct FigRowBits
{
    u8 row : 5;
    u8 rest : 3;
};

/* Fig.flags7F as bits (bit 3: set while the figure is busy choosing, hero_select_step) */
struct FigFlags7F
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 rest : 4;
};

/* World.sel347 bits 0-6: the row hero_select_target gives the active figure. */
struct SelBits
{
    u8 row : 7;
    u8 bit7 : 1;
};

/* the key state in the system area (gSys) */
struct SysKeys
{
    u8 filler0[0x2A];
    u16 keysNew;
    u8 filler2C[0x3E - 0x2C];
    u16 keys3E;
    u8 filler40[0x42 - 0x40];
    u16 keysRepeat;
};

/* Bit n of a flag set. */
static inline u32 flag_bit(u32 flags, s32 n)
{
    return flags & (1 << n);
}

/* World.b2BF bits 6-7 */
struct LevelBits
{
    u8 lo6 : 6;
    u8 level : 2;
};

/* One entry (24 bytes) of the table World.unk1B8 points to (gStatusRowA / gStatusRowB). */
struct StatusRow
{
    u8 filler0[0xC];
    u32 **text; /* per language: the entry's text block (text[lang][1] is its name) */
    u8 cost10;  /* cost at level 0-1 */
    u8 cost11;  /* cost at level 2 */
    u8 filler12[0x18 - 0x12];
};

/* Per-hero flag groups in the party record (as in code_0807ED70.c): three 6-bit "open" sets and
   three "done" sets. */
struct PartyHero
{
    u32 levels0; /* 2 bits per bros attack: its level (World.levels318) */
    u8 filler4[4];
    u32 lo : 12;
    u32 open0 : 6;
    u32 open1 : 6;
    u32 open2 : 6;
    u32 done0 : 6;
    u32 done1 : 6;
    u32 done2 : 6;
    u32 hi : 16;
    u8 filler10[0x3C - 0x10];
} __attribute__((packed, aligned(4)));

extern u8 *gParty;
void upload_obj_tiles(u32 index);
void tile_upload_step(u16 block);

extern struct World *gWorld;
extern u8 gSys[];

/* An attack's cost raised by the setting in gSys[0x8C0]. */
static inline s32 scaled_cost(s32 cost)
{
    return gSys[0x8C0] != 0 ? cost + (gSys[0x8C0] * 2 + 10) : cost;
}
extern const u8 gAnim278[];
extern const u8 gAnim374[];
extern const u32 gStatusTable[];
extern u8 gStatusRowA[];
extern u8 gStatusRowB[];

void hero_marker_sync(void);
void hero_marker_create(struct MenuOwner *owner);
void state_hero_menu_plain(struct MenuOwner *owner);
void state_hero_menu_marker(struct MenuOwner *owner);
u32 pick_target_by_input(struct Fig *obj, s32 mode);
void show_slot4_text_centered(u32 value);
void status_anim_start(void);
s32 set_status_entry(u32 a, u32 b, u32 c);
void clear_world_effect(void);
void refresh_world_object(struct Fig *obj, s32 mode);
void set_world_mode_byte(u8 value);
void set_slot_value(u32 id, s32 value);
struct Node *sprite_node_take(void);
struct Node *sprite_node_alloc(u32 a, u32 b, u32 c);
struct SpriteRef *spawn_obj_by_id(u32 id, u32 a, u32 b, u32 c);
void sprite_entry_update(struct SpriteRef *sprite);
struct Fig *active_candidate(struct Fig *obj);
void hero_select_input(void);
void hero_select_target(void);
u32 status_cursor_step(u32 a, u32 b);
void show_slot4_text_left(u32 value);
void set_world_effect(s32 value);
void release_slot4_tiles(void);
void queue_obj_upload_entry(void);
void state_status_release(struct Panel *panel);
void release_marker_object(void);
void queue_mark_display(void);
s32 slot_marker_step(u32 cursor);
void set_status_word(void);
void state_setup_menu(struct MenuOwner *owner);
void state_wait_free_slots(struct MenuOwner *owner);
void hero_select_cursor(struct MenuOwner *owner);
void hero_select_pick_step(struct MenuOwner *owner);
void hero_select_frame(struct MenuOwner *owner);


/* Runs one frame of the hero-select menu: moves the status cursor, shows the
 * chosen row's text, and when the cursor is confirmed opens the matching
 * sub-menu (attack, item, mark, or leaving the menu for the setup screens). */
void hero_select_step(struct MenuOwner *owner)
{
    u32 cursor;
    u8 command;
    void (*next_state)(struct MenuOwner *);

    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    gWorld->mode346 = gWorld->table31C[cursor];
    command = gWorld->mode346;
    if (cursor != gWorld->cursor342)
    {
        gWorld->cursor342 = cursor;
        show_slot4_text_left(((u32 *)gStatusTable[gSys[0x8C0]])[command]);
        gWorld->unk1B8 = 0;
    }
    if (slot_marker_step(cursor) == 0)
    {
        do { } while (0);
        return;
    }
    switch (command)
    {
    case 0:
        if (gWorld->unk33F > 1)
        {
            ((struct FigFlags7F *)&gWorld->active->flags7F)->bit3 = 1;
            set_world_mode_byte(1);
            set_world_effect(0);
            owner->state = hero_select_cursor;
            release_slot4_tiles();
        }
        else
        {
            gWorld->sel347 = command;
            hero_select_target();
        }
        break;
    case 1:
        ((struct FigFlags7F *)&gWorld->active->flags7F)->bit3 = 1;
        set_world_mode_byte(3);
        set_world_effect(1);
        gWorld->unk1B8 = (gWorld->active == gWorld->list[6]) ? ((u32)gStatusRowA) : ((u32)gStatusRowB);
        queue_obj_upload_entry();
        owner->state = hero_select_pick_step;
        break;
    case 2:
        ((struct FigFlags7F *)&gWorld->active->flags7F)->bit3 = 1;
        ((struct { u8 low7 : 7; u8 bit7 : 1; } *)&gWorld->unk345)->bit7 = 1;
        set_world_mode_byte(6);
        owner->state = hero_select_frame;
        set_world_effect(2);
        queue_mark_display();
        break;
    case 3:
        state_status_release(gWorld->panel310);
        release_marker_object();
        command &= gWorld->b2C0;
        next_state = state_setup_menu;
        if (command == 0)
        {
            next_state = state_wait_free_slots;
        }
        owner->state = next_state;
        owner->state2 = state_wait_free_slots;
        release_slot4_tiles();
        return;
    default:
        return;
    }
    set_status_word();
}

/* Confirms the hero's target: when pick_target_by_input is done, takes the figure on side 2 under the
 * target cursor (or else the leftmost one), shows its name, stores the target, and sets the hero's
 * animation row from the chosen command (sel347) in flags110 bits 0-4. Animation tables: gAnim278
 * is Mario's (list[6]), gAnim374 Luigi's. */
void hero_select_target(void)
{
    struct Fig *hero;
    struct Fig *target;
    struct Fig *fig;
    u8 *sys;
    s32 i;
    u32 ***nameTable;
    u32 animRow;
    u8 *flags110;
    u32 oldFlags;
    s32 newFlags;
    const u8 *anim;

    hero = gWorld->active;
    if ((u8)pick_target_by_input(hero, 2) != 0)
    {
        target = 0;
        i = 0;
        sys = gSys;
        for (; i < 8; i++)
        {
            fig = gWorld->list[i];
            if ((fig->ctrl7E & 6) != 4)
                continue;
            if (fig->flags110 & FIG_UNTARGETABLE)
                continue;
            if (gWorld->cursor352 == fig->slotF4)
            {
                target = fig;
                break;
            }
            if (target != 0 && fig->x40 / 0x100 + fig->sub->unk4 >= target->x40 / 0x100 + target->sub->unk4)
                continue;
            target = fig;
        }
        gWorld->target1BC = (u8 *)target + 8;
        hero->target34 = (u8 *)target + 8;
        nameTable = (u32 ***)target->tableF0;
        show_slot4_text_centered(*(*nameTable)[sys[0x8C0]]);
        status_anim_start();
        set_status_entry(1, 0, 0);
        clear_world_effect();
        refresh_world_object(target, 0xD);
        set_world_mode_byte(2);
        /* the chosen command (sel347, bits 0-6) becomes the hero's animation row, bits 0-4 of flags110 */
        animRow = gWorld->sel347 & 0x7F;
        flags110 = &hero->flags110;
        animRow &= 0x1F;
        oldFlags = *flags110;
        newFlags = ~0x1F;
        newFlags &= oldFlags;
        newFlags |= animRow;
        *flags110 = newFlags;
        if (hero == gWorld->list[6])
            anim = gAnim278 + (((u32)newFlags << 27) >> 27) * 12;
        else
            anim = gAnim374 + (((u32)newFlags << 27) >> 27) * 12;
        hero->row74 = anim;
        gWorld->mode2BD = 2;
        set_slot_value(0x77, -1);
        gWorld->fn24 = hero_marker_create;
    }
}


void sprite_set_action(void *obj, u32 action, u32 arg, u32 extra);
void place_at_active(u32 arg);
void update_slot_marker(u32 cursor, u32 a, u32 b, u32 c);
/* Hero-select cursor step. When status_cursor_step returns a row other than the stored one, the
   choice is confirmed: the active figure leaves its busy state, is placed back at its spot and the
   menu returns to hero_select_step. Otherwise the up/down keys move the selection over the rows
   (wrapping), the marker follows it, and a press on a row sends the figure to pick a target or plays
   the refusal sound. */
void hero_select_cursor(struct MenuOwner *owner)
{
    struct Fig *active;
    s32 cursor;
    s32 last;

    if (!(gWorld->flags2C1 & 8) && (((struct SysKeys *)gSys)->keysNew & 0x300))
        set_slot_value(0x15F, -1);
    active = gWorld->active;
    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    if (cursor != (gWorld->cursor342 & 0x7F))
    {
        struct HeroRef *body = (struct HeroRef *)((u8 *)active + 8);

        ((struct FigFlags7F *)&active->flags7F)->bit3 = 0;
        if (body->ref->b21 == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->ref->b21 == 0xE)
            sprite_set_action(body, 1, 0, 0);
        ((struct FigFlags7F *)&active->flags7F)->bit3 = 0;
        body->target2C = NULL;
        clear_world_effect();
        place_at_active(0xF);
        gWorld->sel347 = 0xFF;
        gWorld->count343 |= 0x80;
        gWorld->cursor342 = cursor | 0x80;
        set_world_mode_byte(0);
        owner->state = hero_select_step;
    }
    else
    {
        cursor = gWorld->count343 & 0x7F;
        last = gWorld->unk33F - 1;
        if (((struct SysKeys *)gSys)->keysRepeat & 0x40)
        {
            if (last != 0)
                set_slot_value(0x5F, -1);
            cursor--;
        }
        if (((struct SysKeys *)gSys)->keysRepeat & 0x80)
        {
            if (last != 0)
                set_slot_value(0x5F, -1);
            cursor++;
        }
        if (cursor < 0)
            cursor = last;
        if (cursor > last)
            cursor = 0;
        gWorld->sel347 = gWorld->table320[cursor];
        if (cursor != gWorld->count343)
        {
            gWorld->count343 = cursor;
            update_slot_marker(cursor, 0, ((u8)((gWorld->active->h11E >> 12) >> gWorld->sel347) ^ 1) & 1, 0);
            gWorld->hero278->ref->b1F = 0;
        }
        if (slot_marker_step(gWorld->cursor342 & 0x7F) > 0)
        {
            if (((u8)((gWorld->active->h11E >> 12) >> gWorld->sel347) ^ 1) & 1)
                hero_select_target();
            else
                set_slot_value(0x47, -1);
        }
    }
}

NONMATCH("asm/code_080FF1DC/hero_select_pick_step.s", void hero_select_pick_step(struct MenuOwner *owner))
{
    struct Fig *active;
    s32 cursor;
    s32 last;
    s32 sel;
    s32 level;
    s32 oldLevel;
    struct StatusRow *row;
    struct PartyHero *hero;
    u8 kind;
    u16 cost;
    s32 need;

    active = gWorld->active;
    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    if (cursor != (gWorld->cursor342 & 0x7F))
    {
        struct HeroRef *body = (struct HeroRef *)((u8 *)active + 8);

        ((struct FigFlags7F *)&active->flags7F)->bit3 = 0;
        if (body->ref->b21 == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->ref->b21 == 0xE)
            sprite_set_action(body, 1, 0, 0);
        body->target2C = NULL;
        clear_world_effect();
        place_at_active(0xF);
        gWorld->sel348 = 0xFF;
        gWorld->cursor344 |= 0x80;
        gWorld->cursor342 = cursor | 0x80;
        set_world_mode_byte(0);
        owner->state = hero_select_step;
        return;
    }

    cursor = gWorld->cursor344 & 0x7F;
    last = gWorld->count340 - 1;
    row = (struct StatusRow *)gSys;
    if (((struct SysKeys *)row)->keysRepeat & 0x40)
    {
        if (last != 0)
            set_slot_value(0x5F, -1);
        cursor--;
    }
    else if (((struct SysKeys *)row)->keysRepeat & 0x80)
    {
        if (last != 0)
            set_slot_value(0x5F, -1);
        cursor++;
    }
    if (cursor < 0)
        cursor = last;
    if (cursor > last)
        cursor = 0;
    gWorld->sel348 = gWorld->table323[cursor];
    sel = gWorld->sel348 & 0x7F;
    level = (gWorld->levels318 >> (sel * 2)) & 3;
    oldLevel = level;
    if (((struct SysKeys *)row)->keys3E & 0x100)
    {
        set_slot_value(0x5F, -1);
        level++;
    }
    else if (((struct SysKeys *)row)->keys3E & 0x200)
    {
        set_slot_value(0x5F, -1);
        level--;
    }
    if (level < 0)
        level = 2;
    if (level > 2)
        level = 0;
    row = (struct StatusRow *)gWorld->unk1B8 + sel;
    gWorld->active->row74 = (const u8 *)row;
    if (cursor != gWorld->cursor344)
    {
        gWorld->cursor344 = cursor;
        ((struct LevelBits *)&gWorld->b2BF)->level = level;
        hero = (struct PartyHero *)gParty + ~active->heroEC;
        kind = sel > 2 ? (sel <= 5 ? 1 : 2) : 0;
        cost = 0;
        switch (kind)
        {
        case 0:
            if (flag_bit(hero->open0 | hero->done0, sel))
                cost = 10;
            break;
        case 1:
            if (flag_bit(hero->open1 | hero->done1, sel - 3))
                cost = 10;
            break;
        case 2:
            if (flag_bit(hero->open2 | hero->done2, sel - 6))
                cost = 10;
            break;
        }
        if (cost != 0)
            cost = scaled_cost(cost);
        update_slot_marker(cursor, 1, ((u8)((gWorld->active->h11E >> 12) >> kind) ^ 1) & 1, cost);
        gWorld->hero278->ref->b1F = 0;
        show_slot4_text_left(row->text[gSys[0x8C0]][1]);
        upload_obj_tiles((u16)level);
    }
    else if (level != oldLevel)
    {
        ((struct LevelBits *)&gWorld->b2BF)->level = level;
        gWorld->levels318 = (gWorld->levels318 & ~(3 << (sel * 2))) | (level << (sel * 2));
        set_world_effect(1);
        upload_obj_tiles((u16)level);
    }
    tile_upload_step(level);
    if (slot_marker_step(gWorld->cursor342 & 0x7F) <= 0)
        return;

    need = level <= 1 ? row->cost10 : row->cost11;
    if (need <= active->spFC
        && !(((active->h11E >> 12) >> (sel > 2 ? (sel <= 5 ? 1 : 2) : 0)) & 1))
    {
        if ((u8)pick_target_by_input(active, 2) != 0)
        {
            struct Fig *best;
            struct Fig *obj;
            u8 *sys;
            s32 i;
            u32 ***tab;

            best = 0;
            i = 0;
            sys = gSys;
            for (; i < 8; i++)
            {
                obj = gWorld->list[i];
                if ((obj->ctrl7E & 6) != 4)
                    continue;
                if (obj->flags110 & FIG_UNTARGETABLE)
                    continue;
                if (gWorld->cursor352 == obj->slotF4)
                {
                    best = obj;
                    break;
                }
                if (best != 0 && obj->x40 / 0x100 + obj->sub->unk4 >= best->x40 / 0x100 + best->sub->unk4)
                    continue;
                best = obj;
            }
            gWorld->target1BC = (u8 *)best + 8;
            active->target34 = (u8 *)best + 8;
            tab = (u32 ***)best->tableF0;
            show_slot4_text_centered(*(*tab)[sys[0x8C0]]);
            clear_world_effect();
            refresh_world_object(best, 0xD);
            status_anim_start();
            set_status_entry(1, 0, 0);
            set_world_mode_byte(5);
            ((struct FigRowBits *)&active->flags110)->row = sel + 3;
            gWorld->mode2BD = 2;
            owner->state = hero_marker_create;
        }
        set_slot_value(0x77, -1);
    }
    else
    {
        set_slot_value(0x47, -1);
    }
}
END_NONMATCH

extern struct ItemData gItemTable[];
extern u32 *gStatusTextTable[];
void set_mark_state(u32 a, u32 b);

/* The walking pose for a figure's body (actions 0 and 0xE become 1). */
static inline void hero_actor_walk(struct HeroRef *actor)
{
    if (actor->ref->b21 == 0)
        sprite_set_action(actor, 1, 0, 0);
    if (actor->ref->b21 == 0xE)
        sprite_set_action(actor, 1, 0, 0);
}

/* The standing pose for a figure's body (action 1 becomes 0, then 0xE). */
static inline void hero_actor_stand(struct HeroRef *actor)
{
    if (actor->ref->b21 == 1)
    {
        sprite_set_action(actor, 0, 0, 0);
        if (actor->ref->b21 == 1)
            sprite_set_action(actor, 0xE, 0, 0);
    }
}

/* Back to the command blocks: the body stands, loses its target and is busy again. */
static inline void hero_actor_cancel(struct HeroRef *actor)
{
    hero_actor_stand(actor);
    actor->target2C = NULL;
    ((struct FigFlags7F *)((u8 *)actor + 0x77))->bit3 = 1;
}

/* gWorkBuf + 0x8E58: the state state_free_saved_list goes back to. */
struct WorkBufSaved
{
    u8 filler0[0x8E58];
    void (*saved)(struct MenuOwner *);
};

/* One byte as eight flag bits. */
struct ByteBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};
u8 is_state_busy(void);
struct Fig *candidate_for_slot(struct Fig *actor);
/* Hero select, item cursor: a cancel or a repeat-key step moves the cursor over the item list,
   the item's name is shown, and the item's marks are set. When the item can be used on one of the
   two heroes, the target is picked (the active hero or a candidate) and the marker state is
   started; otherwise the buzzer plays. If the step-cursor check at the top moved, the owner goes
   to hero_select_step instead. */
void hero_select_frame(struct MenuOwner *owner)
{
    struct Fig *active;
    s32 cursor;
    s32 lastIndex;
    u32 item;
    s32 markStep;
    s32 i;
    s32 canUse;
    u8 *itemCounts;
    struct Fig *fig;
    struct Fig *target;

    if (!(gWorld->flags2C1 & 8) && (((struct SysKeys *)gSys)->keysNew & 0x300))
        set_slot_value(0x15F, -1);
    active = gWorld->active;
    hero_select_input();
    cursor = status_cursor_step(gWorld->cursor342, gWorld->cursorB33E);
    if (cursor != (gWorld->cursor342 & 0x7F))
    {
        struct HeroRef *body = (struct HeroRef *)((u8 *)active + 8);

        ((struct FigFlags7F *)&active->flags7F)->bit3 = 0;
        if (body->ref->b21 == 0)
            sprite_set_action(body, 1, 0, 0);
        if (body->ref->b21 == 0xE)
            sprite_set_action(body, 1, 0, 0);
        body->target2C = NULL;
        clear_world_effect();
        place_at_active(0xF);
        set_mark_state(0, 0);
        set_mark_state(1, 0);
        gWorld->item349 = 0xFF;
        gWorld->cursor342 = cursor | 0x80;
        set_world_mode_byte(0);
        owner->state = hero_select_step;
        return;
    }

    cursor = gWorld->unk345 & 0x7F;
    lastIndex = gWorld->count341 - 1;
    if (((struct SysKeys *)gSys)->keysRepeat & 0x40)
    {
        if (lastIndex != 0)
            set_slot_value(0x5F, -1);
        cursor--;
    }
    if (((struct SysKeys *)gSys)->keysRepeat & 0x80)
    {
        if (lastIndex != 0)
            set_slot_value(0x5F, -1);
        cursor++;
    }
    if (cursor < 0)
        cursor = lastIndex;
    if (cursor > lastIndex)
        cursor = 0;
    gWorld->item349 = gWorld->table32C[cursor];
    item = gWorld->item349;
    gWorld->rowPtr2DC = (u8 *)&gItemTable[item];
    if (!is_state_busy())
    {
        switch (*gWorld->rowPtr2DC)
        {
        case 1:
            set_mark_state(0, 2);
            set_mark_state(1, 2);
            break;
        case 0xB:
            set_mark_state(0, 1);
            set_mark_state(1, 1);
            break;
        default:
            set_mark_state(0, 0);
            set_mark_state(1, 0);
            break;
        }
    }
    if (cursor != gWorld->unk345)
    {
        register u8 zero asm("r0");

        gWorld->unk345 = cursor;
        update_slot_marker(cursor, 2, 1, 0);
        gWorld->hero278->ref->b1F = (zero = 0);
        show_slot4_text_left(gItemTable[item].names[gSys[0x8C0]][1]);
    }
    markStep = slot_marker_step(gWorld->cursor342 & 0x7F);
    itemCounts = gParty + 0x8A;
    if (itemCounts[item] == 0 || markStep <= 0)
        return;

    canUse = 0;
    for (i = 0; i < 2; i++)
    {
        fig = gWorld->heroes80[i];
        if (fig == NULL)
            continue;
        switch (gItemTable[item].kind)
        {
        case 1:
            if ((fig->ctrl7E & 6) == 2 && fig->hpF6 < fig->hpMaxF8)
                canUse = 1;
            break;
        case 3:
            if ((fig->ctrl7E & 6) == 6)
                canUse = 1;
            break;
        case 11:
            if ((fig->ctrl7E & 6) == 2 && fig->spFC < fig->spMaxFE)
                canUse = 1;
            break;
        case 12:
            if ((fig->ctrl7E & 6) == 2 && (fig->hpF6 < fig->hpMaxF8 || fig->spFC < fig->spMaxFE))
                canUse = 1;
            break;
        case 2:
            if ((fig->ctrl7E & 6) != 2)
                break;
            switch (fig->status12C)
            {
            case 0x13:
                if (!(fig->h11E & 0x800))
                    canUse = 1;
                break;
            case 0x14:
                if (!(fig->h11E & 0x400))
                    canUse = 1;
                break;
            default:
                if ((fig->h11E & 0xC00) && (fig->status120 & 0x38000))
                    canUse = 1;
                break;
            }
            if (fig->h11E & 0xF1AB)
                canUse = 1;
            break;
        case 13:
        case 14:
            canUse = 1;
            break;
        }
    }
    if (canUse)
    {
        set_slot_value(0x77, -1);
        switch (*gWorld->rowPtr2DC)
        {
        case 1:
            if (gWorld->rowPtr2DC[5] != 0)
            {
                target = active;
                gWorld->mode2BD = 0x81;
            }
            else
            {
                fig = candidate_for_slot(active);
                if (active->hpF6 < active->hpMaxF8 || fig == NULL || (fig->ctrl7E & 6) == 6)
                    target = active;
                else
                    target = fig;
                gWorld->mode2BD = 1;
            }
            active->target34 = (u8 *)target + 8;
            owner->state = hero_marker_create;
            break;
        case 3:
            target = candidate_for_slot(active);
            active->target34 = (u8 *)target + 8;
            gWorld->mode2BD = 3;
            owner->state = hero_marker_create;
            break;
        case 11:
        {
            struct Fig *cand = candidate_for_slot(active);

            if (active->spFC < active->spMaxFE || cand == NULL || (cand->ctrl7E & 6) == 6)
                target = active;
            else
                target = cand;
            active->target34 = (u8 *)target + 8;
            gWorld->mode2BD = 1;
            owner->state = hero_marker_create;
            break;
        }
        case 12:
        {
            struct Fig *cand = candidate_for_slot(active);

            if (active->hpF6 < active->hpMaxF8 || active->spFC < active->spMaxFE || cand == NULL
                || (cand->ctrl7E & 6) == 6)
                target = active;
            else
                target = cand;
            gWorld->mode2BD = 1;
            active->target34 = (u8 *)target + 8;
            owner->state = hero_marker_create;
            break;
        }
        case 2:
            fig = candidate_for_slot(active);
            if ((active->h11E & 0xF1AB) || fig == NULL || (fig->ctrl7E & 6) == 6)
                target = active;
            else
                target = fig;
            switch (active->status12C)
            {
            case 0x13:
                if (!(active->h11E & 0x800))
                    target = active;
                break;
            case 0x14:
                if (!(active->h11E & 0x400))
                    target = active;
                break;
            default:
                if ((active->h11E & 0xC00) && (active->status120 & 0x38000))
                    target = active;
                break;
            }
            gWorld->mode2BD = 1;
            active->target34 = (u8 *)target + 8;
            owner->state = hero_marker_create;
            break;
        case 13:
        case 14:
            candidate_for_slot(active);
            target = active;
            active->target34 = (u8 *)active + 8;
            gWorld->mode2BD = 1;
            owner->state = hero_marker_create;
            break;
        default:
            set_slot_value(0x47, -1);
            return;
        }

        status_anim_start();
        set_status_entry(1, 0, 0);
        clear_world_effect();
        if (target != NULL)
        {
            if (gWorld->mode2BD & 0x80)
                show_slot4_text_centered(gStatusTextTable[gSys[0x8C0]][2]);
            else if (target->heroEC < 0)
                show_slot4_text_centered(gStatusTextTable[gSys[0x8C0]][~target->heroEC]);
            else
                show_slot4_text_centered(*(*(u32 ***)target->tableF0)[gSys[0x8C0]]);
            if ((target->ctrl7E & 6) == 2)
                refresh_world_object(target, 0x11);
            else
                refresh_world_object(target, 0xD);
        }
        set_world_mode_byte(7);
        ((struct FigRowBits *)&active->flags110)->row = 0x1F;
    }
    else
    {
        set_slot_value(0x47, -1);
    }
}

NONMATCH("asm/code_080FF1DC/hero_marker_sync.s", void hero_marker_sync(void))
{
    struct Fig *active = gWorld->active;
    u8 *target = active->target34;
    struct Marker *m = (struct Marker *)gWorld->node364->next;
    u8 mode;

    if (target != NULL)
    {
        m->x = active->x40 - 0x400;
        m->y = active->y44;
        m->z = active->unkE0 + 0x3000;
        ((struct MarkerBits *)m)->bit6 = 1;
        m = m->link;
        if (gWorld->mode2BD & 0x80)
        {
            for (; m != NULL; m = m->link)
                m->x = 0x80000000;
            return;
        }
    }
    mode = gWorld->mode2BD;
    if (mode != 3)
    {
        u32 side = mode & 0x7F;
        struct Fig **figSlot = gWorld->list;
        u16 n = 8;
        u32 next;

        do
        {
            struct Fig *fig = *figSlot;

            if (FIG_SIDE(fig) == side && !(fig->flags110 & FIG_UNTARGETABLE) && (u8 *)fig + 8 != target)
            {
                u8 ctrl = fig->ctrl7E;

                if ((ctrl & 6) == 4)
                {
                    m->x = fig->x40 + (fig->sub->unk4 << 8);
                    m->y = fig->y44 + (fig->sub->unk5 << 8);
                    m->z = fig->z48 + (fig->sub->unk6 << 8);
                    ((struct MarkerBits *)m)->bit6 = 0;
                }
                else
                {
                    m->x = fig->x40 + 0x400;
                    m->y = fig->y44;
                    m->z = 0x800;
                    ((struct MarkerBits *)m)->bit6 = 1;
                }
                m = m->link;
            }
            figSlot++;
            next = ((u32)n << 16) + 0xFFFF0000;
            n = next >> 16;
        } while (next != 0);
    }
    else
    {
        struct Fig **figp;

        if (m == NULL)
            return;
        figp = &gWorld->list[6];
        if (FIG_SIDE(*figp) != 3 || ((*figp)->flags110 & FIG_UNTARGETABLE))
            figp = &gWorld->list[7];
        m->x = (*figp)->x40 + ((*figp)->sub->unk4 << 8);
        m->y = (*figp)->y44 + ((*figp)->sub->unk5 << 8);
        m->z = (*figp)->z48 + 0x2000;
        ((struct MarkerBits *)m)->bit6 = 1;
        m = m->link;
    }
    for (; m != NULL; m = m->link)
        m->x = 0x80000000;
}
END_NONMATCH

/* Builds the target markers once the hero has none (marker80): a marker sprite (0x7001, frame 0x16)
   in gWorld->node364 with one sprite node per figure on side (mode2BD & 0x7F) that can be targeted,
   or a single node in mode 3, which hero_marker_sync then places. With mode2BD bit 7 set it also
   puts a second marker (frame, b23 and h2A + 1 taken from the hero's sprite) next to the active
   figure's candidate (marker368), and the menu goes on in state_hero_menu_marker, else in
   state_hero_menu_plain. */
void hero_marker_create(struct MenuOwner *owner)
{
    struct World *world;
    struct Panel *panel;
    struct HeroRef *hero;
    struct Node *node;
    struct Fig **figSlot;
    struct Fig *fig;
    struct Fig *cand;
    struct SpriteRef *sprite;
    u32 marker;
    u32 side;
    u32 mode;
    s32 i;

    hero = gWorld->hero278;
    marker = hero->marker80;
    if (marker != 0)
        return;
    figSlot = gWorld->list;
    gWorld->node364 = sprite_node_take();
    gWorld->node364->sprite = spawn_obj_by_id(0x7001, 0x16, 1, 1);
    sprite_entry_update(gWorld->node364->sprite);
    mode = gWorld->mode2BD;
    if (mode != 3)
    {
        /* a node for each targetable figure on that side, two figures per pass */
        side = mode & 0x7F;
        gWorld->node364->next = (struct Node *)marker;
        for (i = 7; i >= 0; i -= 2)
        {
            fig = figSlot[0];
            if (FIG_SIDE(fig) == side)
            {
                if (!(fig->flags110 & FIG_UNTARGETABLE))
                {
                    node = sprite_node_alloc(0x80000000, 0, 0);
                    node->unk0 = (u32)gWorld->node364->next;
                    gWorld->node364->next = node;
                }
            }
            fig = figSlot[1];
            if (FIG_SIDE(fig) == side)
            {
                if (!(fig->flags110 & FIG_UNTARGETABLE))
                {
                    node = sprite_node_alloc(0x80000000, 0, 0);
                    node->unk0 = (u32)gWorld->node364->next;
                    gWorld->node364->next = node;
                }
            }
            figSlot += 2;
        }
    }
    else
    {
        node = sprite_node_alloc(0x80000000, 0, 0);
        node->unk0 = marker;
        gWorld->node364->next = node;
    }
    hero_marker_sync();
    world = gWorld;
    panel = world->panel310;
    panel->a10 = 0;
    panel->a18 = 0;
    if (world->mode2BD & 0x80)
    {
        cand = active_candidate(world->active);
        if (cand != 0)
        {
            sprite = spawn_obj_by_id(0x7001, gWorld->hero278->ref->b21, 2, 1);
            sprite_entry_update(sprite);
            sprite->h0 = (cand->x40 / 0x100) + 0x20;
            sprite->h2 = (cand->y44 / 0x100) - 4;
            sprite->b23 = gWorld->hero278->ref->b23;
            sprite->h2A = gWorld->hero278->ref->h2A + 1;
            gWorld->marker368 = sprite;
        }
        owner->state = state_hero_menu_marker;
    }
    else
    {
        owner->state = state_hero_menu_plain;
    }
}


extern u32 **gHeroMenuTextA[];
extern u8 *gWorkBuf;
void status_anim_wait(void);
void setup_status_panel(void);
void spawn_linked_children(void);
void spawn_timer_child(void);
void sprite_refresh_display(void);
void state_stop_menu_obj(struct MenuOwner *owner);
void state_active_obj_release(struct MenuOwner *owner);
void state_free_saved_list(struct MenuOwner *owner);
NONMATCH("asm/code_080FF1DC/state_hero_menu_plain.s", void state_hero_menu_plain(struct MenuOwner *owner))
{
    struct Fig *fig;
    u8 *target;
    struct HeroRef *actor;
    s32 idx;
    s32 i;

    fig = gWorld->active;
    target = fig->target34;
    pick_target_by_input(fig, gWorld->mode2BD);
    if (target != fig->target34)
    {
        target = fig->target34;
        if (target == NULL)
        {
            show_slot4_text_centered(((u32 *)gHeroMenuTextA[gSys[0x8C0]])[0]);
            place_at_active(0xF);
            ((struct FigFlags7F *)&gWorld->active->flags7F)->bit3 = 0;
        }
        else
        {
            struct Fig *owner28 = ((struct HeroRef *)target)->owner28;
            s16 hero = owner28->heroEC;

            if (hero < 0)
            {
                u32 *text = gStatusTextTable[gSys[0x8C0]];

                if (hero != -1)
                    text++;
                show_slot4_text_centered(*text);
            }
            else
            {
                u32 ***tab = (u32 ***)owner28->tableF0;

                show_slot4_text_centered(*(*tab)[gSys[0x8C0]]);
            }
            if ((target[0x76] & 6) == 2)
                refresh_world_object(((struct HeroRef *)target)->owner28, 0x11);
            else
                refresh_world_object(((struct HeroRef *)target)->owner28, 0xD);
            ((struct FigFlags7F *)&gWorld->active->flags7F)->bit3 = 1;
        }
        hero_marker_sync();
        set_slot_value(0x5F, -1);
    }
    if (target == NULL)
        hero_actor_walk((struct HeroRef *)((u8 *)fig + 8));
    else
        hero_actor_stand((struct HeroRef *)((u8 *)fig + 8));

    if ((gWorld->b2BE & 0x40) && target != NULL)
    {
        idx = ~gWorld->active->heroEC;
        switch (gWorld->mode346)
        {
        case 0:
            gWorld->pick34A[0][idx] = gWorld->sel347;
            gWorld->cmdA2C8[idx][0] = gWorld->cmd2C2[0][0];
            gWorld->cmdB2CE[idx][0] = gWorld->cmd2C2[1][0];
            break;
        case 1:
        {
            u32 sel = gWorld->sel348;
            s16 mask = 3 << (sel * 2);
            u32 *party;

            gWorld->pick34A[1][idx] = sel;
            party = (u32 *)((struct PartyHero *)gParty + idx);
            *party = (*party & ~mask) | (gWorld->levels318 & mask);
            gWorld->cmdA2C8[idx][1] = gWorld->cmd2C2[0][1];
            gWorld->cmdB2CE[idx][1] = gWorld->cmd2C2[1][1];
            switch (gWorld->b2BF >> 6)
            {
            case 0:
                ((struct ByteBits *)&gWorld->flagsC)->b2 = 1;
                ((struct ByteBits *)&gWorld->flagsC)->b3 = 1;
                ((struct ByteBits *)&gWorld->flagsC)->b4 = 1;
                ((struct ByteBits *)&gWorld->flagsC)->b5 = 1;
                break;
            case 1:
                ((struct ByteBits *)&gWorld->flagsC)->b2 = 0;
                ((struct ByteBits *)&gWorld->flagsC)->b3 = 0;
                ((struct ByteBits *)&gWorld->flagsC)->b4 = 1;
                ((struct ByteBits *)&gWorld->flagsC)->b5 = 1;
                break;
            case 2:
                ((struct ByteBits *)&gWorld->flagsC)->b2 = 0;
                ((struct ByteBits *)&gWorld->flagsC)->b3 = 0;
                ((struct ByteBits *)&gWorld->flagsC)->b4 = 0;
                ((struct ByteBits *)&gWorld->flagsC)->b5 = 0;
                break;
            }
            break;
        }
        case 2:
        {
            struct Fig *f = ((struct HeroRef *)target)->owner28;
            u32 ok = 0;

            switch (*gWorld->rowPtr2DC)
            {
            case 1:
                if (f->hpF6 < f->hpMaxF8)
                    ok = 1;
                break;
            case 3:
                if ((target[0x76] & 6) == 6)
                    ok = 1;
                break;
            case 11:
                if (f->spFC < f->spMaxFE)
                    ok = 1;
                break;
            case 12:
                if (f->hpF6 < f->hpMaxF8 || f->spFC < f->spMaxFE)
                    ok = 1;
                break;
            case 2:
                switch (f->status12C)
                {
                default:
                    if ((f->h11E & 0xC00) && (f->status120 & 0x38000))
                        ok = 1;
                    break;
                case 0x13:
                    if (!(f->h11E & 0x800))
                        ok = 1;
                    break;
                case 0x14:
                    if (!(f->h11E & 0x400))
                        ok = 1;
                    break;
                }
                if (f->h11E & 0xF1AB)
                    ok = 1;
                break;
            case 13:
            case 14:
                ok = 1;
                break;
            }
            if (ok == 0)
            {
                set_slot_value(0x47, -1);
                return;
            }
            gWorld->pick34A[2][idx] = gWorld->item349;
            gWorld->cmdA2C8[idx][2] = gWorld->cmd2C2[0][2];
            gWorld->cmdB2CE[idx][2] = gWorld->cmd2C2[1][2];
            break;
        }
        }
        if ((target[0x76] & 6) == 4)
            gWorld->slot350[idx] = ((struct HeroRef *)target)->owner28->slotF4;
        if (gWorld->mode346 == 2)
        {
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)state_stop_menu_obj;
            owner->state = state_free_saved_list;
            for (i = 0; i < 8; i++)
                ((struct ByteBits *)((u8 *)gWorld->list[i] + 0x122))->b6 = 0;
            ((struct ByteBits *)&gWorld->b2C0)->b3 = 1;
            state_status_release(gWorld->panel310);
            release_marker_object();
            spawn_linked_children();
            spawn_timer_child();
            sprite_refresh_display();
        }
        else
        {
            set_slot_value(0x60, -1);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)state_active_obj_release;
            owner->state = state_free_saved_list;
            for (i = 0; i < 8; i++)
                ((struct ByteBits *)((u8 *)gWorld->list[i] + 0x122))->b6 = 0;
            ((struct ByteBits *)&gWorld->b2C0)->b3 = 1;
            state_status_release(gWorld->panel310);
            release_marker_object();
            spawn_linked_children();
            spawn_timer_child();
            sprite_refresh_display();
        }
        return;
    }

    hero_select_input();
    i = slot_marker_step(0);
    if (gWorld->b2BF & 0x10)
        return;
    if (i >= 0 && !(((struct SysKeys *)gSys)->keys3E & 0x300))
        return;
    actor = (struct HeroRef *)((u8 *)fig + 8);
    hero_actor_cancel(actor);
    switch (gWorld->mode346)
    {
    case 0:
        if (gWorld->unk33F > 1)
        {
            gWorld->count343 |= 0x80;
            set_world_mode_byte(1);
            set_world_effect(0);
            release_slot4_tiles();
            status_anim_wait();
            set_status_entry(gWorld->cursorB33E, (u32)gWorld->table31C, 0);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_cursor;
            owner->state = state_free_saved_list;
        }
        else
        {
            ((struct FigFlags7F *)((u8 *)actor + 0x77))->bit3 = 0;
            fig->target34 = NULL;
            place_at_active(0xF);
            gWorld->sel347 = 0xFF;
            gWorld->cursor342 |= 0x80;
            set_world_mode_byte(0);
            status_anim_wait();
            set_status_entry(gWorld->cursorB33E, (u32)gWorld->table31C, 0);
            *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_step;
            owner->state = state_free_saved_list;
        }
        break;
    case 1:
        gWorld->cursor344 |= 0x80;
        set_world_mode_byte(3);
        set_world_effect(1);
        status_anim_wait();
        set_status_entry(gWorld->cursorB33E, (u32)gWorld->table31C, 0);
        queue_obj_upload_entry();
        *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_pick_step;
        owner->state = state_free_saved_list;
        break;
    case 2:
        gWorld->unk345 |= 0x80;
        set_world_mode_byte(6);
        set_world_effect(2);
        status_anim_wait();
        set_status_entry(gWorld->cursorB33E, (u32)gWorld->table31C, 0);
        *(u32 *)(gWorkBuf + 0x8E58) = (u32)hero_select_frame;
        owner->state = state_free_saved_list;
        break;
    }
    if (gWorld->cursor342 & 0x80)
        setup_status_panel();
    set_slot_value(0x61, -1);
}
END_NONMATCH
