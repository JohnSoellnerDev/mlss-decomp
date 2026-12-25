#ifndef GUARD_FIELD_BROS_BROS_H
#define GUARD_FIELD_BROS_BROS_H

#include "global.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_class.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_walk.h"
#include "field/field_map_anim.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "gfx/sprite.h"
#include "struct/map_units.h"
#include "system/sound.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/sprite.h"

/* What the techniques of the two bros have in common. */

/* The gravity of a bro who jumps over to the other one; half of it under water */
#define BRO_JUMP_GRAVITY FIXED(0.93)

/* How long the hand is charged until it can be used */
#define HAND_CHARGE_FRAMES 60

/* From frame `frame` of the charging on the glow at the hand has animation `anim`. */
struct GlowStep
{
    u16 frame;
    u16 anim;
};

/* The same, and the one in front fidgets faster. */
struct ComboGlowStep
{
    u16 frame;
    u16 anim;
    u16 frontAnimSpeed;
} __attribute__((packed, aligned(2)));

/* The further animations of the glow */
enum GlowAnim
{
    GLOW_THROWN = 5,
    GLOW_OUT = 6,
    GLOW_DASH = 7
};

/* The bro steps on a spot that shows something on layer 3 for the first time. */
static inline void bro_mark_link(struct Room *room, struct FieldObj *bro)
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

/* Gives the buttons of the bros (bit 0 the one in front, bit 1 the one behind) back their actions and
 * icons. */
static inline void bros_update_buttons(struct Room *room, u32 which)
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

/* The start of a technique: both stand still, the one behind turns to the other. */
static inline void bros_halt(struct Room *room)
{
    bros_stop(room, 1, 1);
    bro_restore_action_set(room->front);
    bro_update_button(room, room->front, 0, 0);
}

/* The one behind jumps; twice as fast while the techniques are to end quickly. */
static inline void back_bro_step_jump(struct Room *room)
{
    obj_step_jump(room->back);
    obj_step_move(room->back, room->entries);
    if (room->fastMoves)
    {
        obj_step_jump(room->back);
        obj_step_move(room->back, room->entries);
    }
}

/* These are macros because the compiler does not treat the same lines in an inline function alike. */

/* What both do now (enum BroAction), and which lists of actions their buttons go through (enum
 * BroActionSet) */
#define BROS_SET_ACTION(room, what) ((room)->back->action = (room)->front->action = (what))

/* Both go on with the next action, `bro` first. */
#define BROS_NEXT_ACTION(bro, other) ((bro)->action++, (other)->action++)
#define BROS_SET_BUTTONS(room, set) \
    ((room)->back->u.bro.button->actionSet = (room)->front->u.bro.button->actionSet = (set))

#define BROS_SET_WALK_SPEED(room, speed)                                            \
    ((room)->back->walkSpeed = (room)->front->walkSpeed = (room)->back->moveSpeed = \
         (room)->front->moveSpeed = (speed))

/* Both are taken up by what they do together, */
#define BROS_ENGAGE(room)                                             \
    {                                                                 \
        (room)->back->u.bro.busy = (room)->front->u.bro.busy = 1;     \
        (room)->back->u.bro.joined = (room)->front->u.bro.joined = 1; \
    }

/* and free again. */
#define BROS_RELEASE(room)                                            \
    {                                                                 \
        (room)->back->u.bro.joined = (room)->front->u.bro.joined = 0; \
        (room)->back->u.bro.busy = (room)->front->u.bro.busy = 0;     \
    }

#define BROS_RESET_SPEED(room)                                    \
    {                                                             \
        struct FieldObj *back_ = (room)->back;                    \
        struct FieldObj *front_ = (room)->front;                  \
                                                                  \
        back_->moveSpeed = front_->moveSpeed = (room)->walkSpeed; \
        back_->walkSpeed = front_->walkSpeed = (room)->walkSpeed; \
    }

#define BROS_RESET_ANIM_SPEED(room)                                \
    {                                                              \
        struct FieldObj *front_ = (room)->front;                   \
        struct Sprite *frontSprite_ = front_->sprite;              \
        struct Sprite *backSprite_ = (room)->back->sprite;         \
        u8 speed_ = (room)->animSpeed;                             \
                                                                   \
        (room)->back->animSpeed = backSprite_->animSpeed = speed_; \
        front_->animSpeed = frontSprite_->animSpeed = speed_;      \
    }

/* How many frames a jump to or from the other one takes; under water it is slower. */
#define JUMP_FRAMES(room, frames) ((room)->underwater ? (frames) + 6 : (frames))

/* The one behind keeps the place he starts from, to jump back there. */
#define BACK_BRO_NOTE_RETURN(room)                       \
    {                                                    \
        (room)->returnX = TO_PIXELS((room)->back->posX); \
        (room)->returnY = TO_PIXELS((room)->back->posY); \
    }

/* From less than 4 pixels away he jumps straight up. */
#define BACK_BRO_STAND_FOR_JUMP(room)                                \
    {                                                                \
        BRO_SNAP_TO_PIXEL((room)->back);                             \
        (room)->back->prev.posX = (room)->back->posX;                \
        (room)->back->prev.posY = (room)->back->posY;                \
        if ((room)->back->posX >= (room)->front->posX - PIXELS(4) && \
            (room)->back->posX <= (room)->front->posX + PIXELS(4) && \
            (room)->back->posY >= (room)->front->posY - PIXELS(4) && \
            (room)->back->posY <= (room)->front->posY + PIXELS(4))   \
        {                                                            \
            (room)->back->posX = (room)->front->posX;                \
            (room)->back->posY = (room)->front->posY;                \
        }                                                            \
    }

/* The one behind jumps onto the other, */
#define BACK_BRO_JUMP_ONTO_FRONT(room, height, frames)                                                       \
    {                                                                                                        \
        obj_jump_to_height((room)->back, height, BRO_JUMP_GRAVITY >> (room)->underwater, (room)->walkSpeed); \
        obj_start_straight_move((room)->back, MOVE_BY_FRAMES, 0, TO_PIXELS((room)->front->posX),             \
                                TO_PIXELS((room)->front->posY), 0, JUMP_FRAMES(room, frames));               \
    }

/* and back to where he came from. */
#define BACK_BRO_JUMP_BACK(room, height, frames)                                                             \
    {                                                                                                        \
        obj_jump_to_height((room)->back, height, BRO_JUMP_GRAVITY >> (room)->underwater, (room)->walkSpeed); \
        obj_start_straight_move((room)->back, MOVE_BY_FRAMES, 0, (room)->returnX, (room)->returnY, 0,        \
                                JUMP_FRAMES(room, frames));                                                  \
    }

/* From the highest point of a jump that was blocked on he goes back to where he came from. */
#define BACK_BRO_FALL_BACK(room)                                                                      \
    if ((room)->back->speedZ < 0)                                                                     \
    {                                                                                                 \
        obj_end_move((room)->back);                                                                   \
        obj_start_straight_move((room)->back, MOVE_BY_FRAMES, 0, (room)->returnX, (room)->returnY, 0, \
                                JUMP_FRAMES(room, 8));                                                \
        (room)->back->state = OBJ_STATE_WALK;                                                         \
    }

/* He hits his head on the way to the other, or runs into something: he turns back. From the highest point on
 * he falls onto the other. */
#define BACK_BRO_CHECK_JUMP_ONTO(room, falls, blockedUp, blockedDown)                                     \
    {                                                                                                     \
        if ((room)->back->speedZ < 0)                                                                     \
        {                                                                                                 \
            if (HIT_ABOVE((room)->back))                                                                  \
            {                                                                                             \
                BROS_SET_ACTION(room, blockedDown);                                                       \
                BACK_BRO_TURN_BACK(room);                                                                 \
            }                                                                                             \
            else                                                                                          \
            {                                                                                             \
                BROS_SET_ACTION(room, falls);                                                             \
            }                                                                                             \
        }                                                                                                 \
                                                                                                          \
        if ((room)->back->action != (blockedDown) && ((room)->back->objSides || (room)->back->tileSides)) \
        {                                                                                                 \
            BROS_SET_ACTION(room, blockedUp);                                                             \
            obj_end_move((room)->back);                                                                   \
        }                                                                                                 \
    }

/* He has jumped down from the other: both stand and are free. */
#define BROS_LAND(room)                                          \
    {                                                            \
        BROS_SET_ACTION(room, ACTION_STAND);                     \
        BROS_RELEASE(room);                                      \
        (room)->back->state = OBJ_STATE_TURN_WALK;               \
        obj_end_move((room)->back);                              \
        (room)->back->heading = DIR8_HEADING((room)->back->dir); \
        (room)->inAction = 0;                                    \
    }

/* He who swings the hammer does not fall lower than the other one stands. */
#define BACK_BRO_STAY_ABOVE_FRONT(room)                                        \
    {                                                                          \
        if (!(room)->noCombos && OBJ_Z((room)->back) < OBJ_Z((room)->front))   \
            (room)->back->zOffset = OBJ_Z((room)->front) - (room)->back->posZ; \
    }

/* How far above the one who carries him the one behind is in the high jump */
#define CARRY_HEIGHT PIXELS(28)

/* The one behind is carried `height` above the feet of the other. */
#define BACK_BRO_RIDE(room, height)                                \
    {                                                              \
        (room)->back->posX = (room)->front->posX;                  \
        (room)->back->posY = (room)->front->posY;                  \
        (room)->back->posZ = (room)->front->posZ;                  \
        (room)->back->zOffset = (room)->front->zOffset + (height); \
        (room)->back->cellX = (room)->front->cellX;                \
        (room)->back->cellY = (room)->front->cellY;                \
    }

/* While the one in front carries the other, both move as one body. */
#define BROS_JOIN_BOXES(room)                                                                      \
    {                                                                                              \
        (room)->front->boxHeight = (room)->front->boxHeight + (room)->back->boxHeight - PIXELS(8); \
        (room)->front->tileBoxHeight =                                                             \
            (room)->front->tileBoxHeight + (room)->back->tileBoxHeight - PIXELS(8);                \
    }

#define BROS_PART_BOXES(room)                                                                      \
    {                                                                                              \
        (room)->front->boxHeight = (room)->front->boxHeight - (room)->back->boxHeight + PIXELS(8); \
        (room)->front->tileBoxHeight =                                                             \
            (room)->front->tileBoxHeight - (room)->back->tileBoxHeight + PIXELS(8);                \
    }

/* The one behind walks onto the spot of the other. */
#define BACK_BRO_WALK_TO_FRONT(room, z, speed)                                              \
    obj_start_straight_move((room)->back, MOVE_BY_SPEED, 0, TO_PIXELS((room)->front->posX), \
                            TO_PIXELS((room)->front->posY), z, speed)

/* On his way he goes until he is no longer stuck in something and stands, or is there: */
#define BRO_IS_CLEAR(room, bro)                                                        \
    ((!bro_is_stuck(room, bro) && ((bro)->zOffset == 0 || (bro)->standingOn != -1)) || \
     obj_move_running(bro) == 0)

/* then he stops on a whole pixel, */
#define BRO_STOP_ON_PIXEL(bro)          \
    {                                   \
        if (obj_move_running(bro) == 1) \
        {                               \
            BRO_SNAP_TO_PIXEL(bro);     \
        }                               \
        obj_end_move(bro);              \
    }

/* else he goes on. */
#define BRO_WALK_ON(room, bro)                           \
    {                                                    \
        obj_step_move(bro, (room)->entries);             \
        obj_check_move_end(bro);                         \
        bro_settle_on_floor(bro, (room)->entries, 0, 0); \
    }

/* He is on the ground again like without a technique. */
#define BRO_STAND_ON_FLOOR(who)         \
    {                                   \
        (who)->airborne = 0;            \
        (who)->followsFloor = 1;        \
        (who)->u.bro.onTileCorners = 0; \
    }

/* He puts away the hammer or the hand he is using. */
#define BRO_END_TOOL(who)                                                         \
    if ((who)->action >= BRO_HAMMER_SWING && (who)->action <= BRO_HAMMER_HIT_LOW) \
    {                                                                             \
        bro_end_hammer(who);                                                      \
    }                                                                             \
    else if ((who)->action >= BRO_HAND_CHARGE && (who)->action <= BRO_HAND_FLAME) \
    {                                                                             \
        bro_end_hand(who);                                                        \
    }

/* The sounds of the glowing hands and of what both do with them (the last one is stopped twice) */
#define STOP_HAND_SOUNDS()                     \
    {                                          \
        sound_stop_song(SOUND_FIRE_CHARGE);    \
        sound_stop_song(SOUND_THUNDER_CHARGE); \
        sound_stop_song(SOUND_DASH);           \
        sound_stop_song(SOUND_SYNC);           \
        sound_stop_song(SOUND_SYNC);           \
    }

/* The glow leaves his hand. */
#define BRO_THROW_GLOW(who)                                              \
    {                                                                    \
        sprite_set_anim((who)->u.bro.attached, GLOW_THROWN, 0, NULL, 0); \
        (who)->u.bro.attached->flags.mode = ANIM_HOLD_LAST;              \
    }

/* `first` is one bro, `second` the other: both look as they do when they do nothing special. */
#define BROS_SHOW_NORMAL(first, second)           \
    if ((first)->index == 0)                      \
    {                                             \
        bro_set_sprite(first, BRO_SPRITE_MARIO);  \
        bro_set_sprite(second, BRO_SPRITE_LUIGI); \
    }                                             \
    else                                          \
    {                                             \
        bro_set_sprite(first, BRO_SPRITE_LUIGI);  \
        bro_set_sprite(second, BRO_SPRITE_MARIO); \
    }

#define BRO_SNAP_TO_PIXEL(bro) \
    {                          \
        (bro)->posX &= ~0xFF;  \
        (bro)->posY &= ~0xFF;  \
    }

/* The one behind has hit his head: he falls back to where he came from, in the time he was on the way. */
#define BACK_BRO_TURN_BACK(room)                                                                      \
    {                                                                                                 \
        u16 frames_ = (room)->back->moveTime;                                                         \
                                                                                                      \
        obj_end_move((room)->back);                                                                   \
        obj_start_straight_move((room)->back, MOVE_BY_FRAMES, 0, (room)->returnX, (room)->returnY, 0, \
                                frames_);                                                             \
        (room)->back->state = OBJ_STATE_WALK;                                                         \
    }

/* Back to where he was a frame ago */
#define BACK_BRO_UNDO_STEP(room)                            \
    {                                                       \
        (room)->back->posX = (room)->back->prev.posX;       \
        (room)->back->posY = (room)->back->prev.posY;       \
        (room)->back->posZ = (room)->back->prev.posZ;       \
        (room)->back->zOffset = (room)->back->prev.zOffset; \
    }

/* The same onto whole pixels; the height he is at stays. */
#define BACK_BRO_UNDO_STEP_AT_HEIGHT(room)                    \
    {                                                         \
        (room)->back->posX = (room)->back->prev.posX & ~0xFF; \
        (room)->back->posY = (room)->back->prev.posY & ~0xFF; \
        (room)->back->zOffset += (room)->back->posZ;          \
        (room)->back->posZ = (room)->back->prev.posZ;         \
        (room)->back->zOffset -= (room)->back->posZ;          \
    }

#define BACK_BRO_PUT_ONTO_FRONT(room)                   \
    {                                                   \
        (room)->back->posX = (room)->front->posX;       \
        (room)->back->posY = (room)->front->posY;       \
        (room)->back->posZ = (room)->front->posZ;       \
        (room)->back->zOffset = (room)->front->zOffset; \
    }

/* After a step: what he runs into, the tiles that stop him, the floor. */
#define BRO_SETTLE_IN_ROOM(room, bro)                    \
    {                                                    \
        bro_resolve_room_contacts(room, bro);            \
        obj_check_move_end(bro);                         \
        OBJ_CALL(bro, stopAtTiles);                      \
        bro_settle_on_floor(bro, (room)->entries, 0, 0); \
    }

/* The button of the one in front goes back to the jump until the technique is over; then it does again what
 * it did before. */
#define FRONT_BRO_KEEP_BUTTON(room)                                                         \
    {                                                                                       \
        (room)->front->u.bro.button->savedPos[0] = (room)->front->u.bro.button->listPos[0]; \
        (room)->front->u.bro.button->listPos[0] = 0;                                        \
    }

#define FRONT_BRO_RESTORE_BUTTON(room)                                                      \
    {                                                                                       \
        (room)->front->u.bro.button->listPos[0] = (room)->front->u.bro.button->savedPos[0]; \
        (room)->front->u.bro.button->savedPos[0] = -1;                                      \
    }

/* Mario has no water left. */
#define FRONT_BRO_LOSE_WATER(room)                    \
    {                                                 \
        (room)->front->u.bro.waterFilled = 0;         \
        FRONT_BRO_RESTORE_BUTTON(room);               \
        bro_update_button(room, (room)->front, 0, 0); \
    }

extern s16 gDirVectors[];
extern const u8 gDpadHeadingTable[];
extern const u8 gButtonIconTiles[];
extern const u8 gButtonIconSizes[];
extern const s16 gTileCodeOffsets[];

#endif /* GUARD_FIELD_BROS_BROS_H */
