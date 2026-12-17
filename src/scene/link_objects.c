/* World link objects that join scene objects to their partners, with their effects and hand-
 * over callbacks. */

#include "global.h"
#include "struct/owner.h"
#include "struct/chain_node.h"
#include "struct/sprite_node.h"
#include "struct/sprite_flags11.h"
#include "struct/world.h"
#include "struct/obj.h"
#include "struct/scene.h"
#include "struct/sprite.h"
#include "struct/menu_owner.h"
#include "struct/menu_sub.h"
#include "struct/menu_entry.h"
#include "structs.h"
#include "ram_routines.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "scene/link_objects.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"

extern struct World *gWorld;
#define SPRITE_MODE_ANIM_DONE 0x08 /* Sprite.mode: the current animation has finished */

struct Obj;

struct WorldEntry
{
    u8 filler0[0x54];
    void (*cb54)(struct Obj *);
    u8 filler58[0x25];
    u8 level7D;
};

struct KindBits
{
    u8 low : 5;
    u8 kind : 3;
};

struct WorldView
{
    u8 filler0[0x5 - 0x0];
    u8 unk5;
    u8 filler6[0xC - 0x6];
    u8 flags;
    u8 fillerD[0x1C - 0xD];
    u8 *unk1C;
    u8 filler20[0x58 - 0x20];
    struct Scene *scene;
    u8 filler5C[0x60 - 0x5C];
    u8 *linkA;
    u8 *linkB;
    u8 filler68[0x80 - 0x68];
    u32 entries[32];
};

struct SpreadPos
{
    struct ChainNode *head;
    s32 x;
    s32 y;
    s32 z;
    s16 px;
    s16 py;
    s16 pz;
};

extern const u32 gSlotMotion[];
extern const u16 gModeStartX[];
extern const u16 gModeStartY[];
extern const u16 gUnk_08202218[];
extern const u32 gSlotAngle[];
extern s16 gCosineTable[];
extern s16 gSineTable[];


/*
 * On the sprite's event flag (8): plays action 0x1C and hands this object's owner and parameters
 * (unk9C..unkA4) to both world links (A and B, held by gWorld). Link B gets the world entry at the
 * owner's target slot + 2 instead when the scene mode is 3. Each link that is on the field (mode 2)
 * is set up, and moves to the scene's target if its scene-mode bit (A: bit 0, B: bit 1) is set.
 * Then idles in world_links_idle_step.
 */
void obj_setup_world_links(struct Obj *obj)
{
    struct Obj *link;
    struct Owner *owner;
    u32 zero;

    if (obj->pose->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x1C, 0, 0);
        link = (struct Obj *)((u8 *)gWorld->slots[2] + 8);
        link->scene->mode = 0;
        zero = 0;
        link->owner = obj->owner;
        link->unk9C = obj->unk9C;
        link->unkA0 = (s32)obj->unkA0;
        link->velocity = obj->velocity;
        if (((struct SpriteBits *)&link->action)->mode == 2)
        {
            world_link_a_setup(link, obj->scene->mode & 1);
        }
        link = (struct Obj *)((u8 *)gWorld->slots[3] + 8);
        link->scene->mode = zero;
        owner = obj->owner;
        link->owner = owner;
        link->unk9C = obj->unk9C;
        link->unkA0 = (s32)obj->unkA0;
        link->velocity = obj->velocity;
        if (obj->scene->mode == 3)
        {
            link->owner = (struct Owner *)(((struct WorldView *)gWorld)->entries[(s16)owner->entry->slot + 2] + 8);
        }
        if (((struct SpriteBits *)&link->action)->mode == 2)
        {
            world_link_b_setup(link, (obj->scene->mode >> 1) & 1);
        }
        obj->callback = world_links_idle_step;
    }
}

/* Hold countdown started by obj_begin_wait: keeps the scene in mode 1 while the timer runs. When
 * it runs out, the held object (obj->chain->chain) drops one level below its owner, plays action 5
 * with effects 0x2ABF and 0x18CE, and can now be claimed (obj_claim_partner) or linked to a partner
 * (obj_link_to_partner); the hold sound 0x120 stops and obj waits for the release animation. */
void obj_timer_release_hold(struct Obj *obj)
{
    struct Owner *owner;
    u16 timer;

    obj->scene->mode = 1;
    timer = obj->step;
    if (obj->step != 0)
    {
        obj->step = timer - 1;
    }
    else
    {
        obj->callback = obj_wait_target_anim6;
        obj = obj->chain->chain; /* from here on: the held object */
        owner = obj->owner;
        obj->level = owner->level - 1;
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
        obj->pose->flags.bits.mode = 1;
        effect_spawn_at(0x2ABF, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, (struct Actor *)obj);
        effect_from_table_obj((struct Actor *)obj, 0x18CE);
        obj->cb58 = (void (*)(struct Obj *))obj_claim_partner;
        obj->cb60 = (void (*)(struct Obj *))obj_link_to_partner;
        sound_stop_song(0x120);
    }
}

/* Spreads the object's node chain evenly from its head (the position block at 0x0C) to the hold
 * object's position plus the head's offset (px, py, pz in 256ths), the nodes 1/4, 2/4, ... apart,
 * and sets the hold object's level to the object's level minus 12. */
void obj_spread_chain_to_hold(struct Obj *obj)
{
    struct SpreadPos *holdPos;
    struct Obj *hold;
    struct ChainNode *node;
    s32 originX, originY, originZ;
    s32 deltaX, deltaY, deltaZ;
    s32 step;

    /* the position block of the object heads its node chain */
    node = (struct ChainNode *)&obj->x;
    hold = obj->chain;
    holdPos = (struct SpreadPos *)&hold->x;
    hold->level = obj->level - 12;
    originX = node->x;
    originY = node->y;
    originZ = node->h;
    deltaX = holdPos->x + (s32)((struct SpreadPos *)node)->px * 0x100 - originX;
    deltaY = holdPos->y + (s32)((struct SpreadPos *)node)->py * 0x100 - originY;
    deltaZ = holdPos->z + (s32)((struct SpreadPos *)node)->pz * 0x100 - originZ;
    node = node->next;
    step = 1;
    while (node != NULL)
    {
        node->x = (deltaX * step) / 4 + originX;
        node->y = (deltaY * step) / 4 + originY;
        node->h = (deltaZ * step) / 4 + originZ;
        node = node->next;
        step++;
    }
}

/* Sets up world link A: spawns its linked sprite (0x4031) offset to the left of obj, and a chain
 * object (0x4033) whose four sprite nodes are spread between it and the object obj held before.
 * With moveToTarget set, obj then moves to the scene's target; otherwise it idles. */
void world_link_a_setup(struct Obj *obj, u16 moveToTarget)
{
    struct Obj *link;
    struct Obj *chainObj;
    struct SpriteNode *spriteNode;
    struct ChainNode *tail;
    struct ChainNode *node;
    s32 anim;
    s32 i;

    link = (struct Obj *)obj_spawn_linked((struct PoolObj *)obj, 0x4031, (struct PoolObj *)0);
    anim = (obj->unk9C != 0) ? 2 : 3;
    sprite_set_action((struct SpriteObj *)link, anim, 0, 0);
    link->pixX = obj->posX / 0x100 - 0x1C;
    link->pixY = obj->posY / 0x100 - 8;
    link->pixZ = obj->posZ / 0x100 + 0x20;
    link->posX = obj->posX - 0x1400;
    link->y = link->posX;
    link->posY = obj->posY - 0x800;
    link->z = link->posY;
    link->posZ = obj->posZ + 0x2000;
    link->dz = link->posZ;
    link->level = obj->level - 1;
    link->callback = NULL;
    ((struct KindBits *)&link->kind)->kind = 3;
    chainObj = (struct Obj *)obj_spawn((struct PoolObj *)obj->scene, 0x4033, obj->posX / 0x100 - 8, obj->posY / 0x100 - 4, obj->posZ / 0x100 + 0x28, ((struct SpriteFlags11 *)obj->pose)->mirror, 1);
    sprite_set_action((struct SpriteObj *)chainObj, 1, 0, 0);
    chainObj->flags79 |= 1;
    chainObj->callback = obj_spread_chain_to_hold;
    chainObj->chain = obj->chain;
    obj->chain = chainObj;
    /* the position block of the chain object heads a list of four sprite nodes */
    tail = (struct ChainNode *)&chainObj->x;
    ((struct SpreadPos *)tail)->px = 8;
    ((struct SpreadPos *)tail)->py = -2;
    ((struct SpreadPos *)tail)->pz = 0;
    spriteNode = sprite_node_take();
    chainObj->unk4 = spriteNode;
    spriteNode->callback = (void (*))chainObj->pose;
    spriteNode->unk8 = (struct SpriteNode **)(struct SpreadPos *)tail;
    for (i = 0; i < 4; i++)
    {
        node = (struct ChainNode *)sprite_node_alloc(chainObj->y, chainObj->z, chainObj->dz);
        tail->next = node;
        tail = node;
    }
    tail->next = NULL;
    obj->scene->mode = 1;
    if (moveToTarget != 0)
    {
        obj->callback = obj_move_to_scene_target;
    }
    else
    {
        obj->callback = link_state_clear_idle;
    }
}


/* Sets up world link B, the mirror of world_link_a_setup: spawns its linked sprite (0x4032) offset
 * to the right of obj, and a chain object (0x4033) whose four sprite nodes are spread between it
 * and the object obj held before. With moveToTarget set, obj then moves to the scene's target;
 * otherwise it idles. */
void world_link_b_setup(struct Obj *obj, u16 moveToTarget)
{
    struct Obj *link;
    struct Obj *chainObj;
    struct SpriteNode *spriteNode;
    struct ChainNode *tail;
    struct ChainNode *node;
    s32 anim;
    s32 i;

    link = (struct Obj *)obj_spawn_linked((struct PoolObj *)obj, 0x4032, (struct PoolObj *)0);
    anim = (obj->unk9C != 0) ? 2 : 3;
    sprite_set_action((struct SpriteObj *)link, anim, 0, 0);
    link->pixX = obj->posX / 0x100 + 0x20;
    link->pixY = obj->posY / 0x100 + 8;
    link->pixZ = obj->posZ / 0x100 + 0x20;
    link->posX = obj->posX + 0x1800;
    link->y = link->posX;
    link->posY = obj->posY + 0x800;
    link->z = link->posY;
    link->posZ = obj->posZ + 0x2000;
    link->dz = link->posZ;
    link->level = obj->level - 1;
    link->callback = NULL;
    ((struct KindBits *)&link->kind)->kind = 3;
    chainObj = (struct Obj *)obj_spawn((struct PoolObj *)obj->scene, 0x4033, obj->posX / 0x100 + 8, obj->posY / 0x100 + 4, obj->posZ / 0x100 + 0x28, ((struct SpriteFlags11 *)obj->pose)->mirror, 1);
    sprite_set_action((struct SpriteObj *)chainObj, 1, 0, 0);
    chainObj->flags79 |= 1;
    chainObj->callback = obj_spread_chain_to_hold;
    chainObj->chain = obj->chain;
    obj->chain = chainObj;
    /* the position block of the chain object heads a list of four sprite nodes */
    tail = (struct ChainNode *)&chainObj->x;
    ((struct SpreadPos *)tail)->px = 8;
    ((struct SpreadPos *)tail)->py = -2;
    ((struct SpreadPos *)tail)->pz = 0;
    spriteNode = sprite_node_take();
    chainObj->unk4 = spriteNode;
    spriteNode->callback = (void (*))chainObj->pose;
    spriteNode->unk8 = (struct SpriteNode **)(struct SpreadPos *)tail;
    for (i = 0; i < 4; i++)
    {
        node = (struct ChainNode *)sprite_node_alloc(chainObj->y, chainObj->z, chainObj->dz);
        tail->next = node;
        tail = node;
    }
    tail->next = NULL;
    obj->scene->mode = 1;
    if (moveToTarget != 0)
    {
        obj->callback = obj_move_to_scene_target;
    }
    else
    {
        obj->callback = link_state_clear_idle;
    }
}

/* Starts the object's effect: sets its sprite to action 0x1E in mode 1, spawns effect 0x2AE3 at its
   position, and points its callback at obj_spawn_effect_part. The scene's mode is 1 when the owner's
   target is below y 0x6C00 (108 px, positions are 24.8 fixed point), otherwise 0. */
void obj_begin_effect(struct Obj *obj)
{
    struct Scene *scene;
    s32 mode;

    sprite_set_action((struct SpriteObj *)obj, 0x1E, 0, 0);
    obj->pose->flags.bits.mode = 1;
    obj->slot = 0;
    scene = obj->scene;
    mode = 0;
    if (obj->owner->entry->y > 0x6C00)
    {
        mode = 1;
    }
    scene->mode = mode;
    effect_spawn_at(0x2AE3, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, (struct Actor *)obj);
    obj->callback = obj_spawn_effect_part;
    set_slot_value(0xD5, -1);
}

/* Once obj's animation has finished (sprite flag 8): plays action 0x1F and spawns a linked piece
   (0x4036) at the start point for the scene's mode (gModeStartX/gModeStartY, and gUnk_08202218 for
   the height), shown with effect 0x2AED, which goes on in obj_start_anim1_timer. obj then waits in
   obj_stop_anim; sound 0xD5 is stopped and slot 0x118 set to -1. */
void obj_spawn_effect_part(struct Obj *obj)
{
    struct Obj *piece;
    u8 *sceneMode;

    if ((obj->pose->flags.byte & 8) != 0)
    {
        sprite_set_action((struct SpriteObj *)obj, 0x1F, 0, 0);
        obj->pose->flags.bits.mode = 1;
        piece = (struct Obj *)obj_spawn_linked((struct PoolObj *)obj, 0x4036, (struct PoolObj *)0);
        piece->y = piece->posX = gModeStartX[*(sceneMode = &obj->scene->mode)] << 8;
        piece->z = piece->posY = gModeStartY[*sceneMode] << 8;
        piece->dz = piece->posZ = gUnk_08202218[*sceneMode] << 8;
        piece->callback = obj_start_anim1_timer;
        effect_spawn_at(0x2AED, piece->posX / 0x100, piece->posY / 0x100, piece->posZ / 0x100, (struct Actor *)piece);
        obj->callback = obj_stop_anim;
        sound_stop_song(0xD5);
        set_slot_value(0x118, -1);
    }
}


/* Moves the object round the right half of an ellipse centred on (0x50, 0x6C) px, 0x18 wide and
 * 0x10 high per cosine unit: the angle in unk98 (from 0xC000 or 0x4000, set by obj_finish_motion)
 * turns by gSlotAngle[slot] each frame, down or up by the scene's mode. Once it leaves
 * 0x4000..0xC000 the object runs off the left edge (x -0x20) and is released when it gets there.
 * A finished one-shot animation releases it at once (stopping song 0x10C). */
void obj_circle_step(struct Obj *obj)
{
    s32 *angleIn;
    s32 *angleOut;
    s32 angle;
    s32 index;
    s32 cosv;
    s32 sinv;
    s32 cur;
    s32 next;
    s32 mask;

    if ((obj->pose->flags.byte & 6) == 2)
    {
        if ((obj->pose->flags.byte & 8) != 0)
        {
            obj_release((struct PoolObj *)obj);
            sound_stop_song(0x10C);
            return;
        }
    }
    angle = obj->unk98 + 0x8000;
    angleIn = &obj->unk98;
    if (angle < 0)
    {
        angle = obj->unk98 + 0x80FF;
    }
    index = angle >> 8;
    mask = 0xFF;
    cosv = gCosineTable[index & mask];
    obj->y = (cosv / 0x40) * 0x18 + 0x5000;
    sinv = gSineTable[index & mask];
    obj->z = (sinv / 0x40) * 0x10 + 0x6C00;
    angleOut = &obj->unk98;
    cur = *angleIn;
    if (obj->scene->mode != 0)
    {
        next = cur + gSlotAngle[obj->slot];
    }
    else
    {
        next = cur - gSlotAngle[obj->slot];
    }
    *angleOut = next;
    if ((u32)(*angleIn - 0x4000) > 0x8000)
    {
        place_targets((struct Actor *)obj, -0x20, obj->posY / 0x100, obj->posZ / 0x100, 0x100);
        set_motion_start((struct Actor *)obj, gSlotMotion[obj->slot]);
        obj->callback = obj_release_when_motion_done;
    }
}


/* Contact handler (cb60) of an object running off to the left: only the scene's main object
 * counts (1 for any other). Unless obj is left of scene->unk40, or posX is still left of dispX,
 * the object is knocked back: it moves to x 0x50 at gSlotMotion[slot] speed, flips the scene's
 * direction and then circles (obj_finish_motion). Each knock counts in slot; at unk9C it plays
 * action 3. Spawns effect 0x2AFB, plays sound 0x119. Returns -1 for the main object. */
u32 obj_partner_step(struct Obj *obj, struct Obj *other)
{
    if (other != other->scene->main)
    {
        return 1;
    }
    if (obj->posX < other->scene->pos40.x)
    {
        return -1;
    }
    if (obj->posX < obj->y)
    {
        return -1;
    }
    place_targets((struct Actor *)obj, 0x50, obj->posY / 0x100, obj->posZ / 0x100, 0x100);
    set_motion_start((struct Actor *)obj, gSlotMotion[obj->slot]);
    obj->scene->mode ^= 1;
    obj->callback = obj_finish_motion;
    ((u16 *)&obj->slot)[0] = ((u16 *)&obj->slot)[0] + 1; // one more knock
    if (obj->slot >= obj->unk9C)
    {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        obj->pose->flags.bits.mode = 1;
    }
    effect_spawn_at(0x2AFB, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, (struct Actor *)obj);
    set_slot_value(0x119, -1);
    return -1;
}

/* Callback of an object that is knocked off to the left (obj_partner_step): while its motion runs, step it. A
 * finished one-shot animation releases it and stops song 0x10C. When the motion is done, the object's circling
 * angle (unk98) starts at 0xC000, or 0x4000 when the scene runs the other way, and it switches to obj_circle_step. */
void obj_finish_motion(struct Obj *obj)
{
    u32 *angle;
    s32 sceneMode;
    u32 startAngle;

    if ((obj->pose->flags.byte & 6) == 2)
    {
        if ((obj->pose->flags.byte & 8) != 0)
        {
            obj_release((struct PoolObj *)obj);
            sound_stop_song(0x10C);
            return;
        }
    }
    if (step_motion((struct Actor *)obj) == 0)
    {
        angle = &obj->unk98;
        sceneMode = obj->scene->mode;
        startAngle = 0xC000;
        if (sceneMode != 0)
        {
            startAngle = 0x4000;
        }
        *angle = startAngle;
        obj->callback = obj_circle_step;
    }
}

/* Advances the object's motion. When the motion has finished, releases the object and stops song 0x10C. */
void obj_release_when_motion_done(struct Obj *obj)
{
    if (step_motion((struct Actor *)obj) == 0)
    {
        obj_release((struct PoolObj *)obj);
        sound_stop_song(0x10C);
    }
}

/* If the object's sprite has mode flag 8 set, plays action 1 and starts a 0x28-frame timer; when it runs
   out, obj_timer_show places the object. Does nothing otherwise. */
void obj_start_anim1_timer(struct Obj *obj)
{
    if (obj->pose->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 1, 0, 0);
        obj->step = 0x28;
        obj->callback = obj_timer_show;
    }
}

/* Last wait of an object whose animation has played out (see obj_spawn_effect_part): once the sprite
 * reports the animation finished (SPRITE_MODE_ANIM_DONE), stops the action and clears the callback. */
void obj_stop_anim(struct Obj *obj)
{
    if (obj->pose->flags.byte & SPRITE_MODE_ANIM_DONE)
    {
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->callback = NULL;
    }
}

/* Links obj to its partner when the partner is its scene's main object: plays the contact action, arms obj's
 * long timer and phase 1, points the scene's cb54 at obj_remove_target and stops two songs. Returns 0 when
 * linked, 1 when the partner is not the main object. */
u32 obj_link_to_partner(struct Obj *obj, struct Obj *partner)
{
    if (partner != partner->scene->main)
    {
        return 1;
    }
    set_slot_value(0x7D, -1);
    resolve_contact_action((struct PartnerObj *)partner, (struct PartnerObj *)obj, 0, 0, (s16)partner->scene->slot == -1 ? 0x8032012 : 0x8032013);
    obj->timerLong = 0x1B58;
    obj->phase = 1;
    obj->callback = NULL;
    obj->cb54 = NULL;
    obj->scene->cb54 = obj_remove_target;
    obj->scene->cb5C = NULL;
    obj->scene->mode = 1;
    sound_stop_song(0xD5);
    sound_stop_song(0x120);
    return 0;
}

/* Lets obj take the partner: if obj is idle, the partner's owner becomes obj and its callback is set. When the
 * world flag 0x80 is set, the partner's world entry gets the next level and its callback, and the flag is
 * cleared. Always returns -1. */
u32 obj_claim_partner(struct Obj *obj, struct Obj *partner)
{
    struct WorldEntry *entry;

    if (obj->phase != 0)
        return -1;
    partner->owner = (struct Owner *)obj;
    partner->callback = obj_place_target_b;
    obj->scene->mode = 1;
    if ((gWorld->flagsC.byte & 0x80) != 0)
    {
        entry = (struct WorldEntry *)((struct WorldView *)gWorld)->entries[(s16)partner->scene->slot + 2];
        entry->level7D = partner->level + 1;
        entry->cb54 = obj_place_target_a;
        gWorld->flagsC.byte = gWorld->flagsC.byte & 0x7F;
    }
    set_slot_value(0x85, -1);
    return -1;
}


void callback_noop_idle(struct Obj *obj);
void obj_remove_target(struct Obj *obj);
void obj_begin_effect(struct Obj *obj);
void obj_wait_then_callback(struct Obj *obj);
void obj_close_if_free(struct Obj *obj);
void obj_begin_when_free(struct Obj *obj);
void obj_reset_when_free(struct Obj *obj);
u32 obj_claim_partner(struct Obj *obj, struct Obj *partner);
u32 obj_link_to_partner(struct Obj *obj, struct Obj *partner);

void obj_release_when_motion_done(struct Obj *obj);

/* Starts an object's target placement at its scene's position (x, y, z in 0x100 units). The
 * sprite action is 0xC with flags 0x204D, or 0x2000 when the scene slot is unset (-1). Then
 * sets sprite unk20 to 0xF0, places the targets (x is 12 cells to the left), sets the step
 * with offset 0x50, and closes the object once it is free. */
void obj_place_target_a(struct Obj *obj)
{
    struct Scene *scene;
    s32 slot;
    s32 none;
    u32 flags;

    slot = *(s16 *)&obj->scene->slot;
    none = -1;
    flags = 0x204D;
    if (slot == none)
    {
        flags -= 0x4D;
    }
    sprite_set_action((struct SpriteObj *)obj, 0xC, flags, 0);
    obj->pose->animSpeed = 0xF0;
    scene = obj->scene;
    place_targets((struct Actor *)obj, scene->x / 0x100 - 0xC, scene->y / 0x100, scene->z / 0x100, 0x100);
    set_step_and_offsets((struct Actor *)obj, 0x800, 0x50);
    obj->callback = obj_close_if_free;
}

/* The same placement as obj_place_target_a, but the targets sit on the scene's position itself
 * (no x offset), and the object begins its next step once it is free (obj_begin_when_free). */
void obj_place_target_b(struct Obj *obj)
{
    struct Scene *scene;
    s32 slotId;
    s32 noSlot;
    u32 actionFlags;

    slotId = *(s16 *)&obj->scene->slot;
    noSlot = -1;
    actionFlags = 0x204D;
    if (slotId == noSlot)
    {
        actionFlags -= 0x4D;
    }
    sprite_set_action((struct SpriteObj *)obj, 0xC, actionFlags, 0);
    obj->pose->animSpeed = 0xF0;
    scene = obj->scene;
    place_targets((struct Actor *)obj, scene->x / 0x100, scene->y / 0x100, scene->z / 0x100, 0x100);
    set_step_and_offsets((struct Actor *)obj, 0x800, 0x50);
    obj->callback = obj_begin_when_free;
}

/* Takes the object linked behind obj (obj->chain->chain) out of play: its targets are set to where it
 * stands, its motion speed is 0x400, it plays action 7 and leaves the object list. obj's callback then
 * becomes obj_reset_when_free. */
void obj_remove_target(struct Obj *obj)
{
    struct Obj *link = obj->chain->chain;

    place_targets((struct Actor *)link, link->pixX, link->pixY, link->pixZ, 0x100);
    set_motion_start((struct Actor *)link, 0x400);
    sprite_set_action((struct SpriteObj *)link, 7, 0, 0);
    obj_list_remove((struct SpriteObj *)link);
    obj->callback = obj_reset_when_free;
}

/* Waits for the linked target (obj->chain->chain) to set bit 3 of its sprite mode. Then it starts action 6
 * on the target, sets the sprite's mode field to 1, and makes obj wait with obj_wait_then_callback. */
void obj_wait_target_anim6(struct Obj *obj)
{
    struct Obj *target = obj->chain->chain;

    if (target->pose->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)target, 6, 0, 0);
        target->pose->flags.bits.mode = 1;
        obj->callback = obj_wait_then_callback;
    }
}

/* Stops a linked object: its scene leaves link mode (0), and both its callbacks go idle. */
void link_state_clear_idle(struct Obj *obj)
{
    obj->scene->mode = 0;
    obj->cb50 = callback_noop_idle;
    obj->callback = callback_noop_idle;
}

/* Sends the object's chain end to the scene's target point: the chain end's partner callbacks are set,
 * it is placed at the scene entry's x/y/z plus an offset, given speed 0x400, and sound 0xD5 is played. */
void obj_move_to_scene_target(struct Obj *obj)
{
    struct Scene *scene;

    obj->callback = (void (*)(struct Obj *))obj_select_callback;
    obj = obj->chain->chain;
    scene = obj->owner->entry;
    obj_list_push_default((struct SpriteObj *)obj);
    obj->cb58 = (void (*)(struct Obj *))obj_claim_partner;
    obj->cb60 = (void (*)(struct Obj *))obj_link_to_partner;
    place_targets((struct Actor *)obj, scene->x / 0x100 + 0x1C, scene->y / 0x100 + 1, scene->z / 0x100 + 0x18, 0x100);
    set_motion_start((struct Actor *)obj, 0x400);
    set_slot_value(0xD5, -1);
}

/* Idle callback for an object that has nothing to update each frame. */
void callback_noop_idle(struct Obj *obj)
{
}

/* While both linked objects' scenes are idle (mode 0), each takes its pending
   cb50 as its callback and clears cb50. This object keeps stepping while either
   linked object still has a real callback; otherwise it releases the link. */
void world_links_idle_step(struct Obj *obj)
{
    struct Obj *linkedA;
    struct Obj *linkedB;

    linkedA = (struct Obj *)((u8 *)gWorld->slots[2] + 8);
    if (linkedA->scene->mode != 0)
    {
        return;
    }
    linkedB = (struct Obj *)((u8 *)gWorld->slots[3] + 8);
    if (linkedB->scene->mode != 0)
    {
        return;
    }
    linkedA->callback = linkedA->cb50;
    linkedB->callback = linkedB->cb50;
    linkedA->cb50 = NULL;
    linkedB->cb50 = NULL;
    obj->callback = (((linkedA->callback != NULL) && (linkedA->callback != callback_noop_idle)) ||
                     ((linkedB->callback != NULL) && (linkedB->callback != callback_noop_idle)))
                        ? world_links_idle_step
                        : (void (*)(struct Obj *))world_links_release;
}

/* Step: points the object's callback at obj_begin_effect, which starts its effect on the next update; returns 1 (step done). */
u32 sprite_state_step_c(struct Obj *obj)
{
    obj->callback = obj_begin_effect;
    return 1;
}

/* Hands the object over to the scene: if it is flagged (unk9C), it attaches to the owner of the entry
 * after its target's slot instead of its own owner; then the scene shows the object in mode 2. */
u32 obj_attach_to_scene(struct Obj *obj)
{
    struct Owner *owner;
    struct Scene *scene;

    if (obj->unk9C != 0)
    {
        owner = (struct Owner *)((u8 *)((struct WorldView *)gWorld)->entries[*(s16 *)&obj->owner->entry->slot + 2] + 8);
    }
    else
    {
        owner = obj->owner;
    }
    obj->owner = owner;
    obj->callback = callback_noop_idle;
    scene = (struct Scene *)gWorld->slots[0];
    scene->mode = 2;
    scene->entry = obj->owner;
    scene->copyA4 = obj->unk9C;
    scene->copyA8 = (s32)obj->unkA0;
    scene->copyAC = obj->velocity;
    scene->cb54 = (void (*)(struct Obj *))screen_helpers_obj_show_at;
    return 1;
}

/* Same hand-over as obj_attach_to_scene, but the scene shows the object in mode 1. */
u32 scene_attach_mode1(struct Obj *obj)
{
    struct Owner *owner;
    struct Scene *scene;

    if (obj->unk9C != 0)
    {
        owner = (struct Owner *)((u8 *)((struct WorldView *)gWorld)->entries[*(s16 *)&obj->owner->entry->slot + 2] + 8);
    }
    else
    {
        owner = obj->owner;
    }
    obj->owner = owner;
    obj->callback = callback_noop_idle;
    scene = (struct Scene *)gWorld->slots[0];
    scene->mode = 1;
    scene->entry = obj->owner;
    scene->copyA4 = obj->unk9C;
    scene->copyA8 = (s32)obj->unkA0;
    scene->copyAC = obj->velocity;
    scene->cb54 = (void (*)(struct Obj *))screen_helpers_obj_show_at;
    return 1;
}

/*
 * Attaches the object to the world's scene in mode 3. If the object has its
 * own offsets (unk9C set), the owner is the world entry for the target's slot
 * (+8); otherwise the object keeps its owner. The scene gets the owner and the
 * three copied values, and its cb54 callback becomes screen_helpers_obj_show_at.
 */
u32 scene_attach_mode3(struct Obj *obj)
{
    struct Owner *owner;
    struct Scene *scene;

    if (obj->unk9C != 0)
    {
        owner = (struct Owner *)((u8 *)((struct WorldView *)gWorld)->entries[*(s16 *)&obj->owner->entry->slot + 2] + 8);
    }
    else
    {
        owner = obj->owner;
    }
    obj->owner = owner;
    obj->callback = callback_noop_idle;
    scene = (struct Scene *)gWorld->slots[0];
    scene->mode = 3;
    scene->entry = obj->owner;
    scene->copyA4 = obj->unk9C;
    scene->copyA8 = (s32)obj->unkA0;
    scene->copyAC = obj->velocity;
    scene->cb54 = (void (*)(struct Obj *))screen_helpers_obj_show_at;
    return 1;
}

/* Counts down obj's show timer each frame. When it runs out, the object is placed at its scene position (its
 * posY/posZ in 1/256 units) with the motion of its slot, joins the default object list, takes over the step and
 * partner callbacks, and the slot value 0x10C is cleared to -1. */
void obj_timer_show(struct Obj *obj)
{
    u16 timer;
    s32 remaining;

    timer = obj->step;
    remaining = timer - 1;
    obj->step = remaining;
    if ((u16)remaining == 0)
    {
        place_targets((struct Actor *)obj, -0x20, obj->posY / 0x100, obj->posZ / 0x100, 0x100);
        set_motion_start((struct Actor *)obj, gSlotMotion[obj->slot]);
        obj_list_push_default((struct SpriteObj *)obj);
        obj->cb58 = (void (*)(struct Obj *))obj_step_path;
        obj->cb60 = (void (*)(struct Obj *))obj_partner_step;
        obj->callback = obj_release_when_motion_done;
        set_slot_value(0x10C, -1);
    }
}

/* Runs the object's motion. Once the motion is over, it closes the object: sets the world's 0x80 flag,
 * stops the sprite action, sets its sprite unk20 to 0x10 and drops the callback. */
void obj_close_if_free(struct Obj *obj)
{
    u8 busy = step_motion((struct Actor *)obj);

    if (busy == 0)
    {
        ((u8 *)gWorld)[0xC] |= 0x80;
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->pose->animSpeed = 0x10;
        obj->callback = NULL;
    }
}

/* Steps the object's motion. When step_motion returns 0, the object takes
 * obj_clear_when_unflagged as its callback and its owner's partner link is updated. If the
 * scene's unkF6 is 0, the owner's target gets obj_remove_target and mode 1. Finally the
 * owner's unkA8 is set to the step result (0). */
void obj_begin_when_free(struct Obj *obj)
{
    u32 done = step_motion((struct Actor *)obj);
    struct Owner *owner;

    if (done == 0)
    {
        owner = obj->owner;
        obj->callback = (void (*)(struct Obj *))obj_clear_when_unflagged;
        obj->pose->animSpeed = 0x10;
        partner_link_update((struct PartnerObj *)owner, (struct PartnerObj *)obj, 0xFF);
        if (obj->scene->unkF6 == 0)
        {
            owner->entry->cb54 = obj_remove_target;
            owner->entry->mode = 1;
        }
        owner->unkA8 = done;
    }
}

/* Steps the motion of the object's chained partner. Once that motion has finished, resets
 * the scene mode to 0 and parks both callbacks on callback_noop_idle. */
void obj_reset_when_free(struct Obj *obj)
{
    u8 moving = step_motion((struct Actor *)obj->chain->chain);

    if (moving == 0)
    {
        obj->scene->mode = moving;
        obj->cb50 = callback_noop_idle;
        obj->callback = callback_noop_idle;
    }
}

/* Counts down obj's wait (unkA0) while the linked target's sprite has bit 3 of its mode set. When the
 * wait runs out, obj's callback becomes obj_remove_target; until then it goes back to obj_begin_wait. */
void obj_wait_then_callback(struct Obj *obj)
{
    struct Obj *target = obj->chain->chain;

    if (target->pose->flags.byte & 8)
    {
        obj->unkA0 -= 1;
        obj->callback = ((s32)obj->unkA0 != 0) ? (void (*)(struct Obj *))obj_begin_wait : obj_remove_target;
    }
}

struct MenuTask
{
    u8 filler0[0x12];
    u8 flags12;
};

#define MENU_TASK_ANIM_DONE 0x08 // MenuTask.flags12: the current animation has finished

struct MenuTaskBits
{
    u8 filler0[0x12];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct MenuCursor
{
    u8 filler0[0x8];
    struct MenuTask *task;
    u8 filler0C[0x28 - 0x0C];
    struct MenuSub *sub;
    u8 filler2C[0x4];
    void *entry30;
};

struct MenuCell
{
    u8 filler0[0x8];
    struct MenuCursor cursor;
};

struct MenuIndex
{
    u8 filler0[0xEC];
    s16 index;
};

struct MenuScene
{
    u8 filler0[0x113];
    u8 mode113;
};

struct MenuLink
{
    u8 filler0[0x8];
    struct MenuCursor cursor;
    u8 filler3C[0x54 - 0x3C];
    s32 unk54;
};

struct MenuObj;

struct MenuObj
{
    u8 filler0[0x8 - 0x0];
    struct MenuTask *task;
    u8 fillerC[0x14 - 0xC];
    struct MenuObj *parent14;
    const void *vtable;
    u8 cursor1C;
    u8 state1D;
    u8 filler1E[0x20 - 0x1E];
    struct MenuObj *child20;
    void *child24;
    struct MenuScene *scene;
    struct MenuEntry *entry;
    struct MenuOwner *owner;
    u8 filler34[0x38 - 0x34];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    void (*callback)(struct MenuObj *);
    void (*cb50)(struct MenuObj *);
    u8 filler54[0x76 - 0x54];
    u8 flags76;
    u8 filler77[0x9C - 0x77];
    s32 unk9C;
    s32 unkA0;
    s32 unkA4;
    u8 fillerA8[0xAC - 0xA8];
    u16 timerAC;
    u16 stepAE;
};


/* Starts the hold: the owner's target plays action 4, the hold timer runs 0x20 frames (see
 * obj_timer_release_hold), and the hold sound 0x120 starts. */
void obj_begin_wait(struct MenuObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj->owner->target, 4, 0, 0);
    obj->timerAC = 0x20;
    obj->cb50 = (void (*)(struct MenuObj *))obj_timer_release_hold;
    obj->callback = (void (*)(struct MenuObj *))callback_noop_idle;
    set_slot_value(0x120, -1);
}

/* Runs while the owner's target moves. When the motion is done, the callback becomes
 * obj_place_from_entry if unk9C is set, else obj_end_wait. */
void obj_select_callback(struct MenuObj *obj)
{
    if (step_motion((struct Actor *)obj->owner->target) == 0) {
        obj->callback = (obj->unk9C != 0) ? obj_place_from_entry : obj_end_wait;
    }
}

/* Releases the menu's two link lists: plays the 0x1D action on the menu object,
 * marks its task as mode 1, releases every object still on each link's cursor
 * list (gWorld->link60, then link64), marks their tasks as mode 1, and sets the
 * menu's callback to obj_unlink_if_flagged. */
void world_links_release(struct MenuObj *obj)
{
    struct MenuCursor *cursor;

    sprite_set_action((struct SpriteObj *)obj, 0x1D, 0, 0);
    ((struct MenuTaskBits *)obj->task)->mode = 1;
    cursor = &((struct MenuLink *)gWorld->slots[2])->cursor;
    while (cursor->entry30 != NULL) {
        obj_release(cursor->entry30);
    }
    ((struct MenuTaskBits *)cursor->task)->mode = 1;
    cursor = &((struct MenuLink *)gWorld->slots[3])->cursor;
    while (cursor->entry30 != NULL) {
        obj_release(cursor->entry30);
    }
    ((struct MenuTaskBits *)cursor->task)->mode = 1;
    obj->callback = obj_unlink_if_flagged;
}

/* Shows a menu object: plays its action 0x1B, sets its task's mode to 1, spawns effect 0x2AAF at
 * the object's position and makes obj_setup_world_links its next callback. */
void screen_helpers_obj_show_at(struct MenuObj *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0x1B, 0, 0);
    ((struct MenuTaskBits *)obj->task)->mode = 1;
    effect_spawn_at(0x2AAF, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, (struct Actor *)obj);
    obj->callback = (void (*)(struct MenuObj *))obj_setup_world_links;
}

// One step of obj's path to partner: links it through partner_link_update (non-zero while that is
// busy, and returned as is). Each step counts stepAE; once it reaches unk9C the object plays
// action 3 and its task goes to mode 1, and it releases when idle. Spawns effect 0x2B03 at obj.
u32 obj_step_path(struct MenuObj *obj, u32 partner)
{
    u32 result = partner_link_update((struct PartnerObj *)obj, (struct PartnerObj *)partner, 0xFF);

    if (result != 0) {
        return result;
    }
    obj->stepAE++;
    if ((s16)obj->stepAE >= obj->unk9C) {
        sprite_set_action((struct SpriteObj *)obj, 3, 0, 0);
        ((struct MenuTaskBits *)obj->task)->mode = 1;
        obj->callback = screen_helpers_obj_release_when_idle;
    }
    effect_spawn_at(0x2B03, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, (void *)partner);
    return 0;
}

/* Releases this object once its motion is over (step_motion returns 0) or its task's animation has
 * finished (MENU_TASK_ANIM_DONE). Stops song 0x10C first. */
void screen_helpers_obj_release_when_idle(struct MenuObj *obj)
{
    if (step_motion((struct Actor *)obj) == 0 || (obj->task->flags12 & MENU_TASK_ANIM_DONE) != 0) {
        sound_stop_song(0x10C);
        obj_release((struct PoolObj *)obj);
    }
}

/* Callback that waits out the object's action: once none of its action bits (flags76 bits 3-5) are
 * set, it clears the callback and the scene's mode113 flag so the menu can go on. */
void obj_clear_when_unflagged(struct MenuObj *obj)
{
    if ((obj->flags76 & 0x38) == 0) {
        obj->callback = NULL;
        obj->entry->scene->mode113 = 0;
    }
}

/* Ends the object's wait: starts the wait state (obj_begin_wait), then clears the scene's mode113 flag so the menu can go on. */
void obj_end_wait(struct MenuObj *obj)
{
    obj_begin_wait(obj);
    obj->scene->mode113 = 0;
}

/* Menu selection is done: the menu's callback becomes obj_start_if_free, and the owner's target
 * object moves to the cell the scene index picks (cell index + 2). It is placed at that cell's
 * sub-record position, offset by (0x1C, 1, 0x18) in 0x100 units, at motion speed 0x200. */
void obj_place_from_entry(struct MenuObj *obj)
{
    struct MenuCursor *cursor;
    struct MenuSub *sub;

    obj->callback = obj_start_if_free;
    obj = obj->owner->target;
    cursor = &((struct MenuCell *)gWorld->fig[((struct MenuIndex *)obj->entry->scene)->index + 2])->cursor;
    obj->entry = (struct MenuEntry *)cursor;
    sub = cursor->sub;
    place_targets((struct Actor *)obj, sub->unkD8 / 0x100 + 0x1C, sub->unkDC / 0x100 + 1, sub->unkE0 / 0x100 + 0x18, 0x100);
    set_motion_start((struct Actor *)obj, 0x200);
}

/* Callback set by world_links_release: once the menu object's task has flags12 bit 3 set (the flag
 * screen_helpers_obj_release_when_idle also waits for), clears unk54 on both world links (gWorld->link60,
 * link64), stops the object's sprite action and drops the callback, so this runs only once. */
void obj_unlink_if_flagged(struct MenuObj *obj)
{
    if ((obj->task->flags12 & 8) != 0) {
        ((struct MenuLink *)gWorld->slots[2])->unk54 = 0;
        ((struct MenuLink *)gWorld->slots[3])->unk54 = 0;
        sprite_set_action((struct SpriteObj *)obj, -1, -1, 0);
        obj->callback = NULL;
    }
}

/* Callback set by obj_place_from_entry: waits while the owner's target is still moving. Once it has
 * stopped, stops song 0xD5 and moves on to obj_end_wait, running it at once. */
void obj_start_if_free(struct MenuObj *obj)
{
    if (step_motion((struct Actor *)obj->owner->target) == 0)
    {
        sound_stop_song(0xD5);
        obj->callback = obj_end_wait;
        obj->callback(obj);
    }
}
