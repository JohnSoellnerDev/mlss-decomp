/* A sprite with a shadow, and a list of objects; nothing in the game uses them. */

#include "global.h"
#include "battle/actor.h"
#include "battle/shadow_sprite.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/obj_list.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/ram_routines.h"

extern const u8 gShadowSpriteFrames[] = {
#include "data/battle/shadow_sprite/gShadowSpriteFrames.inc"
};

extern const u8 gShadowSpriteRecordBases[] = {
#include "data/battle/shadow_sprite/gShadowSpriteRecordBases.inc"
};

/* the shadow: height limit, record */
extern const s32 gShadowSizes[3][2] = {
#include "data/battle/shadow_sprite/gShadowSizes.inc"
};

ShadowSprite::ShadowSprite()
{
    clear();
}

ShadowSprite::ShadowSprite(u32 bank, u32 index, u32 with_size, u32 anim, u32 prio)
{
    clear();
    create_sprite(bank, index, with_size, anim, prio);
}

ShadowSprite::~ShadowSprite()
{
    release_sprite();
    release_shadow();
}

void ShadowSprite::clear()
{
    prev = NULL;
    next = NULL;
    sprite = NULL;
    shadow = NULL;

    frames = gShadowSpriteFrames;
    recordBases = gShadowSpriteRecordBases;
    script = NULL;
    shownFramePos = 0;
    framePos = 0;
    shownMode = -1;
    mode = -1;
    baseDepth = 0;

    x = 0;
    y = 0;
    z = 0;
    height = 0;
    running = 0;
    standing = 0;
}

void ShadowSprite::create_sprite(u32 bank, u32 index, u32 with_size, u32 anim, u32 prio)
{
    release_sprite();
    mode = anim;
    sprite = sprite_new(bank, index, with_size, -1, -1, -1, -1);
    sprite_set_anim(sprite, anim, -1, NULL, 0);
    sprite_turn_on(sprite);
    sprite->prio0 = sprite->prio1 = sprite->prio2 = sprite->prio3 = prio;
    sprite->depth = 0;
}

void ShadowSprite::create_shadow(u32 bank, u32 index, u32 withSize, u32 recordId, u32 flags)
{
    release_shadow();
    shadow = sprite_new(bank, index, withSize, -1, -1, -1, -1);
    sprite_set_anim(shadow, recordId, -1, NULL, 0);
    sprite_turn_on(shadow);
    shadow->prio0 = flags;
    shadow->depth = DEPTH_LAST;
}

void ShadowSprite::release_sprite()
{
    if (sprite != NULL)
    {
        sprite_delete(sprite);
        sprite = NULL;
    }
}

void ShadowSprite::release_shadow()
{
    if (shadow != NULL)
    {
        sprite_delete(shadow);
        shadow = NULL;
    }
}

void ShadowSprite::set_record_bases(const u8 *recordBases)
{
    this->recordBases = recordBases;
}

void ShadowSprite::set_frames(const u8 *frames)
{
    this->frames = frames;
}

void ShadowSprite::set_frame(u32 value)
{
    framePos = value << 8;
}

void ShadowSprite::set_frame_pos(u16 value)
{
    framePos = value;
}

u32 ShadowSprite::get_frame()
{
    return framePos >> 8;
}

u16 ShadowSprite::get_frame_pos()
{
    return framePos;
}

void ShadowSprite::set_pos(u32 x, u32 y, u32 z)
{
    this->x = x;
    this->y = y;
    this->z = z;
}

void ShadowSprite::get_pos(u32 *out)
{
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

u32 ShadowSprite::get_x()
{
    return x;
}

u32 ShadowSprite::get_y()
{
    return y;
}

u32 ShadowSprite::get_z()
{
    return z;
}

u32 ShadowSprite::get_screen_y()
{
    return y + z;
}

void ShadowSprite::set_mode(u8 value)
{
    mode = value;
}

void ShadowSprite::set_callback(SpriteCallback callback, s32 callbackArg)
{
    this->callback = callback;
    this->callbackArg = callbackArg;
}

u8 ShadowSprite::get_mode()
{
    return mode;
}

u32 ShadowSprite::update_virtual()
{
    return update();
}

u32 ShadowSprite::update()
{
    update_frame();
    update_shadow();
    place(0, 0);
    return 0;
}

/* Shows the picture of the shadow's current frame and mode, but only when one of them has changed. */
void ShadowSprite::update_frame()
{
    const u8 *recordBases = this->recordBases;

    if (recordBases != NULL)
    {
        const u8 *frames = this->frames;

        if (frames != NULL && (this->mode != shownMode || framePos >> 8 != (shownFramePos >> 8)))
        {
            /* modes 0 to 3 have a picture; the frame byte holds the record and the mirror flag */
            s8 mode = this->mode;

            if (mode <= 3)
            {
                if (mode >= 0)
                {
                    /* the low 7 bits are the record, the top bit mirrors the picture */
                    u32 record = 0x7F & frames[framePos >> 8];
                    u32 mirror = frames[framePos >> 8] >> 7;

                    sprite_set_anim(sprite, record + recordBases[mode], 0, callback, callbackArg);
                    sprite->flipX = mirror;
                    if (this->mode == 0)
                        standing = 1;
                }
            }

            /* remember what is shown, for the next check */
            shownMode = this->mode;
            shownFramePos = framePos;
        }
    }
}

/* The higher the sprite, the smaller its shadow. */
void ShadowSprite::update_shadow()
{
    if (shadow != NULL)
    {
        s32 zone;

        for (zone = 0; zone < 3; zone++)
        {
            if (height < gShadowSizes[zone][0])
            {
                if (shadow->anim != gShadowSizes[zone][1])
                    sprite_set_anim(shadow, gShadowSizes[zone][1], -1, NULL, 0);

                sprite_turn_on(shadow);
                break;
            }
        }

        if (zone > 2)
            sprite_turn_off(shadow);
    }
}

void ShadowSprite::place(s32 off_x, s32 off_y)
{
    sprite->x = x / ONE_PIXEL - off_x;
    s32 y = this->y + z;
    sprite->y = y / 256 - off_y;

    if (shadow != NULL)
    {
        shadow->x = sprite->x;
        shadow->y = sprite->y;
    }

    sprite->y += height / 256;
    sprite->depth = baseDepth - (z / ONE_PIXEL - 1024);
}

bool ShadowSprite::is_idle()
{
    if (script == NULL)
        return true;
    if (running == 0)
        return true;

    return false;
}

ShadowSpriteList::ShadowSpriteList()
{
    tail = NULL;
    head = NULL;
    count = 0;
}

ShadowSpriteList::~ShadowSpriteList()
{
    clear();
}

void ShadowSpriteList::append(ShadowSprite *node)
{
    if (!contains(node))
    {
        if (head == NULL)
        {
            node->next = NULL;
            node->prev = NULL;
            tail = node;
            head = node;
        }
        else
        {
            tail->next = node;
            node->prev = tail;
            node->next = NULL;
            tail = node;
        }

        count++;
    }
}

/* Takes a shadow out of the list, wherever it is, and counts one less. */
void ShadowSpriteList::remove(ShadowSprite *node)
{
    /* a shadow that is not in the list is left alone */
    if (contains(node))
    {
        /* the shadow is not the first one in the list */
        if (node->prev != NULL)
        {
            if (node->next != NULL)
            {
                node->prev->next = node->next;
                node->next->prev = node->prev;
            }
            else
            {
                node->prev->next = NULL;
                tail = node->prev;
            }
        }
        else if (node->next != NULL)
        {
            node->next->prev = NULL;
            head = node->next;
        }
        else
        {
            /* it was the only one: the list is empty */
            tail = NULL;
            head = NULL;
        }

        count--;
    }
}

void ShadowSpriteList::clear()
{
    while (head != NULL)
    {
        ShadowSprite *node = head;

        remove(node);
    }
}

u32 ShadowSpriteList::contains(ShadowSprite *node)
{
    for (ShadowSprite *cur = head; cur != NULL; cur = cur->next)
    {
        if (cur == node)
            return 1;
    }

    return 0;
}

ShadowSprite *ShadowSpriteList::first()
{
    return head;
}

ShadowSprite *ShadowSpriteList::last()
{
    return tail;
}

u32 ShadowSpriteList::size()
{
    return count;
}

void ShadowSpriteList::update_all()
{
    for (ShadowSprite *obj = head; obj != NULL; obj = obj->next)
        obj->update_virtual();

    sprites_step_anims();
    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    gSys.oamCur = gWriteOamNodes(gObjLists.oamNodes, gSys.oamCur);
}
