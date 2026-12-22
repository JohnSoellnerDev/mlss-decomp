/* Point-model gfx step of a pair object, field object entry update, and the OAM writers for
 * field object parts. */

#include "global.h"
#include "scene/scene_modes.h"
#include "struct/script.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/stack_arg.h"
#include "system/ram_routines.h"
#include "field/hit_block.h"
#include "field/map_loader.h"
#include "field/obj_boxes.h"
#include "field/obj_child_forward.h"
#include "field/obj_collision.h"
#include "field/obj_flags.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "gfx/triangle_raster.h"
#include "menu/menu_objects.h"
#include "scene/scene_obj.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "effect/effect_state.h"
#include "field/pair_sub_actions.h"
#include "scene/entity_update.h"
#include "scene/scene_sprites.h"
#include "field/obj_entry_update.h"
#include "scene/sprite_nodes.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/task.h"
#include "struct/io_shadow.h"
#include "struct/party.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"

/* One entry of gSys.oam (only the byte holding the priority is named). */
struct OamShadow
{
    u8 filler0[0x5 - 0x0];
    u8 tileHi : 2;
    u8 priority : 2;
    u8 palette : 4;
    u8 filler6[0x8 - 0x6];
};

struct FieldMap;

/* The parts of gSys used by update_obj_gfx_state. */
struct SysRam
{
    u8 filler0[0x80 - 0x0];
    volatile struct OamShadow oam[128]; /* the OAM shadow (first bank) */
};

extern struct AnimGfx *gPointModelGfx; /* the point model's bitmap */
extern s16 (*gPointModelVerts)[3];   /* its 20 vertices, x y z */
extern u8 *gPointModelFaceOrder;         /* its 26 faces, sorted by depth */
extern s16 *gPointModelFaceDepth;        /* the depth of each face */
extern u8 gPointModelAngleX;          /* rotation angles about x, y and z */
extern u8 gPointModelAngleY;
extern u8 gPointModelAngleZ;
extern s16 gPointModelScale;         /* scale */
extern u8 gPointModelVblankSnap;
extern const u8 gPointModelAnimTag[];
extern const u8 gPointModelVertsTag[];
extern const u8 gPointModelOrderTag[];
extern const u8 gPointModelDepthTag[];
extern const u16 gGradientPaletteTable[];
extern const u16 gSlotValueTable[]; /* rows of 6 */
extern const s16 gPointModelVertices[][3];
extern const u8 gFaceTable[][5]; /* kind (0: triangle, else quad), then the vertex indices */
void *anim_load_gfx(void *obj, u16 vramOfs, u16 b, u8 c);

/* Runs one step of the point-model transition (obj->gfxState): frees the old effects, allocates
 * the model buffers, sets up the gradient background, then spins, depth-sorts and draws the 26
 * faces every frame until the scale passes 0xEF, and finally frees the buffers again. */
void update_obj_gfx_state(struct Room *obj)
{
    s32 n;
    u32 vtx;
    u32 fc;
    u32 pos;
    u32 cnt;
    s16 *v;
    s32 a;
    s32 b;
    u8 *order;
    s16 *depth;
    const u8 *face;
    u8 idx;
    u8 swapped;
    struct CullFlag cull;
    struct CullFlag cull2;

    switch ((s8)obj->gfxState)
    {
    case 0:
        gSys.oamHold = 1;
        gBgRequestPtr->bg0On = 0;
        set_flag_2_2(&obj->script->base->task);
        if (obj->fader != NULL)
            menu_obj_free(obj->fader, 3);
        obj->fader = NULL;
        free_effect_state(obj->script);
        if (obj->ringWipe != NULL)
            free_block_if_bit0(obj->ringWipe, 3);
        obj->ringWipe = NULL;
        if (obj->map != NULL)
            obj_release_parts(obj->map, 3);
        obj->map = NULL;
        if (obj->entryTask != NULL)
        {
            obj->entryTask->vtable = gEntryUpdateTaskClass;
            task_remove(obj->entryTask, 3);
        }
        obj->entryTask = NULL;
        load_dirty_blocks(obj, 0xFFFF, 0xFFFF);
        set_0d80_slot(NULL, 0);
        DmaStop(0);
        obj->gfxState++;
        break;
    case 1:
        if (obj->oamTask != NULL)
            task_remove(obj->oamTask, 3);
        obj->oamTask = NULL;
        for (n = 0; n < 128; n++)
        {
            if (((struct SysRam *)&gSys)->oam[n].priority == 0)
                ((struct SysRam *)&gSys)->oam[n].priority = 1;
        }
        if (obj->callbacksPending)
        {
            run_pending_obj_callbacks();
            obj->callbacksPending = 0;
        }
        gPointModelGfx = anim_load_gfx(heap_alloc2(0x1C, 0, gPointModelAnimTag, 1), 0xB000, 0xA800, 0xF);
        gPointModelVerts = heap_alloc(0x78, 0, gPointModelVertsTag, 1);
        gPointModelFaceOrder = heap_alloc(0x1A, 0, gPointModelOrderTag, 1);
        gPointModelFaceDepth = heap_alloc(0x34, 0, gPointModelDepthTag, 1);
        gPointModelAngleX = 0;
        gPointModelAngleY = 0;
        gPointModelAngleZ = 0;
        gPointModelScale = 0;
        obj->gfxState++;
        break;
    case 2:
        build_gradient_table((struct GradObj *)gPointModelGfx);
        gBgRequestPtr->bg0Vofs = 0;
        gBgRequestPtr->bg0Hofs = 0;
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
        CpuCopy32(gGradientPaletteTable, BG_PALETTE(15), 0x20);
        gSys.bgPalDirty |= 0x8000;
        gBgRequestPtr->bg0On = 1;
        if (obj->together || obj->switching)
            set_slot_value(gSlotValueTable[obj->battleStart], -1);
        else if (obj->transitionToBattle)
            set_slot_value(gSlotValueTable[(obj->battleBro + 1) * 6 + obj->battleStart], -1);
        else
            set_slot_value(gSlotValueTable[(obj->leader + 1) * 6 + obj->battleStart], -1);
        obj->gfxState++;
        break;
    case 3:
        if (gPointModelScale > 0xEF)
        {
            gSys.palMask = 0;
            MEM_FILL(0x03DE03DE, BG_PALETTE(0), 0x400);
            MEM_FILL(0x03DE03DE, (void *)0x05000000, 0x400);
            obj->gfxState++;
            gPointModelScale = 0;
            gPointModelAngleX = 0;
            gPointModelAngleY = 0;
            gPointModelAngleZ = 0;
        }
        else
        {
            fill_block_word((void **)gPointModelGfx, 0);
            CpuCopy16(gPointModelVertices, gPointModelVerts, 0x78);
            v = gPointModelVerts[0];
            for (vtx = 0; vtx < 20; vtx++)
            {
                v[1] = (gCosineTable[gPointModelAngleX] * (a = v[1]) +
                        gSineTable[gPointModelAngleX] * (b = v[2])) /
                       0x4000;
                v[2] = (gSineTable[gPointModelAngleX] * -a + gCosineTable[gPointModelAngleX] * b) / 0x4000;
                v[0] = (gCosineTable[gPointModelAngleY] * (a = v[0]) -
                        gSineTable[gPointModelAngleY] * (b = v[2])) /
                       0x4000;
                v[2] = (gSineTable[gPointModelAngleY] * a + gCosineTable[gPointModelAngleY] * b) / 0x4000;
                v[0] = (gCosineTable[gPointModelAngleZ] * (a = v[0]) -
                        gSineTable[gPointModelAngleZ] * (b = v[1])) /
                       0x4000;
                v[1] = (gSineTable[gPointModelAngleZ] * a + gCosineTable[gPointModelAngleZ] * b) / 0x4000;
                v[2] -= 0x800;
                v[0] = DIV(-(v[0] << 11), v[2]) * gPointModelScale / 16;
                v[1] = DIV(-(v[1] << 11), v[2]) * gPointModelScale / 16;
                v[0] += 0x78;
                v[1] += 0x50;
                v += 3;
            }
            order = gPointModelFaceOrder;
            depth = gPointModelFaceDepth;
            face = gFaceTable[0];
            for (fc = 0; fc < 26; fc++)
            {
                *order++ = fc;
                if (face[0] == 0)
                {
                    *depth++ = (gPointModelVerts[face[1]][2] + gPointModelVerts[face[2]][2] +
                                gPointModelVerts[face[3]][2]) /
                               3;
                }
                else
                {
                    s16 *d = depth;
                    s32 sum = gPointModelVerts[face[1]][2] + gPointModelVerts[face[2]][2] +
                              gPointModelVerts[face[3]][2] + gPointModelVerts[face[4]][2];

                    depth = d + 1;
                    if (sum < 0)
                        sum += 3;
                    *d = sum >> 2;
                }
                face += 5;
            }
            do
            {
                swapped = FALSE;
                order = gPointModelFaceOrder;
                for (pos = 0; pos < 25; pos++)
                {
                    if (gPointModelFaceDepth[order[0]] > gPointModelFaceDepth[order[1]])
                    {
                        u8 tmp = order[0];

                        order[0] = order[1];
                        order[1] = tmp;
                        swapped = TRUE;
                    }
                    order++;
                }
            } while (swapped);
            order = gPointModelFaceOrder;
            cnt = 0;
        draw:
            idx = *order++;
            face = gFaceTable[idx];
            /* Both faces are drawn with culling on; a triangle face also clears the quad flag. */
            cull2.enabled = TRUE;
            cull.enabled = TRUE;
            if (face[0] == 0)
            {
                cull2.enabled = FALSE;
                draw_triangle_checked(gPointModelGfx, gPointModelVerts[face[1]][0],
                                      gPointModelVerts[face[1]][1], gPointModelVerts[face[2]][0],
                                      gPointModelVerts[face[2]][1], gPointModelVerts[face[3]][0],
                                      gPointModelVerts[face[3]][1], 0xF, cull);
            }
            else
                draw_quad_face(gPointModelGfx, gPointModelVerts[face[1]][0], gPointModelVerts[face[1]][1],
                               gPointModelVerts[face[2]][0], gPointModelVerts[face[2]][1],
                               gPointModelVerts[face[3]][0], gPointModelVerts[face[3]][1],
                               gPointModelVerts[face[4]][0], gPointModelVerts[face[4]][1], 8, cull2);
            if (++cnt < 26)
                goto draw;
            obj_call_hook_14((struct HookObj14 *)gPointModelGfx);
            anim_dma_upload((struct DmaObj *)gPointModelGfx);
            gPointModelVblankSnap = gSys.vblankCount;
            gPointModelScale += gPointModelVblankSnap * 4;
            gPointModelAngleY += gPointModelVblankSnap * 4;
            gPointModelAngleZ += gPointModelVblankSnap * 4;
        }
        break;
    case 4:
        heap_free_b(gPointModelFaceDepth);
        heap_free_b(gPointModelFaceOrder);
        heap_free_b(gPointModelVerts);
        if (gPointModelGfx != NULL)
            obj_dma_cancel_and_free((struct DmaObj *)gPointModelGfx, 3);
        obj->inTransition = 0;
        gSys.oamHold = 0;
        obj->battle.fadeColour = 0x3DE;
        if (!obj->transitionToBattle)
            set_flags_2_3(&obj->script->base->task);
        break;
    }
}

/* Returns inTransition byte. */
u8 obj_flag_291_bit0(struct Room *obj)
{
    return obj->inTransition != 0;
}

static inline u32 zone_script(struct RoomZone *zone)
{
    return (zone->script[3] << 24) | (zone->script[2] << 16) | (zone->script[1] << 8) | zone->script[0];
}

void obj_update_entry(struct Task *task)
{
    struct Room *obj;
    struct FieldObj **entries;
    struct FieldObj *subA;
    struct FieldObj *subB;
    u32 stopped;
    struct FieldObj *sub;
    struct BroSlot *slot;
    struct RoomZone *zone;
    u32 saved;
    s32 i;
    u32 type;
    u32 hi;
    u32 mode;
    struct FieldObj *unit;
    struct FieldObj *ent;
    u32 n;
    u8 flag;
    u32 f;

    obj = (struct Room *)task->parent;
    if (!obj->inTransition)
    {
        if (obj->fadeMode != 0 && !(u8)object_mode_check(obj))
        {
            switch (obj->fadeMode)
            {
            case 2:
                gSys.palMask &= ~((obj->unkF6 << 16) | obj->unkF4);
            case 1:
                obj->unkF6 = 0;
                obj->unkF4 = 0;
            }
            obj->fadeMode = 0;
        }
        obj->unkF8_5 = 0;
        entries = obj->entries;
        subA = obj->subA;
        subB = obj->subB;
        stopped = 0;
        if (obj->fastMoves)
        {
            stopped = obj->pendingZone != 0;
            if (subA->u.bro.slot->actionSet <= 2)
            {
                obj->fastMoves = 0;
                obj->subA->u.bro.busy = 0;
                if (obj->subB != NULL)
                    obj->subB->u.bro.busy = 0;
            }
            if (obj->pendingZone != 0 && !obj->fastMoves)
            {
                start_effect_slot(obj->script, zone_script(obj->zones[obj->pendingZone != 1]), subA->index,
                                  subA->u.bro.pose);
                obj->pendingZone = 0;
            }
        }
        if ((ROOM_BYTE(obj, 0x208) & 2) && !stopped && !obj->changingPlaces && !subA->moveMode &&
            !subB->moveMode)
        {
            struct RoomZone **zones;

            for (i = 0, zones = obj->zones; i < 2; i++)
            {
                if (i == 0)
                    sub = obj->subA;
                else
                    sub = obj->subB;
                slot = sub->u.bro.slot;
                if (obj->flying)
                {
                    saved = sub->zOffset;
                    sub->zOffset = 0;
                }
                zone = find_table_entry(sub, obj->zoneTable);
                if (obj->flying)
                    sub->zOffset = saved;
                if (zone == NULL)
                    zone = find_entry_containing(obj->shots[0], obj->zoneTable);
                if (zone != NULL)
                {
                    type = ZONE_TRIGGER(zone);
                    hi = ZONE_ALWAYS(zone);
                    if ((type <= ZONE_INSIDE || obj_test_mode(obj, i)) &&
                        (hi == 1 || sub->u.bro.pose != sub->u.bro.prevPose ||
                         (obj->zones[0] != zone && obj->zones[1] != zone)))
                    {
                        if (!obj->entering && !obj->subBApproaches &&
                            (hi == 1 || !(obj->flying || obj->prevFlying)))
                        {
                            hi = ZONE_ENDS_ACTION(zone);
                            if (slot->actionSet > 2 && slot->actionSet != 0xB && hi == 1)
                            {
                                pair_kind8_step(obj, 0, 0);
                                obj->pendingZone = hi << i;
                            }
                            else
                            {
                                start_effect_slot(obj->script, zone_script(zone), sub->index,
                                                  sub->u.bro.pose);
                            }
                        }
                        zones[i] = zone;
                        break;
                    }
                    if (zones[i] != zone)
                        zones[i] = NULL;
                }
                else
                    zones[i] = zone;
                if (stopped)
                    break;
            }
        }
        if ((u8)(obj->phase - ROOM_ENTER) <= ROOM_PLAY - ROOM_ENTER)
        {
            {
                struct BroSlot *slot;

                unit = subA;
                slot = unit->u.bro.slot;
                i = 0;
                while (1)
                {
                    if (unit->u.bro.contactIndex != -1)
                    {
                        ent = entries[unit->u.bro.contactIndex];
                        switch (ent->type)
                        {
                        case 0:
                            if (obj->unk208_3)
                                break;
                        case 1:
                            if (ent->defWord1.word != 0 && ent->interacts && unit->u.bro.meetsChars &&
                                ((ent->contactKind == 0 &&
                                  (unit->u.bro.contactIndex != unit->u.bro.prevContactIndex ||
                                   (unit->u.bro.contactTool != -1 &&
                                    unit->u.bro.contactTool != unit->u.bro.prevContactTool))) ||
                                 (ent->contactKind == 4 &&
                                  (unit->u.bro.contactIndex != unit->u.bro.prevContactIndex ||
                                   unit->u.bro.pose != unit->u.bro.prevPose)) ||
                                 ent->contactKind == 1 ||
                                 (((ent->contactKind == 2 && slot->action == 5) ||
                                   (ent->contactKind == 3 && slot->action == 6)) &&
                                  obj_test_mode(obj, i))))
                            {
                                apply_anim_state(obj, unit, ent);
                                i = 2;
                            }
                            break;
                        case 2:
                            if (ent->defWord1.word != 0 && ent->interacts && unit->u.bro.meetsBoards &&
                                ((ent->contactKind == 0 &&
                                  (unit->u.bro.contactIndex != unit->u.bro.prevContactIndex ||
                                   (unit->u.bro.contactTool != -1 &&
                                    unit->u.bro.contactTool != unit->u.bro.prevContactTool))) ||
                                 (ent->contactKind == 4 &&
                                  (unit->u.bro.contactIndex != unit->u.bro.prevContactIndex ||
                                   unit->u.bro.pose != unit->u.bro.prevPose)) ||
                                 ent->contactKind == 1 ||
                                 (((ent->contactKind == 2 && slot->action == 5) ||
                                   (ent->contactKind == 3 && slot->action == 6)) &&
                                  obj_test_mode(obj, i))))
                            {
                                apply_anim_state(obj, unit, ent);
                                i = 2;
                            }
                            break;
                        case 7:
                            if (!ent->u.block.hittable || ent->u.block.bumpStep != -1)
                                break;
                            if (!unit->u.bro.meetsBlocks)
                                break;
                            if (FIELD_OBJ_CONTACT(unit) & 1)
                                obj_clear_mask_if_timer(ent);
                            if (ent->u.block.fromMap)
                            {
                                if (ent->u.block.hitsLeft <= 0)
                                    break;
                                if (!(FIELD_OBJ_CONTACT(unit) & 1))
                                    break;
                                if (ent->visible)
                                {
                                    u8 code = obj_apply_anim_code(ent, unit->index);

                                    draw_desc_with_offset(obj, ent, ent->u.block.drop, code, 0, (u8)1);
                                    obj_build_message(obj, 0, ent->u.block.drop, ent->u.block.dropCount,
                                                      ent->sprite->y < 0x40);
                                }
                                else
                                {
                                    OBJ_CALL(ent, syncSpriteLink);
                                    set_slot_value(0x95, -1);
                                }
                            }
                            else if (FIELD_OBJ_CONTACT(unit) & 1)
                            {
                                apply_anim_state(obj, unit, ent);
                            }
                            break;
                        case 3:
                            if (obj->phase != ROOM_PLAY)
                                break;
                            if (!unit->u.bro.meetsEnemies)
                            {
                                if (i != 0)
                                    break;
                                if (obj->pairMove != PAIR_MOVE_BARREL)
                                    break;
                                if (!(unit->u.bro.kind & 2))
                                    break;
                            }
                            if ((u8)(unit->u.bro.contactTool + 1) > 1)
                                break;
                            if (unit->u.bro.kind & 2)
                            {
                                if (i == 0 && unit->u.bro.inBarrel)
                                    mode = BATTLE_START_TOUCH;
                                else if ((FIELD_OBJ_BYTE(ent, 0x33D) & 0xF0) == 0x10)
                                {
                                    /* spiked == 1 */
                                    mode = gParty->bros[unit->index].gearStat[1] == 1
                                               ? BATTLE_START_SPIKE_GEAR
                                               : BATTLE_START_SPIKED;
                                }
                                else
                                    mode = BATTLE_START_STOMP;
                            }
                            else if ((u16)(unit->action - 8) <= 1)
                                mode = BATTLE_START_HAMMER;
                            else
                            {
                                if ((obj->together && unit->index != obj->leader) ||
                                    ent->u.enemy.spinStep == 1)
                                    mode = BATTLE_START_CAUGHT;
                                else
                                    mode = BATTLE_START_TOUCH;
                            }
                            flag = 0;
                            f = ROOM_BYTE(obj, 0x208);

                            if (!(f & 0x10))
                                flag = -(unit->index ^ ((f << 29) >> 31)) >> 31;
                            obj_reset_sprites_and_state(obj, mode, unit, ent, flag);
                            obj->subA->speedX = obj->subA->speedY = 0;
                            if (obj->subB != NULL)
                            {
                                obj->subB->speedX = obj->subB->speedY = 0;
                            }
                            unit->u.bro.contactIndex = -1;
                            return;
                        case 5:
                            if (unit->u.bro.contactTool != 0)
                                break;
                            if (test_flag_stage(obj) <= (ent->defWord1.word & 3))
                                break;
                            ent->state = 1;
                            obj_load_record(ent->sprite, 1, 0, NULL, 0);
                            ent->sprite->flags.bits.mode = 2;
                            obj_set_active(ent, 0);
                            set_flag(gSaveData->roomFlags, NULL, ent->defWord1.bits.flagId + 0x1160, 1);
                            break;
                        case 4:
                            if (unit->u.bro.contactTool != 0)
                                break;
                            ent->state = 1;
                            obj_load_record(ent->sprite, 1, 0, NULL, 0);
                            ent->sprite->flags.bits.mode = 1;
                            obj_set_active(ent, 0);
                            break;
                        }
                    }
                    i++;
                    if (i > 1)
                        break;
                    if (i == 1)
                    {
                        unit = obj->subB;
                        slot = unit->u.bro.slot;
                    }
                }
            }
        }
    }
    obj->prevScrollX = obj->scrollX;
    obj->prevScrollX = obj->scrollX;
    entries = obj->entries;
    n = obj->entryCount;
    for (; n != 0; n--, entries++)
    {
        struct FieldObj *o = *entries;

        OBJ_CALL(o, storePrevious);
    }
    for (i = 0; i < 8; i++)
        save_prev_position(obj->shots[i]);
}

extern const u8 gCarrierTrackStepTable[];

void obj_update_oam(struct Task *task)
{
    struct Room *obj;
    u16 *oam;
    u32 n;
    struct FieldObj *target;
    struct OamNode *node;
    struct FieldObj *rideA;
    struct FieldObj *rideB;
    u32 kind;
    u32 row;
    struct FieldObj *carrier;
    s32 i;

    obj = (struct Room *)task->parent;
    update_effect_slots(obj->script);
    oam = gSys.oamCur;
    if (obj->iconsY > -0x38)
    {
        u32 idx = obj->leader;
        s32 parts;
        u32 flip;

        if ((obj->leftBro == 31 && (gSys.keyMask & 8) != 0) || (obj->together || obj->changingPlaces))
            parts = 2;
        else
            parts = 1;
        for (i = 0; i < parts; i++)
        {
            flip = 0;
            if (i == 1 && obj->unk20B_1 && !obj->together && !obj->changingPlaces)
                flip = 1;
            oam = build_sprite_oam(task, oam, idx, flip);
            idx ^= 1;
        }
    }
    if (obj->iconSwap != 0)
    {
        obj->iconSwap++;
        if (obj->iconSwap == 9)
            obj->iconSwap = 0;
    }
    obj_list_pass_0a8c();
    carrier = NULL;
    rideA = obj->subA;
    rideB = obj->subB;
    if (rideA->spriteKind == 0x1025 || rideA->spriteKind == 0x1029)
        carrier = rideA;
    else if (rideA->spriteKind == 0x103F)
        carrier = rideA;
    else if (rideB->spriteKind == 0x1025 || rideB->spriteKind == 0x103F)
        carrier = rideB;
    if (carrier && ((u16)(carrier->action - 8) <= 1 || (u16)(carrier->action - 0x59) <= 6 ||
                    (u16)(carrier->action - 0x3B) <= 1 || (u16)(carrier->action - 0x80) <= 3 ||
                    (u16)(carrier->action - 0x88) <= 3))
    {
        kind = carrier->dir;
        if (kind > 1)
        {
            if ((u16)kind <= 6)
            {
                struct Sprite *sprite = carrier->sprite;

                if (sprite->anim > 4 || sprite->frame > 4)
                {
                    if ((u16)(carrier->action - 8) <= 1)
                    {
                        s32 off = (FIELD_OBJ_BYTE(carrier, 0x33C) << 25) >> 23;
                        u8 *list = (u8 *)obj->entries;

                        target = *(struct FieldObj **)(list + off);
                    }
                    else
                    {
                        target = rideA;
                    }
                    if (carrier->action == 8)
                    {
                        if (carrier->spriteKind == 0x1029)
                            row = 0x18;
                        else
                            row = 8;
                    }
                    else if (carrier->spriteKind == 0x1029)
                        row = 0x10;
                    else
                        row = 0;
                    node = carrier->sprite->oamNodes;
                    for (n = gCarrierTrackStepTable[row + carrier->dir]; n != 0; n--)
                        node = node->next;
                    node->key = target->sprite->oamNodes->key - 1;
                }
            }
        }
    }
    {
        register struct ObjListHead *head asm("r10") = &gObjLists;
        register struct OamNode *list asm("r5") = head->oamCur;
        struct FieldObj **slot = obj->entries;
        s32 j;

        for (j = 0; j < obj->entryCount; j++, slot++)
        {
            struct FieldObj *child = *slot;

            if (child)
                list = OBJ_CALL(child, emitShadow, list, obj->entries);
        }
        head->oamCur = list;
    }
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

/* An entry of the shadow OAM (gSys.oam). The fourth halfword of each entry holds one affine parameter. */
struct ShadowOamEntry
{
    u16 attr0;
    u16 attr1;
    u32 attr2 : 16;
    u32 affine : 16;
};

/* gSys seen from the start of a shadow OAM bank: gSys + bank * 0x400 */
struct SysOamBank
{
    u8 filler0[0x80];
    struct ShadowOamEntry entries[128];
};

extern const s16 gOamPartBaseOffsetTable[];
extern const s16 gOamPartRingOffsetTable[];
extern const s8 gOamPartOffsetTable[];
extern const u16 gOamPartAttrTable[];

/* Writes the OAM entries for one part of a pair object's sprite at oam and returns the next free
   entry: an optional extra entry above the sprite, the sprite and its second half, and, when the
   part is flipped, the affine matrix in the bank being built. */
u16 *build_sprite_oam(struct Task *task, u16 *oam, u32 part_index, u32 flip)
{
    struct Room *obj = (struct Room *)task->parent;
    struct FieldObj *part = obj->entries[part_index];
    s32 side = !part->u.bro.leads;
    u8 anim = ROOM_BYTE(obj, 0x209);
    u32 x;
    u32 y;
    u32 pos_x;
    u32 pos_y;
    u32 flipBit;
    u32 tile;
    u32 tile_attr;

    if ((anim & 0x1E) == 0)
    {
        x = obj->iconsX + gOamPartBaseOffsetTable[side * 2];
        y = obj->iconsY + gOamPartBaseOffsetTable[side * 2 + 1];
    }
    else
    {
        x = obj->iconsX + gOamPartRingOffsetTable[side * 24 + ((u32)(anim << 27) >> 28) * 3];
        y = obj->iconsY + gOamPartRingOffsetTable[side * 24 + ((u32)(anim << 27) >> 28) * 3 + 1];
    }
    if (part->u.bro.slot->blocked)
    {
        oam[0] = (y + 11) & 0xFF;
        oam[1] = ((x + 9) & 0x1FF) | 0x4000;
        oam[2] = (((s32)part_index << 5) + 0x7E) | 0xE000;
        oam += 4;
    }
    pos_x = gOamPartOffsetTable[part->u.bro.slot->action * 2] + x;
    pos_y = gOamPartOffsetTable[part->u.bro.slot->action * 2 + 1] + y;
    flipBit = flip ? 0x100 : 0;
    oam[0] = flipBit | gOamPartAttrTable[part->u.bro.slot->action * 2] | (pos_y & 0xFF);
    oam[1] = gOamPartAttrTable[part->u.bro.slot->action * 2 + 1] | (pos_x & 0x1FF);
    tile = (part_index << 5) + 0x6E;
    if (part->u.bro.slot->action == 6 && (gSys.frameCount1C & 8))
        tile_attr = (tile + 0x10) | 0xE000;
    else
        tile_attr = tile | 0xE000;
    oam[2] = tile_attr;
    oam += 4;
    oam[0] = ((y - (flip * 2 - 0x10)) & 0xFF) | flipBit;
    oam[1] = ((x + flip * 2) & 0x1FF) | 0x4000;
    oam[2] = ((side << 2) + 0x66) | 0xE000;
    oam += 4;
    oam[0] = flipBit | (y & 0xFF);
    oam[1] = (x & 0x1FF) | 0x8000;
    oam[2] = (((s32)part_index << 4) + 0x46) | 0xE000;
    oam += 4;
    if (flip)
    {
        /* affine matrix 0 of the bank being built (in entries 0-3) */
        ((volatile struct SysOamBank *)(((u8 *)&gSys) + (gSys.oamBank << 10)))->entries[0].affine = 0x180;
        ((volatile struct SysOamBank *)(((u8 *)&gSys) + (gSys.oamBank << 10)))->entries[1].affine = 0;
        ((volatile struct SysOamBank *)(((u8 *)&gSys) + (gSys.oamBank << 10)))->entries[2].affine = 0;
        ((volatile struct SysOamBank *)(((u8 *)&gSys) + (gSys.oamBank << 10)))->entries[3].affine = 0x180;
    }
    return oam;
}

struct MapTile *tile_query(struct FieldMap *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC,
                           ByteArg adjustArg, ByteArg flagArg)
{
    struct MapTile *tile;
    long adjust = adjustArg.value;
    u32 flag = flagArg.value;

    tile = tile_ptr_at(world, x / 0x1000, y / 0x1000);
    *outA = (tile->floor << 11) << tile->doubled;
    if (tile->top != 0 || (tile->openTop & flag))
    {
        bool32 blocked = FALSE;
        s32 lx = x & 0xFFF;
        s32 ly = y & 0xFFF;

        switch (tile->blockShape)
        {
        case 8:
            if (ly > 0x7FF)
                blocked = TRUE;
            break;
        case 9:
            if (ly <= 0x7FF)
                blocked = TRUE;
            break;
        case 10:
            if (lx <= 0x7FF)
                blocked = TRUE;
            break;
        case 11:
            if (lx > 0x7FF)
                blocked = TRUE;
            break;
        case 12:
            if (lx < ly)
                blocked = TRUE;
            break;
        case 13:
            if (lx < 0xF00 - ly)
                blocked = TRUE;
            break;
        case 14:
            if (lx > 0xF00 - ly)
                blocked = TRUE;
            break;
        case 15:
            if (lx > ly)
                blocked = TRUE;
            break;
        }
        if (blocked)
        {
            do
            {
                *outB = -1;
            } while (0);
            *outC = -1;
        }
        else
        {
            s32 c;
            *outB = *outA + ((tile->height << 11) << tile->doubled);
            if (!(tile->openTop & flag))
                c = *outB + ((tile->top << 11) << tile->doubled);
            else
                c = 0x7FFFFFFF;
            do
            {
                *outC = c;
            } while (0);
        }
    }
    else
    {
        *outB = -1;
        *outC = -1;
    }
    if (adjust)
    {
        switch ((u32)tile->floorSlope)
        {
        case 4:
            *outA += x & 0xF00;
            break;
        case 5:
            *outA += 0x1000 - (x & 0xF00);
            break;
        case 6:
            *outA += 0x1000 - (y & 0xF00);
            break;
        }
        switch ((u32)tile->blockShape)
        {
        case 4:
            *outC += x & 0xF00;
            break;
        case 5:
            *outC += 0x1000 - (x & 0xF00);
            break;
        case 6:
            *outC += 0x1000 - (y & 0xF00);
            break;
        }
    }
    return tile;
}

/* Turns frame `frame` (group * directions + direction) of sprite entry `index` in `bank` into the
   record to load and whether to draw it flipped. Entry word bits 29-30 give how many directions the
   frames face (0: one, 1: four, 2/3: eight), bit 28 whether every direction has its own frame (else
   mirrored ones share, 3 or 5 frames a group); gFrameAttrTable gives the frame within the group
   (bits 0-6) and the flip (bit 7). A one-direction sprite loads record `frame` unflipped. */
void decode_coord_mode(u32 bank, u32 index, s32 frame, u8 *outRecord, u8 *outFlip)
{
    u32 entryWord;
    u32 dirMode;
    u32 allDirsDrawn;
    s32 groupStart;
    u8 attr;

    entryWord = *(u32 *)(gTableEntryRows[bank] + (index << 2));
    dirMode = (entryWord << 1) >> 30;
    allDirsDrawn = (entryWord << 3) >> 31;
    if (dirMode != 0)
    {
        // Split frame into the group's first record and the direction (four-direction ones doubled).
        if (allDirsDrawn == 0)
        {
            if (dirMode == 1)
            {
                groupStart = (frame / 4) * 3;
                frame -= (frame / 4) * 4;
                frame *= 2;
            }
            else
            {
                groupStart = (frame / 8) * 5;
                frame -= (frame / 8) * 8;
            }
        }
        else if (dirMode == 1)
        {
            groupStart = (frame / 4) * 4;
            frame -= groupStart;
            frame *= 2;
        }
        else
        {
            groupStart = (frame / 8) * 8;
            frame -= groupStart;
        }
        attr = gFrameAttrTable[(dirMode << 4) + (allDirsDrawn << 3) + frame];
        *outRecord = groupStart + (attr & 0x7F);
        *outFlip = attr >> 7;
    }
    else
    {
        *outRecord = frame;
        *outFlip = 0;
    }
}

/* Tags obj with the entry-update task class (gEntryUpdateTaskClass) and removes it from the task list of
 * the given kind. */
void entry_update_task_remove(struct Task *task, u32 kind)
{
    task->vtable = gEntryUpdateTaskClass;
    task_remove(task, kind);
}

/* Inserts obj as a task of the given kind, then sets its class to the entry update task class. */
struct Task *entry_update_task_insert(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gEntryUpdateTaskClass;
    return task;
}

/* Puts obj into the task list at kind and gives it the object-update OAM task class, so its callbacks
   run as the OAM update task. */
struct Task *obj_update_oam_task_insert(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gObjUpdateOamTaskClass;
    return task;
}
