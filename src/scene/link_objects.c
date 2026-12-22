/* World link objects that join scene objects to their partners, with their effects and hand-
 * over callbacks. */

#include "global.h"
#include "struct/draw_node.h"
#include "struct/sprite_node.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/sprite.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "scene/link_objects.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "globals.h"

extern const u32 gSlotMotion[];
extern const u16 gModeStartX[];
extern const u16 gModeStartY[];
extern const u16 gSceneStartHeights[];
extern const u32 gSlotAngle[];

/*
 * On the sprite's event flag (8): plays action 0x1C and hands this object's owner and parameters
 * (vars[0]..unkA4) to both world links (A and B, held by gWorld). Link B gets the world hero of the
 * owner's target slot + 2 instead when the scene mode is 3. Each link that is on the field (mode 2)
 * is set up, and moves to the scene's target if its scene-mode bit (A: bit 0, B: bit 1) is set.
 * Then idles in world_links_idle_step.
 */
void obj_setup_world_links(struct Actor *obj)
{
    struct Actor *link;
    struct Actor *owner;
    u32 zero;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x1C, 0, 0);
        link = &gWorld->slots[2]->body;
        link->part->enemyState = 0;
        zero = 0;
        link->owner = obj->owner;
        link->work.vars[0] = obj->work.vars[0];
        link->work.vars[1] = obj->work.vars[1];
        link->work.vars[2] = obj->work.vars[2];
        if (link->mode.bits.side == 2)
        {
            world_link_a_setup(link, obj->part->enemyState & 1);
        }
        link = &gWorld->slots[3]->body;
        link->part->enemyState = zero;
        owner = obj->owner;
        link->owner = owner;
        link->work.vars[0] = obj->work.vars[0];
        link->work.vars[1] = obj->work.vars[1];
        link->work.vars[2] = obj->work.vars[2];
        if (obj->part->enemyState == 3)
        {
            link->owner = &gWorld->fig[owner->part->id + 2]->body;
        }
        if (link->mode.bits.side == 2)
        {
            world_link_b_setup(link, (obj->part->enemyState >> 1) & 1);
        }
        obj->state = world_links_idle_step;
    }
}

/* Hold countdown started by obj_begin_wait: keeps the scene in mode 1 while the timer runs. When
 * it runs out, the held object (obj->child->child) drops one level below its owner, plays action 5
 * with effects 0x2ABF and 0x18CE, and can now be claimed (obj_claim_partner) or linked to a partner
 * (obj_link_to_partner); the hold sound 0x120 stops and obj waits for the release animation. */
void obj_timer_release_hold(struct Actor *obj)
{
    struct Actor *owner;
    u16 timer;

    obj->part->enemyState = 1;
    timer = obj->timer;
    if (obj->timer != 0)
    {
        obj->timer = timer - 1;
    }
    else
    {
        obj->state = obj_wait_target_anim6;
        obj = obj->child->child; /* from here on: the held object */
        owner = obj->owner;
        obj->drawDepth = owner->drawDepth - 1;
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        effect_spawn_at(0x2ABF, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        effect_from_table_obj(obj, 0x18CE);
        obj->handlers[0] = obj_claim_partner;
        obj->handlers[2] = obj_link_to_partner;
        sound_stop_song(0x120);
    }
}

/* Spreads the object's node chain evenly from its head (the position block at 0x0C) to the hold
 * object's position plus the head's offset (px, py, pz in 256ths), the nodes 1/4, 2/4, ... apart,
 * and sets the hold object's level to the object's level minus 12. */
void obj_spread_chain_to_hold(struct Actor *obj)
{
    struct SpriteNode *holdPos;
    struct Actor *hold;
    struct SpriteNode *node;
    s32 originX, originY, originZ;
    s32 deltaX, deltaY, deltaZ;
    s32 step;

    /* the position block of the object heads its node chain */
    node = ACTOR_NODE(obj);
    hold = obj->child;
    holdPos = ACTOR_NODE(hold);
    hold->drawDepth = obj->drawDepth - 12;
    originX = node->x;
    originY = node->y;
    originZ = node->z;
    deltaX = holdPos->x + node->vx * 0x100 - originX;
    deltaY = holdPos->y + node->vy * 0x100 - originY;
    deltaZ = holdPos->z + node->vz * 0x100 - originZ;
    node = node->next;
    step = 1;
    while (node != NULL)
    {
        node->x = (deltaX * step) / 4 + originX;
        node->y = (deltaY * step) / 4 + originY;
        node->z = (deltaZ * step) / 4 + originZ;
        node = node->next;
        step++;
    }
}

/* Sets up world link A: spawns its linked sprite (0x4031) offset to the left of obj, and a chain
 * object (0x4033) whose four sprite nodes are spread between it and the object obj held before.
 * With moveToTarget set, obj then moves to the scene's target; otherwise it idles. */
void world_link_a_setup(struct Actor *obj, u16 moveToTarget)
{
    struct Actor *link;
    struct Actor *chainObj;
    struct DrawNode *spriteNode;
    struct SpriteNode *tail;
    struct SpriteNode *node;
    s32 anim;
    s32 i;

    link = obj_spawn_linked(obj, 0x4031, NULL);
    anim = (obj->work.vars[0] != 0) ? 2 : 3;
    sprite_set_action(link, anim, 0, 0);
    link->vx = obj->baseX / 0x100 - 0x1C;
    link->vy = obj->baseY / 0x100 - 8;
    link->vz = obj->baseZ / 0x100 + 0x20;
    link->baseX = obj->baseX - 0x1400;
    link->posX = link->baseX;
    link->baseY = obj->baseY - 0x800;
    link->posY = link->baseY;
    link->baseZ = obj->baseZ + 0x2000;
    link->posZ = link->baseZ;
    link->drawDepth = obj->drawDepth - 1;
    link->state = NULL;
    link->flags78.bits.shadow = 3;
    chainObj = obj_spawn(obj->part, 0x4033, obj->baseX / 0x100 - 8, obj->baseY / 0x100 - 4,
                         obj->baseZ / 0x100 + 0x28, obj->sprite->oam.bits.flipX, 1);
    sprite_set_action(chainObj, 1, 0, 0);
    chainObj->flags.bits.noShadow = 1;
    chainObj->state = obj_spread_chain_to_hold;
    chainObj->child = obj->child;
    obj->child = chainObj;
    /* the position block of the chain object heads a list of four sprite nodes */
    tail = ACTOR_NODE(chainObj);
    tail->vx = 8;
    tail->vy = -2;
    tail->vz = 0;
    spriteNode = sprite_node_take();
    chainObj->node = spriteNode;
    spriteNode->sprite = chainObj->sprite;
    spriteNode->chain = &tail->next;
    for (i = 0; i < 4; i++)
    {
        node = sprite_node_alloc(chainObj->posX, chainObj->posY, chainObj->posZ);
        tail->next = node;
        tail = node;
    }
    tail->next = NULL;
    obj->part->enemyState = 1;
    if (moveToTarget != 0)
    {
        obj->state = obj_move_to_scene_target;
    }
    else
    {
        obj->state = link_state_clear_idle;
    }
}

/* Sets up world link B, the mirror of world_link_a_setup: spawns its linked sprite (0x4032) offset
 * to the right of obj, and a chain object (0x4033) whose four sprite nodes are spread between it
 * and the object obj held before. With moveToTarget set, obj then moves to the scene's target;
 * otherwise it idles. */
void world_link_b_setup(struct Actor *obj, u16 moveToTarget)
{
    struct Actor *link;
    struct Actor *chainObj;
    struct DrawNode *spriteNode;
    struct SpriteNode *tail;
    struct SpriteNode *node;
    s32 anim;
    s32 i;

    link = obj_spawn_linked(obj, 0x4032, NULL);
    anim = (obj->work.vars[0] != 0) ? 2 : 3;
    sprite_set_action(link, anim, 0, 0);
    link->vx = obj->baseX / 0x100 + 0x20;
    link->vy = obj->baseY / 0x100 + 8;
    link->vz = obj->baseZ / 0x100 + 0x20;
    link->baseX = obj->baseX + 0x1800;
    link->posX = link->baseX;
    link->baseY = obj->baseY + 0x800;
    link->posY = link->baseY;
    link->baseZ = obj->baseZ + 0x2000;
    link->posZ = link->baseZ;
    link->drawDepth = obj->drawDepth - 1;
    link->state = NULL;
    link->flags78.bits.shadow = 3;
    chainObj = obj_spawn(obj->part, 0x4033, obj->baseX / 0x100 + 8, obj->baseY / 0x100 + 4,
                         obj->baseZ / 0x100 + 0x28, obj->sprite->oam.bits.flipX, 1);
    sprite_set_action(chainObj, 1, 0, 0);
    chainObj->flags.bits.noShadow = 1;
    chainObj->state = obj_spread_chain_to_hold;
    chainObj->child = obj->child;
    obj->child = chainObj;
    /* the position block of the chain object heads a list of four sprite nodes */
    tail = ACTOR_NODE(chainObj);
    tail->vx = 8;
    tail->vy = -2;
    tail->vz = 0;
    spriteNode = sprite_node_take();
    chainObj->node = spriteNode;
    spriteNode->sprite = chainObj->sprite;
    spriteNode->chain = &tail->next;
    for (i = 0; i < 4; i++)
    {
        node = sprite_node_alloc(chainObj->posX, chainObj->posY, chainObj->posZ);
        tail->next = node;
        tail = node;
    }
    tail->next = NULL;
    obj->part->enemyState = 1;
    if (moveToTarget != 0)
    {
        obj->state = obj_move_to_scene_target;
    }
    else
    {
        obj->state = link_state_clear_idle;
    }
}

/* Starts the object's effect: sets its sprite to action 0x1E in mode 1, spawns effect 0x2AE3 at its
   position, and points its callback at obj_spawn_effect_part. The scene's mode is 1 when the owner's
   target is below y 0x6C00 (108 px, positions are 24.8 fixed point), otherwise 0. */
void obj_begin_effect(struct Actor *obj)
{
    struct ActorPart *scene;
    s32 mode;

    sprite_set_action(obj, 0x1E, 0, 0);
    obj->sprite->flags.bits.mode = 1;
    obj->u.dx = 0;
    scene = obj->part;
    mode = 0;
    if (obj->owner->part->homeY > 0x6C00)
    {
        mode = 1;
    }
    scene->enemyState = mode;
    effect_spawn_at(0x2AE3, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj->state = obj_spawn_effect_part;
    set_slot_value(0xD5, -1);
}

/* Once obj's animation has finished (sprite flag 8): plays action 0x1F and spawns a linked piece
   (0x4036) at the start point for the scene's mode (gModeStartX/gModeStartY, and gSceneStartHeights for
   the height), shown with effect 0x2AED, which goes on in obj_start_anim1_timer. obj then waits in
   obj_stop_anim; sound 0xD5 is stopped and slot 0x118 set to -1. */
void obj_spawn_effect_part(struct Actor *obj)
{
    struct Actor *piece;
    u8 *sceneMode;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x1F, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        piece = obj_spawn_linked(obj, 0x4036, NULL);
        piece->posX = piece->baseX = gModeStartX[*(sceneMode = &obj->part->enemyState)] << 8;
        piece->posY = piece->baseY = gModeStartY[*sceneMode] << 8;
        piece->posZ = piece->baseZ = gSceneStartHeights[*sceneMode] << 8;
        piece->state = obj_start_anim1_timer;
        effect_spawn_at(0x2AED, piece->baseX / 0x100, piece->baseY / 0x100, piece->baseZ / 0x100, piece);
        obj->state = obj_stop_anim;
        sound_stop_song(0xD5);
        set_slot_value(0x118, -1);
    }
}

/* Moves the object round the right half of an ellipse centred on (0x50, 0x6C) px, 0x18 wide and
 * 0x10 high per cosine unit: the angle in ground (from 0xC000 or 0x4000, set by obj_finish_motion)
 * turns by gSlotAngle[slot] each frame, down or up by the scene's mode. Once it leaves
 * 0x4000..0xC000 the object runs off the left edge (x -0x20) and is released when it gets there.
 * A finished one-shot animation releases it at once (stopping song 0x10C). */
void obj_circle_step(struct Actor *obj)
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

    if (obj->sprite->flags.bits.mode == 1)
    {
        if (obj->sprite->flags.bits.animDone)
        {
            obj_release(obj);
            sound_stop_song(0x10C);
            return;
        }
    }
    angle = obj->ground + 0x8000;
    angleIn = &obj->ground;
    if (angle < 0)
    {
        angle = obj->ground + 0x80FF;
    }
    index = angle >> 8;
    mask = 0xFF;
    cosv = gCosineTable[index & mask];
    obj->posX = (cosv / 0x40) * 0x18 + 0x5000;
    sinv = gSineTable[index & mask];
    obj->posY = (sinv / 0x40) * 0x10 + 0x6C00;
    angleOut = &obj->ground;
    cur = *angleIn;
    if (obj->part->enemyState != 0)
    {
        next = cur + gSlotAngle[obj->u.dx];
    }
    else
    {
        next = cur - gSlotAngle[obj->u.dx];
    }
    *angleOut = next;
    if ((u32)(*angleIn - 0x4000) > 0x8000)
    {
        place_targets(obj, -0x20, obj->baseY / 0x100, obj->baseZ / 0x100, 0x100);
        set_motion_start(obj, gSlotMotion[obj->u.dx]);
        obj->state = obj_release_when_motion_done;
    }
}

/* Contact handler (cb60) of an object running off to the left: only the scene's main object
 * counts (1 for any other). Unless obj is left of the part's baseX, or posX is still left of dispX,
 * the object is knocked back: it moves to x 0x50 at gSlotMotion[slot] speed, flips the scene's
 * direction and then circles (obj_finish_motion). Each knock counts in slot; at vars[0] it plays
 * action 3. Spawns effect 0x2AFB, plays sound 0x119. Returns -1 for the main object. */
u32 obj_partner_step(struct Actor *obj, struct Actor *other)
{
    if (other != other->part->body.child)
    {
        return 1;
    }
    if (obj->baseX < other->part->body.baseX)
    {
        return -1;
    }
    if (obj->baseX < obj->posX)
    {
        return -1;
    }
    place_targets(obj, 0x50, obj->baseY / 0x100, obj->baseZ / 0x100, 0x100);
    set_motion_start(obj, gSlotMotion[obj->u.dx]);
    obj->part->enemyState ^= 1;
    obj->state = obj_finish_motion;
    (&obj->u.dx)[0] = (&obj->u.dx)[0] + 1; // one more knock
    if (obj->u.dx >= obj->work.vars[0])
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->sprite->flags.bits.mode = 1;
    }
    effect_spawn_at(0x2AFB, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    set_slot_value(0x119, -1);
    return -1;
}

/* Callback of an object that is knocked off to the left (obj_partner_step): while its motion runs, step it. A
 * finished one-shot animation releases it and stops song 0x10C. When the motion is done, the object's circling
 * angle (ground) starts at 0xC000, or 0x4000 when the scene runs the other way, and it switches to obj_circle_step. */
void obj_finish_motion(struct Actor *obj)
{
    u32 *angle;
    s32 sceneMode;
    u32 startAngle;

    if (obj->sprite->flags.bits.mode == 1)
    {
        if (obj->sprite->flags.bits.animDone)
        {
            obj_release(obj);
            sound_stop_song(0x10C);
            return;
        }
    }
    if (step_motion(obj) == 0)
    {
        angle = &obj->ground;
        sceneMode = obj->part->enemyState;
        startAngle = 0xC000;
        if (sceneMode != 0)
        {
            startAngle = 0x4000;
        }
        *angle = startAngle;
        obj->state = obj_circle_step;
    }
}

/* Advances the object's motion. When the motion has finished, releases the object and stops song 0x10C. */
void obj_release_when_motion_done(struct Actor *obj)
{
    if (step_motion(obj) == 0)
    {
        obj_release(obj);
        sound_stop_song(0x10C);
    }
}

/* If the object's sprite has mode flag 8 set, plays action 1 and starts a 0x28-frame timer; when it runs
   out, obj_timer_show places the object. Does nothing otherwise. */
void obj_start_anim1_timer(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 1, 0, 0);
        obj->timer = 0x28;
        obj->state = obj_timer_show;
    }
}

/* Last wait of an object whose animation has played out (see obj_spawn_effect_part): once the sprite
 * reports the animation finished (SPRITE_MODE_ANIM_DONE), stops the action and clears the callback. */
void obj_stop_anim(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}

/* Links obj to its partner when the partner is its scene's main object: plays the contact action, arms obj's
 * long timer and phase 1, points the scene's state at obj_remove_target and stops two songs. Returns 0 when
 * linked, 1 when the partner is not the main object. */
u32 obj_link_to_partner(struct Actor *obj, struct Actor *partner)
{
    if (partner != partner->part->body.child)
    {
        return 1;
    }
    set_slot_value(0x7D, -1);
    resolve_contact_action(partner, obj, 0, 0, partner->part->id == -1 ? 0x8032012 : 0x8032013);
    obj->jumpInit = 0x1B58;
    obj->work.vars[3] = 1;
    obj->state = NULL;
    obj->handler54 = NULL;
    obj->part->body.state = obj_remove_target;
    obj->part->body.handler54 = NULL;
    obj->part->enemyState = 1;
    sound_stop_song(0xD5);
    sound_stop_song(0x120);
    return 0;
}

/* Lets obj take the partner: if obj is idle, the partner's owner becomes obj and its callback is set. When the
 * world flag 0x80 is set, the partner's world entry gets the next level and its callback, and the flag is
 * cleared. Always returns -1. */
u32 obj_claim_partner(struct Actor *obj, struct Actor *partner)
{
    struct ActorPart *entry;

    if (obj->work.vars[3] != 0)
        return -1;
    partner->owner = obj;
    partner->state = obj_place_target_b;
    obj->part->enemyState = 1;
    if (gWorld->flagsC.bits.carrying)
    {
        entry = gWorld->fig[partner->part->id + 2];
        entry->body.drawDepth = partner->drawDepth + 1;
        entry->body.state = obj_place_target_a;
        gWorld->flagsC.bits.carrying = 0;
    }
    set_slot_value(0x85, -1);
    return -1;
}

/* Starts an object's target placement at its scene's position (x, y, z in 0x100 units). The
 * sprite action is 0xC with flags 0x204D, or 0x2000 when the scene slot is unset (-1). Then
 * sets animation speed to 0xF0, places the targets (x is 12 cells to the left), sets the step
 * with offset 0x50, and closes the object once it is free. */
void obj_place_target_a(struct Actor *obj)
{
    struct ActorPart *scene;
    s32 slot;
    s32 none;
    u32 flags;

    slot = obj->part->id;
    none = -1;
    flags = 0x204D;
    if (slot == none)
    {
        flags -= 0x4D;
    }
    sprite_set_action(obj, 0xC, flags, 0);
    obj->sprite->animSpeed = 0xF0;
    scene = obj->part;
    place_targets(obj, scene->homeX / 0x100 - 0xC, scene->homeY / 0x100, scene->homeZ / 0x100, 0x100);
    set_step_and_offsets(obj, 0x800, 0x50);
    obj->state = obj_close_if_free;
}

/* The same placement as obj_place_target_a, but the targets sit on the scene's position itself
 * (no x offset), and the object begins its next step once it is free (obj_begin_when_free). */
void obj_place_target_b(struct Actor *obj)
{
    struct ActorPart *scene;
    s32 slotId;
    s32 noSlot;
    u32 actionFlags;

    slotId = obj->part->id;
    noSlot = -1;
    actionFlags = 0x204D;
    if (slotId == noSlot)
    {
        actionFlags -= 0x4D;
    }
    sprite_set_action(obj, 0xC, actionFlags, 0);
    obj->sprite->animSpeed = 0xF0;
    scene = obj->part;
    place_targets(obj, scene->homeX / 0x100, scene->homeY / 0x100, scene->homeZ / 0x100, 0x100);
    set_step_and_offsets(obj, 0x800, 0x50);
    obj->state = obj_begin_when_free;
}

/* Takes the object linked behind obj (obj->child->child) out of play: its targets are set to where it
 * stands, its motion speed is 0x400, it plays action 7 and leaves the object list. obj's callback then
 * becomes obj_reset_when_free. */
void obj_remove_target(struct Actor *obj)
{
    struct Actor *link = obj->child->child;

    place_targets(link, link->vx, link->vy, link->vz, 0x100);
    set_motion_start(link, 0x400);
    sprite_set_action(link, 7, 0, 0);
    obj_list_remove(link);
    obj->state = obj_reset_when_free;
}

/* Waits for the linked target (obj->child->child) to set bit 3 of its sprite mode. Then it starts action 6
 * on the target, sets the sprite's mode field to 1, and makes obj wait with obj_wait_then_callback. */
void obj_wait_target_anim6(struct Actor *obj)
{
    struct Actor *target = obj->child->child;

    if (target->sprite->flags.bits.animDone)
    {
        sprite_set_action(target, 6, 0, 0);
        target->sprite->flags.bits.mode = 1;
        obj->state = obj_wait_then_callback;
    }
}

/* Stops a linked object: its scene leaves link mode (0), and both its callbacks go idle. */
void link_state_clear_idle(struct Actor *obj)
{
    obj->part->enemyState = 0;
    obj->savedState = callback_noop_idle;
    obj->state = callback_noop_idle;
}

/* Sends the object's chain end to the scene's target point: the chain end's partner callbacks are set,
 * it is placed at the scene entry's x/y/z plus an offset, given speed 0x400, and sound 0xD5 is played. */
void obj_move_to_scene_target(struct Actor *obj)
{
    struct ActorPart *scene;

    obj->state = obj_select_callback;
    obj = obj->child->child;
    scene = obj->owner->part;
    obj_list_push_default(obj);
    obj->handlers[0] = obj_claim_partner;
    obj->handlers[2] = obj_link_to_partner;
    place_targets(obj, scene->homeX / 0x100 + 0x1C, scene->homeY / 0x100 + 1, scene->homeZ / 0x100 + 0x18,
                  0x100);
    set_motion_start(obj, 0x400);
    set_slot_value(0xD5, -1);
}

/* Idle callback for an object that has nothing to update each frame. */
void callback_noop_idle(struct Actor *obj)
{
}

/* While both linked objects' scenes are idle (mode 0), each takes its pending
   savedState as its callback and clears savedState. This object keeps stepping while either
   linked object still has a real callback; otherwise it releases the link. */
void world_links_idle_step(struct Actor *obj)
{
    struct Actor *linkedA;
    struct Actor *linkedB;

    linkedA = &gWorld->slots[2]->body;
    if (linkedA->part->enemyState != 0)
    {
        return;
    }
    linkedB = &gWorld->slots[3]->body;
    if (linkedB->part->enemyState != 0)
    {
        return;
    }
    linkedA->state = linkedA->savedState;
    linkedB->state = linkedB->savedState;
    linkedA->savedState = NULL;
    linkedB->savedState = NULL;
    obj->state = (((linkedA->state != NULL) && (linkedA->state != callback_noop_idle)) ||
                  ((linkedB->state != NULL) && (linkedB->state != callback_noop_idle)))
                     ? world_links_idle_step
                     : world_links_release;
}

/* Step: points the object's callback at obj_begin_effect, which starts its effect on the next update;
 * returns 1 (step done). */
u32 sprite_state_step_c(struct Actor *obj)
{
    obj->state = obj_begin_effect;
    return 1;
}

/* Hands the object over to the scene: if it is flagged (vars[0]), it attaches to the owner of the entry
 * after its target's slot instead of its own owner; then the scene shows the object in mode 2. */
u32 obj_attach_to_scene(struct Actor *obj)
{
    struct Actor *owner;
    struct ActorPart *scene;

    if (obj->work.vars[0] != 0)
    {
        owner = &gWorld->fig[obj->owner->part->id + 2]->body;
    }
    else
    {
        owner = obj->owner;
    }
    obj->owner = owner;
    obj->state = callback_noop_idle;
    scene = gWorld->slots[0];
    scene->enemyState = 2;
    scene->body.owner = obj->owner;
    scene->body.work.vars[0] = obj->work.vars[0];
    scene->body.work.vars[1] = obj->work.vars[1];
    scene->body.work.vars[2] = obj->work.vars[2];
    scene->body.state = screen_helpers_obj_show_at;
    return 1;
}

/* Same hand-over as obj_attach_to_scene, but the scene shows the object in mode 1. */
u32 scene_attach_mode1(struct Actor *obj)
{
    struct Actor *owner;
    struct ActorPart *scene;

    if (obj->work.vars[0] != 0)
    {
        owner = &gWorld->fig[obj->owner->part->id + 2]->body;
    }
    else
    {
        owner = obj->owner;
    }
    obj->owner = owner;
    obj->state = callback_noop_idle;
    scene = gWorld->slots[0];
    scene->enemyState = 1;
    scene->body.owner = obj->owner;
    scene->body.work.vars[0] = obj->work.vars[0];
    scene->body.work.vars[1] = obj->work.vars[1];
    scene->body.work.vars[2] = obj->work.vars[2];
    scene->body.state = screen_helpers_obj_show_at;
    return 1;
}

/*
 * Attaches the object to the world's scene in mode 3. If the object has its
 * own offsets (vars[0] set), the owner is the world entry for the target's slot
 * (+8); otherwise the object keeps its owner. The scene gets the owner and the
 * three copied values, and its state callback becomes screen_helpers_obj_show_at.
 */
u32 scene_attach_mode3(struct Actor *obj)
{
    struct Actor *owner;
    struct ActorPart *scene;

    if (obj->work.vars[0] != 0)
    {
        owner = &gWorld->fig[obj->owner->part->id + 2]->body;
    }
    else
    {
        owner = obj->owner;
    }
    obj->owner = owner;
    obj->state = callback_noop_idle;
    scene = gWorld->slots[0];
    scene->enemyState = 3;
    scene->body.owner = obj->owner;
    scene->body.work.vars[0] = obj->work.vars[0];
    scene->body.work.vars[1] = obj->work.vars[1];
    scene->body.work.vars[2] = obj->work.vars[2];
    scene->body.state = screen_helpers_obj_show_at;
    return 1;
}

/* Counts down obj's show timer each frame. When it runs out, the object is placed at its scene position (its
 * posY/posZ in 1/256 units) with the motion of its slot, joins the default object list, takes over the step and
 * partner callbacks, and the slot value 0x10C is cleared to -1. */
void obj_timer_show(struct Actor *obj)
{
    u16 timer;
    s32 remaining;

    timer = obj->timer;
    remaining = timer - 1;
    obj->timer = remaining;
    if ((u16)remaining == 0)
    {
        place_targets(obj, -0x20, obj->baseY / 0x100, obj->baseZ / 0x100, 0x100);
        set_motion_start(obj, gSlotMotion[obj->u.dx]);
        obj_list_push_default(obj);
        obj->handlers[0] = obj_step_path;
        obj->handlers[2] = obj_partner_step;
        obj->state = obj_release_when_motion_done;
        set_slot_value(0x10C, -1);
    }
}

/* Runs the object's motion. Once the motion is over, it closes the object: sets the world's 0x80 flag,
 * stops the sprite action, sets its animation speed to 0x10 and drops the callback. */
void obj_close_if_free(struct Actor *obj)
{
    u8 busy = step_motion(obj);

    if (busy == 0)
    {
        gWorld->flagsC.bits.carrying = 1;
        sprite_set_action(obj, -1, -1, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = NULL;
    }
}

/* Steps the object's motion. When step_motion returns 0, the object takes
 * obj_clear_when_unflagged as its callback and its owner's partner link is updated. If the
 * scene's hp is 0, the owner's target gets obj_remove_target and mode 1. Finally the
 * owner's vars[3] is set to the step result (0). */
void obj_begin_when_free(struct Actor *obj)
{
    u32 done = step_motion(obj);
    struct Actor *owner;

    if (done == 0)
    {
        owner = obj->owner;
        obj->state = obj_clear_when_unflagged;
        obj->sprite->animSpeed = 0x10;
        partner_link_update(owner, obj, 0xFF);
        if (obj->part->hp == 0)
        {
            owner->part->body.state = obj_remove_target;
            owner->part->enemyState = 1;
        }
        owner->work.vars[3] = done;
    }
}

/* Steps the motion of the object's chained partner. Once that motion has finished, resets
 * the scene mode to 0 and parks both callbacks on callback_noop_idle. */
void obj_reset_when_free(struct Actor *obj)
{
    u8 moving = step_motion(obj->child->child);

    if (moving == 0)
    {
        obj->part->enemyState = moving;
        obj->savedState = callback_noop_idle;
        obj->state = callback_noop_idle;
    }
}

/* Counts down obj's wait (vars[1]) while the linked target's sprite has bit 3 of its mode set. When the
 * wait runs out, obj's callback becomes obj_remove_target; until then it goes back to obj_begin_wait. */
void obj_wait_then_callback(struct Actor *obj)
{
    struct Actor *target = obj->child->child;

    if (target->sprite->flags.bits.animDone)
    {
        obj->work.vars[1] -= 1;
        obj->state = (obj->work.vars[1] != 0) ? obj_begin_wait : obj_remove_target;
    }
}

/* Starts the hold: the owner's target plays action 4, the hold timer runs 0x20 frames (see
 * obj_timer_release_hold), and the hold sound 0x120 starts. */
void obj_begin_wait(struct Actor *obj)
{
    sprite_set_action(obj->child->child, 4, 0, 0);
    obj->timer = 0x20;
    obj->savedState = obj_timer_release_hold;
    obj->state = callback_noop_idle;
    set_slot_value(0x120, -1);
}

/* Runs while the owner's target moves. When the motion is done, the callback becomes
 * obj_place_from_entry if vars[0] is set, else obj_end_wait. */
void obj_select_callback(struct Actor *obj)
{
    if (step_motion(obj->child->child) == 0)
    {
        obj->state = (obj->work.vars[0] != 0) ? obj_place_from_entry : obj_end_wait;
    }
}

/* Releases the menu's two link lists: plays the 0x1D action on the menu object,
 * marks its task as mode 1, releases every object still on each link's cursor
 * list (gWorld->slots[2], then slots[3]), marks their tasks as mode 1, and sets the
 * menu's callback to obj_unlink_if_flagged. */
void world_links_release(struct Actor *obj)
{
    struct Actor *cursor;

    sprite_set_action(obj, 0x1D, 0, 0);
    obj->sprite->flags.bits.mode = 1;
    cursor = &gWorld->slots[2]->body;
    while (cursor->child != NULL)
    {
        obj_release(cursor->child);
    }
    cursor->sprite->flags.bits.mode = 1;
    cursor = &gWorld->slots[3]->body;
    while (cursor->child != NULL)
    {
        obj_release(cursor->child);
    }
    cursor->sprite->flags.bits.mode = 1;
    obj->state = obj_unlink_if_flagged;
}

/* Shows a menu object: plays its action 0x1B, sets its task's mode to 1, spawns effect 0x2AAF at
 * the object's position and makes obj_setup_world_links its next callback. */
void screen_helpers_obj_show_at(struct Actor *obj)
{
    sprite_set_action(obj, 0x1B, 0, 0);
    obj->sprite->flags.bits.mode = 1;
    effect_spawn_at(0x2AAF, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
    obj->state = obj_setup_world_links;
}

// One step of obj's path to partner: links it through partner_link_update (non-zero while that is
// busy, and returned as is). Each step counts u.dx; once it reaches vars[0] the object plays
// action 3 and its task goes to mode 1, and it releases when idle. Spawns effect 0x2B03 at obj.
u32 obj_step_path(struct Actor *obj, struct Actor *partner)
{
    u32 result = partner_link_update(obj, partner, 0xFF);

    if (result != 0)
    {
        return result;
    }
    obj->u.dx++;
    if (obj->u.dx >= obj->work.vars[0])
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->sprite->flags.bits.mode = 1;
        obj->state = screen_helpers_obj_release_when_idle;
    }
    effect_spawn_at(0x2B03, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, partner);
    return 0;
}

/* Releases this object once its motion is over (step_motion returns 0) or its task's animation has
 * finished (SPRITE_ANIM_DONE). Stops song 0x10C first. */
void screen_helpers_obj_release_when_idle(struct Actor *obj)
{
    if (step_motion(obj) == 0 || obj->sprite->flags.bits.animDone)
    {
        sound_stop_song(0x10C);
        obj_release(obj);
    }
}

/* Callback that waits out the object's action: once none of its action bits (flags76 bits 3-5) are
 * set, it clears the callback and the scene's mode113 flag so the menu can go on. */
void obj_clear_when_unflagged(struct Actor *obj)
{
    if (!obj->mode.bits.hold)
    {
        obj->state = NULL;
        obj->owner->part->enemyState = 0;
    }
}

/* Ends the object's wait: starts the wait state (obj_begin_wait), then clears the scene's mode113 flag so
 * the menu can go on. */
void obj_end_wait(struct Actor *obj)
{
    obj_begin_wait(obj);
    obj->part->enemyState = 0;
}

/* Menu selection is done: the menu's callback becomes obj_start_if_free, and the owner's target
 * object moves to the cell the scene index picks (cell index + 2). It is placed at that cell's
 * sub-record position, offset by (0x1C, 1, 0x18) in 0x100 units, at motion speed 0x200. */
void obj_place_from_entry(struct Actor *obj)
{
    struct Actor *cursor;
    struct ActorPart *part;

    obj->state = obj_start_if_free;
    obj = obj->child->child;
    cursor = &gWorld->fig[obj->owner->part->id + 2]->body;
    obj->owner = cursor;
    part = cursor->part;
    place_targets(obj, part->homeX / 0x100 + 0x1C, part->homeY / 0x100 + 1, part->homeZ / 0x100 + 0x18,
                  0x100);
    set_motion_start(obj, 0x200);
}

/* Callback set by world_links_release: once the menu object's task has flags12 bit 3 set (the flag
 * screen_helpers_obj_release_when_idle also waits for), clears the states on both world links (gWorld->slots[2],
 * slots[3]), stops the object's sprite action and drops the callback, so this runs only once. */
void obj_unlink_if_flagged(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        gWorld->slots[2]->body.state = NULL;
        gWorld->slots[3]->body.state = NULL;
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}

/* Callback set by obj_place_from_entry: waits while the owner's target is still moving. Once it has
 * stopped, stops song 0xD5 and moves on to obj_end_wait, running it at once. */
void obj_start_if_free(struct Actor *obj)
{
    if (step_motion(obj->child->child) == 0)
    {
        sound_stop_song(0xD5);
        obj->state = obj_end_wait;
        obj->state(obj);
    }
}
