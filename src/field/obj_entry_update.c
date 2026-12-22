/* The room's sprite task (objects and buttons), its triggers, and the star that breaks up the picture
 * before a battle. */

#include "global.h"
#include "struct/canvas.h"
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
#include "system/link_window.h"
#include "globals.h"
#include "struct/task.h"
#include "struct/io_shadow.h"
#include "struct/party.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/bro_sprite.h"

extern struct Canvas *gBattleStarGfx; /* the point model's bitmap */
extern s16 (*gBattleStarVerts)[3];   /* its 20 vertices, x y z */
extern u8 *gBattleStarFaceOrder;         /* its 26 faces, sorted by depth */
extern s16 *gBattleStarFaceDepth;        /* the depth of each face */
extern u8 gBattleStarAngleX;          /* rotation angles about x, y and z */
extern u8 gBattleStarAngleY;
extern u8 gBattleStarAngleZ;
extern s16 gBattleStarScale;         /* scale */
extern u8 gBattleStarVblankSnap;
extern const u8 gPointModelAnimTag[];
extern const u8 gPointModelVertsTag[];
extern const u8 gPointModelOrderTag[];
extern const u8 gPointModelDepthTag[];
extern const u16 gGradientPaletteTable[];
extern const u16 gSlotValueTable[]; /* rows of 6 */
extern const s16 gBattleStarVertices[][3];
extern const u8 gBattleStarFaces[][5]; /* kind (0: triangle, else quad), then the vertex indices */

/* One frame of the star that turns out of the picture before a battle: a solid with 20 corners and 26 faces,
 * drawn by hand into a bitmap, until it fills the screen. */
void room_step_battle_star(struct Room *obj)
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
        field_script_free_text(obj->script);
        if (obj->ringWipe != NULL)
            ring_wipe_destroy(obj->ringWipe, 3);
        obj->ringWipe = NULL;
        if (obj->map != NULL)
            field_map_destroy(obj->map, 3);
        obj->map = NULL;
        if (obj->entryTask != NULL)
        {
            obj->entryTask->vtable = gRoomTriggerTaskClass;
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
            if (gSys.oam[0][n].attr2.bits.priority == 0)
                gSys.oam[0][n].attr2.bits.priority = 1;
        }
        if (obj->callbacksPending)
        {
            run_pending_obj_callbacks();
            obj->callbacksPending = 0;
        }
        STORE_NEW(gBattleStarGfx, canvas_init(heap_alloc2(sizeof(struct Canvas), 0, gPointModelAnimTag, 1),
                                              0xB000, 0xA800, 0xF));
        gBattleStarVerts = heap_alloc(0x78, 0, gPointModelVertsTag, 1);
        gBattleStarFaceOrder = heap_alloc(0x1A, 0, gPointModelOrderTag, 1);
        gBattleStarFaceDepth = heap_alloc(0x34, 0, gPointModelDepthTag, 1);
        gBattleStarAngleX = 0;
        gBattleStarAngleY = 0;
        gBattleStarAngleZ = 0;
        gBattleStarScale = 0;
        obj->gfxState++;
        break;
    case 2:
        canvas_upload_map(gBattleStarGfx);
        gBgRequestPtr->bg0Vofs = 0;
        gBgRequestPtr->bg0Hofs = 0;
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
        CpuCopy32(gGradientPaletteTable, BG_PALETTE(15), 0x20);
        gSys.bgPalDirty |= 0x8000;
        gBgRequestPtr->bg0On = 1;
        if (obj->together || obj->switching)
            play_sound(gSlotValueTable[obj->battleStart], -1);
        else if (obj->transitionToBattle)
            play_sound(gSlotValueTable[(obj->battleBro + 1) * 6 + obj->battleStart], -1);
        else
            play_sound(gSlotValueTable[(obj->leader + 1) * 6 + obj->battleStart], -1);
        obj->gfxState++;
        break;
    case 3:
        if (gBattleStarScale > 0xEF)
        {
            gSys.palMask = 0;
            MEM_FILL(0x03DE03DE, BG_PALETTE(0), 0x400);
            MEM_FILL(0x03DE03DE, (void *)0x05000000, 0x400);
            obj->gfxState++;
            gBattleStarScale = 0;
            gBattleStarAngleX = 0;
            gBattleStarAngleY = 0;
            gBattleStarAngleZ = 0;
        }
        else
        {
            canvas_fill(gBattleStarGfx, 0);
            CpuCopy16(gBattleStarVertices, gBattleStarVerts, 0x78);
            v = gBattleStarVerts[0];
            for (vtx = 0; vtx < 20; vtx++)
            {
                v[1] = (gCosineTable[gBattleStarAngleX] * (a = v[1]) +
                        gSineTable[gBattleStarAngleX] * (b = v[2])) /
                       0x4000;
                v[2] = (gSineTable[gBattleStarAngleX] * -a + gCosineTable[gBattleStarAngleX] * b) / 0x4000;
                v[0] = (gCosineTable[gBattleStarAngleY] * (a = v[0]) -
                        gSineTable[gBattleStarAngleY] * (b = v[2])) /
                       0x4000;
                v[2] = (gSineTable[gBattleStarAngleY] * a + gCosineTable[gBattleStarAngleY] * b) / 0x4000;
                v[0] = (gCosineTable[gBattleStarAngleZ] * (a = v[0]) -
                        gSineTable[gBattleStarAngleZ] * (b = v[1])) /
                       0x4000;
                v[1] = (gSineTable[gBattleStarAngleZ] * a + gCosineTable[gBattleStarAngleZ] * b) / 0x4000;
                v[2] -= 0x800;
                v[0] = DIV(-(v[0] << 11), v[2]) * gBattleStarScale / 16;
                v[1] = DIV(-(v[1] << 11), v[2]) * gBattleStarScale / 16;
                v[0] += 0x78;
                v[1] += 0x50;
                v += 3;
            }
            order = gBattleStarFaceOrder;
            depth = gBattleStarFaceDepth;
            face = gBattleStarFaces[0];
            for (fc = 0; fc < 26; fc++)
            {
                *order++ = fc;
                if (face[0] == 0)
                {
                    *depth++ = (gBattleStarVerts[face[1]][2] + gBattleStarVerts[face[2]][2] +
                                gBattleStarVerts[face[3]][2]) /
                               3;
                }
                else
                {
                    s16 *d = depth;
                    s32 sum = gBattleStarVerts[face[1]][2] + gBattleStarVerts[face[2]][2] +
                              gBattleStarVerts[face[3]][2] + gBattleStarVerts[face[4]][2];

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
                order = gBattleStarFaceOrder;
                for (pos = 0; pos < 25; pos++)
                {
                    if (gBattleStarFaceDepth[order[0]] > gBattleStarFaceDepth[order[1]])
                    {
                        u8 tmp = order[0];

                        order[0] = order[1];
                        order[1] = tmp;
                        swapped = TRUE;
                    }
                    order++;
                }
            } while (swapped);
            order = gBattleStarFaceOrder;
            cnt = 0;
        draw:
            idx = *order++;
            face = gBattleStarFaces[idx];
            /* Both faces are drawn with culling on; a triangle face also clears the quad flag. */
            cull2.enabled = TRUE;
            cull.enabled = TRUE;
            if (face[0] == 0)
            {
                cull2.enabled = FALSE;
                canvas_draw_triangle(gBattleStarGfx, gBattleStarVerts[face[1]][0],
                                     gBattleStarVerts[face[1]][1], gBattleStarVerts[face[2]][0],
                                     gBattleStarVerts[face[2]][1], gBattleStarVerts[face[3]][0],
                                     gBattleStarVerts[face[3]][1], 0xF, cull);
            }
            else
                canvas_draw_quad(gBattleStarGfx, gBattleStarVerts[face[1]][0], gBattleStarVerts[face[1]][1],
                                 gBattleStarVerts[face[2]][0], gBattleStarVerts[face[2]][1],
                                 gBattleStarVerts[face[3]][0], gBattleStarVerts[face[3]][1],
                                 gBattleStarVerts[face[4]][0], gBattleStarVerts[face[4]][1], 8, cull2);
            if (++cnt < 26)
                goto draw;
            canvas_make_tiles(gBattleStarGfx);
            canvas_upload_tiles(gBattleStarGfx);
            gBattleStarVblankSnap = gSys.vblankCount;
            gBattleStarScale += gBattleStarVblankSnap * 4;
            gBattleStarAngleY += gBattleStarVblankSnap * 4;
            gBattleStarAngleZ += gBattleStarVblankSnap * 4;
        }
        break;
    case 4:
        heap_free_b(gBattleStarFaceDepth);
        heap_free_b(gBattleStarFaceOrder);
        heap_free_b(gBattleStarVerts);
        if (gBattleStarGfx != NULL)
            canvas_destroy(gBattleStarGfx, 3);
        obj->inTransition = 0;
        gSys.oamHold = 0;
        obj->battle.fadeColour = 0x3DE;
        if (!obj->transitionToBattle)
            set_flags_2_3(&obj->script->base->task);
        break;
    }
}

/* Is the way into a battle still going on? */
u8 room_in_transition(struct Room *obj)
{
    return obj->inTransition != 0;
}

static inline u32 zone_script(struct RoomZone *zone)
{
    return (zone->script[3] << 24) | (zone->script[2] << 16) | (zone->script[1] << 8) | zone->script[0];
}

/* Starts what the bros have set off: the script of a zone, of a character or a sign, a battle with an enemy,
 * what comes out of a block, or a rock or barrel that breaks. Then keeps all positions for the next frame. */
void room_run_triggers(struct Task *task)
{
    struct Room *obj;
    struct FieldObj **entries;
    struct FieldObj *front;
    struct FieldObj *back;
    u32 stopped;
    struct FieldObj *sub;
    struct BroButtonState *slot;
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
        obj->keysFiltered = 0;
        entries = obj->entries;
        front = obj->front;
        back = obj->back;
        stopped = 0;
        if (obj->fastMoves)
        {
            stopped = obj->pendingZone != 0;
            if (front->u.bro.button->actionSet <= ACTIONS_LOOK)
            {
                obj->fastMoves = 0;
                obj->front->u.bro.busy = 0;
                if (obj->back != NULL)
                    obj->back->u.bro.busy = 0;
            }
            if (obj->pendingZone != 0 && !obj->fastMoves)
            {
                field_script_start_event(obj->script, zone_script(obj->zones[obj->pendingZone != 1]),
                                         front->index, front->u.bro.pose);
                obj->pendingZone = 0;
            }
        }
        if ((ROOM_BYTE(obj, 0x208) & 2) && !stopped && !obj->changingPlaces && !front->moveMode &&
            !back->moveMode)
        {
            struct RoomZone **zones;

            for (i = 0, zones = obj->zones; i < 2; i++)
            {
                if (i == 0)
                    sub = obj->front;
                else
                    sub = obj->back;
                slot = sub->u.bro.button;
                if (obj->flying)
                {
                    saved = sub->zOffset;
                    sub->zOffset = 0;
                }
                zone = bro_find_zone(sub, obj->zoneTable);
                if (obj->flying)
                    sub->zOffset = saved;
                if (zone == NULL)
                    zone = shot_find_zone(obj->shots[0], obj->zoneTable);
                if (zone != NULL)
                {
                    type = ZONE_TRIGGER(zone);
                    hi = ZONE_ALWAYS(zone);
                    if ((type <= ZONE_INSIDE || room_test_keys(obj, i)) &&
                        (hi == 1 || sub->u.bro.pose != sub->u.bro.prevPose ||
                         (obj->zones[0] != zone && obj->zones[1] != zone)))
                    {
                        if (!obj->entering && !obj->backApproaches &&
                            (hi == 1 || !(obj->flying || obj->prevFlying)))
                        {
                            hi = ZONE_ENDS_ACTION(zone);
                            if (slot->actionSet > ACTIONS_LOOK && slot->actionSet != ACTIONS_MINI && hi == 1)
                            {
                                bros_end_pair_move(obj, 0, 0);
                                obj->pendingZone = hi << i;
                            }
                            else
                            {
                                field_script_start_event(obj->script, zone_script(zone), sub->index,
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
                struct BroButtonState *slot;

                unit = front;
                slot = unit->u.bro.button;
                i = 0;
                while (1)
                {
                    if (unit->u.bro.contactIndex != -1)
                    {
                        ent = entries[unit->u.bro.contactIndex];
                        switch (ent->type)
                        {
                        case 0:
                            if (obj->joinsOnTouch)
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
                                 (((ent->contactKind == 2 && slot->action == BUTTON_TALK) ||
                                   (ent->contactKind == 3 && slot->action == BUTTON_LOOK)) &&
                                  room_test_keys(obj, i))))
                            {
                                room_start_obj_script(obj, unit, ent);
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
                                 (((ent->contactKind == 2 && slot->action == BUTTON_TALK) ||
                                   (ent->contactKind == 3 && slot->action == BUTTON_LOOK)) &&
                                  room_test_keys(obj, i))))
                            {
                                room_start_obj_script(obj, unit, ent);
                                i = 2;
                            }
                            break;
                        case 7:
                            if (!ent->u.block.hittable || ent->u.block.bumpStep != -1)
                                break;
                            if (!unit->u.bro.meetsBlocks)
                                break;
                            if (obj_contact_word(unit) & 1)
                                block_start_bump(ent);
                            if (ent->u.block.fromMap)
                            {
                                if (ent->u.block.hitsLeft <= 0)
                                    break;
                                if (!(obj_contact_word(unit) & 1))
                                    break;
                                if (ent->visible)
                                {
                                    u8 code = block_roll_drop(ent, unit->index);

                                    draw_desc_with_offset(obj, ent, ent->u.block.drop, code, 0, (u8)1);
                                    obj_build_message(obj, 0, ent->u.block.drop, ent->u.block.dropCount,
                                                      ent->sprite->y < 0x40);
                                }
                                else
                                {
                                    OBJ_CALL(ent, showSprite);
                                    play_sound(0x95, -1);
                                }
                            }
                            else if (obj_contact_word(unit) & 1)
                            {
                                room_start_obj_script(obj, unit, ent);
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
                                else if (ent->u.enemy.spiked == 1)
                                {
                                    /* spiked == 1 */
                                    mode = gParty->bros[unit->index].gearStat[1] == 1
                                               ? BATTLE_START_SPIKE_GEAR
                                               : BATTLE_START_SPIKED;
                                }
                                else
                                    mode = BATTLE_START_STOMP;
                            }
                            else if (unit->action >= BRO_HAMMER_HIT_HIGH &&
                                     unit->action <= BRO_HAMMER_HIT_LOW)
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
                            obj->front->speedX = obj->front->speedY = 0;
                            if (obj->back != NULL)
                            {
                                obj->back->speedX = obj->back->speedY = 0;
                            }
                            unit->u.bro.contactIndex = -1;
                            return;
                        case 5:
                            if (unit->u.bro.contactTool != 0)
                                break;
                            if (hammer_level(obj) <= (ent->defWord1.word & 3))
                                break;
                            ent->state = 1;
                            sprite_set_anim(ent->sprite, 1, 0, NULL, 0);
                            ent->sprite->flags.bits.mode = ANIM_VANISH;
                            obj_set_active(ent, 0);
                            set_flag(gSaveData->roomFlags, NULL, ent->defWord1.bits.flagId + 0x1160, 1);
                            break;
                        case 4:
                            if (unit->u.bro.contactTool != 0)
                                break;
                            ent->state = 1;
                            sprite_set_anim(ent->sprite, 1, 0, NULL, 0);
                            ent->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                            obj_set_active(ent, 0);
                            break;
                        }
                    }
                    i++;
                    if (i > 1)
                        break;
                    if (i == 1)
                    {
                        unit = obj->back;
                        slot = unit->u.bro.button;
                    }
                }
            }
        }
    }
    obj->prevScrollX = obj->prevScrollX = obj->scrollX;
    entries = obj->entries;
    n = obj->entryCount;
    for (; n != 0; n--, entries++)
    {
        OBJ_CALL(*entries, storePrevious);
    }
    for (i = 0; i < 8; i++)
        shot_store_previous(obj->shots[i]);
}

extern const u8 gCarrierTrackStepTable[];

/* Draws the bros' button icons and the sprites of the map. The hammer's head is brought in front of what it
 * hits. */
void room_draw_sprites(struct Task *task)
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
    field_script_update_sprites(obj->script);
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
            if (i == 1 && obj->shrinksOtherButton && !obj->together && !obj->changingPlaces)
                flip = 1;
            oam = room_draw_button(task, oam, idx, flip);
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
    rideA = obj->front;
    rideB = obj->back;
    if (rideA->spriteKind == BRO_SPRITE_MARIO_HAMMER || rideA->spriteKind == BRO_SPRITE_MINI_MARIO_HAMMER)
        carrier = rideA;
    else if (rideA->spriteKind == BRO_SPRITE_LUIGI_HAMMER)
        carrier = rideA;
    else if (rideB->spriteKind == BRO_SPRITE_MARIO_HAMMER || rideB->spriteKind == BRO_SPRITE_LUIGI_HAMMER)
        carrier = rideB;
    if (carrier &&
        ((carrier->action >= BRO_HAMMER_HIT_HIGH && carrier->action <= BRO_HAMMER_HIT_LOW) ||
         (carrier->action >= BRO_SHRINK_SWING && carrier->action <= BRO_GROW_SETTLE) ||
         (carrier->action >= BRO_BURY_SWING && carrier->action <= BRO_BURY_PAUSE) ||
         (carrier->action >= BRO_SQUASH_LUIGI_SWING && carrier->action <= BRO_SQUASH_LUIGI_RECOVER) ||
         (carrier->action >= BRO_SQUASH_MARIO_SWING && carrier->action <= BRO_SQUASH_MARIO_RECOVER)))
    {
        kind = carrier->dir;
        if (kind > 1)
        {
            if ((u16)kind <= 6)
            {
                if (carrier->sprite->anim > 4 || carrier->sprite->frame > 4)
                {
                    if (carrier->action >= BRO_HAMMER_HIT_HIGH && carrier->action <= BRO_HAMMER_HIT_LOW)
                    {
                        target = obj->entries[carrier->u.bro.contactIndex];
                    }
                    else
                    {
                        target = rideA;
                    }
                    if (carrier->action == BRO_HAMMER_HIT_HIGH)
                    {
                        if (carrier->spriteKind == BRO_SPRITE_MINI_MARIO_HAMMER)
                            row = 0x18;
                        else
                            row = 8;
                    }
                    else if (carrier->spriteKind == BRO_SPRITE_MINI_MARIO_HAMMER)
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
        struct ObjListHead *head = OBJ_LISTS;
        struct OamNode *list = head->oamCur;
        struct FieldObj **slot = obj->entries;
        s32 j;

        for (j = 0; j < obj->entryCount; j++, slot++)
        {
            if (*slot)
                list = OBJ_CALL(*slot, emitShadow, list, obj->entries);
        }
        head->oamCur = list;
    }
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

extern const s16 gOamPartBaseOffsetTable[];
extern const s16 gOamPartRingOffsetTable[];
extern const s8 gOamPartOffsetTable[];
extern const u16 gOamPartAttrTable[];

/* Draws the button icon of bro part_index: the cross over it if it is blocked, the action, the letter and
 * the frame, twice as wide with `flip`. While the bros change places the two icons go around each other. */
u16 *room_draw_button(struct Task *task, u16 *oam, u32 part_index, u32 flip)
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
    if (part->u.bro.button->blocked)
    {
        oam[0] = (y + 11) & 0xFF;
        oam[1] = ((x + 9) & 0x1FF) | 0x4000;
        oam[2] = (((s32)part_index << 5) + 0x7E) | 0xE000;
        oam += 4;
    }
    pos_x = gOamPartOffsetTable[part->u.bro.button->action * 2] + x;
    pos_y = gOamPartOffsetTable[part->u.bro.button->action * 2 + 1] + y;
    flipBit = flip ? 0x100 : 0;
    oam[0] = flipBit | gOamPartAttrTable[part->u.bro.button->action * 2] | (pos_y & 0xFF);
    oam[1] = gOamPartAttrTable[part->u.bro.button->action * 2 + 1] | (pos_x & 0x1FF);
    tile = (part_index << 5) + 0x6E;
    if (part->u.bro.button->action == BUTTON_LOOK && (gSys.frameCount1C & 8))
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
        /* affine matrix 0 of the bank being built */
        gSys.oam[gSys.oamBank][0].attr3 = 0x180;
        gSys.oam[gSys.oamBank][1].attr3 = 0;
        gSys.oam[gSys.oamBank][2].attr3 = 0;
        gSys.oam[gSys.oamBank][3].attr3 = 0x180;
    }
    return oam;
}

/* The tile at (x, y) and its heights there: floor, and bottom and top of the block above it (-1 without one,
 * no end if the block is open at the top). Half and slanted blocks only count on their side; slopes add
 * their height when `adjust` is set. */
struct MapTile *map_tile_heights(struct FieldMap *world, s32 x, s32 y, s32 *outA, s32 *outB, s32 *outC,
                                 ByteArg adjustArg, ByteArg flagArg)
{
    struct MapTile *tile;
    long adjust = adjustArg.value;
    u32 flag = flagArg.value;

    tile = field_map_tile_at(world, x / 0x1000, y / 0x1000);
    *outA = (tile->floor << 11) << tile->doubled;
    if (tile->top != 0 || (tile->openTop & flag))
    {
        bool32 blocked = FALSE;
        s32 lx = x & 0xFFF;
        s32 ly = y & 0xFFF;

        switch (tile_block_shape(tile))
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

/* Animation and flip for number `frame` (group * directions + direction) of a sprite that is drawn in
 * several directions, as obj_set_dir_anim numbers them. */
void sprite_dir_anim(u32 bank, u32 index, s32 frame, u8 *outRecord, u8 *outFlip)
{
    struct SpriteEntry entry;
    u32 dirMode;
    u32 allDirsDrawn;
    s32 groupStart;
    u8 attr;

    entry = *SPRITE_ENTRY(bank, index);
    dirMode = entry.dirMode;
    allDirsDrawn = entry.allDirsDrawn;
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

void room_trigger_task_destroy(struct Task *task, u32 kind)
{
    task->vtable = gRoomTriggerTaskClass;
    task_remove(task, kind);
}

struct Task *room_trigger_task_init(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gRoomTriggerTaskClass;
    return task;
}

struct Task *room_sprite_task_init(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gRoomSpriteTaskClass;
    return task;
}
