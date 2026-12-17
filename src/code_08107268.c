#include "global.h"
#include "struct/task_node.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite_mode_bits.h"
#include "struct/scene.h"
#include "struct/effect.h"
#include "struct/menu.h"
#include "struct/sprite.h"
#include "struct/obj.h"
#include "struct/figure.h"
#include "struct/work.h"
#include "battle/battle_display.h"
#include "battle/battle_end.h"
#include "battle/status_markers.h"
#include "battle/turn_states.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_parts.h"
#include "gfx/tile_slots.h"
#include "hero/partner_chase.h"
#include "menu/result_screen.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "script/slot_values.h"
#include "script/part_cmds.h"
#include "struct/sys.h"
#include "struct/world.h"

extern struct World *gWorld;

extern struct Sys gSys;

struct ModeBlock
{
    u8 filler0[0xA];
    u8 mode;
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

struct SavedList
{
    u8 filler0[4];
    void *unk4;
    void *unk8;
};

struct Link2
{
    u8 filler0[0x14];
    u16 unk14;
};

struct Cand
{
    u8 filler0[0x10];
    struct Link2 *link;
};

struct Pos
{
    u8 filler0[0x18];
    s32 x;
    s32 y;
    s32 z;
};

struct Callback
{
    u8 filler0[0x4C];
    void (*fn)(void *);
};

struct Entry
{
    u8 filler0[0xC];
    void *unkC;
    u8 filler10[0x12 - 0x10];
    u16 unk12;
};

struct Chance
{
    u8 filler0[0x28];
    u16 unk28;
    u16 unk2A;
};

/* An OAM entry from the sprite pool, kept in a ring of entries */
struct MarkerNode
{
    s16 x;    /* OAM attr0: despite the name, the screen y (low 8 bits) */
    s16 y;    /* OAM attr1: the screen x (low 9 bits) */
    u16 tile; /* OAM attr2: palette, priority and tile */
    u16 unk6;
    u8 filler8[4];
    struct MarkerNode *prev;
    struct MarkerNode *next;
};

struct MarkerLink
{
    u16 unk0; /* the unit sprite's screen x */
    s16 y2;   /* its screen y */
    u8 filler4[0x12 - 0x4];
    u8 flags12;
    u8 filler13[0x14 - 0x13];
    u16 mask14;
    u8 filler16[0x34 - 0x16];
    struct MarkerNode *poseList;
};

struct MarkerData
{
    u8 filler0[4];
    s8 unk4;
    s8 unk5;
    s8 unk6;
    u8 filler7[0xB - 0x7];
    u8 unkB;
    u8 unkC;
};

struct MarkerDataU6
{
    u8 filler0[6];
    u8 unk6;
};

struct MarkerObj
{
    u32 self0;
    u8 filler4[0xC];
    struct MarkerLink *link;
    u8 filler14[0x7E - 0x14];
    u8 mode7E;
    u8 filler7F[0xE4 - 0x7F];
    struct MarkerData *data;
    u8 fillerE8[0x118 - 0xE8];
    struct Sprite *poseCache;
    u8 filler11C[0x11E - 0x11C];
    u16 flags11E;
    u8 filler120[0x122 - 0x120];
    u8 flags122;
    u8 filler123[0x126 - 0x123];
    u16 timer;
    u8 frame;
    u8 subframe;
};

struct MarkerPool
{
    u8 filler0[2];
    u8 used;
    u8 filler3[0x38 - 0x3];
    struct MarkerNode *free;
};

extern u8 *gWorkBuf;
extern const u16 gEffectCodeTable[];
extern void *gModelCtx;
extern s8 gTable400Timer[];
extern s8 gTable400Y[];
extern u8 gMarkerFrameIndexTable[];
extern s8 gMarkerOffsetXTable[];
extern s8 gMarkerOffsetYTable[];
extern s8 gTable800Lo[];
extern u8 gTable800Hi[];
extern u8 gTable800Ofs[];
extern u8 gTable800Y[];
extern s8 gTable800X[];
extern s8 gTable800X2[];
extern u8 gTable800Flip[];
extern u8 gTable800Tile[];

void display_pause(void);
void obj_detach_active(void *obj);
void sprite_load_tables(u32 index);
void load_table_entries(u16 code);
u32 is_state_busy(void);
s32 rand_below(s32 n, u32 value);
u32 mt19937_next(void);
void draw_fixed_labels(void);
void offset_three_words(u8 *camera, s32 *a, s32 *b, s32 *d, u32 hide);
void ensure_code_entry(u32 id);
void alloc_code_entry(u32 id);
struct TaskNode *task_create_list_4c(void *fn, void *obj);
extern u8 gUnk_02000080;
extern u8 gUnk_02000280;
extern u16 gUnk_0200000C;
extern u16 gUnk_0200001C[];
extern u16 gUnk_0200001E;
extern u16 gGlyphIndexTable[];
extern u32 gMapTable[];
u32 sprite_node_release(struct SpriteNode *node);
struct SpriteObj;
void obj_release_node(struct SpriteObj *obj);
u8 sub_obj_running(void *menu);
void draw_sprite_block(u32 a, u32 b, u32 c, u32 d, u32 e);
void sprite_set_action(struct SpriteObj *obj, s32 mode, s32 image, s32 flags);
struct TaskNode;
struct TaskNode *list_add_task(struct TaskNode **list, void *fn);
void noop_stub_080826AC(void);
void run_sequence_of_obj_b(struct SpriteObj *obj);

/* Menu scroll, middle phase: the scene keeps scrolling, each frame faster (scrollStep grows by 0x19),
 * until the timer runs out; then it plays the scroll sound and moves on to state_menu_scroll_begin. */
void state_menu_scroll_wait(struct Owner *owner)
{
    struct WorldView *world = (struct WorldView *)gWorld;
    u16 *scrollPos = &world->scene->pos40.scroll;
    s32 scrollBase = *scrollPos - 1;
    s32 pixels = owner->scrollStep;

    if (pixels < 0)
    {
        pixels += 0xFF;
    }
    pixels >>= 8;
    *scrollPos = scrollBase - pixels;
    owner->scrollStep += 0x19;
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        set_slot_value((world->figMode2C0 & 4) ? 0xFA : 0xE8, -1);
        owner->timer = 0x28;
        owner->state = state_menu_scroll_begin;
    }
}

/* Clears both palette shadows and marks every palette dirty (gSys[0] is objPalDirty, gSys[1] bgPalDirty),
   clears the menu's unk44 flag, and starts the timer task that finishes the menu clear. */
void menu_init_clear(void)
{
    gWorld->menu248->unk44 = 0;
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, &gUnk_02000080, 0x200);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, &gUnk_02000280, 0x200);
    gSys.objPalDirty = 0xFFFF;
    gSys.bgPalDirty = 0xFFFF;
    task_create_list_4c(state_clear_menu_flag_and_end, 0)->timer = 0x20;
}

/* Counts the owner's timer down; when it runs out, clears the world's menu flag and ends the state. */
void state_clear_menu_flag_and_end(struct Owner *owner)
{
    u16 timer = owner->timer;
    s16 signedTimer = owner->timer;

    if (signedTimer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct WorldView *world = (struct WorldView *)gWorld;
        s32 flags = world->flags2BF;
        s32 mask = ~0x20;

        mask &= flags;
        world->flags2BF = mask;
        owner->state = NULL;
    }
}

/* Menu state that brakes the scene scroll: each frame it moves the scroll down by 1 plus the owner's
 * scrollStep (8.8 fixed point) and adds 25 to scrollStep. Once the scroll is at or below zero it is
 * pinned to 0 and the owner's state is cleared. */
void state_menu_scroll_stop(struct Owner *owner)
{
    register struct Owner *menu asm("r2") = owner;
    struct WorldView *world = (struct WorldView *)gWorld;
    u16 *scrollPtr = &world->scene->pos40.scroll;
    s32 pos = *scrollPtr - 1;
    s32 speed = menu->scrollStep, newPos;
    if (speed < 0)
        speed += 0xFF;
    newPos = pos - (speed >> 8);
    pos = 0;
    *scrollPtr = newPos;
    menu->scrollStep += 25;
    scrollPtr = &world->scene->pos40.scroll;
    if ((s16)*scrollPtr <= 0)
    {
        *scrollPtr = pos;
        menu->state = 0;
    }
}

/* Menu scroll, first phase: while the owner's timer runs, moves the scene scroll one step per frame
 * and counts the timer down. When it reaches zero, clears the scroll step and moves on to state_menu_scroll_stop. */
void state_menu_scroll_begin(struct Owner *owner)
{
    s32 timer = owner->timer;

    if (timer != 0)
    {
        gWorld->scene->pos40.scroll++;
        owner->timer--;
    }
    else
    {
        owner->scrollStep = timer;
        owner->state = state_menu_scroll_stop;
    }
}

/* Menu state: sets bit 0 of the BG2CNT shadow, clears the shadow word at 0x0200001E and the
   register it feeds, fills 0x20 words at VRAM 0x06008000 with 0x11111111, then waits 0x40
   frames in state_menu_scroll_wait with the scroll step reset. */
void state_menu_clear_vram(struct Owner *owner)
{
    vu16 *bg = (vu16 *)&gUnk_0200000C;

    *bg |= 1;
    bg += 8;
    *(vu16 *)&gUnk_0200001E = 0;
    *bg = *(vu16 *)&gUnk_0200001E;
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0x11111111, (void *)0x06008000, 0x20);
    owner->timer = 0x40;
    owner->scrollStep = 0;
    owner->state = state_menu_scroll_wait;
}

/* Menu-open state: counts the owner's timer down, then once both of the world's pending fields (unk27C,
 * unk280) are clear it pauses the display, sets a 0x20-frame timer and moves on to state_menu_slide_in. */
void state_wait_menu_clear(struct Owner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        struct WorldView *world = (struct WorldView *)gWorld;

        if ((world->unk27C | world->unk280) == 0)
        {
            display_pause();
            owner->timer = 0x20;
            owner->state = state_menu_slide_in;
        }
    }
}

/* Opens the menu: sets bit 5 on the figure and sprite mode fields of the world, loads the menu
   sprite's code, fills its 0x500-byte VRAM block and starts state_menu_build as a task. */
void menu_open_setup(void)
{
    struct WorldView *world = (struct WorldView *)gWorld;

    ((struct SpriteModeBits *)&world->figMode2C0)->bit5 = 1;
    ((struct SpriteModeBits *)&world->flags2BF)->bit5 = 1;
    ensure_code_entry(0x7009);
    alloc_code_entry(0x7009);
    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0x80008000, (void *)0x0600F800, 0x500);
    task_create_list_4c(state_menu_build, 0)->timer = 0;
}

/* Marker sequence, first step for the marker hero (hero33F: 0 = A, 1 = B): waits until that hero's sprite
   reports flag 8, then sets a timer of 8 and hands over to state_heroes_anim_stop. */
void state_hero_sprite_check(struct Owner *owner)
{
    struct Obj *hero = (struct Obj *)gWorld->slots[gWorld->hero33F + 6];

    if (((struct Sprite *)hero->y)->flags.byte & 8)
    {
        owner->timer = 8;
        owner->state = state_heroes_anim_stop;
        owner->state(owner);
    }
}

/* Marker sequence, final step for the marker hero (hero33F: 0 = A, 1 = B): counts the timer down, then
   once it runs out plays action 2 on that hero's body, restarts the timer, hands over to
   state_marker_gfx_place and plays the hero's sound (0xF3 for A, 0x103 for B). */
void state_hero_anim_then_notify(struct Owner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        sprite_set_action((struct SpriteObj *)((u8 *)((struct Obj *)gWorld->slots[gWorld->hero33F + 6]) + 8), 2, 0, 0);
        owner->timer = 0x20;
        owner->state = state_marker_gfx_place;
        owner->state(owner);
        set_slot_value(gWorld->hero33F ? 0x103 : 0xF3, -1);
    }
}

/* Counts the owner's timer down. When it runs out, detaches the owner's sprite, restarts the timer at
 * 0x20 and moves on to state_hero_anim_then_notify, which runs at once. */
void state_marker_reset_then_anim(struct Owner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        obj_detach_active(owner->sprite);
        owner->timer = 0x20;
        owner->state = state_hero_anim_then_notify;
        owner->state(owner);
    }
}

/* Counts the owner's timer down; when it runs out, detaches the owner's sprite, sets the timer to 16 and
   runs state_marker_text_place. */
void state_marker_reset_then_text(struct Owner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer != 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        obj_detach_active(owner->sprite);
        owner->timer = 0x10;
        owner->state = state_marker_text_place;
        owner->state(owner);
    }
}

/* Loads the marker's graphics (codes 0x2038, 0x2067 and the standing sprite of the active brother: 0x204E
   when gWorld->unk340 is set, else hero A's 0x2001), then shows the marker after 4 frames. */
void state_queue_texts(struct Owner *owner)
{
    s32 standingCode;

    ensure_code_entry(0x2038);
    ensure_code_entry(0x2067);
    standingCode = gWorld->hero340 ? 0x204E : 0x2001;
    ensure_code_entry(standingCode);
    alloc_code_entry(0x2038);
    alloc_code_entry(0x2067);
    alloc_code_entry(gWorld->hero340 ? 0x204E : 0x2001);
    owner->timer = 4;
    owner->state = state_marker_show;
    owner->state(owner);
}

/* Adds one symbol 0x200 to the player. A random roll out of 100 picks its rarity: kind 1 for most rolls,
 * kind 2 above 0x5B and kind 3 above 0x61. */
void add_random_symbol_200(void)
{
    s32 roll = rand_below(100, mt19937_next());
    s32 tier;

    tier = roll >= 0;
    if (roll > 0x5B)
    {
        tier++;
    }
    if (roll > 0x61)
    {
        tier++;
    }
    symbol_add(0x200, tier);
}

/* Adds the symbol of a battle part to the player's symbols, with a chance: a sure drop (sure != 0) always
 * adds the symbol in unk28, otherwise the symbol in unk2A is added when a roll of 0-30 falls under its
 * 5-bit chance plus bonus. The symbol id is the value's top 11 bits. */
void chance_add_symbol(struct Chance *chance, s32 bonus, s32 sure)
{
    u32 value;

    if (chance == 0)
    {
        return;
    }
    if (sure == 0)
    {
        u32 bits = ((u8 *)chance)[0x2A];
        s32 chanceRoll = ((bits << 27) >> 27) + bonus;

        if (chanceRoll <= rand_below(0x1F, mt19937_next()))
        {
            return;
        }
        value = chance->unk2A;
    }
    else
    {
        value = chance->unk28;
    }
    value >>= 5;
    if (value != 0)
    {
        symbol_add(value, 1);
    }
}

/* Copies the owner's block mode into the world's mode byte, then refreshes the slot markers. */
void copy_obj_mode_to_world(struct Owner *owner)
{
    gWorld->stateByte = owner->block->mode;
    update_slot_markers();
}

/* Stores the world's new game mode (mode3A5) and sets flags0B bit 6 (0x40) to flag the change. */
void set_world_mode_byte(u8 mode)
{
    s32 flags;

    gWorld->unk3A5 = mode;
    flags = gWorld->flags0B.byte;
    gWorld->flags0B.byte = flags | 0x40;
}

/* Counts the owner's timer down; once it runs out, parks the owner's sprite at screen (0x78, 0x40),
 * clears its bit 4 and bits 1-2, sets bit 1 of its flags, and returns the owner to state 0. */
void state_sprite_park(struct Owner *owner)
{
    struct Sprite *sprite = owner->sprite;
    u16 timer = owner->timer;
    s16 signedTimer = owner->timer;

    if (signedTimer > 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        s32 spriteFlags = sprite->flags.byte;
        s32 mask = ~0x10;

        mask &= spriteFlags;
        sprite->x = 0x78;
        sprite->y = 0x40;
        mask &= ~6;
        sprite->flags.byte = mask | 2;
        owner->state = 0;
    }
}

/* Waits for the target object's sprite to finish its animation (flags bit 0x08). Then the owner moves on
   to state_hero_select_confirm. */
void state_wait_obj_active(struct Owner *owner)
{
    if (((struct Sprite *)((struct Obj *)owner->fig)->y)->flags.byte & 8)
    {
        owner->state = state_hero_select_confirm;
    }
}

/* Draws the owner's number, right-aligned at x 0xB8 on the level-up stat row (gWorld->pose342,
 * 16 px rows, offset 0x28). When the sprite's flag 8 is set, releases the sprite and moves on to
 * state_cursor_anim_step. */
void state_pose_draw_free(struct Owner *owner)
{
    s32 rowY = (gWorld->cursor342 << 4) + 0x28;
    s32 number = owner->index;
    s32 rightX = number_right_edge(number, 0xB8);

    draw_digits_c0_p11(number, rightX, rowY, 0);
    if (owner->sprite->flags.byte & 8)
    {
        obj_release_node((struct SpriteObj *)owner->sprite);
        owner->timer = 0;
        owner->state = state_cursor_anim_step;
    }
}

/* Digit entry for one column: the digit keeps spinning (draw_digit_cycle, with posY * 3 frames per
   digit). When the cycle's low 11 bits are zero the column is locked in and posY moves on to the next
   column; after column 7 the state goes on to state_draw_value_step. */
void state_fx_step_counter(struct Owner *owner)
{
    u16 old;
    u32 cycle = draw_digit_cycle(owner, owner->posY * 3);
    u32 masked;

    owner->timer = cycle;
    masked = cycle & 0x7FF;
    if (masked == 0)
    {
        old = owner->posY;
        owner->posY = old + 1;
        if ((s16)old > 7)
        {
            owner->timer = masked;
            owner->state = state_draw_value_step;
        }
    }
}

/* Once the stat row cursor (gWorld->obj278) has its sprite's flag 0x08 set, plays its action 5, sets
 * the sprite's unk20 to 0x10 and moves owner on to state_select_pose. */
void state_obj_anim_5_when_active(struct Owner *owner)
{
    struct Owner *cursor = gWorld->obj278;

    if (cursor->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)cursor, 5, 0, 0);
        cursor->sprite->animSpeed = 0x10;
        owner->state = state_select_pose;
    }
}

// Clears the BG3 scroll shadow (gUnk_0200001C: the x, y scroll the map is drawn at), copies the
// map's frame tile rows into the map source, adds the list task state_init_map_tiles, then moves
// on to state_hero_entry_timeline and starts the song-slot 0x36 cue.
void state_map_copy_and_list(struct Owner *owner)
{
    void *mapSrc;

    gUnk_0200001C[0] = 0;
    mapSrc = gWorld->slot4;
    copy_map_rect_add(mapSrc, 0, 0xC, 5, 6, 0xC,
                      (void *)(*(u32 *)((gGlyphIndexTable[0x26] << 2) + (u32)gMapTable) + (u32)gMapTable), 0x9200);
    ((struct WorldView *)gWorld)->listOut374 = list_add_task((struct TaskNode **)(&gWorld->list4C), state_init_map_tiles);
    owner->state = state_hero_entry_timeline;
    set_slot_value(0x36, -1);
}

// State handler: draws the owner's index as a number, left-aligned 8 pixels right of and 8 pixels above
// the owner's position.
void draw_obj_at_xy(struct Owner *owner)
{
    draw_digits_49_p11(owner->index, owner->posX + 8, owner->posY - 8, 0);
}

/* Once the world is free, adds a list task (state_wait_result_then_close) that waits for the result,
   copies the figure's X position and target into it, and moves the figure on to state_figure_jump_start. */
void state_spawn_list_entry(struct Owner *owner)
{
    if (!(u8)is_state_busy())
    {
        struct Entry *entry = (struct Entry *)list_add_task((struct TaskNode **)(&gWorld->list4C), state_wait_result_then_close);

        s32 posX = owner->posX;

        entry->unk12 = posX;
        entry->unkC = (struct Obj *)owner->fig;
        owner->state = state_figure_jump_start;
    }
}

/* Draws the owner's target value as hex digits at its position. Bit 12 of the timer (set) right-aligns the digits to the number's right edge. */
void draw_entry_flags(struct Owner *owner)
{
    void *value = (struct Obj *)owner->fig;
    s32 x = owner->posX;
    s32 y = owner->posY;
    u16 timer = owner->timer;

    draw_digits_49_p11((s32)value, x, y, ((s16)timer >> 12) & 1);
}

/* Counts the owner's timer down. When it runs out and the world is free ((u8)is_state_busy() is 0), spawns the
   record object 0x7002, loads its record 0, pauses the display and moves on to state_heroes_walk_to_end. */
void state_load_record_when_free(struct Owner *owner)
{
    u16 timer = owner->timer;

    if (owner->timer > 0)
    {
        owner->timer = timer - 1;
    }
    else
    {
        u8 busy = (u8)is_state_busy();

        if (busy == 0)
        {
            void *obj = spawn_obj_by_id(0x7002, 0, 0, 0);

            obj_load_record(obj, 0, -1, 0, busy);
            display_pause();
            owner->state = (void (*)(struct Owner *))state_heroes_walk_to_end;
        }
    }
}

/* Battle state: sets the old effect's mode (flags5 bits 0-1) to 1, clears bit 6 of the flags
   byte at +0x122 of all 8 slot objects, goes on to state_wait_free_then_2199, marks flag
   0x20000000 pending and loads the fixed label entries. */
void state_clear_hero_flags(struct Owner *owner)
{
    struct Effect *effect = gWorld->oldEffect;
    s32 flags = effect->flags5;
    s32 mask = ~3;
    s32 i;

    mask &= flags;
    flags = mask | 1;
    effect->flags5 = flags;
    for (i = 0; i < 8; i++)
    {
        u8 *slotFlags = (u8 *)((struct Obj *)gWorld->slots[i]) + 0x122;

        *(s8 *)slotFlags &= ~0x40;
    }
    owner->state = state_wait_free_then_2199;
    set_cur_flags_pending(0x20000000);
    draw_fixed_labels();
}

/* Sets the old effect's mode to 2 (the low two bits of flags5), moves the owner on to state_apply_hero_stats
   and requests the 0x200000 update. */
void state_effect_mode_2(struct Owner *owner)
{
    struct Effect *effect = gWorld->oldEffect;
    s32 flags = effect->flags5;
    s32 mask = ~3;

    mask &= flags;
    flags = mask | 2;
    effect->flags5 = flags;
    owner->state = state_apply_hero_stats;
    set_cur_flags_pending(0x200000);
}

/* Ends the current effect: clears its low two flag bits, releases the slot objects and mark callbacks,
 * starts song 0xB on slot 1, then moves the owner on to the result-effects state. */
void state_effect_release(struct Owner *owner)
{
    struct Effect *effect = gWorld->oldEffect;
    s32 flags = effect->flags5;
    s32 mask = ~3;

    mask &= flags;
    effect->flags5 = mask;
    set_mark_callbacks();
    release_slot_objects();
    set_slot_target(1, 0xB, -1);
    owner->state = (void (*)(struct Owner *))state_play_result_effects;
    set_cur_flags_pending(0x400000);
}

/* Waits until the world's object list is idle and bit 2 of flags2BF is clear. Then, if the menu is in mode 2, it clears
 * both mark states, and it moves the owner on to world_objects_tick. */
void state_wait_menu_ready(struct Owner *owner)
{
    if (world_list_idle())
    {
        struct WorldView *world = (struct WorldView *)gWorld;

        if ((world->flags2BF & 4) == 0)
        {
            if (world->menuMode346 == 2)
            {
                set_mark_state(0, 0);
                set_mark_state(1, 0);
            }
            owner->state = (void (*)(struct Owner *))world_objects_tick;
        }
    }
}

/* Counts the owner's timer down one step; once it has run out and no state is busy, refreshes the slot markers and moves on to state_update_hero_markers. */
void state_countdown_then_clear(struct Owner *owner)
{
    s32 timer = (u16)owner->timer - 1;

    owner->timer = timer;
    if ((s16)timer <= 0)
    {
        if (!(u8)is_state_busy())
        {
            update_slot_markers();
            owner->state = (void (*)(struct Owner *))state_update_hero_markers;
        }
    }
}

/* Once no task is pending on the world (task310 is clear), runs the sequence for the current object
 * (at curObj + 8), hands the owner back to world_mode_step and sets flags 4. */
void state_active_obj_release(struct Owner *owner)
{
    struct WorldView *world = (struct WorldView *)gWorld;

    if (world->task310 == 0)
    {
        u8 *curObj = world->curObj;

        noop_stub_080826AC();
        run_sequence_of_obj_b((struct SpriteObj *)(curObj + 8));
        owner->state = (void (*)(struct Owner *))world_mode_step;
        set_cur_flags_both(4);
    }
}

/* Waits until the game is not busy and flags0B bit 2 is clear. Then it starts the pair at curObj + 8,
   takes one from the item count in unk349 and clears that slot to 0xFF (none), and moves to
   state_update_hero_markers with flag 8 set. */
void state_obj_release_when_free(struct Owner *owner)
{
    if (!(u8)is_state_busy())
    {
        if ((gWorld->flags0B.byte & 4) == 0)
        {
            pair_begin((struct Actor *)(gWorld->active + 8));
            change_item_count(gWorld->item349, -1);
            gWorld->item349 = 0xFF;
            owner->state = (void (*)(struct Owner *))state_update_hero_markers;
            set_cur_flags(8);
        }
    }
}

/* Once no task is pending on the world, loads the sprite tables for the
 * current item and moves the object to state_obj_release_when_free. */
void state_stop_menu_obj(struct Owner *owner)
{
    struct WorldView *world = (struct WorldView *)gWorld;

    if (world->task310 == 0)
    {
        sprite_load_tables(world->unk349);
        owner->state = state_obj_release_when_free;
        set_cur_flags_both(4);
    }
}

/* Frees the saved list the menu owner was holding: releases its sprite nodes (if any) and its node,
   then goes back to the state saved in gWorkBuf. */
void state_free_saved_list(struct Owner *owner)
{
    void **slot = &((struct WorldView *)gWorld)->savedList;
    struct SpriteNode *node = ((struct SavedList *)*slot)->unk8;

    while (node != NULL)
        node = (struct SpriteNode *)sprite_node_release(node);
    obj_release_node(((struct SavedList *)*slot)->unk4);
    ((struct SavedList *)*slot)->unk4 = 0;
    *slot = 0;
    owner->state = ((struct Work *)gWorkBuf)->savedState;
}

/* Opens the menu from the active state, once the game is no longer busy: the owner waits for the menu
 * to be ready (state_wait_menu_ready), the current object's flags 0x100 are set, the menu entry part of
 * the current object is reset, and bit 2 of flags2BF is set. */
void state_menu_open_active(struct Owner *owner)
{
    if (!(u8)is_state_busy())
    {
        s32 flags;

        owner->state = state_wait_menu_ready;
        set_cur_flags_both(0x100);
        reset_entry_part((struct OwnerObj *)((struct WorldView *)gWorld)->unk244, gWorld->active[0xF4],
                         *(u32 *)(gWorld->active + 0xE8));
        flags = gWorld->flags2BF.byte;
        gWorld->flags2BF.byte = flags | 4;
    }
}

/* Steps the figure picked by figMode2C0's low bit until its motion is done; then sets that figure to
   action 4, the figure selected by figMode2C0 bit 2 to action 9, and hands the owner over to figure_sync_step. */
void state_show_figs(struct Owner *owner)
{
    struct WorldView *world = (struct WorldView *)gWorld;
    u32 figSide = ((u32)world->figMode2C0 << 29) >> 31;
    s32 movingIdx = 1;
    struct Owner *moving;

    movingIdx ^= figSide;
    moving = (struct Owner *)((u8 *)world->fig80[movingIdx] + 8);
    if (step_motion((struct Actor *)moving) == 0)
    {
        struct Owner *selected;
        u32 figMode = gWorld->figMode2C0.byte;
        s32 selOffset = 4;
        u8 *figs;

        selOffset &= figMode;
        figs = (u8 *)gWorld + 0x80;
        selected = (struct Owner *)((u8 *)*(struct Obj **)(figs + selOffset) + 8);
        sprite_set_action((struct SpriteObj *)moving, 4, 0, 0);
        sprite_set_action((struct SpriteObj *)selected, 9, 0, 0);
        owner->state = (void (*)(struct Owner *))figure_sync_step;
    }
}

/* Waits until the figure that figMode2C0 bit 2 does not pick has its sprite flag bit 3 set; then hands the owner
 * over to state_camera. */
void state_fig_active_call(struct Owner *owner)
{
    struct WorldView *world = (struct WorldView *)gWorld;
    u32 figSide = ((u32)world->figMode2C0 << 29) >> 31;
    s32 figIndex = 1;
    struct Figure *fig;

    figIndex ^= figSide;
    fig = world->fig80[figIndex];
    if (fig->link->flags.byte & 8)
    {
        owner->state = (void (*)(struct Owner *))state_camera;
        owner->state(owner);
    }
}

/* Runs the current object's callback (its fn at +0x4C) if it has one. Otherwise the owner goes back
   to the state saved in gWorkBuf->savedState and runs that. */
void state_call_active_callback(struct Owner *owner)
{
    struct Callback *obj = (struct Callback *)(gWorld->active + 8);

    if (obj->fn != 0)
    {
        obj->fn(obj);
    }
    else
    {
        owner->state = ((struct Work *)gWorkBuf)->savedState;
        owner->state(owner);
    }
}

/* Unless the current object's flag byte (0x122) has bit 5 (0x20) set, switches the owner to the
   state saved in the work buffer and runs it once right away. */
void state_call_saved_if_flag(struct Owner *owner)
{
    u8 *curFlags = gWorld->active + 0x122;

    if ((*curFlags & 0x20) == 0)
    {
        owner->state = ((struct Work *)gWorkBuf)->savedState;
        owner->state(owner);
    }
}

/* Waiting for the current object to settle: a pending flag (bit 1 of flags0B) is cleared first. Then, while the
 * object's timer at +0xF6 runs, the owner goes on to state_update_bits once its bits 0x38 (+0x7E) are clear.
 * When the timer is 0 and no state is busy, it chooses the hero. */
void state_obj_wait_then_select(struct Owner *owner)
{
    struct WorldView *world = (struct WorldView *)gWorld;
    u8 *curObj = world->curObj;
    s32 flags = world->flags0B;

    if (flags & 2)
    {
        s32 cleared = ~2;

        cleared &= flags;
        world->flags0B = cleared;
    }
    else if (*(s16 *)(curObj + 0xF6) != 0)
    {
        if ((curObj[0x7E] & 0x38) == 0)
        {
            owner->state = (void (*)(struct Owner *))state_update_bits;
        }
    }
    else if (!(u8)is_state_busy())
    {
        owner->state = (void (*)(struct Owner *))state_choose_hero;
    }
}

/* Waits on world flag bit 1 (flags0B): while it is set, clears it. Once it is clear, puts the owner
 * back into the state saved in gWorkBuf (the state it had before the flag was raised). */
void state_restore_saved_when_flag(struct Owner *owner)
{
    struct WorldView *world = (struct WorldView *)gWorld;
    s32 flags = world->flags0B;

    if (flags & 2)
    {
        s32 mask = ~2;

        mask &= flags;
        world->flags0B = mask;
    }
    else
    {
        owner->state = ((struct Work *)gWorkBuf)->savedState;
    }
}

/* Once the world is free, spawns the owner's effect (picked by its index) at the current object's
   position, offset by two units on y and two units down in height, then moves on to state_move. */
void state_place_sprite_at_obj(struct Owner *owner)
{
    struct Pos *pos;
    u8 *obj;

    if ((u8)is_state_busy() == 0)
    {
        obj = gWorld->active;
        pos = (struct Pos *)obj;
        effect_spawn_at(gEffectCodeTable[(u16)owner->index], pos->x / 0x100, pos->y / 0x100 + 2, pos->z / 0x100 - 2, (struct Actor *)(obj + 8));
        owner->state = (void (*)(struct Owner *))state_move;
    }
}

/* Picks the owner's effect from its status (kept in scrollStep): 1 gives effect 0, 2 gives effect 8,
 * anything else gives effect 0xE. Loads that effect's code, then moves on to state_place_sprite_at_obj. */
void state_select_by_status(struct Owner *owner)
{
    s16 status = owner->scrollStep;
    u16 effectIndex;

    if (status != 1)
    {
        effectIndex = 0xE;
        if (status == 2)
        {
            effectIndex = 8;
        }
    }
    else
    {
        effectIndex = 0;
    }
    owner->index = effectIndex;
    owner->state = state_place_sprite_at_obj;
    load_table_entries(gEffectCodeTable[(u16)owner->index]);
}

/* Once the menu is done: points the mark callbacks at panel_slide_end, draws the
   active candidate's sprite, and starts a 12-frame pause before state_wait_then_clear. */
void state_wait_result_then_close(struct Owner *owner)
{
    if (sub_obj_running(gWorld->menu248) != 1)
    {
        struct Obj *target = (struct Obj *)owner->fig;
        struct Cand *cand;

        set_mark_callbacks();
        cand = (struct Cand *)active_candidate((struct Rec *)target);
        if (cand != 0)
        {
            draw_sprite_block(4, 0, 0x20, 0, cand->link->unk14);
        }
        owner->timer = 0xC;
        owner->state = state_wait_then_clear;
    }
}

/* Draws this owner's number, right-aligned at x 0xB8 on the row of the world's pose342 (16 px rows,
 * offset 0x28). After ten frames it queues state_scroll_clamp_then_finish on the world's task list
 * and moves on to state_add_points_to_hero. */
void state_cursor_anim_step(struct Owner *owner)
{
    s32 row_y = (gWorld->cursor342 << 4) + 0x28;
    s32 number = owner->index;
    s32 right_x = number_right_edge(number, 0xB8);

    draw_digits_c0_p11(number, right_x, row_y, 0);
    owner->timer++;
    if ((s16)owner->timer > 9)
    {
        list_add_task((struct TaskNode **)(&gWorld->list4C), state_scroll_clamp_then_finish);
        owner->timer = 0;
        owner->state = state_add_points_to_hero;
    }
}

/* Waits while the world's flag 4 is set or the state is busy. Once both are clear, runs
 * candidate_dispatch and moves the owner to state_fig_flags_reset. */
void state_wait_free_then_2199(struct Owner *owner)
{
    if ((gWorld->flags0B.byte & 4) == 0)
    {
        if (!(u8)is_state_busy())
        {
            candidate_dispatch();
            owner->state = (void (*)(struct Owner *))state_fig_flags_reset;
        }
    }
}

/* Task: slides the level-up scroll arrows right, 3 px a frame (8.8 fixed point). Once they are
 * past screen x 0x103 it releases them and the marker, clears the scroll pointer and ends the state. */
void state_scroll_clamp_then_finish(struct Owner *owner)
{
    struct Scroll *arrows = gWorld->scrollObj37C;
    struct Scroll *cursor = (struct Scroll *)gWorld->obj278;
    s32 pos;
    s32 x;
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    pos = arrows->pos10 + 0x300;
    arrows->pos10 = pos;
    cursor->pos10 = pos;
    x = arrows->pos10;
    if (x < 0)
    {
        x += 0xFF;
    }
    x >>= 8;
    screenX = x;
    screenY = 0;
    screenZ = 0;
    offset_three_words(gWorld->focus24C, &screenX, &screenY, &screenZ, 0);
    if (screenX > 0x103)
    {
        release_marker_object();
        obj_release((struct PoolObj *)arrows);
        gWorld->scrollObj37C = 0;
        owner->state = 0;
    }
}

/* State handler: counts owner->timer down one per frame. At zero it pauses the display and clears
 * owner->state, which ends the wait. */
void state_wait_then_clear(struct Owner *owner)
{
    s32 timer = owner->timer;

    if (timer != 0)
    {
        owner->timer--;
    }
    else
    {
        display_pause();
        owner->state = NULL;
    }
}

extern void *gModelCtx;
