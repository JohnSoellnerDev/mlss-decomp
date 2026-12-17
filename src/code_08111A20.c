#include "global.h"
#include "ram_routines.h"
#include "action_obj.h"
#include "struct/angle_step.h"
#include "battle/action_part_states.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "scene/scene_obj_states.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"

/* sprite id an ActionRecord shows: unk16 | (low nibble of unk1E) << 12, plus 0x1000 */
#define RECORD_SPRITE_ID(rec) ((rec)->unk16 | ((((u32)(rec)->unk1E << 28) >> 16) + 0x1000))
#define SPRITE_FLYER 0x4136       /* the object thrown in timed_effect_then_step */
#define SPRITE_FLYER_TRAIL 0x4137 /* the afterimages it leaves */
#define FLYER_TRAIL_INTERVAL 3    /* frames between afterimages */

extern const struct AngleStep gAngleStepTable[];
extern const u16 gWaveSlotTable[];

/* Once the current animation ends: plays animation 5 or 8 (by the owner's part kind), spawns the
 * companion object 0x40A7/0x40A8 next to obj, and object 0x40A9 with a chain of 5 layout nodes
 * that obj_layout_node_chain spreads out each frame. */
void obj_spawn_part_chain(struct ActionObj *obj)
{
    struct ActionObj *companion;
    struct ActionObj *chainObj;
    struct SpriteTake *take;
    struct LayoutNode *tail;
    struct LayoutNode *node;
    s32 i;

    if (obj->record->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)obj, (-obj->owner->part->kind != 1) ? 8 : 5, 0, 0);
        ((struct ActionFlagBits *)&obj->record->flags)->mode = 1;
        companion = (struct ActionObj *)obj_spawn_linked((struct PoolObj *)obj, (-obj->owner->part->kind != 1) ? 0x40A8 : 0x40A7, (struct PoolObj *)0);
        companion->posX = companion->baseX = obj->baseX - 0x1B00;
        companion->posY = companion->baseY = obj->baseY + 0x200;
        companion->posZ = companion->baseZ = obj->baseZ + 0xF00;
        companion->timer = obj->timer - 1;
        companion->state = obj_place_at_owner_target;
        ((struct Bits78 *)&companion->filler78)->hi3 = 1;
        chainObj = (struct ActionObj *)obj_spawn((struct PoolObj *)obj->part, 0x40A9, obj->baseX / 0x100 - 0xE, obj->baseY / 0x100 - 1,
                             obj->baseZ / 0x100 + 0x10, ((u32)obj->record->unk11 << 25) >> 31, 1);
        companion->child = chainObj;
        sprite_set_action((struct SpriteObj *)chainObj, 0, 0, 0);
        chainObj->state = obj_layout_node_chain;
        ((struct Bits78 *)&chainObj->filler78)->hi3 = 0;
        /* obj->chain is the list head: treat its address as a node whose next is the head */
        tail = (struct LayoutNode *)&chainObj->chain;
        take = (struct SpriteTake *)sprite_node_take();
        chainObj->take = take;
        take->record = chainObj->record;
        take->pos = tail;
        for (i = 0; i < 5; i++)
        {
            node = (struct LayoutNode *)sprite_node_alloc(chainObj->posX, chainObj->posY, chainObj->posZ);
            tail->next = node;
            tail = node;
        }
        tail->next = NULL;
        obj->state = obj_anim_6_or_9_unless_held;
    }
}

/* Places the nodes of the chain at obj+0xC evenly on the line from the part's start point (shifted by a
 * fixed offset) to its anchor: node k sits (k + 1) sixths of the way there. */
void obj_layout_node_chain(struct ActionObj *obj)
{
    struct ActionPart *part;
    register struct LayoutNode *start asm("r4");
    struct LayoutOffsets *anchor;
    s32 baseX;
    s32 baseY;
    s32 baseZ;
    s32 targetY;
    s32 stepX;
    s32 stepY;
    s32 stepZ;
    struct LayoutNode *node;
    s32 accX;
    s32 accY;
    s32 accZ;

    part = obj->part;
    start = (struct LayoutNode *)&part->offs;
    anchor = (struct LayoutOffsets *)((u8 *)part->unk38 + 0xC);
    baseX = start->x - 0xE00;
    targetY = start->y;
    baseY = targetY - 0x100;
    baseZ = start->z + 0x1000;
    stepX = anchor->unk4 - baseX;
    targetY += 0x100;
    stepY = anchor->unk8 - targetY;
    stepZ = anchor->unkC - baseZ;
    node = (struct LayoutNode *)((u8 *)obj + 0xC);
    if (node != 0)
    {
        accZ = stepZ;
        accY = stepY;
        accX = stepX;
        do
        {
            node->x = accX / 6 + baseX;
            node->y = accY / 6 + baseY;
            node->z = accZ / 6 + baseZ;
            node = node->next;
            accZ += stepZ;
            accY += stepY;
            accX += stepX;
        } while (node != 0);
    }
}
