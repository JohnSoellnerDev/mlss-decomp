/* The room's sprite task (objects and buttons), its triggers, and the star that breaks up the picture before
 * a battle. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bro_contacts.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_state.h"
#include "field/field_map.h"
#include "field/field_map_load.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_state.h"
#include "field/room_build.h"
#include "field/room_camera.h"
#include "field/room_change.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "field/shot.h"
#include "gfx/canvas.h"
#include "gfx/palette_fader.h"
#include "gfx/ring_wipe.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "script/field_script.h"
#include "script/script_vars.h"
#include "struct/anim_set.h"
#include "struct/battle_params.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/canvas.h"
#include "struct/field_map.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/io_shadow.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vtable.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"

#define STAR_VERTICES   20
#define STAR_FACES      26
#define STAR_FACE_BYTES 5
#define STAR_DISTANCE   0x800 /* from the eye to its middle */
#define STAR_FULL_SCALE 240   /* it fills the screen */
#define STAR_COLOUR     0x3DE /* yellow: what the screen is filled with at the end */

extern struct Canvas *gBattleStarGfx; /* the bitmap it is drawn into */
extern s16 (*gBattleStarVerts)[3];    /* its vertices, turned: x and y on the screen, z */
extern u8 *gBattleStarFaceOrder;      /* its faces, the furthest first */
extern s16 *gBattleStarFaceDepth;     /* the depth of each face */
extern u8 gBattleStarAngleX;          /* how far it has turned about each axis */
extern u8 gBattleStarAngleY;
extern u8 gBattleStarAngleZ;
extern s16 gBattleStarScale;     /* in 1/16 */
extern u8 gBattleStarVblankSnap; /* frames the last picture took */

extern const u8 gPointModelAnimTag[];
extern const u8 gPointModelVertsTag[];
extern const u8 gPointModelOrderTag[];
extern const u8 gPointModelDepthTag[];

extern const u16 gGradientPaletteTable[];
extern const u16 gRoomBattleStartSounds[]; /* sounds by enum BattleStart: for both bros, Mario and Luigi */
extern const s16 gBattleStarVertices[][3];
extern const u8 gBattleStarFaces[][STAR_FACE_BYTES]; /* 0: triangle, else quad; then its vertices */

/* One frame of the star that turns out of the picture before a battle: a solid with 20 corners and 26 faces,
 * drawn by hand into a bitmap, until it fills the screen. */
void room_step_battle_star(struct Room *room)
{
    s32 oamIndex;
    u32 vertexNum;
    u32 faceNum;
    u32 pos;
    u32 drawn;
    s16 *vertex;
    s32 first;
    s32 second;
    u8 *order;
    s16 *depth;
    const u8 *face;
    u8 faceNumDrawn;
    u8 swapped;

    switch (room->gfxState)
    {
    case TRANSITION_STAR:
        gSys.oamHold = 1;
        gBgRequestPtr->bg0On = 0;
        task_pause(&room->script->base->task);
        if (room->fader != NULL)
            palette_fader_destroy(room->fader, 3);

        room->fader = NULL;
        field_script_free_text(room->script);
        if (room->ringWipe != NULL)
            ring_wipe_destroy(room->ringWipe, 3);

        room->ringWipe = NULL;
        if (room->map != NULL)
            field_map_destroy(room->map, 3);

        room->map = NULL;

        if (room->entryTask != NULL)
        {
            room->entryTask->vtable = gRoomTriggerTaskClass;
            task_remove(room->entryTask, 3);
        }

        room->entryTask = NULL;
        room_keep_palettes(room, ALL_PALETTES, ALL_PALETTES);
        set_vblank_handler(NULL, 0);
        DmaStop(0);
        room->gfxState++;
        break;

    case TRANSITION_STAR_SPRITES:
        if (room->oamTask != NULL)
            task_remove(room->oamTask, 3);

        room->oamTask = NULL;

        for (oamIndex = 0; oamIndex < 128; oamIndex++)
        {
            if (gSys.oam[0][oamIndex].attr2.bits.priority == 0)
                gSys.oam[0][oamIndex].attr2.bits.priority = 1;
        }

        if (room->callbacksPending)
        {
            sprites_free();
            room->callbacksPending = 0;
        }

        gBattleStarGfx = NEW(canvas_init(heap_new(sizeof(struct Canvas), 0, gPointModelAnimTag, 1),
                                         VRAM_OFFSET(BG_MAP(22)), VRAM_OFFSET(BG_MAP(21)), 15));
        gBattleStarVerts =
            heap_new_array(STAR_VERTICES * sizeof(*gBattleStarVerts), 0, gPointModelVertsTag, 1);
        gBattleStarFaceOrder = NEW(heap_new_array(STAR_FACES, 0, gPointModelOrderTag, 1));
        gBattleStarFaceDepth = NEW(heap_new_array(STAR_FACES * sizeof(s16), 0, gPointModelDepthTag, 1));

        gBattleStarAngleX = 0;
        gBattleStarAngleY = 0;
        gBattleStarAngleZ = 0;
        gBattleStarScale = 0;
        room->gfxState++;
        break;

    case TRANSITION_STAR_GRAPHICS:
        canvas_upload_map(gBattleStarGfx);
        gBgRequestPtr->bg0Vofs = 0;
        gBgRequestPtr->bg0Hofs = 0;
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
        CpuCopy32(gGradientPaletteTable, BG_PALETTE(15), PALETTE_SIZE);
        gSys.bgPalDirty |= 1 << 15;
        gBgRequestPtr->bg0On = 1;

        if (room->together || room->switching)
            play_sound(gRoomBattleStartSounds[room->battleStart], -1);
        else if (room->transitionToBattle)
            play_sound(gRoomBattleStartSounds[(room->battleBro + 1) * 6 + room->battleStart], -1);
        else
            play_sound(gRoomBattleStartSounds[(room->leader + 1) * 6 + room->battleStart], -1);

        room->gfxState++;
        break;

    case TRANSITION_STAR_GROWS:
        if (gBattleStarScale >= STAR_FULL_SCALE)
        {
            gSys.palMask = 0;

            MEM_FILL(STAR_COLOUR << 16 | STAR_COLOUR, BG_PALETTE(0), PLTT_SIZE);
            MEM_FILL(STAR_COLOUR << 16 | STAR_COLOUR, (void *)PLTT, PLTT_SIZE);
            room->gfxState++;
            gBattleStarScale = 0;
            gBattleStarAngleX = 0;
            gBattleStarAngleY = 0;
            gBattleStarAngleZ = 0;
        }
        else
        {
            canvas_fill(gBattleStarGfx, 0);
            CpuCopy16(gBattleStarVertices, gBattleStarVerts, STAR_VERTICES * sizeof(*gBattleStarVerts));

            /* turned about x, y and z, then seen in perspective */
            vertex = gBattleStarVerts[0];
            for (vertexNum = 0; vertexNum < STAR_VERTICES; vertexNum++)
            {
                vertex[1] = (gCosineTable[gBattleStarAngleX] * (first = vertex[1]) +
                             gSineTable[gBattleStarAngleX] * (second = vertex[2])) /
                            SINE_ONE;
                vertex[2] =
                    (gSineTable[gBattleStarAngleX] * -first + gCosineTable[gBattleStarAngleX] * second) /
                    SINE_ONE;
                vertex[0] = (gCosineTable[gBattleStarAngleY] * (first = vertex[0]) -
                             gSineTable[gBattleStarAngleY] * (second = vertex[2])) /
                            SINE_ONE;
                vertex[2] =
                    (gSineTable[gBattleStarAngleY] * first + gCosineTable[gBattleStarAngleY] * second) /
                    SINE_ONE;
                vertex[0] = (gCosineTable[gBattleStarAngleZ] * (first = vertex[0]) -
                             gSineTable[gBattleStarAngleZ] * (second = vertex[1])) /
                            SINE_ONE;
                vertex[1] =
                    (gSineTable[gBattleStarAngleZ] * first + gCosineTable[gBattleStarAngleZ] * second) /
                    SINE_ONE;

                vertex[2] -= STAR_DISTANCE;
                vertex[0] = DIV(-(vertex[0] * STAR_DISTANCE), vertex[2]) * gBattleStarScale / 16;
                vertex[1] = DIV(-(vertex[1] * STAR_DISTANCE), vertex[2]) * gBattleStarScale / 16;
                vertex[0] += 120;
                vertex[1] += 80;
                vertex += 3;
            }

            /* the faces are drawn from the back to the front, by the mean depth of their corners */
            order = gBattleStarFaceOrder;
            depth = gBattleStarFaceDepth;
            face = gBattleStarFaces[0];
            for (faceNum = 0; faceNum < STAR_FACES; faceNum++)
            {
                *order++ = faceNum;

                if (face[0] == 0)
                {
                    *depth++ = (gBattleStarVerts[face[1]][2] + gBattleStarVerts[face[2]][2] +
                                gBattleStarVerts[face[3]][2]) /
                               3;
                }
                else
                {
                    s16 *quadDepth = depth;
                    s32 sum = gBattleStarVerts[face[1]][2] + gBattleStarVerts[face[2]][2] +
                              gBattleStarVerts[face[3]][2] + gBattleStarVerts[face[4]][2];

                    /* sum / 4, but with the step of depth in front of it */
                    depth = quadDepth + 1;
                    if (sum < 0)
                        sum += 3;
                    *quadDepth = sum >> 2;
                }

                face += STAR_FACE_BYTES;
            }

            do
            {
                swapped = false;
                order = gBattleStarFaceOrder;
                for (pos = 0; pos < STAR_FACES - 1; pos++)
                {
                    if (gBattleStarFaceDepth[order[0]] > gBattleStarFaceDepth[order[1]])
                    {
                        u8 nearer = order[0];

                        order[0] = order[1];
                        order[1] = nearer;
                        swapped = true;
                    }

                    order++;
                }
            } while (swapped);

            order = gBattleStarFaceOrder;
            for (drawn = 0; drawn < STAR_FACES; drawn++)
            {
                faceNumDrawn = *order++;
                face = gBattleStarFaces[faceNumDrawn];

                /* both kinds of faces are left out where they show their back */
                if (face[0] == 0)
                {
                    CANVAS_DRAW_TRIANGLE_CONST(gBattleStarGfx, gBattleStarVerts[face[1]][0],
                                               gBattleStarVerts[face[1]][1], gBattleStarVerts[face[2]][0],
                                               gBattleStarVerts[face[2]][1], gBattleStarVerts[face[3]][0],
                                               gBattleStarVerts[face[3]][1], 15, (u8) true);
                }
                else
                {
                    CANVAS_DRAW_QUAD_CONST(gBattleStarGfx, gBattleStarVerts[face[1]][0],
                                           gBattleStarVerts[face[1]][1], gBattleStarVerts[face[2]][0],
                                           gBattleStarVerts[face[2]][1], gBattleStarVerts[face[3]][0],
                                           gBattleStarVerts[face[3]][1], gBattleStarVerts[face[4]][0],
                                           gBattleStarVerts[face[4]][1], 8, (u8) true);
                }
            }

            /* the longer the picture took, the further it goes on */
            canvas_make_tiles(gBattleStarGfx);
            canvas_upload_tiles(gBattleStarGfx);
            gBattleStarVblankSnap = gSys.vblankCount;
            gBattleStarScale += gBattleStarVblankSnap * 4;
            gBattleStarAngleY += gBattleStarVblankSnap * 4;
            gBattleStarAngleZ += gBattleStarVblankSnap * 4;
        }
        break;

    /* the battle can begin */
    case 4:
        heap_delete(gBattleStarFaceDepth);
        heap_delete(gBattleStarFaceOrder);
        heap_delete(gBattleStarVerts);

        if (gBattleStarGfx != NULL)
            canvas_destroy(gBattleStarGfx, 3);

        room->inTransition = 0;
        gSys.oamHold = 0;
        room->battle.fadeColour = STAR_COLOUR;

        if (!room->transitionToBattle)
            task_resume(&room->script->base->task);
        break;
    }
}

/* Is the way into a battle still going on? */
bool room_in_transition(struct Room *room)
{
    return room->inTransition != 0;
}

static inline u32 zone_script(struct RoomZone *zone)
{
    return DEF_WORD(zone->script);
}

/* Whether the object starts its script because of what bro `which` does (enum ObjTrigger). */
#define OBJ_TRIGGERED(room, target, unit, button, which)                                                     \
    (((target)->trigger == TRIGGER_TOUCH &&                                                                  \
      ((unit)->u.bro.contactIndex != (unit)->u.bro.prevContactIndex ||                                       \
       ((unit)->u.bro.contactTool != -1 && (unit)->u.bro.contactTool != (unit)->u.bro.prevContactTool))) ||  \
     ((target)->trigger == TRIGGER_DOING && ((unit)->u.bro.contactIndex != (unit)->u.bro.prevContactIndex || \
                                             (unit)->u.bro.doing != (unit)->u.bro.prevDoing)) ||             \
     (target)->trigger == TRIGGER_TOUCHING ||                                                                \
     ((((target)->trigger == TRIGGER_TALK && (button)->action == BUTTON_TALK) ||                             \
       ((target)->trigger == TRIGGER_LOOK && (button)->action == BUTTON_LOOK)) &&                            \
      room_test_keys(room, which)))

/* Starts what the bros have set off: the script of a zone, of a character or a sign, a battle with an enemy,
 * what comes out of a block, or a rock or barrel that breaks. Then keeps all positions for the next frame. */
void room_run_triggers(struct Task *task)
{
    struct Room *room = (struct Room *)task->parent;
    struct FieldObj **entries;
    struct FieldObj *front;
    struct FieldObj *back;
    u32 stopped;
    struct RoomZone *zone;
    s32 i;
    u32 start;
    u32 remaining;
    u8 notLeader;

    if (!room->inTransition)
    {
        if (room->fadeMode != FADE_NONE && !room_fade_running(room))
        {
            switch (room->fadeMode)
            {
            case FADE_OUT:
                gSys.palMask &= ~((room->fadedObjPalettes << 16) | room->fadedBgPalettes);
            /* fallthrough */
            case FADE_IN:
                room->fadedObjPalettes = 0;
                room->fadedBgPalettes = 0;
            }

            room->fadeMode = FADE_NONE;
        }

        room->keysFiltered = 0;
        entries = room->entries;
        front = room->front;
        back = room->back;
        stopped = 0;

        /* a zone waited for the end of what the bros did together */
        if (room->fastMoves)
        {
            stopped = room->pendingZone != 0;

            if (front->u.bro.button->actionSet <= ACTIONS_LOOK)
            {
                room->fastMoves = 0;
                room->front->u.bro.busy = 0;
                if (room->back != NULL)
                    room->back->u.bro.busy = 0;
            }

            if (room->pendingZone != 0 && !room->fastMoves)
            {
                field_script_start_event(room->script, zone_script(room->zones[room->pendingZone != 1]),
                                         front->index, front->u.bro.doing);
                room->pendingZone = 0;
            }
        }

        if (room->playerSteers != 0u && !stopped && !room->changingPlaces && !front->moveMode &&
            !back->moveMode)
        {
            struct RoomZone **zones;

            for (i = 0, zones = room->zones; i < 2; i++)
            {
                struct FieldObj *bro;
                struct BroButtonState *button;
                u32 zOffset;

                if (i == 0)
                    bro = room->front;
                else
                    bro = room->back;

                button = bro->u.bro.button;

                if (room->flying)
                {
                    zOffset = bro->zOffset;
                    bro->zOffset = 0;
                }

                zone = bro_find_zone(bro, room->zoneTable);
                if (room->flying)
                    bro->zOffset = zOffset;

                if (zone == NULL)
                    zone = shot_find_zone(room->shots[0], room->zoneTable);
                if (zone != NULL)
                {
                    u32 type = ZONE_TRIGGER(zone);
                    u32 always = ZONE_ALWAYS(zone);

                    if ((type <= ZONE_INSIDE || room_test_keys(room, i)) &&
                        (always == 1 || bro->u.bro.doing != bro->u.bro.prevDoing ||
                         (room->zones[0] != zone && room->zones[1] != zone)))
                    {
                        if (!room->entering && !room->backApproaches &&
                            (always == 1 || !(room->flying || room->prevFlying)))
                        {
                            u32 endsAction = ZONE_ENDS_ACTION(zone);

                            if (button->actionSet > ACTIONS_LOOK && button->actionSet != ACTIONS_MINI &&
                                endsAction == 1)
                            {
                                bros_end_pair_move(room, 0, 0);
                                room->pendingZone = endsAction << i;
                            }
                            else
                            {
                                field_script_start_event(room->script, zone_script(zone), bro->index,
                                                         bro->u.bro.doing);
                            }
                        }

                        zones[i] = zone;
                        break;
                    }

                    if (zones[i] != zone)
                        zones[i] = NULL;
                }
                else
                {
                    zones[i] = zone;
                }

                if (stopped)
                    break;
            }
        }

        if (room->phase >= ROOM_ENTER && room->phase <= ROOM_PLAY)
        {
            {
                struct FieldObj *bro = front;
                struct BroButtonState *button = bro->u.bro.button;

                i = 0;
                while (1)
                {
                    if (bro->u.bro.contactIndex != -1)
                    {
                        struct FieldObj *touched = entries[bro->u.bro.contactIndex];

                        switch (touched->type)
                        {
                        case FIELD_OBJ_BRO:
                            if (room->joinsOnTouch)
                                break;
                            /* fallthrough */

                        case FIELD_OBJ_CHAR:
                            if (touched->defWord1.word != 0 && touched->interacts && bro->u.bro.meetsChars &&
                                OBJ_TRIGGERED(room, touched, bro, button, i))
                            {
                                room_start_obj_script(room, bro, touched);
                                i = 2;
                            }
                            break;

                        case FIELD_OBJ_BOARD:
                            if (touched->defWord1.word != 0 && touched->interacts && bro->u.bro.meetsBoards &&
                                OBJ_TRIGGERED(room, touched, bro, button, i))
                            {
                                room_start_obj_script(room, bro, touched);
                                i = 2;
                            }
                            break;

                        case FIELD_OBJ_BLOCK:
                            if (!touched->u.block.hittable || touched->u.block.bumpStep != -1)
                                break;
                            if (!bro->u.bro.meetsBlocks)
                                break;

                            if (obj_contact_word(bro) & OBJ_ABOVE)
                                block_start_bump(touched);
                            if (touched->u.block.fromMap)
                            {
                                if (touched->u.block.hitsLeft <= 0)
                                    break;
                                if (!(obj_contact_word(bro) & OBJ_ABOVE))
                                    break;

                                if (touched->visible)
                                {
                                    bool given = block_roll_drop(touched, bro->index);

                                    room_show_popup_above(room, touched, touched->u.block.drop, given, 0,
                                                          true);
                                    room_build_item_message(room, 0, touched->u.block.drop,
                                                            touched->u.block.dropCount,
                                                            touched->sprite->y < 64);
                                }
                                else
                                {
                                    OBJ_CALL(touched, showSprite);
                                    play_sound(SOUND_HIDDEN_BLOCK, -1);
                                }
                            }
                            else if (obj_contact_word(bro) & OBJ_ABOVE)
                            {
                                room_start_obj_script(room, bro, touched);
                            }
                            break;

                        case FIELD_OBJ_ENEMY:
                            if (room->phase != ROOM_PLAY)
                                break;

                            if (!bro->u.bro.meetsEnemies)
                            {
                                if (i != 0)
                                    break;
                                if (room->pairMove != PAIR_MOVE_BARREL)
                                    break;
                                if (!(bro->u.bro.contact & OBJ_BELOW))
                                    break;
                            }

                            if (bro->u.bro.contactTool != TOOL_NONE && bro->u.bro.contactTool != TOOL_HAMMER)
                                break;

                            if (bro->u.bro.contact & OBJ_BELOW)
                            {
                                if (i == 0 && bro->u.bro.inBarrel)
                                {
                                    start = BATTLE_START_TOUCH;
                                }
                                else if (touched->u.enemy.spiked == 1)
                                {
                                    start = gParty->bros[bro->index].gearStat[WORN_BADGE_EFFECT] == 1
                                                ? BATTLE_START_SPIKE_GEAR
                                                : BATTLE_START_SPIKED;
                                }
                                else
                                {
                                    start = BATTLE_START_STOMP;
                                }
                            }
                            else if (bro->action >= BRO_HAMMER_HIT_HIGH && bro->action <= BRO_HAMMER_HIT_LOW)
                            {
                                start = BATTLE_START_HAMMER;
                            }
                            else if ((room->together && bro->index != room->leader) ||
                                     touched->u.enemy.spinStep == TOSS_SPIN)
                            {
                                start = BATTLE_START_CAUGHT;
                            }
                            else
                            {
                                start = BATTLE_START_TOUCH;
                            }

                            notLeader = 0;
                            if (!room->together)
                                notLeader = (u32) - (bro->index ^ room->leader) >> 31; /* not the leader */
                            room_meet_enemy(room, start, bro, touched, notLeader);
                            room->front->speedX = room->front->speedY = 0;

                            if (room->back != NULL)
                                room->back->speedX = room->back->speedY = 0;
                            bro->u.bro.contactIndex = -1;
                            return;

                        case FIELD_OBJ_ROCK:
                            if (bro->u.bro.contactTool != TOOL_HAMMER)
                                break;

                            /* the rock is too hard for his hammer */
                            if (hammer_level(room) <= (touched->defWord1.word & 3))
                                break;

                            touched->state = OBJ_STATE_PLAY;
                            sprite_set_anim(touched->sprite, ANIM_BREAKS, 0, NULL, 0);
                            touched->sprite->flags.mode = ANIM_VANISH;
                            obj_set_active(touched, 0);
                            SET_GAME_FLAG(FLAG_ROCK_BROKEN(touched->defWord1.bits.flagId), true);
                            break;

                        case FIELD_OBJ_BARREL:
                            if (bro->u.bro.contactTool != TOOL_HAMMER)
                                break;

                            touched->state = OBJ_STATE_PLAY;
                            sprite_set_anim(touched->sprite, ANIM_BREAKS, 0, NULL, 0);
                            touched->sprite->flags.mode = ANIM_HOLD_LAST;
                            obj_set_active(touched, 0);
                            break;
                        }
                    }

                    i++;
                    if (i > 1)
                        break;

                    if (i == 1)
                    {
                        bro = room->back;
                        button = bro->u.bro.button;
                    }
                }
            }
        }
    }

    /* (meant are prevScrollX and prevScrollY) */
    room->prevScrollX = room->prevScrollX = room->scrollX;
    entries = room->entries;
    remaining = room->entryCount;
    for (; remaining != 0; remaining--, entries++)
    {
        OBJ_CALL(*entries, storePrevious);
    }

    for (i = 0; i < ROOM_SHOTS; i++)
        shot_store_previous(room->shots[i]);
}

#define ICON_SWAP_FRAMES 9u /* the icons of the buttons change places */

/* Where the hammer's head is among the parts of the sprite, for each direction: a hit, one high up, and both
 * for mini Mario */
extern const u8 gHammerHeadNodes[];

/* Draws the bros' button icons and the sprites of the map. The hammer's head is brought in front of what it
 * hits. */
void room_draw_sprites(struct Task *task)
{
    struct Room *room = (struct Room *)task->parent;
    u16 *oam;
    u32 nodesBefore;
    struct FieldObj *target;
    struct OamNode *node;
    struct FieldObj *front;
    struct FieldObj *back;
    u32 rowStart;
    struct FieldObj *hammerBro;
    s32 i;

    field_script_update_sprites(room->script);
    oam = gSys.oamCur;

    if (room->iconsY > ICONS_HIDDEN_Y)
    {
        u32 index = room->leader;
        s32 icons;
        u32 small;

        if ((room->leftBro == NO_BRO_LEFT && (gSys.keyMask & START_BUTTON) != 0) ||
            (room->together || room->changingPlaces))
        {
            icons = 2;
        }
        else
        {
            icons = 1;
        }

        for (i = 0; i < icons; i++)
        {
            small = 0;
            if (i == 1 && room->shrinksOtherButton && !room->together && !room->changingPlaces)
                small = 1;
            oam = room_draw_button(task, oam, index, small);
            index ^= 1;
        }
    }

    if (room->iconSwap != 0u)
    {
        room->iconSwap++;
        if (room->iconSwap == ICON_SWAP_FRAMES)
            room->iconSwap = 0;
    }

    sprites_draw();
    hammerBro = NULL;
    front = room->front;
    back = room->back;

    if (front->spriteKind == BRO_SPRITE_MARIO_HAMMER || front->spriteKind == BRO_SPRITE_MINI_MARIO_HAMMER)
        hammerBro = front;
    else if (front->spriteKind == BRO_SPRITE_LUIGI_HAMMER)
        hammerBro = front;
    else if (back->spriteKind == BRO_SPRITE_MARIO_HAMMER || back->spriteKind == BRO_SPRITE_LUIGI_HAMMER)
        hammerBro = back;

    if (hammerBro &&
        ((hammerBro->action >= BRO_HAMMER_HIT_HIGH && hammerBro->action <= BRO_HAMMER_HIT_LOW) ||
         (hammerBro->action >= BRO_SHRINK_SWING && hammerBro->action <= BRO_GROW_SETTLE) ||
         (hammerBro->action >= BRO_BURY_SWING && hammerBro->action <= BRO_BURY_PAUSE) ||
         (hammerBro->action >= BRO_SQUASH_LUIGI_SWING && hammerBro->action <= BRO_SQUASH_LUIGI_RECOVER) ||
         (hammerBro->action >= BRO_SQUASH_MARIO_SWING && hammerBro->action <= BRO_SQUASH_MARIO_RECOVER)))
    {
        u32 dir = hammerBro->dir;

        /* seen from the front or the side, once the hammer has come down */
        if (dir > DIR8_UP_RIGHT &&
            ((u16)dir <= DIR8_LEFT && (hammerBro->sprite->anim > 4 || hammerBro->sprite->frame > 4)))
        {
            if (hammerBro->action >= BRO_HAMMER_HIT_HIGH && hammerBro->action <= BRO_HAMMER_HIT_LOW)
                target = room->entries[hammerBro->u.bro.contactIndex];
            else
                target = front;

            if (hammerBro->action == BRO_HAMMER_HIT_HIGH)
            {
                if (hammerBro->spriteKind == BRO_SPRITE_MINI_MARIO_HAMMER)
                    rowStart = 3 * 8;
                else
                    rowStart = 1 * 8;
            }
            else if (hammerBro->spriteKind == BRO_SPRITE_MINI_MARIO_HAMMER)
            {
                rowStart = 2 * 8;
            }
            else
            {
                rowStart = 0;
            }

            /* the part of his sprite that is the hammer's head */
            node = hammerBro->sprite->oamNodes;
            for (nodesBefore = gHammerHeadNodes[rowStart + hammerBro->dir]; nodesBefore != 0; nodesBefore--)
                node = node->next;

            node->key = target->sprite->oamNodes->key - 1;
        }
    }

    {
        struct ObjListHead *head = OBJ_LISTS;
        struct OamNode *list = head->oamCur;
        struct FieldObj **entry = room->entries;
        s32 j;

        for (j = 0; j < room->entryCount; j++, entry++)
        {
            if (*entry)
                list = OBJ_CALL(*entry, emitShadow, list, room->entries);
        }

        head->oamCur = list;
    }

    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

extern const s16 gButtonIconPlaces[]; /* x and y of the front bro's button, of the other one's */

/* the same for each of 8 steps while they change places: x, y and 0 */
extern const s16 gButtonIconSwapPlaces[];

/* x and y of the picture of an action (enum BroButton) in the frame */
extern const s8 gButtonPictureOffsets[];
extern const u16 gButtonPictureAttrs[]; /* and its shape and size (attributes 0 and 1) */

/* The tiles of the buttons */
#define BUTTON_FRAME_TILE(index)   ((index) * 16 + 70)
#define BUTTON_LETTER_TILE(second) ((second) * 4 + 102)
#define BUTTON_ACTION_TILE(index)  ((index) * 32 + 110)
#define BUTTON_CROSS_TILE(index)   ((index) * 32 + 126)

#define BUTTON_PALETTE OAM_PALETTE(14)

/* Draws the button of a bro: the cross over it if it is blocked, what it does, its letter and the frame, two
 * thirds as big with `small`. While the bros change places the two buttons go around each other. */
u16 *room_draw_button(struct Task *task, u16 *oam, u32 broIndex, u32 small)
{
    struct Room *room = (struct Room *)task->parent;
    struct FieldObj *bro = room->entries[broIndex];
    s32 second = !bro->u.bro.leads;
    u32 x;
    u32 y;
    u32 actionX;
    u32 actionY;
    u32 affine;
    u32 tile;
    u32 tileAttr;

    if (room->iconSwap == 0u)
    {
        x = room->iconsX + gButtonIconPlaces[second * 2];
        y = room->iconsY + gButtonIconPlaces[second * 2 + 1];
    }
    else
    {
        x = room->iconsX + gButtonIconSwapPlaces[second * 24 + room->iconSwap * 3];
        y = room->iconsY + gButtonIconSwapPlaces[second * 24 + room->iconSwap * 3 + 1];
    }

    if (bro->u.bro.button->blocked)
    {
        oam[0] = OAM_Y(y + 11);
        oam[1] = OAM_X(x + 9) | OAM_SIZE(1);
        oam[2] = BUTTON_CROSS_TILE((s32)broIndex) | BUTTON_PALETTE;
        oam += 4;
    }

    actionX = gButtonPictureOffsets[bro->u.bro.button->action * 2] + x;
    actionY = gButtonPictureOffsets[bro->u.bro.button->action * 2 + 1] + y;
    affine = small ? OAM_AFFINE_ON : 0;
    oam[0] = affine | gButtonPictureAttrs[bro->u.bro.button->action * 2] | OAM_Y(actionY);
    oam[1] = gButtonPictureAttrs[bro->u.bro.button->action * 2 + 1] | OAM_X(actionX);
    tile = BUTTON_ACTION_TILE(broIndex);

    if (bro->u.bro.button->action == BUTTON_LOOK && (gSys.updateCount & 8))
        tileAttr = (tile + 16) | BUTTON_PALETTE; /* it blinks */
    else
        tileAttr = tile | BUTTON_PALETTE;

    oam[2] = tileAttr;

    oam += 4;
    oam[0] = OAM_Y(y - (small * 2 - 16)) | affine;
    oam[1] = OAM_X(x + small * 2) | OAM_SIZE(1);
    oam[2] = BUTTON_LETTER_TILE(second) | BUTTON_PALETTE;

    oam += 4;
    oam[0] = affine | OAM_Y(y);
    oam[1] = OAM_X(x) | OAM_SIZE(2);
    oam[2] = BUTTON_FRAME_TILE((s32)broIndex) | BUTTON_PALETTE;
    oam += 4;

    if (small)
    {
        /* affine matrix 0 of the bank being built */
        gSys.oam[gSys.oamBank][0].attr3 = FIXED(1.5);
        gSys.oam[gSys.oamBank][1].attr3 = 0;
        gSys.oam[gSys.oamBank][2].attr3 = 0;
        gSys.oam[gSys.oamBank][3].attr3 = FIXED(1.5);
    }

    return oam;
}

/* The tile has no block above its floor there. */
#define NO_BLOCK_ABOVE()          \
    do                            \
    {                             \
        *blockBottom = NO_HEIGHT; \
        *blockTop = NO_HEIGHT;    \
    } while (0)

/* The tile at (x, y) and its heights there: floor, and bottom and top of the block above it (NO_HEIGHT
 * without one). A block whose top is open has no end there if `openTops` is set. Blocks that fill only a part
 * of the cell count in that part; `withSlopes` adds the height of the slopes. */
struct MapTile *map_tile_heights(struct FieldMap *map, s32 x, s32 y, s32 *floor, s32 *blockBottom,
                                 s32 *blockTop, BoolArg withSlopesArg, BoolArg openTopsArg)
{
    struct MapTile *tile;
    u32 withSlopes = withSlopesArg.value;
    u32 openTops = openTopsArg.value;

    tile = field_map_tile_at(map, TO_CELL(x), TO_CELL(y));
    *floor = TILE_HEIGHT(tile, floor);

    if (tile->top != 0 || (tile->openTop & openTops))
    {
        bool32 outside = false;
        s32 cellX = CELL_REST(x);
        s32 cellY = CELL_REST(y);

        switch (tile_block_shape(tile))
        {
        case BLOCK_BACK_HALF:
            if (cellY >= ONE_CELL / 2)
                outside = true;
            break;
        case BLOCK_FRONT_HALF:
            if (cellY < ONE_CELL / 2)
                outside = true;
            break;
        case BLOCK_RIGHT_HALF:
            if (cellX < ONE_CELL / 2)
                outside = true;
            break;
        case BLOCK_LEFT_HALF:
            if (cellX >= ONE_CELL / 2)
                outside = true;
            break;
        case BLOCK_BACK_RIGHT:
            if (cellX < cellY)
                outside = true;
            break;
        case BLOCK_FRONT_RIGHT:
            if (cellX < PIXELS(15) - cellY)
                outside = true;
            break;
        case BLOCK_BACK_LEFT:
            if (cellX > PIXELS(15) - cellY)
                outside = true;
            break;
        case BLOCK_FRONT_LEFT:
            if (cellX > cellY)
                outside = true;
            break;
        }

        if (outside)
        {
            NO_BLOCK_ABOVE();
        }
        else
        {
            s32 top;

            *blockBottom = *floor + TILE_HEIGHT(tile, height);

            if (!(tile->openTop & openTops))
                top = *blockBottom + TILE_HEIGHT(tile, top);
            else
                top = ENDLESS_HEIGHT;

            *blockTop = top;
        }
    }
    else
    {
        NO_BLOCK_ABOVE();
    }

    if (withSlopes)
    {
        switch ((u32)tile->floorSlope)
        {
        case TILE_RISES_RIGHT:
            *floor += IN_CELL(x);
            break;
        case TILE_RISES_LEFT:
            *floor += ONE_CELL - IN_CELL(x);
            break;
        case TILE_RISES_BACK:
            *floor += ONE_CELL - IN_CELL(y);
            break;
        }

        switch ((u32)tile->blockShape)
        {
        case TILE_RISES_RIGHT:
            *blockTop += IN_CELL(x);
            break;
        case TILE_RISES_LEFT:
            *blockTop += ONE_CELL - IN_CELL(x);
            break;
        case TILE_RISES_BACK:
            *blockTop += ONE_CELL - IN_CELL(y);
            break;
        }
    }

    return tile;
}

/* Animation and flip for number `frame` (group * directions + direction) of a sprite that is drawn in
 * several directions, as obj_set_dir_anim numbers them. */
void sprite_dir_anim(u32 bank, u32 index, s32 frame, u8 *outRecord, u8 *outFlip)
{
    struct SpriteEntry entry = *SPRITE_ENTRY(bank, index);
    u32 dirMode = entry.dirMode;
    u32 allDirsDrawn = entry.allDirsDrawn;
    s32 groupStart;
    u8 attr;

    if (dirMode != 0)
    {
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
        *outRecord = groupStart + FRAME_ANIM(attr);
        *outFlip = FRAME_FLIPPED(attr);
    }
    else
    {
        *outRecord = frame;
        *outFlip = 0;
    }
}

void room_trigger_task_destroy(struct Task *task, u32 flags)
{
    task->vtable = gRoomTriggerTaskClass;
    task_remove(task, flags);
}

struct Task *room_trigger_task_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gRoomTriggerTaskClass;
    return task;
}

struct Task *room_sprite_task_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gRoomSpriteTaskClass;
    return task;
}
