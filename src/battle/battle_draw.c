/* The picture a battler shows for what it does, and helpers for single OBJs, texts and numbers in tiles, the
 * boxes and palettes of battlers, and the list of the sprites that are drawn (gModelCtx). */

#include "global.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "gba/oam.h"
#include "gfx/palette_fader.h"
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

static inline void sprite_update_part(struct Sprite *sprite, s32 action, u32 frame, s32 flip, s32 hold,
                                      s32 animSpeed)
{
    u16 depth = sprite->depth;

    sprite_set_anim(sprite, action, frame, NULL, 0);
    sprite->depth = depth;
    sprite->flags.animDone = 0;
    sprite->oam.flipX = flip;
    sprite_show(sprite);
    sprite->animSpeed = animSpeed;
    sprite->flags.hold = hold;
}

extern const u8 gObjWidths[];
extern const u8 gObjHeights[];

/* The boxes: for each sprite rows of 9 bytes, which are the frame (-1 ends the sprite's rows), the box, an
 * unused byte and whether this is the frame's last box. The offsets say where the rows of a sprite start, -1:
 * none. */
extern const s16 gBroBoxOffsets[];
extern const s8 gBroBoxes[];
extern const s16 gEnemyBoxOffsets[];
extern const s8 gEnemyBoxes[];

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

    if (obj->mode.hold && obj->part->id < 0)
        return;

    sprite = obj->sprite;
    animSpeed = sprite->animSpeed;
    shownId = SPRITE_ID(sprite);
    restAction = obj->restAction;
    hold = 0;
    flip = sprite->oam.flipX;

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
            while (!(scan->template->status & IS_MAIN_PART))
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
        if (obj->mode.side == SIDE_HERO)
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

            if (gWorld->brosFlags.carrying)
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

                sprite_update_part(sprite, action, frame, flip, hold, animSpeed);

                if (obj != &gWorld->slots[SLOT_MARIO]->body)
                    sprite = gWorld->slots[SLOT_MARIO]->body.sprite;
                else
                    sprite = gWorld->slots[SLOT_LUIGI]->body.sprite;

                shownId = SPRITE_ID(sprite);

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

                case SPRITE_HURT_CARRYING(0):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(0, 0);
                    break;

                case SPRITE_HURT_CARRYING(0) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(0, 0);
                    break;

                case SPRITE_HURT(0, 1):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(0, 1);
                    break;

                case SPRITE_HURT(0, 1) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(0, 1);
                    break;

                case SPRITE_HURT(0, 2):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(0, 2);
                    break;

                case SPRITE_HURT(0, 2) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(0, 2);
                    break;

                case SPRITE_HURT(1, 0):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(1, 0);
                    break;

                case SPRITE_HURT(1, 0) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(1, 0);
                    break;

                case SPRITE_HURT(1, 1):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(1, 1);
                    break;

                case SPRITE_HURT(1, 1) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(1, 1);
                    break;

                case SPRITE_HURT(1, 2):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(1, 2);
                    break;

                case SPRITE_HURT(1, 2) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(1, 2);
                    break;

                case SPRITE_HURT(3, 1):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(3, 1);
                    break;

                case SPRITE_HURT(3, 2):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(3, 2);
                    break;

                case SPRITE_HURT(4, 0):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(4, 0);
                    break;

                case SPRITE_HURT(4, 1):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(4, 1);
                    break;

                case SPRITE_HURT(4, 2):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(4, 2);
                    break;

                case SPRITE_HURT(3, 0):
                case SPRITE_HURT_CARRYING(3):
                    spriteId = SPRITE_LUIGI_HURT_ON_BACK(3, 0);
                    break;

                case SPRITE_HURT(3, 1) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(3, 1);
                    break;

                case SPRITE_HURT(3, 2) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(3, 2);
                    break;

                case SPRITE_HURT(4, 0) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(4, 0);
                    break;

                case SPRITE_HURT(4, 1) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(4, 1);
                    break;

                case SPRITE_HURT(4, 2) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(4, 2);
                    break;

                case SPRITE_HURT(3, 0) + 1:
                case SPRITE_HURT_CARRYING(3) + 1:
                    spriteId = SPRITE_MARIO_HURT_ON_BACK(3, 0);
                    break;

                default:
                    return;
                }

                if (spriteId != shownId)
                    hidden_sprite_set_id(sprite, spriteId);
                sprite_update_part(sprite, action, frame, flip, hold, animSpeed);
                return;
            }
        }
        else if (obj->mode.side == SIDE_ENEMY)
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

                obj->mode.hold = 0;
            }
        }
    }

    if (spriteId != shownId)
        hidden_sprite_set_id(sprite, spriteId);

    ring = obj->part;
    if (ring != NULL && (&ring->body == obj || obj->flags.attached))
    {
        sprite_update_part(ring->body.sprite, action, frame, flip, hold, animSpeed);

        for (child = ring->body.child; child != NULL; child = child->child)
        {
            if (child->flags.attached)
                sprite_update_part(child->sprite, action, frame, flip, hold, animSpeed);
        }

        node = ring->link;
        if (node == NULL)
            return;

        while (node != ring)
        {
            sprite_update_part(node->body.sprite, action, frame, flip, hold, animSpeed);

            for (child = node->body.child; child != NULL; child = child->child)
            {
                if (child->flags.attached)
                    sprite_update_part(child->sprite, action, frame, flip, hold, animSpeed);
            }

            node = node->link;
        }

        return;
    }

    sprite_update_part(sprite, action, frame, flip, hold, animSpeed);
}

/* Gives part p the pose values of another part (see sprite_copy_pose_to_ring). */
static inline void sprite_copy_pose(struct Sprite *p, s32 scaleX, s32 scaleY, s32 stretchX, s32 stretchY,
                                    s32 rotation, s32 flip, s32 endMode, s32 hold, s32 animSpeed)
{
    p->scaleX = scaleX;
    p->scaleY = scaleY;
    p->stretchX = stretchX;
    p->stretchY = stretchY;
    p->rotation = rotation;
    p->oam.flipX = flip;
    p->flags.mode = endMode;
    p->flags.hold = hold;
    p->animSpeed = animSpeed;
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
    flip = part->oam.flipX;
    endMode = ((u32) * (u8 *)&part->flags << 29) >> 30; /* part->flags.mode */
    hold = part->flags.hold;
    animSpeed = part->animSpeed;

    ring = obj->part;
    if (ring == NULL)
        return;

    if (&ring->body != obj)
    {
        if (!obj->flags.attached)
            return;
        sprite_copy_pose(ring->body.sprite, scaleX, scaleY, stretchX, stretchY, rotation, flip, endMode, hold,
                         animSpeed);
    }

    for (child = ring->body.child; child != NULL; child = child->child)
    {
        if (child->flags.attached)
        {
            sprite_copy_pose(child->sprite, scaleX, scaleY, stretchX, stretchY, rotation, flip, endMode, hold,
                             animSpeed);
        }
    }

    node = ring->link;
    if (node == NULL)
        return;

    while (node != ring)
    {
        sprite_copy_pose(node->body.sprite, scaleX, scaleY, stretchX, stretchY, rotation, flip, endMode, hold,
                         animSpeed);

        for (child = node->body.child; child != NULL; child = child->child)
        {
            if (child->flags.attached)
            {
                sprite_copy_pose(child->sprite, scaleX, scaleY, stretchX, stretchY, rotation, flip, endMode,
                                 hold, animSpeed);
            }
        }

        node = node->link;
    }
}

/* Puts an OBJ at a place on the screen, or marks it as not visible (attr3 = 1) when it lies outside. */
void oam_node_set_position(struct OamNode *node, s32 x, s32 y)
{
    s32 w;
    s32 h;
    s32 xMask;
    s32 yMask;

    w = gObjWidths[(node->attr1 >> 14) + ((node->attr0 >> 14) << 2)];
    h = gObjHeights[(node->attr1 >> 14) + ((node->attr0 >> 14) << 2)];
    if (x < -w || x >= SCREEN_WIDTH || y < -h || y >= SCREEN_HEIGHT)
    {
        node->attr3 = 1;
        return;
    }

    xMask = OAM_X(-1);
    node->attr1 = (x & xMask) | OAM_WITHOUT_X(node->attr1);
    yMask = OAM_Y(-1);
    node->attr0 = (y & yMask) | OAM_WITHOUT_Y(node->attr0);
}

/* The last column of a character, its width - 1: a font begins with four bits for each */
#define GLYPH_LAST_COLUMN(font, ch) (((font)[(ch) / 8 + 1] >> (((ch) & 7) * 4)) & 0xF)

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

        fontIdx = GLYPH_SET(glyph);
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
        x = nextX + GLYPH_LAST_COLUMN(fonts[fontIdx], glyph);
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
        text_draw_glyph((u32 *)base, maxTiles, x + ((6 - GLYPH_LAST_COLUMN(font, glyph)) >> 1), y, font,
                        (u8)glyph, palette, 0);
        x += 7;
        value -= digit * place;
    }
}

/* Finds the row and gives the actor its box at the sprite's scale; returns the number of the next row from
 * the function there, unless this is the frame's last box. */
#define LOAD_BOX(actor, sprite, rows, index)              \
    row = (rows) + index * 9;                             \
                                                          \
    if (index == 0)                                       \
    {                                                     \
        while (row[0] != (sprite)->frame && row[0] != -1) \
        {                                                 \
            index++;                                      \
            row = (rows) + index * 9;                     \
        }                                                 \
    }                                                     \
                                                          \
    sx = (sprite)->scaleX;                                \
    sy = (sprite)->scaleY;                                \
    (actor)->boxMinX = (row[1] * sx) / 256;               \
    (actor)->boxMaxX = (row[2] * sx) / 256;               \
    (actor)->boxMinZ = (row[3] * sy) / 256;               \
    (actor)->boxMaxZ = (row[4] * sy) / 256;               \
    (actor)->boxMinY = (row[5] * sx) / 256;               \
    (actor)->boxMaxY = (row[6] * sx) / 256;               \
                                                          \
    if (row[8] == 0)                                      \
        return index + 1;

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

    if (obj->mode.noContact)
        return -1;
    if (obj->part == NULL)
        return -1;

    sprite = obj->sprite;
    if (sprite == NULL)
        return -1;

    if (sprite->banks.bank == 1)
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
        LOAD_BOX(obj, sprite, gBroBoxes + offset, index)
    }
    else if (sprite->banks.bank == 3)
    {
        s32 offset;

        offset = gEnemyBoxOffsets[sprite->spriteId];
        if (offset < 0)
            return -1;
        LOAD_BOX(obj, sprite, gEnemyBoxes + offset, index)
    }

    return -1;
}

/* After menu_palette_borrow: OBJ palette 13 gets its old colours again. Whatever has taken it since then
 * moves to a free palette below. */
void menu_palette_give_back(void)
{
    s32 i;
    struct Sprite *obj;

    if (gWorld->brosFlags.refreshPalette)
    {
        gWorld->brosFlags.refreshPalette = 0;
        i = 13;
        while (gModelCtx->palSlots[i] != OBJ_SLOT_FREE)
        {
            i -= 1;
            if (gModelCtx->palSlots[i] == OBJ_SLOT_FREE || i == 0)
                break;
        }

        if (i >= 1 && i <= 12)
        {
            gModelCtx->palSlots[i] = gModelCtx->palSlots[13];
            MEM_COPY(OBJ_PALETTE(13), OBJ_PALETTE(i), PALETTE_SIZE);
            gSys.objPalDirty |= 1 << i;

            for (obj = gModelCtx->first; obj != NULL; obj = obj->next)
            {
                if (!obj->flags.hidden && (obj->palMask & (1 << 13)))
                    obj->palMask = (obj->palMask & ~(1 << 13)) | (1 << i);
            }

            for (i = 0; i < 8; i++)
            {
                if (gWorld->fader->slots[i].rows.row == 13 &&
                    gWorld->fader->slots[i].kind.state != FADER_SLOT_FREE)
                {
                    palette_anim_stop(gWorld->fader, i, 0);
                    break;
                }
            }
        }

        gModelCtx->palSlots[13] = gModelCtx->palSlots[12];
        MEM_COPY(gWorkBuf->savedPalettes[13], OBJ_PALETTE(13), PALETTE_SIZE);
        gSys.objPalDirty |= 1 << 13;
    }
}

/* Keeps the colours of OBJ palette 13 aside and frees it, for the menu over the bros. */
void menu_palette_borrow(void)
{
    MEM_COPY(OBJ_PALETTE(13), gWorkBuf->savedPalettes[13], PALETTE_SIZE);
    gModelCtx->palSlots[13] = OBJ_SLOT_FREE;
    gWorld->brosFlags.refreshPalette = 1;
}

/* The height of the top of a battler, in pixels. */
s32 part_height(struct ActorPart *part)
{
    return part->setup->ofsZ;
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

/* How an enemy takes a jump, a hammer or a hand attack of the bros (enum SoloAttack): enum PartReaction, -1
 * for other kinds. */
s32 part_reaction_to(struct ActorPart *part, s32 kind)
{
    s32 reaction = part->template->reaction;

    switch (kind)
    {
    case SOLO_JUMP:
        return JUMP_REACTION(reaction);
    case SOLO_HAMMER:
        return HAMMER_REACTION(reaction);
    case SOLO_HAND:
        return HAND_REACTION(reaction);
    }

    return -1;
}

/* How far a character moves the next one to the right */
static inline s32 glyph_advance(u32 width, s32 spacing)
{
    s32 gap = spacing + 1;

    return width + gap;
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

        if (c >= GLYPH_SET_BYTE(3))
        {
            total += glyph_advance(GLYPH_LAST_COLUMN(font + (GLYPH_SET(c)), *text), spacing);
        }
        else if (c != 0)
        {
            total += glyph_advance(GLYPH_LAST_COLUMN(font, c), spacing);
        }
        else
        {
            return total;
        }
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

/* Puts an OBJ at a point of the battle. */
void oam_node_place_at(struct OamNode *node, s32 x, s32 y, s32 h)
{
    s32 pos[3];
    u32 packedH;

    pos[0] = x;
    pos[1] = y;
    pos[2] = h;
    world_to_screen(&pos[0], &pos[1], &pos[2], 0);
    oam_node_set_position(node, pos[0], pos[1]);
    packedH = pos[2] | OAM_KEY_PRIORITY(1);
    node->key = packedH;
    node->attr2 = (node->attr2 & ~OAM_PRIORITY(3)) | OAM_PRIORITY(packedH >> 30);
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
        gModelCtx->first = replacement;

    if (next != NULL)
        next->prev = replacement;
    else
        gModelCtx->last = replacement;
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
    if (node == gModelCtx->first)
        return;

    prev = other->prev;
    if (prev != NULL)
        prev->next = node;
    else
        gModelCtx->first = node;

    other->prev = node;
    node->prev = prev;
    node->next = other;
    gModelCtx->count++;
}

/* Puts a sprite at the end of the active list. */
void sprite_list_append(struct Sprite *node)
{
    struct Sprite *tail;

    if (node == NULL)
        return;
    if (node->next != node->prev)
        return;
    if (node == gModelCtx->first)
        return;

    tail = gModelCtx->last;
    if (tail != NULL)
        tail->next = node;
    else
        gModelCtx->first = node;

    node->prev = tail;
    gModelCtx->count++;
    gModelCtx->last = node;
}

/* Puts a sprite at the front of the active list. */
void sprite_list_push(struct Sprite *node)
{
    struct Sprite *head;

    if (node == NULL)
        return;
    if (node->next != node->prev)
        return;
    if (node == gModelCtx->first)
        return;

    head = gModelCtx->first;
    if (head != NULL)
        head->prev = node;
    else
        gModelCtx->last = node;

    node->next = head;
    gModelCtx->count++;
    gModelCtx->first = node;
}

/* Takes a sprite off the active list. */
void sprite_list_remove(struct Sprite *node)
{
    struct Sprite *next;
    struct Sprite *prev;

    if (node == NULL)
        return;

    node->flags.hidden = 1;
    next = node->next;
    prev = node->prev;
    if (next == prev && node != gModelCtx->first)
        return;

    if (prev != NULL)
        prev->next = next;
    else
        gModelCtx->first = next;

    if (next != NULL)
        next->prev = prev;
    else
        gModelCtx->last = prev;

    node->oam.mosaic = 0;
    node->prev = NULL;
    node->next = NULL;
    gModelCtx->count--;
}

/* Makes a sprite that shows animation `variant` of sprite id, with priority attr. mode 1: it is not put
 * on the active list. */
struct Sprite *sprite_create(u16 id, u32 variant, u32 attr, u32 mode)
{
    struct Sprite *obj;

    obj = sprite_new(0, id, mode, -1, -1, -1, -1);
    sprite_set_anim(obj, variant, -1, NULL, 0);
    obj->priority.prio0 = attr;
    obj->priority.prio1 = attr;
    obj->priority.prio2 = attr;
    obj->priority.prio3 = attr;

    if (mode == 1)
        sprite_list_remove(obj);
    return obj;
}
