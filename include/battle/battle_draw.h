#ifndef GUARD_BATTLE_BATTLE_DRAW_H
#define GUARD_BATTLE_BATTLE_DRAW_H

#include "global.h"

struct Actor;
struct ActorPart;
struct OamNode;
struct Sprite;

void sprite_set_action(Actor *obj, s32 action, s32 spriteId, s32 frame);
void sprite_copy_pose_to_ring(Actor *obj);

void oam_node_set_position(OamNode *node, s32 x, s32 y);

void draw_text(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette);
void draw_text_number(u8 *base, u8 maxTiles, u16 x, u16 y, s32 value, u8 palette, s32 align, u32 *font);
s32 actor_load_touch_box(Actor *obj, s32 index);
void menu_palette_give_back(void);
void menu_palette_borrow(void);

s32 part_height(ActorPart *part);
void sprite_move_tiles(Sprite *sprite, u32 row);
s32 part_reaction_to(ActorPart *part, s32 kind);
s32 measure_text(u32 index, u8 *text, s32 spacing);
s32 to_bcd(s32 value);
s32 draw_decimal_digits(s32 value, void (*put_digit)(s32, s32, u32), u32 arg);
void oam_node_place_at(OamNode *node, s32 x, s32 y, s32 h);
u32 sprite_count_parts(Sprite *sprite);

void sprite_list_replace(Sprite *node, Sprite *replacement);
void sprite_list_insert_before(Sprite *node, Sprite *other);
void sprite_list_append(Sprite *node);
void sprite_list_push(Sprite *node);
void sprite_list_remove(Sprite *node);
Sprite *sprite_create(u16 id, u32 variant, u32 attr, u32 mode);

/* sprite_set_action: the action the actor rests in (Actor.restAction) */
#define REST_ACTION (-1)

/* The first two actions of all enemies' sprites (0 is also HERO_STAND) */
#define ENEMY_STANDS 0
#define ENEMY_HURT   1

/* and instead of the number of a sprite: the one it shows, or its usual one */
#define SAME_SPRITE 0
#define OWN_SPRITE  (-1)

/* The boxes: for each sprite rows of 9 bytes, which are the frame (-1 ends the sprite's rows), the box, an
 * unused byte and whether this is the frame's last box. The offsets say where the rows of a sprite start, -1:
 * none. */
extern s16 gBroBoxOffsets[];
extern s8 gBroBoxes[];
extern s16 gEnemyBoxOffsets[];
extern s8 gEnemyBoxes[];

#endif /* GUARD_BATTLE_BATTLE_DRAW_H */
