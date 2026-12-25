#ifndef GUARD_BATTLE_BATTLE_HUD_H
#define GUARD_BATTLE_BATTLE_HUD_H

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/items.h"
#include "struct/task.h"

/* The ring of command blocks around the active bro (World.commandRing) */
struct CommandRing
{
    struct TaskNode *next;
    void (*fn)(struct CommandRing *);
    u8 filler8[4];
    u8 *kinds; /* of each block (0x7F: a blank one, else added to base); NULL: only the block to go back */
    s16 index; /* the block in front */
    s16 count; /* blocks to set up */
    s16 base;
    s16 shown;    /* blocks on the ring now */
    s16 hopSpeed; /* vertical speed of the block in front while it hops */
};

/* A command block that flies in an arc from `start` (in pixels) to its target */
struct BlockFlight
{
    struct TaskNode *next;
    void (*fn)(struct BlockFlight *);
    struct Actor *obj;
    u8 fillerC[4];
    s16 progress; /* 0 to 0x4000 */
    s16 startX;
    s16 startY;
};

/* The window at the bottom with hints about the active bro (World.hintWindow) */
struct HintWindow
{
    struct TaskNode *next;
    void (*fn)(struct HintWindow *);
    u8 filler8[4];
    struct RasterNode *windowLine; /* sets the window up at its first scanline */
    u8 filler10[2];
    s16 scroll; /* of the text, 8.8 fixed point */
    u8 filler14[2];
    s16 holdTime; /* frames before the text starts to scroll */
    s16 fits;     /* the text is narrow enough to stay still */
};

/* ListWindow.kind: it is to be drawn anew */
#define LIST_NEW 0x80000000

/* The window with one of the lists of enum BattleList (World.listWindow) */
struct ListWindow
{
    struct TaskNode *next;
    void (*fn)(struct ListWindow *);
    u8 *items;
    u32 kind; /* 0-2; LIST_NEW */
    s16 row;
    u8 filler12[2];
    s16 scroll; /* 8.8 fixed point */
    s16 count;  /* rows */
};

/* What the hint window tells about (World.hintMode) */
enum HintMode
{
    HINT_COMMANDS = 0,
    HINT_SOLO_LIST = 1,
    HINT_SOLO_TARGET = 2,
    HINT_BROS_LIST = 3,
    HINT_BROS_TARGET = 5,
    HINT_ITEM_LIST = 6,
    HINT_ITEM_TARGET = 7
};

/* Actions of SPRITE_BATTLE_ICONS. From the cursors on there are always two, for Mario's button and then for
 * Luigi's. */
enum BattleIcon
{
    /* 0-4: a command block (enum BattleCommand), 5-8: greyed out (COMMAND_GREYED) */
    CURSOR_LIST = 9,
    CURSOR_LIST_BARRED = 11, /* the entry can't be used now */
    CURSOR_ON_ENEMY = 13,
    CURSOR_ON_ACTIVE = 15, /* the bro whose turn it is */
    CURSOR_ON_BRO = 17,
    CURSOR_ADVANCED = 19, /* CURSOR_LIST at a Bros. Attack with an advanced form, in English */

    ICON_TARGET_MARK = 22, /* under each enemy that is hit */
    ICON_DODGE_JUMP = 23,  /* over a bro in the enemies' turn */
    ICON_DODGE_HAMMER = 25,
    ICON_DODGE_NO_JUMP = 27, /* he can't (STATUS_NO_JUMP) */
    ICON_DODGE_NO_HAMMER = 29,
    CURSOR_ADVANCED_FRENCH = 31 /* and so on in the order of the languages */
};

/* Sets `useful` when an item of that kind would do something for the bro: he lacks HP or BP, is down, or has
 * a status it ends (weight counts when it has a time limit or is not the one his gear gives him). */
#define CHECK_ITEM_USEFUL(itemKind, bro, useful)                                                          \
    switch (itemKind)                                                                                     \
    {                                                                                                     \
    case ITEM_KIND_HEAL_HP:                                                                               \
        if ((bro)->body.mode.side == SIDE_HERO && (bro)->hp < (bro)->maxHp)                               \
            useful = 1;                                                                                   \
        break;                                                                                            \
                                                                                                          \
    case ITEM_KIND_REVIVE:                                                                                \
        if ((bro)->body.mode.side == SIDE_OUT)                                                            \
            useful = 1;                                                                                   \
        break;                                                                                            \
                                                                                                          \
    case ITEM_KIND_HEAL_BP:                                                                               \
        if ((bro)->body.mode.side == SIDE_HERO && (bro)->bp < (bro)->maxBp)                               \
            useful = 1;                                                                                   \
        break;                                                                                            \
                                                                                                          \
    case ITEM_KIND_HEAL_HP_BP:                                                                            \
        if ((bro)->body.mode.side == SIDE_HERO && ((bro)->hp < (bro)->maxHp || (bro)->bp < (bro)->maxBp)) \
            useful = 1;                                                                                   \
        break;                                                                                            \
                                                                                                          \
    case ITEM_KIND_CURE:                                                                                  \
        if ((bro)->body.mode.side != SIDE_HERO)                                                           \
            break;                                                                                        \
                                                                                                          \
        switch ((bro)->gearEffect[WORN_PANTS])                                                            \
        {                                                                                                 \
        case GEAR_EFFECT_LIGHT:                                                                           \
            if (!((bro)->status & STATUS_LIGHT))                                                          \
                useful = 1;                                                                               \
            break;                                                                                        \
        case GEAR_EFFECT_HEAVY:                                                                           \
            if (!((bro)->status & STATUS_HEAVY))                                                          \
                useful = 1;                                                                               \
            break;                                                                                        \
        default:                                                                                          \
            if (((bro)->status & STATUS_WEIGHT) && ((bro)->turns.weight != 0u))                           \
                useful = 1;                                                                               \
            break;                                                                                        \
        }                                                                                                 \
                                                                                                          \
        if ((bro)->status & STATUS_CURABLE)                                                               \
            useful = 1;                                                                                   \
        break;                                                                                            \
                                                                                                          \
    case ITEM_KIND_BATTLE_POW:                                                                            \
    case ITEM_KIND_BATTLE_DEF:                                                                            \
        useful = 1;                                                                                       \
        break;                                                                                            \
    }

void bro_jump_try(s32 index);
void bro_jump_wait(struct TaskNode *task);
void bro_jump_start(struct TaskNode *task);
void bro_jump_rise(struct TaskNode *task);
void bro_jump_fall(struct TaskNode *task);
void bro_jump_land(struct TaskNode *task);

void command_ring_fill(struct CommandRing *ring);
void command_ring_open(struct CommandRing *ring);
void command_ring_close(struct CommandRing *ring);
void command_ring_update(struct CommandRing *ring);
void command_ring_draw_labels(void);
struct BlockFlight *command_block_fly(struct Actor *block, s32 x, s32 y, s32 height, s32 peak);
void command_block_fly_step(struct BlockFlight *task);
s32 command_ring_move_cursor(u32 cursor, u32 count);
s32 command_block_check_hit(u32 slot);

void draw_big_number_rolling(u32 oldDigits, u32 newDigits, s32 x, s32 y, u32 angle);
void draw_number_rolling(u32 oldDigits, u32 newDigits, s32 x, s32 y, u32 angle);
void draw_battle_number_scaled(u32 digits, s32 x, s32 y, s32 scale, s32 centred);
void cursor_place(s32 x, s32 y, s32 z, s32 mode, u32 picture);
void cursor_point_at_part(struct ActorPart *part, s32 action);
void cursor_place_in_list(s32 index, s32 list, s32 highlighted, s32 modeBase);
void bros_level_icon_step(u16 block);
void hint_window_show_text(struct HintWindow *task);
void hint_window_scroll_text(struct RasterNode *task);

void list_window_show(s32 kind);
void list_window_set_registers(void);
void list_window_fill(struct ListWindow *list);
void list_window_draw_sprites(struct ListWindow *list);
void hint_window_slide_out(struct RasterNode *line);
void info_line_open(void);
void hint_window_open_sliding(void);
void hint_window_slide_in(struct RasterNode *line);

struct TaskNode *hp_panel_create(u32 index);
void hp_panel_draw(struct TaskNode *panel);
void hp_panel_draw_with_max(struct TaskNode *panel);
void hp_panel_slide_in(struct TaskNode *panel);
void hp_panel_slide_out(struct TaskNode *panel);

void dodge_sign_update(u32 index);
void dodge_sign_idle(struct TaskNode *sign);
void dodge_sign_shrink(struct TaskNode *sign);
bool target_pick_by_dpad(struct ActorPart *actor, s32 mode);
void dodge_signs_release(void);
void dodge_sign_release(u32 index);
struct TaskNode *dodge_sign_get(u32 index);
void dodge_signs_update(void);
void dodge_signs_show(u32 kind);
void hp_panel_close(u32 index);
void hp_panels_close(void);

/* What hp_panel_set_mode shows (TaskNode.index of the panel) */
enum HpPanelMode
{
    HP_PANEL_HP_AND_BP = 0,
    HP_PANEL_BP = 1, /* with its maximum */
    HP_PANEL_HP = 2  /* with its maximum */
};

void hp_panel_set_mode(u32 index, u32 mode);
void hp_panel_load_tiles(void);
void hp_panels_create(void);

void info_line_slide_in_end(struct RasterNode *line);
void info_line_slide_in_gap(struct RasterNode *line);
void info_line_slide_in(struct RasterNode *line);
void hint_window_slid_out(struct RasterNode *line);
void hint_window_start_slide_out(void);
void info_line_start_slide_out(void);

void list_window_close(void);
void list_window_upload(struct ListWindow *list);
void hint_window_end(struct HintWindow *window);
void hint_window_close(void);
void hint_window_set_registers(struct RasterNode *line);
void hint_window_change_text(struct HintWindow *window);
void hint_window_step(struct HintWindow *window);
void hint_window_open(void);

void info_line_show_centered(void *text);
void info_line_release(void);
void info_line_show(void *text);
void bros_level_icon_show(u16 block);
void bros_level_icon_load(void);

void cursor_release(void);
void cursor_glide_step(struct TaskNode *task);
void cursor_point_at_active(s32 frame);
void cursor_set_position(s32 x, s32 y, s32 z);
s32 number_right_edge(u32 value, s32 x);

void draw_big_digits_luigi(u32 value, u32 x, s32 y, s32 centred);
void draw_digits_luigi(u32 value, u32 x, s32 y, s32 centred);
void draw_big_digits_mario(u32 value, u32 x, s32 y, s32 centred);
void draw_digits_mario(u32 value, u32 x, s32 y, s32 centred);

u32 command_block_put_back(void);
u32 command_block_take_out(void);
void command_block_hop(void);
void command_ring_wait_block(struct CommandRing *ring);
s32 command_ring_show(u32 count, u8 *kinds, u32 base);

void bros_jump_by_buttons(void);
void info_line_slide_out_end(struct RasterNode *line);
void info_line_slide_out(struct RasterNode *line);

void hint_window_slide_back(struct HintWindow *line);
void command_ring_refill(struct CommandRing *ring);
void info_line_slid_out(struct RasterNode *line);

#endif /* GUARD_BATTLE_BATTLE_HUD_H */
