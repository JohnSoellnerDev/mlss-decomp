#ifndef GUARD_BATTLE_BATTLE_ENGINE_H
#define GUARD_BATTLE_BATTLE_ENGINE_H

#include "global.h"
#include "struct/actor.h"

struct ActorPart;
struct DrawNode;
struct OamNode;
struct RasterNode;
struct Sprite;
struct SpriteNode;
struct TaskNode;

TaskNode *number_popup(u32 value, s32 x, s32 y, s32 z, s32 side, s32 kind, u8 *out);

#define HIT_EFFECT_DEFAULT 0x193 /* Actor.hitEffect of a hit without one of its own */

TaskNode *heal_popup_spawn(u32 digit, s32 x, s32 y, s32 z, u32 flag);
void heal_popup_fly_off(TaskNode *task);
RasterNode *raster_line_add(void *handler, s32 line, void *frameFn);
void battle_vblank(void);

void actor_show_number(Actor *obj, s32 value, s32 kind, s32 x, s32 y, s32 z);
void actor_show_hit(Actor *obj);
void hero_hurt_start(Actor *obj, s32 status);
void hero_hurt_end(TaskNode *task);
void hero_ko_start(TaskNode *task);

void contact_list_update(void);
s32 draw_actor_box(Actor *obj, s32 slot);

/* The OBJ tiles of a full square of 32 x 32 pixels, for draw_actor_box */
#define BOX_TILE 0x3B0

/* The dark background of a hit: what the bros' moves pass to bros_dim_background */
#define HIT_DIM_DEPTH  76
#define HIT_DIM_FRAMES 12

void bros_dim_background(s32 depth, u32 frames);

/* Actions of SPRITE_BUTTONS: A, then B */
enum ButtonPicture
{
    BUTTON_PICTURE_TAP_A = 2,
    BUTTON_PICTURE_TAP_B = 3,

    /* + enum ButtonWay * 2 */
    BUTTON_PICTURE_NONE = 10,
    BUTTON_PICTURE_UP = 11,
    BUTTON_PICTURE_RIGHT = 12,
    BUTTON_PICTURE_DOWN = 13,
    BUTTON_PICTURE_LEFT = 14,
    BUTTON_PICTURE_UP_RIGHT = 15,
    BUTTON_PICTURE_UP_DOWN = 16,
    BUTTON_PICTURE_UP_LEFT = 17,
    BUTTON_PICTURE_DOWN_RIGHT = 18,
    BUTTON_PICTURE_LEFT_RIGHT = 19,
    BUTTON_PICTURE_DOWN_LEFT = 20,
    BUTTON_PICTURE_NOT_LEFT = 21,
    BUTTON_PICTURE_NOT_DOWN = 22,
    BUTTON_PICTURE_NOT_RIGHT = 23,
    BUTTON_PICTURE_NOT_UP = 24,
    BUTTON_PICTURE_ALL_WAYS = 25,
    BUTTON_PICTURE_A_AND_B = 26 /* in turn */
};

/* How a button has to be pressed (hero_show_button) */
enum ButtonWay
{
    BUTTON_TAP = 0,
    BUTTON_MASH = 1,
    BUTTON_HOLD = 2,
    BUTTON_RELEASE = 3
};

/* What hero_show_button can show in place of a key */
#define BUTTON_IF_LEARNT 0xFF000000 /* + the key: SPRITE_BUTTON_HINT until the advanced move is known */
#define BUTTON_ONLY_HINT -1         /* SPRITE_BUTTON_HINT, pointing at the bro */
#define BUTTON_NOTHING   -2

/* battle_word_show */
enum BattleWord
{
    WORD_GOOD = 1,  /* 0 is the same */
    WORD_GREAT = 2, /* the last press of an attack */
    WORD_OK = 3,
    WORD_LUCKY = 4,
    WORD_CRITICAL = 5,
    WORD_MISS = 6,
    WORD_ADVANCE = 7 /* goes on in the advanced form */
};

/* The action of the SPRITE_WORD_... that says "Advance!" */
#define WORD_ADVANCE_PICTURE 6

void hero_show_button(Actor *body, s32 kind, s32 dx, s32 dy, s32 way);
void hero_hide_button(Actor *obj);
void battle_word_show(u32 word, Actor *body, s32 x, s32 y);
u16 bros_move_count_perfect(void);
s32 enemy_take_damage(void *attacker, Actor *victim, u32 damage);
void bros_undim_background(void);

void contact_list_remove(Actor *obj);
void contact_list_add(Actor *obj, ContactHandler handler);
void contact_list_add_enemy(Actor *obj);

void battle_fade_hold(void);
void battle_fade_resume(u32 reverse, s32 unused);
void battle_fade_start(u32 kind, u16 colour, u32 frames, u16 bgMask, u16 objMask);
void battle_fade_start_background(u32 kind, u16 colour, u32 frames);
void draw_number(u32 digits, s32 x, s32 y, u32 palette, u32 centred);

void oam_nodes_copy(OamNode *row, u32 count);

DrawNode *draw_node_take_for_actor(Actor *actor);
DrawNode *draw_node_take(void);
Actor *fixed_actor(u32 slot);
SpriteNode *sprite_node_release(SpriteNode *node);
SpriteNode *sprite_node_alloc(s32 x, s32 y, s32 z);
SpriteNode *sprite_node_alloc_empty(void);
void hidden_sprite_release(Sprite *obj);
void sprite_hide(void *obj);
void hidden_sprite_set_id(Sprite *obj, u32 spriteId);

void map_point_to_screen(s32 *x, s32 *y, s32 *z, u32 w);
void world_to_screen(s32 *x, s32 *y, s32 *z, u32 hide);
void actor_place_sprite(Actor *actor);
void sprite_place_at(Sprite *sprite, u32 x, u32 y, u32 z, u32 unused);
s32 find_enemy_slot(s32 id);
u32 count_targets_on_side(u32 side);
void part_rings_join(ActorPart *head_a, ActorPart *head_b);
void part_leave_ring(ActorPart *head);

void actor_start_motion_task(Actor *obj);
TaskNode *vblank_task_add(void *fn, void *obj);
TaskNode *late_task_add(void *fn, void *obj);
TaskNode *draw_task_add(void *fn, void *obj);
TaskNode *model_task_add(void *fn);
TaskNode *blocking_task_add(void *fn);
TaskNode *task_list_add(TaskNode **list, void *fn);
void run_task_list(TaskNode **list);

void hero_dropped_fall(Actor *obj);
void hero_ko_lie(TaskNode *task);
bool hero_hurt_fall(Actor *obj);
void hero_hurt_land(TaskNode *task);
void heal_popup_rise(TaskNode *task);

#endif /* GUARD_BATTLE_BATTLE_ENGINE_H */
