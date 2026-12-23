/* Field commands: conditions, the bros, the display and its fades, the map, the camera, changing rooms and
 * moving objects. */

#include "global.h"
#include "field/bros/bros_battle_start.h"
#include "field/bros/bros_spin_jump.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_surf.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/obj_tween.h"
#include "field/room_camera.h"
#include "field/room_change.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "menu/gear.h"
#include "menu/items.h"
#include "script/field_room_cmds.h"
#include "script/field_script.h"
#include "script/script_vars.h"
#include "script/shared_cmds.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/room.h"
#include "struct/script.h"

/* A speed in a script command: pixels a frame, or sixteenths with bit 6 set */
#define SCRIPT_SPEED(value) (((value) & 0x40) ? (((value) & 0xF) << 4) : ((value) << 8))

/* Arguments of cmd_change_room and cmd_change_room_cells */
struct ChangeRoomArgs
{
    u16 room;
    u16 unk2;
    s32 flags; /* bit 0: the bros walk in from the edge, bit 1: a bro who is on his own stays where he is */
    u8 dir;
    u8 filler9[3];
    s32 x;
    s32 y;
    s32 z;
    s8 music; /* ENTER_MUSIC_* or a song */
    u8 filler19[3];
    s32 script; /* -1: none */
};

/* Arguments of cmd_place_at_point */
struct PlaceArgs
{
    s32 inTiles; /* nonzero: x/y/z are in 16-pixel tiles; low 4 bits clear: on the tile's centre */
    s32 x;
    s32 y;
    s32 z;
    s32 unk10;
    s32 warp; /* obj_place's copy flag: the position becomes the object's base too */
    s32 relative; /* add to the object's position instead of setting it */
};

/* Arguments of cmd_set_var_direction; from and to are entries of the room */
struct VarDirCmd
{
    s16 var;
    u16 unk2;
    u32 flag;
    u32 from;
    u32 to;
};

/* The thread waits until its object's move ends. */
void script_wait_for_move(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                          u32 unused)
{
    thread->flags |= SCRIPT_WAIT_MOVE;
}

/* Script command: jumps to block[2] if watch condition block[0] answers block[1]. */
s8 cmd_branch_if_condition(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                           u32 *args)
{
    struct ScriptWatch *watch = &gFieldScript->query;

    ScriptCondition *table;
    u8 result;
    if (obj != NULL)
        watch->obj = obj;
    table = (ScriptCondition *)gScriptConditions;
    result = table[args[0]](SCRIPT_ROOM(script), watch);
    if (result == args[1])
        thread->pc = args[2];
    return 1;
}

/* Script command: turns off watch args[1]. A nonzero args[0] does nothing. */
s8 cmd_stop_watch(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    u32 flag = *args++;

    if (flag == 0)
        gFieldScript->watchMask &= ~(1 << *args);
    return 1;
}

/* Script command: says what a watch is about. args: the watch, flags, an entry index. With flag bit 1 the
 * entry is what has to be in box (flag bit 0), and an index past the last entry stands for the active
 * bro, or the leading one when it is odd. Without it the entry is the object the watch is for. */
s8 cmd_set_watch_object(struct ScriptTask *script, void *unused, s32 *args)
{
    struct FieldScriptState **state = &gFieldScript;
    s32 index = *args++;
    struct ScriptWatch *watch = &(*state)->watches[index];
    u32 flags = *args++;
    u32 one = 1;
    struct WatchBox *box = &watch->boxes[flags & one];

    if (flags & 2)
    {
        u8 *count = &SCRIPT_ROOM(script)->entryCount;
        s32 entryId = *args;

        if (entryId >= *count)
        {
            watch->useLeader = entryId & one;
            entryId = 0xFF;
        }
        box->entry = entryId;
    }
    else
    {
        s32 entryId = *args;

        watch->obj = *(SCRIPT_ROOM(script)->entries + entryId);
    }
    return 1;
}

/* Script command: stores the keys pressed at the touched object in script variable args[0]. */
s8 cmd_set_var_contact_keys(struct ScriptTask *script, struct ScriptThread *thread, s32 *args, u32 *vars)
{
    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[0], SCRIPT_ROOM(script)->contactKeys);
    return 1;
}

/* Script command: stores the address of the map cell at (args[2], args[3]) in script variable args[0].
 * The point is in pixels when args[1] is set, else in cells. */
s8 cmd_set_var_map_cell(struct ScriptTask *script, struct ScriptThread *thread, s32 *args, u32 *vars)
{
    void *tile;

    if (args[1] != 0)
    {
        args[2] >>= 4;
        args[3] >>= 4;
    }
    tile = field_map_tile_at(SCRIPT_ROOM(script)->map, args[2], args[3]);
    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, args[0], (u32)tile);
    return 1;
}

/* Script command: stores the direction (one of 8) from one entry to another in a script variable. With
 * flag set the variable gets garbage. */
s8 cmd_set_var_direction(struct ScriptTask *script, struct ScriptThread *thread, struct VarDirCmd *cmd,
                         u32 *vars)
{
    struct FieldObj *from = SCRIPT_ROOM(script)->entries[cmd->from];
    struct FieldObj *to = SCRIPT_ROOM(script)->entries[cmd->to];
    u32 direction;

    if (cmd->flag == 0)
        direction = direction_octant(script->ctx, from->posX, from->posY, to->posX, to->posY);
    set_var(vars, thread->vars, gGameVars->roomFlags, NULL, cmd->var, direction);
    return 1;
}

/* Script command: updates the enemies' children at once when *mode is 0. */
s8 cmd_update_enemies(struct ScriptTask *script, void *unused, u32 *args)
{
    if (*args == 0)
        room_revive_enemies(SCRIPT_ROOM(script));
    return 1;
}

/* Script command: waits until neither bro is in the middle of an action. */
s8 cmd_wait_bros_action(struct ScriptTask *script, struct ScriptThread *thread)
{
    u32 result;

    if (bros_in_technique(SCRIPT_ROOM(script)) == 0)
    {
        result = 1;
    }
    else
    {
        thread->pc = thread->cmdStart;
        result = 0;
    }
    return result;
}

/* Script command: waits until the room's transition is over. */
s8 cmd_wait_room_transition(struct ScriptTask *script, struct ScriptThread *thread)
{
    u32 result;

    if (room_in_transition(SCRIPT_ROOM(script)) == 0)
    {
        result = 1;
    }
    else
    {
        thread->pc = thread->cmdStart;
        result = 0;
    }
    return result;
}

/* Script command: 0 starts the end of a room transition, 1 starts the map's line scroll, 2 stops it. */
s8 cmd_room_display(struct ScriptTask *script, void *unused, u32 *args)
{
    s32 op = *args++;

    switch (op)
    {
    case 0:
        room_start_battle_transition(SCRIPT_ROOM(script), *args, 0);
        break;
    case 1:
        room_start_waves(SCRIPT_ROOM(script), 0);
        break;
    case 2:
        room_stop_waves(SCRIPT_ROOM(script));
        break;
    }
    return 1;
}

/* Script command: sets what the bros are doing together (enum PairMove); 5 does nothing. */
s8 cmd_set_pair_move(struct ScriptTask *script, void *unused, u32 *args)
{
    u32 mode = *args;

    if (mode != 5)
        bros_set_pair_move_unstuck(SCRIPT_ROOM(script), mode);
    return 1;
}

/* Script command: starts one of the bros' special poses and moves; numbers below 5 are pair moves as in
 * cmd_set_pair_move. */
s8 cmd_control_pair(struct ScriptTask *script, void *unused, u32 *args)
{
    u32 mode = *args;

    switch (mode)
    {
    case 5:
        bros_ready_surf(SCRIPT_ROOM(script));
        break;
    case 6:
        bros_start_surf(SCRIPT_ROOM(script));
        break;
    case 7:
        bros_end_surf(SCRIPT_ROOM(script));
        break;
    case 8:
        bros_surf_into_whirlpool(SCRIPT_ROOM(script), 1);
        break;
    case 9:
        room_set_hammer_color(SCRIPT_ROOM(script));
        break;
    case 10:
        front_bro_end_tool(SCRIPT_ROOM(script));
        break;
    case 11:
        bros_stop_surf(SCRIPT_ROOM(script));
        break;
    default:
        bros_set_pair_move(SCRIPT_ROOM(script), mode, 0);
        break;
    }
    return 1;
}

/* Script command: lets the spinning bros land on the object below them (0), or rise from it (2). 1 and 3
 * wait until that is over. */
s8 cmd_pair_land_on_entry(struct ScriptTask *script, struct ScriptThread *thread, s32 *args)
{
    s32 cmd_word = *args;
    s32 mode = (cmd_word >> 1) & 0xF;

    switch (mode)
    {
    case 0:
        switch (cmd_word & 1)
        {
        case 0:
            bros_spin_onto_peg(SCRIPT_ROOM(script));
            break;
        case 1:
            /* 1 while the pair is still in state 0x27/0x28 */
            if (bros_on_peg(SCRIPT_ROOM(script)) != 0)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
            break;
        }
        break;
    case 1:
        switch (mode & cmd_word)
        {
        case 0:
            bros_spin_into_whirl(SCRIPT_ROOM(script));
            break;
        case 1:
            /* 1 while the pair is still in state 0x2A/0x2B */
            if (bros_in_whirl(SCRIPT_ROOM(script)) != 0)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
            break;
        }
        break;
    }
    return 1;
}

/* Script command: waits until the bros are together. */
s8 cmd_wait_bros_together(struct ScriptTask *script, struct ScriptThread *thread, u32 *args)
{
    u32 result;

    if (SCRIPT_ROOM(script)->together)
    {
        result = 1;
    }
    else
    {
        thread->pc = thread->cmdStart;
        result = 0;
    }
    return result;
}

/* Script command: whether the player may switch the leader. */
s8 cmd_allow_switch(struct ScriptTask *script, void *unused, u32 *flag)
{
    struct Room *room = SCRIPT_ROOM(script);
    u32 value = *flag;

    room->maySwitch = value;
    return 1;
}

/* Script command: jumps to args[1] if the bros have no items and no gear (args[0] = 1), or some (0). */
s8 cmd_branch_if_inventory_empty(void *unused0, struct ScriptThread *thread, u32 *args)
{
    u32 found = item_list_fill(NULL, ITEM_ANYWHERE, BAG_ITEMS);
    u32 match;
    u32 expect;

    if (found == 0)
    {
        found = gear_list_fill(0, NULL, 1);
        if (found == 0)
            found = gear_list_fill(1, NULL, 1);
    }
    match = 0;
    if (found == 0)
        match = 1;
    expect = *args++;
    if (match == expect)
        thread->pc = *args;
    return 1;
}

/* Script command: 0 asks for the Game Over screen, 1 for the ending. */
s8 cmd_end_game(struct ScriptTask *script, void *unused, u32 *args)
{
    switch (*args)
    {
    case 0:
        room_request_game_over(SCRIPT_ROOM(script));
        break;
    case 1:
        room_request_ending(SCRIPT_ROOM(script));
        break;
    }
    return 1;
}

/* Script command: opens menu args[0], the save menu for -0x20. */
s8 cmd_open_menu(struct ScriptTask *script, void *unused, s32 *args)
{
    s32 value = *args;

    if (value != -0x20)
        room_request_menu(SCRIPT_ROOM(script), value);
    else
        room_request_save_menu(SCRIPT_ROOM(script));
    return 0;
}

/* Script command: 0 goes on with a fade that is on hold, 1 does so in the other direction, 2 puts the
 * running one on hold. */
s8 cmd_control_fade(struct ScriptTask *script, void *unused, s32 *args)
{
    s32 mode = *args;

    switch (mode)
    {
    case 0:
    case 1:
        room_resume_fade(SCRIPT_ROOM(script), mode);
        break;
    case 2:
        room_hold_fade(SCRIPT_ROOM(script));
        break;
    }
    return 1;
}

/* Script command: waits until the running fade or wipe is over. */
s8 cmd_wait_fade(struct ScriptTask *script, struct ScriptThread *thread)
{
    u32 result;

    if ((u8)room_fade_running(SCRIPT_ROOM(script)) != 1)
    {
        result = 1;
    }
    else
    {
        thread->pc = thread->cmdStart;
        result = 0;
    }
    return result;
}

/* Script command: fades the palettes of two masks (block[5], block[6]) to or from a colour of red, green
 * and blue parts in block[1] frames. */
s8 cmd_fade_palettes_to_colour(struct ScriptTask *script, void *unused, u32 *args)
{
    struct Room *room = SCRIPT_ROOM(script);
    u32 flags = args[0];
    u32 mode = 1;
    u32 drawArgA;
    u32 drawArgB;

    if (flags != 0)
        mode = 2;
    drawArgA = args[1];
    drawArgB = args[2];
    drawArgB |= args[3] << 5;
    drawArgB |= args[4] << 10;
    drawArgB <<= 16;
    drawArgB >>= 16;
    room_start_fade(room, mode, drawArgA, drawArgB, (u16)args[5], (u16)args[6]);
    return 1;
}

/* Script command: like cmd_fade_palettes_to_colour with black, or white with bit 1 of the flags. */
s8 cmd_fade_palettes(struct ScriptTask *script, void *unused, u32 *args)
{
    u32 flags = args[0];
    u32 limitFlag = flags & 2;
    u32 modeFlag;
    u32 limit = 0;
    u32 mode;
    struct Room *room;

    if (limitFlag)
        limit = 0x7FFF;
    room = SCRIPT_ROOM(script);
    modeFlag = flags & 1;
    mode = 1;
    if (modeFlag)
        mode = 2;
    room_start_fade(room, mode, args[1], limit, (u16)args[2], (u16)args[3]);
    return 1;
}

/* Script command: fades the whole screen in or out from black (0, 1) or white (2, 3), or starts a circle
 * wipe around the first bro (4, 5). */
s8 cmd_fade_screen(struct ScriptTask *script, void *unused, u32 *args)
{
    u16 mode = 0;
    u32 limit;
    s32 x;
    s32 y;

    switch (*args++)
    {
    case 0:
        mode = 1;
        limit = 0;
        break;
    case 1:
        mode = 2;
        limit = 0;
        break;
    case 2:
        mode = 1;
        limit = 0xFFFF;
        break;
    case 3:
        mode = 2;
        limit = 0xFFFF;
        break;
    case 5:
        mode = 1;
    case 4:
        room_entry_screen_pos(SCRIPT_ROOM(script), SCRIPT_ROOM(script)->front->index, &x, &y);
        room_start_circle_wipe(SCRIPT_ROOM(script), mode + 6, *args, x, y - 16);
        return 1;
    default:
        mode = *args;
        break;
    }
    room_start_fade(SCRIPT_ROOM(script), mode, *args, limit, 0xFFFF, 0xFFFF);
    return 1;
}

/* Script command: bit 0 of the argument says whether the camera is centred; with bit 1 nothing changes. */
s8 cmd_set_camera_centered(struct ScriptTask *script, void *unused, u32 *args)
{
    if ((((s32)*args >> 1) & 1) == 0)
    {
        SCRIPT_ROOM(script)->cameraCentered = *args;
    }
    return 1;
}

/* Script command: marks change args[0] of the current map as made or not (args[1]), for the next time the
 * map is loaded. */
s8 cmd_set_map_change_flag(void *unused0, void *unused1, s32 *args)
{
    set_flag(NULL, NULL, MAP_CHANGE_FLAG_BASE + gMapChanges[gAreaLayerCfg.changeSet].list[args[0]].flag,
             args[1]);
    return 1;
}

/* Script command: waits until the shake is over. */
s8 cmd_wait_shake(void *unused, struct ScriptThread *thread, u32 *args)
{
    if (gFieldScript->shakeCount != 0 || gFieldScript->shakeMode != SHAKE_OFF)
    {
        thread->pc = thread->cmdStart;
        return 0;
    }
    return 1;
}

/* Script command: lets the shake end once the offset is back near 0. */
s8 cmd_stop_shake(void *unused0, void *unused1, u32 *args)
{
    gFieldScript->shakeMode = SHAKE_SETTLE;
    return 1;
}

/* Script command: gives map sprite args[0] the value args[4]. */
s8 cmd_stop_map_palette_anim(struct ScriptTask *script, void *unused, u8 *args)
{
    field_map_stop_palette_anim(SCRIPT_ROOM(script)->map, args[0], args[4]);
    return 1;
}

/* Script command: makes map sprite args[0]. */
s8 cmd_start_map_palette_anim(struct ScriptTask *script, void *unused, u8 *args)
{
    field_map_start_palette_anim(SCRIPT_ROOM(script)->map, args[0]);
    return 1;
}

/* Script command: starts animation args[0] of the map. */
s8 cmd_start_map_animation(struct ScriptTask *script, void *unused, u16 *args)
{
    field_map_start_tile_anim(SCRIPT_ROOM(script)->map, args[0]);
    return 0;
}

/* Script command: makes change args[0] of the map. */
s8 cmd_change_map(struct ScriptTask *script, void *unused, u16 *args)
{
    field_map_make_change(SCRIPT_ROOM(script)->map, args[0]);
    return 0;
}

/* Script command: waits while a motion that this thread started runs. */
s8 cmd_wait_motion(void *unused, struct FieldObj *obj, struct ScriptThread *thread)
{
    struct MotionSlot *slot = gFieldScript->motions;
    s32 i;

    for (i = 0; i < 4; i++)
    {
        if ((gFieldScript->motionMask >> i) & 1)
        {
            if (obj != NULL)
            {
                if (obj->index + FIELD_THREAD_OBJECT == slot->owner)
                {
                    thread->pc = thread->cmdStart;
                    return 0;
                }
            }
            else if (gFieldScript->curThread == slot->owner)
            {
                thread->pc = thread->cmdStart;
                return 0;
            }
        }
        slot++;
    }
    return 1;
}

/* Script command: scrolls the camera to the leading bro, at speed args[1], or in args[1] frames when
 * args[0] is set. */
s8 cmd_scroll_to_leader(struct ScriptTask *script, struct ScriptThread *thread, s32 *args)
{
    s32 x;
    s32 y;
    u32 bit;

    if (args[0] == 0)
        args[1] = SCRIPT_SPEED(args[1]);
    bit = SCRIPT_ROOM(script)->leader;
    room_entry_screen_pos(SCRIPT_ROOM(script), bit, &x, &y);
    room_start_scroll(SCRIPT_ROOM(script), args[0] + 1, 1, x - 0x78, y - 0x64, (s16)args[1]);
    thread->flags |= SCRIPT_WAIT_SCROLL;
    return 0;
}

static inline u16 bg2_speed_bits(s32 speed)
{
    return (speed << 6) | AREA_BG1_MODE | AREA_BG2_MOVABLE;
}

static inline u16 bg1_speed_bits(s32 speed)
{
    return speed << 8;
}

/* Script command: how fast BG1 (args[1]) and BG2 (args[2]) follow the camera. With args[0] = 1 only the
 * sideways speeds change. It writes into gAreaEntryTable, which is in the ROM, so nothing happens; the
 * map code uses the copy gAreaLayerCfg. */
s8 cmd_set_layer_speeds(struct ScriptTask *script, void *unused, s32 *args)
{
    s32 bg1Speed;
    s32 bg2Speed;
    struct AreaEntry *area;

    bg1Speed = args[1];
    if (bg1Speed & 0x40)
    {
        bg1Speed &= 0x3F;
        bg1Speed = (u32)bg1Speed >> 2;
    }
    else
    {
        bg1Speed = (bg1Speed > 1) ? 3 : 0;
    }
    bg2Speed = args[2];
    if (bg2Speed & 0x40)
    {
        bg2Speed &= 0x3F;
        bg2Speed = (u32)bg2Speed >> 2;
    }
    else
    {
        bg2Speed = (bg2Speed > 1) ? 3 : 0;
    }
    area = (struct AreaEntry *)SCRIPT_ROOM(script)->area;
    area->layerMode = (bg1_speed_bits(bg1Speed) | bg2_speed_bits(bg2Speed)) | (args[0] << 3) | args[0];
    return 0;
}

/* Script command: scrolls the camera to (args[2], args[3]), in tiles when args[0] is set. args[1] bit 0:
 * relative, bits 1-2: how args[4] is meant (1: a speed). */
s8 cmd_scroll_camera(struct ScriptTask *script, struct ScriptThread *thread, s32 *args)
{
    s32 flags;
    s32 bits;
    u32 mode;

    if (args[0] != 0)
    {
        args[2] <<= 4;
        args[3] <<= 4;
    }
    bits = args[1];
    mode = (bits >> 1) & 3;
    flags = bits;
    if (mode == 1)
        args[4] = SCRIPT_SPEED(args[4]);
    room_start_scroll(SCRIPT_ROOM(script), (flags >> 1) & 3, flags & 1, args[2], args[3], (s16)args[4]);
    thread->flags |= SCRIPT_WAIT_SCROLL;
    return 0;
}

/* Script command: takes the bros to a place in another room. */
s8 cmd_change_room(struct ScriptTask *owner, void *unused, struct ChangeRoomArgs *args)
{
    s32 flags;

    args->x = args->x << 8;
    args->y = args->y << 8;
    args->z = args->z << 8;
    if (args->script == -1)
        args->script = 0;
    room_change_room(SCRIPT_ROOM(owner), args->room, (u8)((flags = args->flags) & 1), args->dir, args->x,
                     args->y, args->z, 0, args->script, args->music, (u8)((flags >> 1) & 1));
    return 0;
}

/* Script command: like cmd_change_room, with the place in cells. */
s8 cmd_change_room_cells(struct ScriptTask *owner, void *unused, struct ChangeRoomArgs *args)
{
    s32 flags;

    args->x = args->x << 12;
    args->y = args->y << 12;
    args->z = (args->z << 11) / 5;
    if (args->script == -1)
        args->script = 0;
    room_change_room(SCRIPT_ROOM(owner), args->room, (u8)((flags = args->flags) & 1), args->dir, args->x,
                     args->y, args->z, 0, args->script, args->music, (u8)((flags >> 1) & 1));
    return 0;
}

/* Script command: sets the start (kinds 0, 1) or the destination (2, 3) of the enemy's walk, in tiles for
 * the odd kinds. With block[0] set it is that of its body. */
s8 cmd_set_move_points(void *unused0, struct FieldObj *obj, void *unused2, u32 *args)
{
    if (*args++ != 0)
        obj = obj->u.enemy.body;
    if ((*args & 1) != 0)
    {
        args[1] <<= 4;
        args[2] <<= 4;
        args[3] <<= 4;
    }
    switch ((s32)*args++)
    {
    case 0:
    case 1:
        obj->moveStartX = *args++;
        obj->moveStartY = *args++;
        obj->moveStartOffset = *args;
        break;
    case 2:
    case 3:
        obj->moveDestX = *args++;
        obj->moveDestY = *args;
        break;
    }
    return 1;
}

/* Script command: sets the two distances an enemy picks from when it wanders. Flags: bit 0 means tiles,
 * bit 1 its body. */
s8 cmd_set_wander_lengths(void *unused0, struct FieldObj *obj, void *unused2, u32 *args)
{
    u32 flags = args[0];
    s16 scale;
    struct FieldObjWander *wander;

    if ((flags & 2) != 0)
        obj = obj->u.enemy.body;
    scale = 1;
    flags &= 1;
    args++;
    if (flags != 0)
        scale = 0x10;
    wander = &obj->ai.params.wander;
    wander->length[0] = *args++ * scale;
    wander->length[1] = *args * scale;
    return 1;
}

/* Script command: ends the object's scale tweens (2: x, 4: y, 6: both) or its rotation (16), or waits for
 * them (3, 5, 7, 17). */
s8 cmd_control_tweens(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    switch (args[0])
    {
    case 6:
        obj_stop_scale_y_tween(obj);
    case 2:
        obj_stop_scale_x_tween(obj);
        break;
    case 4:
        obj_stop_scale_y_tween(obj);
        break;
    case 16:
        obj_stop_rotation_tween(obj);
        break;
    case 7:
        if (!obj_scale_y_tween_running(obj))
            break;
    case 3:
        if (obj_scale_x_tween_running(obj))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    case 5:
        if (obj_scale_y_tween_running(obj))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    case 17:
        if (obj_rotation_tween_running(obj))
        {
            thread->pc = thread->cmdStart;
            return 0;
        }
        break;
    }
    return 1;
}

/* Script command: turns the object's sprite by angle block[1]; flags bit 0: the other way round, bit 1:
 * whether block[2] is a time or a step. */
s8 cmd_tween_rotation(void *unused0, struct FieldObj *obj, void *unused2, s32 *args)
{
    s32 flags = args[0];
    u32 mode = ((flags >> 1) & 1) + 1;
    u32 angle = (u16)args[1];
    s32 dir = (flags & 1) ? -1 : 1;

    obj_tween_rotation(obj, mode, angle, dir, (u16)args[2]);
    return 1;
}

/* Script command: scales the object's width (flag bit 2) and height (bit 3) to args[1]; bit 0: relative,
 * bit 1: whether args[2] is a time or a step. */
s8 cmd_tween_scale(void *unused0, struct FieldObj *obj, void *unused2, s32 *args)
{
    s32 flags = args[0];

    if (flags & 4)
        obj_tween_scale_x(obj, ((flags >> 1) & 1) + 1, flags & 1, args[1], args[2]);
    flags = args[0];
    if (flags & 8)
        obj_tween_scale_y(obj, ((flags >> 1) & 1) + 1, flags & 1, args[1], args[2]);
    return 1;
}

/* Script command: jumps to args[2] if entry args[0] of the room is in a jump (args[1] = 1) or not (0). */
s8 cmd_branch_if_entry_jumping(struct ScriptTask *script, struct ScriptThread *thread, u32 *args)
{
    u32 index = *args++;
    struct FieldObj *obj = *(SCRIPT_ROOM(script)->entries + index);
    u32 jumping = (u32)~obj->jumpFrame >> 31;
    u32 expect = *args++;

    if (jumping == expect)
        thread->pc = *args;
    return 1;
}

/* Script command: the same for the thread's own object. */
s8 cmd_branch_if_jumping(void *unused0, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    u32 jumping = (u32)~obj->jumpFrame >> 31;
    u32 expect = *args++;

    if (jumping == expect)
        thread->pc = *args;
    return 1;
}

/* Script command: starts a jump with launch speed args[0] (0) or that many pixels high (1) and waits for
 * it, sets the gravity of the object's jumps (2), or ends its jump (3). */
s8 cmd_jump(void *unused0, struct FieldObj *obj, struct ScriptThread *thread, u32 *args)
{
    u32 mode = *args++;

    if ((mode & 2) == 0)
    {
        obj_start_jump(obj, mode, args[0]);
        thread->flags |= SCRIPT_WAIT_MOTION | SCRIPT_WAIT_MOVE;
    }
    else if (mode == 2)
    {
        obj_set_jump_gravity(obj, (s16)*args);
    }
    else
    {
        obj_end_jump(obj);
    }
    return 1;
}

/* Script command: moves the object beside entry block[0] of the room (block[1] to block[3] pixels away)
 * in one frame. */
s8 cmd_move_beside_entry(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                         s32 *args)
{
    struct FieldObj *entry = *(SCRIPT_ROOM(script)->entries + args[0]);
    u32 result;
    u32 started = obj_start_straight_move(obj, MOVE_BY_FRAMES, 0, (entry->posX >> 8) + args[1],
                                          (entry->posY >> 8) + args[2], (entry->posZ >> 8) + args[3], 1);

    if (started == 0)
    {
        result = 1;
    }
    else
    {
        script_wait_for_move(script, obj, thread, 0);
        result = 0;
    }
    return result;
}

/* Script command: puts the object where entry args[0] of the room is. The camera goes along if it
 * follows the object. */
s8 cmd_place_at_entry(struct ScriptTask *script, struct FieldObj *obj, void *unused2, s32 *args)
{
    struct FieldObj *entry = *(SCRIPT_ROOM(script)->entries + args[0]);
    struct Room *room;

    obj_place(obj, entry->posX, entry->posY, entry->posZ + entry->zOffset, 1, 0);
    room = SCRIPT_ROOM(script);
    if (room->cameraFollows)
    {
        u32 field = room->cameraTarget;

        if (field == obj->index)
            camera_jump_to_entry(room, field, 0);
    }
    return 0;
}

/* Script command: puts the object at a point (struct PlaceArgs). The camera goes along if it follows the
 * object. */
s8 cmd_place_at_point(struct ScriptTask *script, struct FieldObj *obj, void *unused2, s32 *block)
{
    struct PlaceArgs *args = (struct PlaceArgs *)block;
    s32 flags = args->inTiles;
    s32 listFocus;

    if (flags != 0)
    {
        s32 x = args->x << 4;

        args->x = x;
        args->y <<= 4;
        args->z <<= 4;
        if ((flags & 0xF) == 0)
        {
            args->x = x + 8;
            args->y = (args->y >> 4 << 4) + 8;
        }
    }
    obj_place(obj, args->x << 8, args->y << 8, args->z << 8, args->warp, args->relative);
    listFocus = 0;
    if (SCRIPT_ROOM(script)->cameraFollows)
    {
        if (SCRIPT_ROOM(script)->cameraTarget == obj->index)
            listFocus = 1;
    }
    if (listFocus & args->warp)
        camera_jump_to_entry(SCRIPT_ROOM(script), obj->index, 0);
    return 0;
}

/* Script command: moves the object to where entry block[0] of the room is, and waits for it. */
s8 cmd_move_to_entry(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    struct FieldObj *entry = *(SCRIPT_ROOM(script)->entries + args[0]);
    u32 result;
    u32 started = obj_start_straight_move(obj, MOVE_BY_SPEED, 0, entry->posX >> 8, entry->posY >> 8,
                                          entry->posZ >> 8, 0);

    if (started == 0)
    {
        result = 1;
    }
    else
    {
        script_wait_for_move(script, obj, thread, 0);
        result = 0;
    }
    return result;
}

/* Script command: moves the object args[1] pixels in direction args[0] (0-7 clockwise from the back, 8
 * up, 9 down), or that many tiles when args[2] is set, and waits for it. */
s8 cmd_move_in_direction(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread,
                         s32 *args)
{
    s32 x;
    s32 y;
    s32 z;
    s32 flags;

    script_direction_offset(script->ctx, args, &x, &y, &z);
    args += 3;
    flags = *args++;
    if ((flags & 3) == 1)
    {
        s32 speed = *args;

        *args = SCRIPT_SPEED(speed);
        if (*args != 0)
            obj_set_move_speed(obj, *args);
    }
    obj_start_straight_move(obj, flags & 3, 1, x, y, z, args[0]);
    script_wait_for_move(script, obj, thread, 0);
    return 0;
}

/* Script command: moves the object to (args[2] to args[4]), in tiles when args[0] is set, and waits
 * for it. args[1] bit 0: relative, bits 1-2: how args[5] is meant (1: a speed). */
s8 cmd_move_object(struct ScriptTask *script, struct FieldObj *obj, struct ScriptThread *thread, s32 *args)
{
    u32 hit;
    u32 result;

    if (args[0] != 0)
    {
        args[2] <<= 4;
        args[3] <<= 4;
        args[4] <<= 4;
    }
    if (((args[1] >> 1) & 3) == 1)
    {
        s32 value = args[5];

        args[5] = SCRIPT_SPEED(value);
        if (args[5] != 0)
            obj_set_move_speed(obj, args[5]);
    }
    hit = obj_start_straight_move(obj, (args[1] >> 1) & 3, args[1] & 1, args[2], args[3], args[4], args[5]);
    if (hit == 0)
    {
        result = 1;
    }
    else
    {
        script_wait_for_move(script, obj, thread, 0);
        result = 0;
    }
    return result;
}
