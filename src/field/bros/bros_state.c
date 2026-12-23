/* What the rest of the game asks about the bros and tells them. */

#include "global.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_tools.h"
#include "field/bros/bros.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/field_map_anim.h"
#include "field/obj_floor.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "script/script_vars.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/room.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/sound.h"

extern const u8 gButtonScriptValues[];

/* For the scripts: are the bros dashing? */
bool bros_dashing(struct Room *room)
{
    bool dashing = false;
    s8 doing = room->front->u.bro.doing;

    if (doing == DOING_DASH_SPEED_UP || doing == DOING_DASH)
        dashing = true;
    return dashing;
}

/* 1 while a whirlwind carries the bros. After that the icons show as usual. */
bool bros_in_whirl(struct Room *room)
{
    if (room->front->action >= BRO_SPIN_TO_WHIRL && room->front->action <= BRO_SPIN_WHIRL_UP)
        return true;
    room->iconsForce = 0;
    return false;
}

/* 1 while the bros turn on a peg. */
bool bros_on_peg(struct Room *room)
{
    if (room->front->action >= BRO_SPIN_TO_PEG && room->front->action <= BRO_SPIN_ON_PEG)
        return true;
    room->iconsForce = 0;
    return false;
}

/* Is the high jump or the spin jump under way? */
bool bros_pair_jumping(struct Room *room)
{
    if (room->front->action >= BRO_HIGH_JUMP_ON_UP && room->front->action <= BRO_HIGH_JUMP_HOP_DOWN)
        return true;
    if (room->front->action < BRO_SPIN_ON_UP || room->front->action > BRO_SPIN_READY)
        return false;
    return true;
}

/* Is one of the bros doing something other than walking, jumping and using his own tool? */
bool bros_in_technique(struct Room *room)
{
    if (room->front->action > BRO_HAND_FLAME)
        return true;
    if (room->back->action > BRO_HAND_FLAME)
        return true;
    return false;
}

void bros_end_pair_move_unstuck(struct Room *room, u32 miniOnly)
{
    bros_end_pair_move(room, miniOnly, 1);
}

/* The hammers the bros have: 0 none, 1 normal, 2 super, 3 ultra. */
u32 hammer_level(void *obj)
{
    u32 level;

    if (test_flag(gGameVars->roomFlags, NULL, FLAG_ULTRA_HAMMERS) == 0)
    {
        if (test_flag(gGameVars->roomFlags, NULL, FLAG_SUPER_HAMMERS) == 0)
            level = test_flag(gGameVars->roomFlags, NULL, FLAG_HAMMERS) != 0;
        else
            level = 2;
    }
    else
    {
        level = 3;
    }
    return level;
}

/* The bros walk past each other to change places; when both have arrived the other one leads. */
void bros_step_change_places(struct Room *room)
{
    obj_step_move(room->front, room->entries);
    obj_step_move(room->back, room->entries);
    if (obj_move_running(room->front) == 0 && obj_move_running(room->back) == 0)
    {
        bros_switch_leader(room);
        bros_line_up(room, 0);
    }
}

/* Unused: whether bros who are apart walk together again when they touch. */
void room_set_joins_on_touch(struct Room *room, u32 value)
{
    room->joinsOnTouch = value;
}

/* Stops the sounds of the glowing hands. */
void bros_stop_hand_sounds(struct Room *room)
{
    STOP_HAND_SOUNDS();
}

/* The bro in front puts away the hammer or the hand he is using. */
void front_bro_end_tool(struct Room *room)
{
    BRO_END_TOOL(room->front);
}

/* What the button of the bro shows, for the scripts. */
u8 bro_button_value(struct Room *room, u32 broIndex)
{
    struct BroButtonState *button = room->entries[broIndex]->u.bro.button;
    u32 list = !room->entries[broIndex]->u.bro.leads;
    u8 value = button->listPos[list];

    if (room->entries[broIndex]->u.bro.leads || !room->together || button->actionSet == ACTIONS_BARREL_RIDE)
        value = gButtonScriptValues[value];
    return value;
}

/* Shows the buttons of the bros again (bit 0 the one in front, bit 1 the one behind). */
void bros_refresh_buttons(struct Room *room, u32 which)
{
    if ((which & 1) != 0)
    {
        bro_restore_action_set(room->front);
        bro_update_button(room, room->front, 0, 0);
    }
    if ((which & 2) != 0)
    {
        bro_restore_action_set(room->back);
        bro_update_button(room, room->back, room->together, 0);
    }
}

/* Puts the buttons of the bros back to the jump (bits as above). */
void bros_reset_buttons(struct Room *room, u32 which)
{
    if ((which & 1) != 0)
    {
        room->front->u.bro.button->listPos[0] = 0;
        bro_update_button(room, room->front, 0, 0);
    }
    if ((which & 2) != 0)
    {
        room->back->u.bro.button->listPos[1] = 0;
        bro_update_button(room, room->back, room->together, 0);
    }
}

/* Loads the icon of the bro's button into VRAM. */
void bro_load_button_icon(struct Room *room, struct FieldObj *bro)
{
    struct UnpackJob *tiles = room->gfx->tiles[4];
    const u8 *firstTiles = gButtonIconTiles;
    u32 action = bro->u.bro.button->action;

    dma_copy_or_queue(tiles->dst + (firstTiles[action] << 5),
                      (void *)(OBJ_VRAM + 0x6E * 0x20 + (bro->index << 10)), gButtonIconSizes[action] << 5,
                      0x20, 0);
}

/* The bro steps on a spot that shows something on layer 3 for the first time. */
void room_mark_link(struct Room *room, struct FieldObj *bro)
{
    s32 link = obj_link_on_floor(bro);

    if (link >= 0)
    {
        s32 mask;

        if (!(room->linksReported & (mask = 1 << link)))
        {
            field_map_make_changes_by_id(room->map, link);
            room->linksReported |= mask;
            play_sound(SOUND_SECRET, -1);
        }
    }
}

/* A buried bro cannot come out where something stands above him: that blocks his button. */
void bro_check_dig_out(struct Room *room, struct FieldObj *bro)
{
    if (bro->u.bro.underground)
    {
        bro_scan_objs_above(bro, &room->entries[2], room->entryCount - 2);
        if (bro_in_low_passage(bro) && bro->u.bro.button->actionSet != ACTIONS_UNDERGROUND_TALK)
            bro->u.bro.button->blockReasons |= BLOCK_JUMP;
    }
}

/* bros_set_pair_move for the scripts. */
void bros_set_pair_move_unstuck(struct Room *room, u32 mode)
{
    bros_set_pair_move(room, mode, 1);
}
