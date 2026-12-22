#ifndef GUARD_FIELD_BROS_H
#define GUARD_FIELD_BROS_H

#include "global.h"
#include "field/bro_sounds.h"
#include "field/map_loader.h"
#include "field/obj_child_forward.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "field/pair_steps.h"
#include "hero/hero_follow.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "system/agb_main.h"

/* What the techniques of the two bros have in common. */

/* The gravity of a bro who jumps over to the other one; half of it under water */
#define BRO_JUMP_GRAVITY 0xEE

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

/* Gives the buttons of the bros (bit 0 the one in front, bit 1 the one behind) back their actions and icons. */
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

#define BACK_BRO_UNDO_STEP(room)                            \
    {                                                       \
        (room)->back->posX = (room)->back->prev.posX;       \
        (room)->back->posY = (room)->back->prev.posY;       \
        (room)->back->posZ = (room)->back->prev.posZ;       \
        (room)->back->zOffset = (room)->back->prev.zOffset; \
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

/* Mario has no water left: his button does again what it did before. */
#define FRONT_BRO_LOSE_WATER(room)                                                          \
    {                                                                                       \
        (room)->front->u.bro.waterFilled = 0;                                               \
        (room)->front->u.bro.button->listPos[0] = (room)->front->u.bro.button->savedPos[0]; \
        (room)->front->u.bro.button->savedPos[0] = -1;                                      \
        bro_update_button(room, (room)->front, 0, 0);                                       \
    }

#endif /* GUARD_FIELD_BROS_H */
