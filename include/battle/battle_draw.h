#ifndef GUARD_BATTLE_BATTLE_DRAW_H
#define GUARD_BATTLE_BATTLE_DRAW_H

#include "global.h"

struct Actor;
struct ActorPart;
struct OamNode;
struct Sprite;

void sprite_set_action(struct Actor *obj, s32 action, s32 spriteId, s32 frame);
void sprite_copy_pose_to_ring(struct Actor *obj);

void oam_node_set_position(struct OamNode *node, s32 x, s32 y);

void draw_text(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette);
void draw_text_number(u8 *base, u8 maxTiles, u16 x, u16 y, s32 value, u8 palette, s32 align, u32 *font);
s32 actor_load_touch_box(struct Actor *obj, s32 index);
void menu_palette_give_back(void);
void menu_palette_borrow(void);

s32 part_height(struct ActorPart *part);
void sprite_move_tiles(struct Sprite *sprite, u32 row);
s32 part_reaction_to(struct ActorPart *part, s32 kind);
s32 measure_text(u32 index, const u8 *text, s32 spacing);
s32 to_bcd(s32 value);
s32 draw_decimal_digits(s32 value, void (*put_digit)(s32, s32, u32), u32 arg);
void oam_node_place_at(struct OamNode *node, s32 x, s32 y, s32 h);
u32 sprite_count_parts(struct Sprite *sprite);

void sprite_list_replace(struct Sprite *node, struct Sprite *replacement);
void sprite_list_insert_before(struct Sprite *node, struct Sprite *other);
void sprite_list_append(struct Sprite *node);
void sprite_list_push(struct Sprite *node);
void sprite_list_remove(struct Sprite *node);
struct Sprite *sprite_create(u16 id, u32 variant, u32 attr, u32 mode);

extern s16 gLightShapePoints[];

/* sprite_set_action: the action the actor rests in (Actor.restAction) */
#define REST_ACTION (-1)

/* The first two actions of all enemies' sprites (0 is also HERO_STAND) */
#define ENEMY_STANDS 0
#define ENEMY_HURT   1

/* and instead of the number of a sprite: the one it shows, or its usual one */
#define SAME_SPRITE 0
#define OWN_SPRITE  (-1)

/* The actor plays an action of the sprite it shows: as the sprite says, once and then stays on the last
 * picture, or over and over. (Macros because the compiler orders the arguments of the calls differently in
 * inline functions.) */
#define PLAY(actor, action)      sprite_set_action(actor, action, SAME_SPRITE, 0)
#define PLAY_ONCE(actor, action) PLAY_SPRITE_ONCE(actor, action, SAME_SPRITE)
#define PLAY_LOOP(actor, action) PLAY_SPRITE_LOOP(actor, action, SAME_SPRITE)

/* The same with another sprite, and from a picture in the middle on */
#define PLAY_SPRITE(actor, action, id)             sprite_set_action(actor, action, id, 0)
#define PLAY_SPRITE_FROM(actor, action, id, frame) sprite_set_action(actor, action, id, frame)

#define PLAY_SPRITE_ONCE(actor, action, id)           \
    {                                                 \
        sprite_set_action(actor, action, id, 0);      \
        (actor)->sprite->flags.mode = ANIM_HOLD_LAST; \
    }

#define PLAY_SPRITE_LOOP(actor, action, id)      \
    {                                            \
        sprite_set_action(actor, action, id, 0); \
        (actor)->sprite->flags.mode = ANIM_LOOP; \
    }

#endif /* GUARD_BATTLE_BATTLE_DRAW_H */
