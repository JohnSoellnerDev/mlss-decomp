/* The picture a battler shows for what it does, and helpers for single OBJs, texts and numbers in tiles, the
 * boxes and palettes of battlers, and the list of the sprites that are drawn (gActiveObjList). */

#include "global.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "gba/oam.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_work.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/text_obj.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "text/get_font.h"
#include "text/text_printer.h"

extern const u8 gObjWidths[];
extern const u8 gObjHeights[];

/* The boxes: for each sprite rows of 9 bytes, which are the frame (-1 ends the sprite's rows), the box, an
 * unused byte and whether this is the frame's last box. The offsets say where the rows of a sprite start, -1:
 * none. */
extern const s16 gBroBoxOffsets[];

extern const s8 gBroBoxes[];
extern const s16 gEnemyBoxOffsets[];
extern const s8 gEnemyBoxes[];

/* Starts an action of a sprite; the depth, which sprite_set_anim changes, stays. */
static void sprite_restart(struct Sprite *sprite, s32 action, s32 frame, s32 flip, s32 animSpeed, s32 hold)
{
    u16 depth = sprite->depth;

    sprite_set_anim(sprite, action, frame, NULL, 0);
    sprite->depth = depth;
    sprite->animDone = 0;
    sprite->flipX = flip;
    sprite_show(sprite);
    sprite->animSpeed = animSpeed;
    sprite->hold = hold;
}

/* Shows an action of a sprite, from picture `frame` on. A bro who is down or tripped gets that sprite in
 * place of his usual one, and a bro at less than 15% of his HP stands differently. While one bro carries the
 * other both change to their sprites for that. An actor that is one of several parts changes all of them,
 * with their attached children. */
void sprite_set_action(struct Actor *obj, s32 action, s32 spriteId, s32 frame)
{
    struct Sprite *sprite;
    struct ActorPart *node;
    struct ActorPart *scan;
    struct Actor *child;
    s32 animSpeed;
    s32 shownId;
    s32 restAction;
    s32 hold;
    s32 flip;
    s32 ownId;
    s32 trippedId;
    s32 downId;
    struct ActorPart *ring;

    if (obj->hold && obj->part->id < 0)
        return;

    sprite = obj->sprite;
    animSpeed = sprite->animSpeed;
    shownId = sprite->spriteId | ((sprite->bank + 1) << 12);
    restAction = obj->restAction;
    hold = 0;
    flip = sprite->flipX;

    if (obj->part == NULL || obj != &obj->part->body)
    {
        ownId = 0;
    }
    else
    {
        ownId = obj->part->setup->spriteId;
        if (ownId == 0)
        {
            scan = obj->part->link;
            while (!(scan->tmpl->status & IS_MAIN_PART))
                scan = scan->link;

            ownId = scan->setup->spriteId;
        }
    }

    if (spriteId < 0) /* OWN_SPRITE */
        spriteId = ownId;
    if (spriteId == SAME_SPRITE)
        spriteId = shownId;
    if (action < 0) /* REST_ACTION */
        action = restAction;

    if (obj == &obj->part->body)
    {
        if (obj->side == SIDE_HERO)
        {
            s16 id;

            /* both are set again before they are used */
            if (obj->part != NULL)
            {
                node = obj->part;
                child = node->body.child;
            }
            else
            {
                node = NULL;
                child = NULL;
            }

            id = obj->part->id;
            if (id == PART_ID_MARIO)
            {
                trippedId = SPRITE_MARIO_TRIPPED;
                downId = SPRITE_MARIO_DOWN;
            }
            else if (id == PART_ID_LUIGI)
            {
                trippedId = SPRITE_LUIGI_TRIPPED;
                downId = SPRITE_LUIGI_DOWN;
            }

            if (spriteId == ownId)
            {
                if (action == HERO_STAND)
                {
                    if (obj->part->status & STATUS_TRIPPED)
                        spriteId = trippedId;
                    else if (obj->part->status & STATUS_DOWN)
                        spriteId = downId;
                }

                if (spriteId == ownId && obj->part->hp * 100 < obj->part->maxHp * 15 && action == HERO_STAND)
                    action = HERO_STAND_WEAK;
            }

            if (gWorld->carrying)
            {
                switch (spriteId)
                {
                case SPRITE_MARIO:
                    spriteId = SPRITE_MARIO_CARRIES;
                    break;
                case SPRITE_LUIGI:
                    spriteId = SPRITE_LUIGI_CARRIES;
                    break;
                case SPRITE_MARIO_DODGE_HAMMER:
                    spriteId = SPRITE_MARIO_CARRIES_HAMMER;
                    break;
                case SPRITE_LUIGI_DODGE_HAMMER:
                    spriteId = SPRITE_LUIGI_CARRIES_HAMMER;
                    break;
                }

                if (spriteId != SAME_SPRITE && spriteId != shownId)
                    hidden_sprite_set_id(sprite, spriteId);

                sprite_restart(sprite, action, frame, flip, animSpeed, hold);

                if (obj != &gWorld->slots[SLOT_MARIO]->body)
                    sprite = gWorld->slots[SLOT_MARIO]->body.sprite;
                else
                    sprite = gWorld->slots[SLOT_LUIGI]->body.sprite;

                shownId = sprite->spriteId | ((sprite->bank + 1) << 12);

                switch (spriteId)
                {
                case SPRITE_MARIO_CARRIES:
                    spriteId = SPRITE_LUIGI_ON_BACK;
                    break;

                case SPRITE_LUIGI_CARRIES:
                    spriteId = SPRITE_MARIO_ON_BACK;
                    break;

                case SPRITE_MARIO_CARRIES_HAMMER:
                    if (action == HERO_FALL)
                        return;
                    spriteId = SPRITE_LUIGI_ON_BACK_HAMMER;
                    break;

                case SPRITE_LUIGI_CARRIES_HAMMER:
                    if (action == HERO_FALL)
                        return;
                    spriteId = SPRITE_MARIO_ON_BACK_HAMMER;
                    break;

                case SPRITE_MARIO_TRIPPED:
                    spriteId = SPRITE_LUIGI_ON_BACK_TRIPPED;
                    break;

                case SPRITE_LUIGI_TRIPPED:
                    spriteId = SPRITE_MARIO_ON_BACK_TRIPPED;
                    break;

                case SPRITE_MARIO_DOWN:
                    spriteId = SPRITE_LUIGI_ON_BACK_DOWN;
                    break;

                case SPRITE_LUIGI_DOWN:
                    spriteId = SPRITE_MARIO_ON_BACK_DOWN;
                    break;

                case SPRITE_MARIO_FLEE:
                    spriteId = SPRITE_LUIGI_ON_BACK_FLEE;
                    break;

                case SPRITE_LUIGI_FLEE:
                    spriteId = SPRITE_MARIO_ON_BACK_FLEE;
                    break;

                case SPRITE_MARIO_CARRIES_HURT:
                    spriteId = SPRITE_LUIGI_ON_BACK_HURT_BACKWARDS;
                    break;

                case SPRITE_LUIGI_CARRIES_HURT:
                    spriteId = SPRITE_MARIO_ON_BACK_HURT_BACKWARDS;
                    break;

                case SPRITE_MARIO_HURT_FORWARDS:
                    spriteId = SPRITE_LUIGI_ON_BACK_HURT_FORWARDS;
                    break;

                case SPRITE_LUIGI_HURT_FORWARDS:
                    spriteId = SPRITE_MARIO_ON_BACK_HURT_FORWARDS;
                    break;

                case SPRITE_MARIO_HURT_UPWARDS:
                    spriteId = SPRITE_LUIGI_ON_BACK_HURT_UPWARDS;
                    break;

                case SPRITE_LUIGI_HURT_UPWARDS:
                    spriteId = SPRITE_MARIO_ON_BACK_HURT_UPWARDS;
                    break;

                case SPRITE_MARIO_PRICKED_BACKWARDS:
                    spriteId = SPRITE_LUIGI_ON_BACK_PRICKED_BACKWARDS;
                    break;

                case SPRITE_LUIGI_PRICKED_BACKWARDS:
                    spriteId = SPRITE_MARIO_ON_BACK_PRICKED_BACKWARDS;
                    break;

                case SPRITE_MARIO_PRICKED_FORWARDS:
                    spriteId = SPRITE_LUIGI_ON_BACK_PRICKED_FORWARDS;
                    break;

                case SPRITE_LUIGI_PRICKED_FORWARDS:
                    spriteId = SPRITE_MARIO_ON_BACK_PRICKED_FORWARDS;
                    break;

                case SPRITE_MARIO_PRICKED_UPWARDS:
                    spriteId = SPRITE_LUIGI_ON_BACK_PRICKED_UPWARDS;
                    break;

                case SPRITE_LUIGI_PRICKED_UPWARDS:
                    spriteId = SPRITE_MARIO_ON_BACK_PRICKED_UPWARDS;
                    break;

                case SPRITE_MARIO_HURT_FORWARDS_SHORT:
                    spriteId = SPRITE_LUIGI_ON_BACK_HURT_FORWARDS_SHORT;
                    break;

                case SPRITE_MARIO_HURT_UPWARDS_SHORT:
                    spriteId = SPRITE_LUIGI_ON_BACK_HURT_UPWARDS_SHORT;
                    break;

                case SPRITE_MARIO_PRICKED_BACKWARDS_SHORT:
                    spriteId = SPRITE_LUIGI_ON_BACK_PRICKED_BACKWARDS_SHORT;
                    break;

                case SPRITE_MARIO_PRICKED_FORWARDS_SHORT:
                    spriteId = SPRITE_LUIGI_ON_BACK_PRICKED_FORWARDS_SHORT;
                    break;

                case SPRITE_MARIO_PRICKED_UPWARDS_SHORT:
                    spriteId = SPRITE_LUIGI_ON_BACK_PRICKED_UPWARDS_SHORT;
                    break;

                case SPRITE_MARIO_HURT_BACKWARDS_SHORT:
                case SPRITE_MARIO_CARRIES_HURT_SHORT:
                    spriteId = SPRITE_LUIGI_ON_BACK_HURT_BACKWARDS_SHORT;
                    break;

                case SPRITE_LUIGI_HURT_FORWARDS_SHORT:
                    spriteId = SPRITE_MARIO_ON_BACK_HURT_FORWARDS_SHORT;
                    break;

                case SPRITE_LUIGI_HURT_UPWARDS_SHORT:
                    spriteId = SPRITE_MARIO_ON_BACK_HURT_UPWARDS_SHORT;
                    break;

                case SPRITE_LUIGI_PRICKED_BACKWARDS_SHORT:
                    spriteId = SPRITE_MARIO_ON_BACK_PRICKED_BACKWARDS_SHORT;
                    break;

                case SPRITE_LUIGI_PRICKED_FORWARDS_SHORT:
                    spriteId = SPRITE_MARIO_ON_BACK_PRICKED_FORWARDS_SHORT;
                    break;

                case SPRITE_LUIGI_PRICKED_UPWARDS_SHORT:
                    spriteId = SPRITE_MARIO_ON_BACK_PRICKED_UPWARDS_SHORT;
                    break;

                case SPRITE_LUIGI_HURT_BACKWARDS_SHORT:
                case SPRITE_LUIGI_CARRIES_HURT_SHORT:
                    spriteId = SPRITE_MARIO_ON_BACK_HURT_BACKWARDS_SHORT;
                    break;

                default:
                    return;
                }

                if (spriteId != shownId)
                    hidden_sprite_set_id(sprite, spriteId);
                sprite_restart(sprite, action, frame, flip, animSpeed, hold);

                return;
            }
        }
        else if (obj->side == SIDE_ENEMY)
        {
            if (spriteId == ownId && action == ENEMY_STANDS)
            {
                if (obj->part->status & STATUS_DOWN)
                {
                    action = obj->part->setup->hurtAction;
                    if (action == REST_ACTION)
                        action = ENEMY_HURT;
                    hold = 1;
                }

                obj->hold = 0;
            }
        }
    }

    if (spriteId != shownId)
        hidden_sprite_set_id(sprite, spriteId);

    ring = obj->part;
    if (ring != NULL && (&ring->body == obj || obj->attached))
    {
        sprite_restart(ring->body.sprite, action, frame, flip, animSpeed, hold);

        for (child = ring->body.child; child != NULL; child = child->child)
        {
            if (child->attached)
            {
                sprite_restart(child->sprite, action, frame, flip, animSpeed, hold);
            }
        }

        node = ring->link;
        if (node == NULL)
            return;

        while (node != ring)
        {
            sprite_restart(node->body.sprite, action, frame, flip, animSpeed, hold);

            for (child = node->body.child; child != NULL; child = child->child)
            {
                if (child->attached)
                {
                    sprite_restart(child->sprite, action, frame, flip, animSpeed, hold);
                }
            }

            node = node->link;
        }

        return;
    }

    sprite_restart(sprite, action, frame, flip, animSpeed, hold);
}

static void sprite_set_pose(struct Sprite *sprite, s32 scaleX, s32 scaleY, s32 stretchX, s32 stretchY,
                            s32 rotation, s32 flip, s32 endMode, s32 hold, s32 animSpeed)
{
    sprite->scaleX = scaleX;
    sprite->scaleY = scaleY;
    sprite->stretchX = stretchX;
    sprite->stretchY = stretchY;
    sprite->rotation = rotation;
    sprite->flipX = flip;
    sprite->endMode = endMode;
    sprite->hold = hold;
    sprite->animSpeed = animSpeed;
}

/* Gives the actor's scale, rotation, flip and speed to all parts of its ring and their attached children. */
void sprite_copy_pose_to_ring(struct Actor *obj)
{
    struct Sprite *part;
    struct ActorPart *ring;
    struct ActorPart *node;
    struct Actor *child;
    s32 scaleX;
    s32 scaleY;
    s32 stretchX;
    s32 stretchY;
    s32 rotation;
    s32 flip;
    s32 endMode;
    s32 hold;
    s32 animSpeed;

    part = obj->sprite;
    scaleX = part->scaleX;
    scaleY = part->scaleY;
    stretchX = part->stretchX;
    stretchY = part->stretchY;
    rotation = part->rotation;
    flip = part->flipX;
    endMode = part->endMode;
    hold = part->hold;
    animSpeed = part->animSpeed;

    ring = obj->part;
    if (ring == NULL)
        return;

    if (&ring->body != obj)
    {
        if (!obj->attached)
            return;

        sprite_set_pose(ring->body.sprite, scaleX, scaleY, stretchX, stretchY, rotation, flip, endMode, hold,
                        animSpeed);
    }

    for (child = ring->body.child; child != NULL; child = child->child)
    {
        if (child->attached)
        {
            sprite_set_pose(child->sprite, scaleX, scaleY, stretchX, stretchY, rotation, flip, endMode, hold,
                            animSpeed);
        }
    }

    node = ring->link;
    if (node == NULL)
        return;

    while (node != ring)
    {
        sprite_set_pose(node->body.sprite, scaleX, scaleY, stretchX, stretchY, rotation, flip, endMode, hold,
                        animSpeed);

        for (child = node->body.child; child != NULL; child = child->child)
        {
            if (child->attached)
            {
                sprite_set_pose(child->sprite, scaleX, scaleY, stretchX, stretchY, rotation, flip, endMode,
                                hold, animSpeed);
            }
        }

        node = node->link;
    }
}

/* Makes a sprite that shows animation `variant` of sprite id, with priority attr. mode 1: it is not put
 * on the active list. */
struct Sprite *sprite_create(u16 id, u32 variant, u32 attr, u32 mode)
{
    struct Sprite *obj;

    obj = sprite_new(0, id, mode, -1, -1, -1, -1);
    sprite_set_anim(obj, variant, -1, NULL, 0);
    obj->prio0 = attr;
    obj->prio1 = attr;
    obj->prio2 = attr;
    obj->prio3 = attr;

    if (mode == 1)
        sprite_list_remove(obj);
    return obj;
}

/* Takes a sprite off the active list. */
void sprite_list_remove(struct Sprite *node)
{
    struct Sprite *next;
    struct Sprite *prev;

    if (node == NULL)
        return;

    node->hidden = 1;
    next = node->next;
    prev = node->prev;
    if (next == prev && node != gActiveObjList->first)
        return;

    if (prev != NULL)
        prev->next = next;
    else
        gActiveObjList->first = next;

    if (next != NULL)
        next->prev = prev;
    else
        gActiveObjList->last = prev;

    node->mosaic = 0;
    node->prev = NULL;
    node->next = NULL;
    gActiveObjList->count--;
}

/* Puts a sprite at the front of the active list. */
void sprite_list_push(struct Sprite *node)
{
    struct Sprite *head;

    if (node == NULL)
        return;
    if (node->next != node->prev)
        return;
    if (node == gActiveObjList->first)
        return;

    head = gActiveObjList->first;
    if (head != NULL)
        head->prev = node;
    else
        gActiveObjList->last = node;

    node->next = head;
    gActiveObjList->count++;
    gActiveObjList->first = node;
}

/* Puts a sprite at the end of the active list. */
void sprite_list_append(struct Sprite *node)
{
    struct Sprite *tail;

    if (node == NULL)
        return;
    if (node->next != node->prev)
        return;
    if (node == gActiveObjList->first)
        return;

    tail = gActiveObjList->last;
    if (tail != NULL)
        tail->next = node;
    else
        gActiveObjList->first = node;

    node->prev = tail;
    gActiveObjList->count++;
    gActiveObjList->last = node;
}

/* Puts a sprite on the active list in front of `other`. This and the two functions below do nothing when
 * it is on the list already. */
void sprite_list_insert_before(struct Sprite *node, struct Sprite *other)
{
    struct Sprite *prev;

    if (node == NULL)
        return;
    if (node->next != node->prev)
        return;
    if (node == gActiveObjList->first)
        return;

    prev = other->prev;
    if (prev != NULL)
        prev->next = node;
    else
        gActiveObjList->first = node;

    other->prev = node;
    node->prev = prev;
    node->next = other;
    gActiveObjList->count++;
}

/* Puts a sprite in the place of another one on the active list. */
void sprite_list_replace(struct Sprite *node, struct Sprite *replacement)
{
    struct Sprite *next = node->next;
    struct Sprite *prev = node->prev;

    node->next = NULL;
    node->prev = NULL;
    replacement->next = next;

    replacement->prev = prev;
    if (prev != NULL)
        prev->next = replacement;
    else
        gActiveObjList->first = replacement;

    if (next != NULL)
        next->prev = replacement;
    else
        gActiveObjList->last = replacement;
}

/* How many OBJs the current picture of a sprite has. */
u32 sprite_count_parts(struct Sprite *sprite)
{
    u8 *cell = sprite->cellData;
    u8 count = cell[0];

    if (count & 0x80)
        count = cell[7];
    return count;
}

/* Puts an OBJ at a place on the screen, or marks it as not visible (attr3 = 1) when it lies outside. */
void oam_node_set_position(struct OamNode *node, s32 x, s32 y)
{
    s32 w;
    s32 h;

    w = gObjWidths[(node->attr1 >> 14) + ((node->attr0 >> 14) << 2)];
    h = gObjHeights[(node->attr1 >> 14) + ((node->attr0 >> 14) << 2)];
    if (x < -w || x >= SCREEN_WIDTH || y < -h || y >= SCREEN_HEIGHT)
    {
        node->attr3 = 1;
        return;
    }

    x &= OAM_X(-1);
    node->attr1 = OAM_WITHOUT_X(node->attr1) | x;
    y &= OAM_Y(-1);
    node->attr0 = OAM_WITHOUT_Y(node->attr0) | y;
}

/* Puts an OBJ at a point of the battle. */
void oam_node_place_at(struct OamNode *node, s32 x, s32 y, s32 h)
{
    s32 pos[3];

    pos[0] = x;
    pos[1] = y;
    pos[2] = h;
    world_to_screen(&pos[0], &pos[1], &pos[2], 0);
    oam_node_set_position(node, pos[0], pos[1]);
    node->key = pos[2] | (1 << 30);
    node->attr2 = (node->attr2 & ~OAM_PRIORITY(3)) | OAM_PRIORITY(node->key >> 30);
}

/* Draws a text into a block of tiles that is maxTiles wide, until it reaches the right end. 0xFE takes
 * the next character from the second font; 0xFF is skipped. */
void draw_text(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette)
{
    u32 **fonts;
    s32 glyph;
    s32 fontIdx;
    s32 nextX;

    fonts = get_font(3);
    y = ((fonts[0][0] & 0xF) << 2) + y;
    y++;
    palette &= 0xF;
    while (*text != 0)
    {
        if (x + 8 > maxTiles * 8)
            return;

        do
        {
            glyph = *text++;
        } while (glyph == TEXT_COMMAND);

        fontIdx = 0xFF - glyph;
        if (fontIdx > 1)
        {
            fontIdx = 0;
        }
        else
        {
            if (fonts[fontIdx] == NULL)
                continue;
            glyph = *text++;
        }

        text_draw_glyph((u32 *)base, maxTiles, x, y, fonts[fontIdx], glyph, palette, 0);
        nextX = x + 1;
        x = nextX + ((fonts[fontIdx][glyph / 8 + 1] >> ((glyph & 7) * 4)) & 0xF);
    }
}

/* Draws a number into a block of tiles that is maxTiles wide. align 1: it ends at x, 2: x is its middle.
 * font NULL takes the usual one. */
void draw_text_number(u8 *base, u8 maxTiles, u16 x, u16 y, s32 value, u8 palette, s32 align, u32 *font)
{
    s32 count;
    s32 place;
    s32 digit;
    s32 glyph;

    if (font == NULL)
        font = *get_font(3);
    y = ((font[0] & 0xF) << 2) + y;
    y++;
    palette &= 0xF;

    count = 1;
    place = 10;
    while (place - 1 < value)
    {
        count++;
        place *= 10;
    }

    if (align != 0)
    {
        if (align == 1)
        {
            x -= count * 7;
            x--;
        }
        else if (align == 2)
        {
            x = x - count * 7 / 2;
        }
    }

    for (count--; count != -1; count--)
    {
        if (x + 7 > maxTiles * 8)
            return;

        value *= 10;
        digit = DIV(value, place);
        glyph = digit + '0';
        text_draw_glyph((u32 *)base, maxTiles,
                        x + ((6 - ((font[glyph / 8 + 1] >> ((glyph & 7) * 4)) & 0xF)) >> 1), y, font, glyph,
                        palette, 0);
        x += 7;
        value -= digit * place;
    }
}

/* Calls put_digit(position, digit, arg) for each decimal digit from the first to the last, which has
 * position 0. Returns how many there are. */
s32 draw_decimal_digits(s32 value, void (*put_digit)(s32, s32, u32), u32 arg)
{
    s32 count = 1;
    s32 place = 10;
    s32 digits;
    s32 digit;

    while (place - 1 < value)
    {
        count++;
        place *= 10;
    }

    digits = count;

    while (count != 0)
    {
        value *= 10;
        digit = DIV(value, place);
        value -= digit * place;
        count--;
        put_digit(count, digit, arg);
    }

    return digits;
}

/* Gives the actor its box for touching others in the current frame of its sprite. A frame can have
 * several boxes: index 0 is the first one, and the function returns the index of the next, or -1 after
 * the last. Only the sprites of the bros and the enemies have boxes. */
s32 actor_load_touch_box(struct Actor *obj, s32 index)
{
    struct Sprite *sprite;
    const s8 *row;
    s32 sx;
    s32 sy;
    s32 anim;
    s16 id;

    if (obj->noContact)
        return -1;
    if (obj->part == NULL)
        return -1;

    sprite = obj->sprite;
    if (sprite == NULL)
        return -1;

    if (sprite->bank == 1)
    {
        s32 offset;

        id = obj->part->id;
        if (id == PART_ID_MARIO)
            anim = 0;
        if (id == PART_ID_LUIGI)
            anim = 77;
        offset = gBroBoxOffsets[anim];
        if (offset < 0)
            return -1;

        row = gBroBoxes + offset + index * 9;

        if (index == 0)
        {
            while (row[0] != sprite->frame && row[0] != -1)
            {
                index++;
                row = gBroBoxes + offset + index * 9;
            }
        }

        sx = sprite->scaleX;
        sy = sprite->scaleY;
        obj->boxMinX = (row[1] * sx) / 256;
        obj->boxMaxX = (row[2] * sx) / 256;
        obj->boxMinZ = (row[3] * sy) / 256;
        obj->boxMaxZ = (row[4] * sy) / 256;
        obj->boxMinY = (row[5] * sx) / 256;
        obj->boxMaxY = (row[6] * sx) / 256;

        if (row[8] == 0)
            return index + 1;
    }
    else if (sprite->bank == 3)
    {
        s32 offset;

        offset = gEnemyBoxOffsets[sprite->spriteId];
        if (offset < 0)
            return -1;

        row = gEnemyBoxes + offset + index * 9;

        if (index == 0)
        {
            while (row[0] != sprite->frame && row[0] != -1)
            {
                index++;
                row = gEnemyBoxes + offset + index * 9;
            }
        }

        sx = sprite->scaleX;
        sy = sprite->scaleY;
        obj->boxMinX = (row[1] * sx) / 256;
        obj->boxMaxX = (row[2] * sx) / 256;
        obj->boxMinZ = (row[3] * sy) / 256;
        obj->boxMaxZ = (row[4] * sy) / 256;
        obj->boxMinY = (row[5] * sx) / 256;
        obj->boxMaxY = (row[6] * sx) / 256;

        if (row[8] == 0)
            return index + 1;
    }

    return -1;
}

/* After menu_palette_borrow: OBJ palette 13 gets its old colours again. Whatever has taken it since then
 * moves to a free palette below. */
void menu_palette_give_back(void)
{
    s32 i;
    struct Sprite *obj;

    if (gWorld->refreshPalette)
    {
        gWorld->refreshPalette = 0;
        i = 13;
        while (gActiveObjList->palSlots[i] != OBJ_SLOT_FREE)
        {
            i -= 1;
            if (gActiveObjList->palSlots[i] == OBJ_SLOT_FREE || i == 0)
                break;
        }

        if (i >= 1 && i <= 12)
        {
            gActiveObjList->palSlots[i] = gActiveObjList->palSlots[13];
            MEM_COPY(OBJ_PALETTE(13), OBJ_PALETTE(i), PALETTE_SIZE);
            gSys.objPalDirty |= 1 << i;

            for (obj = gActiveObjList->first; obj != NULL; obj = obj->next)
            {
                if (!obj->hidden && (obj->palMask & (1 << 13)))
                    obj->palMask = (obj->palMask & ~(1 << 13)) | (1 << i);
            }

            for (i = 0; i < 8; i++)
            {
                if (gWorld->fader->slots[i].row == 13 && gWorld->fader->slots[i].state != FADER_SLOT_FREE)
                {
                    gWorld->fader->anim_stop(i, 0);
                    break;
                }
            }
        }

        gActiveObjList->palSlots[13] = gActiveObjList->palSlots[12];
        MEM_COPY(gWorkBuf->savedPalettes[13], OBJ_PALETTE(13), PALETTE_SIZE);
        gSys.objPalDirty |= 1 << 13;
    }
}

/* The decimal digits of a number, one in each nibble. */
s32 to_bcd(s32 value)
{
    s32 digits = 1;
    s32 place = 10;
    s32 bcd;
    s32 digit;

    while (place - 1 < value)
    {
        digits++;
        place *= 10;
    }

    bcd = 0;
    while (--digits != -1)
    {
        value *= 10;
        digit = DIV(value, place);
        value -= digit * place;
        bcd = (bcd << 4) | digit;
    }

    return bcd;
}

/* The width of a text in pixels, with `spacing` + 1 pixels after each character. 0xFC to 0xFE take the
 * next character from another font; 0xFF and the byte after it are skipped. */
s32 measure_text(u32 index, const u8 *text, s32 spacing)
{
    u32 *font;
    s32 total;
    s32 c;

    total = 0;
    font = *get_font(index);
    for (;;)
    {
        c = *text++;
        if (c == TEXT_COMMAND)
        {
            text++;
            continue;
        }

        if (c >= 252)
        {
            /* How far a character moves the next one to the right */
            u32 width = ((font + (0xFF - c))[*text / 8 + 1] >> ((*text & 7) * 4)) & 0xF;
            s32 gap = spacing + 1;
            total += width + gap;
        }
        else if (c != 0)
        {
            /* How far a character moves the next one to the right */
            u32 width = (font[c / 8 + 1] >> ((c & 7) * 4)) & 0xF;
            s32 gap = spacing + 1;
            total += width + gap;
        }
        else
        {
            return total;
        }
    }
}

/* How an enemy takes a jump, a hammer or a hand attack of the bros (enum SoloAttack): enum PartReaction, -1
 * for other kinds. */
s32 part_reaction_to(struct ActorPart *part, s32 kind)
{
    s32 reaction = part->tmpl->reaction;

    switch (kind)
    {
    case SOLO_JUMP:
        return (u32)reaction >> 6;
    case SOLO_HAMMER:
        return (reaction >> 4) & 3;
    case SOLO_HAND:
        return (reaction >> 2) & 3;
    }

    return -1;
}

/* Copies tiles within a sprite's graphics, as the three numbers at gLightShapePoints[row] say: count,
 * source, destination. A negative source clears the destination instead. */
void sprite_move_tiles(struct Sprite *sprite, u32 row)
{
    u8 *tiles;
    const s16 *entry;
    s32 size;
    s32 srcOfs;
    s32 dstOfs;

    if (sprite == NULL)
        return;

    tiles = sprite->tiles;
    if (tiles == NULL)
        return;

    entry = &gLightShapePoints[row];
    size = entry[0] * 32;
    srcOfs = entry[1] * 32;
    dstOfs = entry[2] * 32;

    if (srcOfs < 0)
    {
        MEM_FILL(0, tiles + dstOfs, size);
    }
    else
    {
        MEM_COPY(tiles + srcOfs, tiles + dstOfs, size);
    }
}

/* The height of the top of a battler, in pixels. */
s32 part_height(struct ActorPart *part)
{
    return part->setup->ofsZ;
}

/* Keeps the colours of OBJ palette 13 aside and frees it, for the menu over the bros. */
void menu_palette_borrow(void)
{
    MEM_COPY(OBJ_PALETTE(13), gWorkBuf->savedPalettes[13], PALETTE_SIZE);
    gActiveObjList->palSlots[13] = OBJ_SLOT_FREE;
    gWorld->refreshPalette = 1;
}
