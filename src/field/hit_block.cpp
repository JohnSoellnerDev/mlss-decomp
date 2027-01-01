/* The blocks the bros hit from below: what they give, their look once they are used up, and the bump. */

#include "global.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_state.h"
#include "field/room_build.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "menu/items.h"
#include "script/script_vars.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/unpack.h"

/* pairs of sprite and animation, by Block.look */
u16 gSpriteSelectAnimTable[] = {
#include "data/field/hit_block/gSpriteSelectAnimTable.inc"
};

/* The sprite all blocks share, and its animation of a used up block */
#define SPRITE_BLOCKS 0x8000

#define ANIM_USED_UP 3

/* How long there is for each of the hits a block takes, in frames */
#define FRAMES_PER_HIT 17

u8 gObjAnimOffsetTable[] = {
#include "data/field/hit_block/gObjAnimOffsetTable.inc"
};

u8 gBlockBumpOffsets[] = {
#include "data/field/hit_block/gBlockBumpOffsets.inc"
};

/* Constructor of a block that a script puts into the room. */
Block::Block(u32 def, u32 index) : FieldObj(def, index)
{
    hittable = 1;
    look = 0;
    unusedFlag = 0;
    fromMap = 0;
    drop = DROP_NOTHING;

    /* As the block was before the first hit */
    spriteOfsY = 0;
    bumpStep = -1;
    hitsLeft = 1;
    hitTimer = -1;
    blockId = -1;
    mapDef = NULL;
    pendingSprite = NULL;
}

/* Constructor of block blockId of the map, from its 8-byte entry. It is empty if it has been hit before. */
Block::Block(BlockDef *def, u16 blockId, u32 unused, u32 index) : FieldObj(unused, index)
{
    /* the cell (its height in 8 pixels) and an offset in pixels from it: 5 bits with a sign for each
     * axis, one after the other from the highest bit of cellZ on */
    s32 offset = (def->cellZ >> 7) | ((def->offsets[0] << 1) & 0x1E);
    s32 x = (def->cellX * 16 + ((def->offsets[0] & 8) ? offset | -0x20 : offset)) * ONE_PIXEL;

    offset = (def->offsets[0] >> 4) | ((def->offsets[1] << 4) & 0x10);
    s32 y = (def->cellY * 16 + ((def->offsets[1] & 1) ? offset | -0x20 : offset)) * ONE_PIXEL;
    offset = def->offsets[1] >> 1;
    place(x, y, ((def->cellZ & 0x7F) * 8 + ((def->offsets[1] & 0x20) ? offset | -0x20 : offset)) * ONE_PIXEL,
          0, 0);

    visible = 1;
    hasShadow = 1;
    trigger = TRIGGER_TOUCH;
    turnsToBro = 0;

    solidToBros = 1;
    stoppedByBros = 1;
    touchable = 1;
    stoppedByObjs = 0;
    solidToObjs = 0;
    stoppedByTiles = 0;
    autoPriority = 1;

    airborne = 0;
    followsFloor = 0;
    shadowKind = SHADOW_SMALL_FIXED;
    activeOffscreen = 1;

    type = FIELD_OBJ_BLOCK;
    standable = 0;
    spriteKindIndex = 0;
    spriteExtraIndex = 0;
    hasTileMap = 0;
    defaultRecord = 0;
    startScript = 0;

    onMeet.script = 0;
    active = 1;
    interacts = 0;
    state = OBJ_STATE_PLAY;

    if (!test_flag(gGameVars->roomFlags, NULL, blockId + FLAG_BLOCK_HIT_BASE))
    {
        /* not hit yet */
        u32 look = def->kind == BLOCK_PER_BRO ? 2 : def->kind == BLOCK_SECOND_LOOK;

        this->look = look;
        hittable = 1;
    }
    else
    {
        hittable = 0;
    }

    unusedFlag = 0;
    fromMap = 1;
    drop = DROP_NOTHING;

    /* As the block was before the first hit */
    spriteOfsY = 0;
    bumpStep = -1;
    hitsLeft = 1;
    hitTimer = -1;

    this->blockId = blockId;
    mapDef = def;
    pendingSprite = NULL;
}

/* A script's block has two sprites, for before and after it is used up; the one not shown waits in
 * pendingSprite. The others show an animation of the common block sprite. */
void Block::create_sprite(const u16 *spriteIds, const u16 *animIds, PaletteFader *codes)
{
    u32 spriteId;
    u32 anim;

    /* a block from a script: the sprite is made, then the used-up one waits */
    if (!fromMap)
    {
        FieldObj::create_sprite(spriteIds, animIds, codes);

        /* the common block sprite needs no used-up one */
        if (spriteKind == SPRITE_BLOCKS)
            return;

        /* the used-up sprite is made now and waits */
        pendingSprite = sprite_new(0, SPRITE_BLOCKS, 0, -1, -1, -1, -1);
        sprite_set_anim(pendingSprite, ANIM_USED_UP, -1, NULL, 0);

        /* a block that can be hit keeps its sprite; the used-up one waits */
        if (hittable)
            return;

        /* A sprite takes the place of another one in the drawing order. */
        pendingSprite->depth = this->sprite->depth;
        pendingSprite->prio0 = this->sprite->prio0;
        pendingSprite->prio1 = this->sprite->prio1;
        pendingSprite->prio2 = this->sprite->prio2;
        pendingSprite->prio3 = this->sprite->prio3;

        /* the two sprites swap: the used-up one is shown now */
        Sprite *usedUp = pendingSprite;
        pendingSprite = this->sprite;
        this->sprite = usedUp;
        return;
    }

    /* the sprite and its animation come from the look of the block, or are used up */
    if (hittable)
    {
        spriteId = gSpriteSelectAnimTable[look * 2];
        anim = gSpriteSelectAnimTable[look * 2 + 1];
    }
    else
    {
        spriteId = SPRITE_BLOCKS;
        anim = ANIM_USED_UP;
    }

    /* the sprite is made with that look */
    Sprite *sprite = sprite_new(2, spriteId, 0, -1, -1, -1, -1);
    dirMode = 0;
    allDirsDrawn = 0;
    sprite_set_anim(sprite, anim, -1, NULL, 0);

    /* as many tiles as its largest picture has */
    if (sprite->tileJob != NULL)
    {
        s32 tileCount = read_packed_length(sprite->tileJob->src) >> 5;

        if (tileCount > sprite->tileCount)
            sprite->tileCount = tileCount;
    }

    /* the priorities from before a battle or a menu are kept */
    if (spriteSave.valid)
    {
        sprite->prio0 = spriteSave.prio0;
        sprite->prio1 = spriteSave.prio1;
    }
    else
    {
        sprite->prio1 = 1;
        sprite->prio0 = 1;
    }

    /* the new sprite is the block's */
    this->sprite = sprite;
    spriteSave.valid = 0;
    load_boxes();
}

/* Keeps how the block looks, for Block::create_sprite after a battle or a menu. */
void Block::save_sprite()
{
    if (!hittable && !fromMap && pendingSprite != NULL)
    {
        spriteSave.flipX = pendingSprite->flipX;
        spriteSave.prio0 = pendingSprite->prio0;
        spriteSave.prio1 = pendingSprite->prio1;
        spriteSave.mode = pendingSprite->endMode;
        spriteSave.animDone = pendingSprite->animDone;
        spriteSave.hold = pendingSprite->hold;
        spriteSave.anim = pendingSprite->anim;

        spriteSave.frame = pendingSprite->frame;
        spriteSave.frameTime = pendingSprite->frameTime;
        spriteSave.animTime = pendingSprite->animTime;
        spriteSave.scaleX = pendingSprite->scaleX;
        spriteSave.scaleY = pendingSprite->scaleY;
        spriteSave.valid = 1;
        return;
    }

    FieldObj::save_sprite();
}

/* The block has been hit: rolls what comes out. Coins with a count above 1 are a block that can be hit that
 * many times within 17 frames each. Returns 0 if nothing comes out. */
bool Block::roll_drop(u32 broIndex)
{
    BlockDef *def = mapDef;
    u16 drop = drop_roll((def->drops[1] << 8) | def->drops[0], def->kind, broIndex);
    u32 count = (drop >> 5) & 0x7F;
    u32 kind = drop & 0xF;

    this->drop = kind;

    if (drop & DROP_GIVEN)
    {
        if (this->drop != DROP_NOTHING && this->drop <= DROP_COINS)
        {
            if (count > 1)
            {
                /* the first hit starts the timer: the count hits, one after another */
                if (hitTimer == -1)
                {
                    hitTimer = count * FRAMES_PER_HIT;
                    hitsLeft = count - 1;
                }
                else if (--hitsLeft == 0)
                {
                    hitTimer = 0;
                }
            }
            else
            {
                /* one coin or less: no more hits are needed */
                hitsLeft = 0;
                hitTimer = 0;
            }

            dropCount = 0;
        }
        else
        {
            /* not coins: the count is the number of items that come out */
            dropCount = count;
            hitsLeft = 0;
            hitTimer = 0;
        }

        /* the block is marked in the room's flags */
        set_flag(gGameVars->roomFlags, NULL, blockId + FLAG_BLOCK_HIT_BASE, true);
        return true;
    }

    return false;
}

/* Lets a used up block be hit again. */
void Block::refill()
{
    if (hittable)
        return;

    hittable = 1;

    if (pendingSprite != NULL)
    {
        look = 0;
        sprite_delist(sprite);
        sprite_enlist(pendingSprite);

        /* A sprite takes the place of another one in the drawing order. */
        pendingSprite->depth = sprite->depth;
        pendingSprite->prio0 = sprite->prio0;
        pendingSprite->prio1 = sprite->prio1;
        pendingSprite->prio2 = sprite->prio2;
        pendingSprite->prio3 = sprite->prio3;

        Sprite *shown = pendingSprite;
        pendingSprite = sprite;
        sprite = shown;
        if (visible)
            return;

        sprite_delist(shown);
    }
    else
    {
        sprite_set_anim(sprite, gSpriteSelectAnimTable[look * 2 + 1], 1, NULL, 0);
        set_flag(gGameVars->roomFlags, NULL, blockId + FLAG_BLOCK_HIT_BASE, false);
        drop = DROP_NOTHING;

        /* As the block was before the first hit */
        spriteOfsY = 0;
        bumpStep = -1;
        hitsLeft = 1;
        hitTimer = -1;
    }
}

/* The block is empty. */
void Block::use_up()
{
    if (!hittable)
        return;

    hittable = 0;
    spriteOfsY = 0;

    if (pendingSprite != NULL)
    {
        sprite_delist(sprite);
        sprite_enlist(pendingSprite);

        /* A sprite takes the place of another one in the drawing order. */
        pendingSprite->depth = sprite->depth;
        pendingSprite->prio0 = sprite->prio0;
        pendingSprite->prio1 = sprite->prio1;
        pendingSprite->prio2 = sprite->prio2;
        pendingSprite->prio3 = sprite->prio3;

        Sprite *shown = pendingSprite;
        pendingSprite = sprite;
        sprite = shown;
    }
    else
    {
        sprite_set_anim(sprite, ANIM_USED_UP, 0, NULL, 0);
    }
}

/* One frame of the block: it bobs, or jumps when it has been hit. When the time for more hits is over it is
 * used up. */
void Block::step_anim(u32 frame)
{
    if (hittable)
    {
        if (bumpStep == -1)
        {
            spriteOfsY = gObjAnimOffsetTable[(frame >> 3) & 3];
        }
        else if (bumpStep >= 0)
        {
            bumpStep++;
            spriteOfsY = gBlockBumpOffsets[bumpStep];
            if (spriteOfsY == 0)
            {
                bumpStep = -1;
                if (fromMap && hitTimer == 0)
                    use_up();
            }
        }

        if (hitTimer > 0)
            hitTimer--;
    }
    else if (fromMap)
    {
        if (!test_flag(gGameVars->roomFlags, NULL, blockId + FLAG_BLOCK_HIT_BASE))
            sprite_set_anim(sprite, gSpriteSelectAnimTable[look * 2 + 1], 0, NULL, 0);
    }
}

/* FieldObj::show_sprite for a block. */
void Block::show_sprite()
{
    visible = 1;
    sprite_enlist(sprite);
    shadow = SHADOW_PIC_SMALL_FIXED;
}

/* The block starts to jump, unless it is used up. */
void Block::start_bump()
{
    if (hitsLeft != 0)
    {
        spriteOfsY = 0;
        bumpStep = 0;
    }
}
