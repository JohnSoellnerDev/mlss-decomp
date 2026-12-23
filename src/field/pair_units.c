/* How each technique is broken off when a battle begins. */

#include "global.h"
#include "field/bros.h"
#include "struct/room.h"
#include "field/obj_flags.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "system/agb_main.h"
#include "field/obj_child_forward.h"
#include "field/obj_collision.h"
#include "field/obj_motion.h"
#include "struct/vtable.h"
#include "struct/task.h"
#include "field/pair_units.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/bro_sprite.h"

extern const u8 gRegrowSteps[];
extern const u16 gRegrowSizes[];

/* One frame of growing again before a battle: gRegrowSteps names the size for every four frames. */
void bro_step_regrow(struct Room *room, struct FieldObj *bro)
{
    u8 step = gRegrowSteps[bro->u.bro.counter / 4];
    u32 last = step & REGROW_LAST;
    u8 anim = bro->sprite->anim;
    u8 frame = bro->sprite->frame;
    u32 size = step & REGROW_SIZE;

    bro_set_sprite(bro, gRegrowSizes[size + bro->u.bro.statusIndex * 2]);
    sprite_set_anim(bro->sprite, anim, frame, NULL, 0);
    bro->sprite->scaleY = gRegrowSizes[size + bro->u.bro.statusIndex * 2 + 1];
    if (last != 0)
    {
        room->gfxState = TRANSITION_STAR;
        room->resetsAction = 1;
    }
    else
    {
        bro->u.bro.counter++;
    }
}

/* The buried bro jumps out of the ground. */
void bro_dig_out_for_battle(struct Room *room, struct FieldObj *bro)
{
    bros_stop(room, 1, 1);
    bro->u.bro.underground = 0;
    bro->passesHardFloor = 1;
    bro->passesLedges = 1;
    bro->action = BRO_DIG_OUT;
    bro->u.bro.busy = 1;
    bro->spriteOfsY = 0;
    bro->u.bro.drawnBelowAll = 0;
    bro->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(bro, BRO_SPRITE_LUIGI_DIG_OUT);
    bro->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    play_sound(SOUND_DIG, -1);
}

extern const u16 gMiniMarioSprites[]; /* 5 ids; the place of his one in it goes into statusIndex */

/* Mini Mario begins to grow. */
void bro_regrow_for_battle(struct Room *room, struct FieldObj *bro)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (gMiniMarioSprites[i] == bro->spriteKind)
        {
            bro->u.bro.statusIndex = i;
            break;
        }
    }
    bros_stop(room, 1, 1);

    bro->state = OBJ_STATE_STILL;
    bro->action = BRO_MINI_BATTLE;
    bro->u.bro.busy = 1;
    bro->spriteOfsY = 0;
    if (bro->u.bro.joined)
    {
        bro->u.bro.partner->action = BRO_MINI_BATTLE;
        bro->u.bro.partner->u.bro.busy = 1;
        bro->u.bro.partner->spriteOfsY = 0;
    }
    bro->u.bro.counter = 0;
    play_sound(SOUND_GROW, -1);
}

/* The bro jumps out of his barrel, which breaks. */
void bro_break_barrel_for_battle(struct Room *room, struct FieldObj *bro)
{
    bros_stop(room, 1, 1);
    bro->action = BRO_BARREL_BREAK;
    bro->u.bro.busy = 1;
    bro->spriteOfsY = 0;
    if (bro->u.bro.joined)
    {
        bro->u.bro.partner->action = BRO_BARREL_BREAK;
        bro->u.bro.partner->u.bro.busy = 1;
        bro->u.bro.partner->spriteOfsY = 0;
    }
    bro_set_sprite(bro, BRO_SPRITE_LUIGI);
    obj_jump_to_height(bro, 24, DEFAULT_GRAVITY, room->walkSpeed);
    OBJ_CALL(bro, syncFacing, 1);
    bro->spriteOfsY = 0;
    bro_attach_barrel_debris(bro);
    bro->u.bro.attached->animSpeed = room->animSpeed;
    play_sound(SOUND_BARREL_BREAK, -1);
}

/* The same while the other stands on it. */
void bros_break_barrel_for_battle(struct Room *room)
{
    bros_stop(room, 1, 1);
    BROS_SET_ACTION(room, BRO_BARREL_BATTLE);
    room->back->u.bro.busy = room->front->u.bro.busy = 1;
    room->back->spriteOfsY = room->front->spriteOfsY = 0;
    bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
    obj_jump_to_height(room->front, 24, DEFAULT_GRAVITY, room->walkSpeed);
    OBJ_CALL(room->front, syncFacing, 1);
    room->drawnInFront = 0;
    bro_attach_barrel_debris(room->front);
    room->front->u.bro.attached->animSpeed = room->animSpeed;
    play_sound(SOUND_BARREL_BREAK, -1);
}

/* Mario spits the water out. */
void bro_spit_out_for_battle(struct Room *room, struct FieldObj *bro)
{
    bros_stop(room, 1, 1);
    bro->action = BRO_SPIT_ALL;
    bro->u.bro.busy = 1;
    bro->spriteOfsY = 0;
    bro->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(bro, BRO_SPRITE_MARIO_SPIT);
    bro->animSpeed = bro->sprite->animSpeed = room->animSpeed;
    shot_start(room->shots[0], TOOL_SPIT_ALL, room->front, 0);
    bro->u.bro.counter = 70;
    play_sound(SOUND_SPRAY, -1);
}

/* Any other technique: the bro just looks normal again and blinks. */
void bro_drop_technique(struct Room *room, struct FieldObj *bro)
{
    s32 i;
    s32 normalSprite;
    struct Sprite *sprite;

    bro->action = BRO_BLINK;
    if (bro->u.bro.joined)
        bro->u.bro.partner->action = BRO_BLINK;
    for (i = 0; i < ROOM_SHOTS; i++)
        shot_end(room->shots[i]);
    if (bro->index == 0)
        normalSprite = BRO_SPRITE_MARIO;
    else
        normalSprite = BRO_SPRITE_LUIGI;
    bro_set_sprite(bro, normalSprite);
    sprite = bro->sprite;
    sprite->scaleY = SPRITE_FULL_SCALE;
    sprite->scaleX = SPRITE_FULL_SCALE;
    bro->spriteOfsY = 0;
    OBJ_CALL(bro, startBlink, BLINK_SLOWER);
    play_sound(SOUND_DROP_TECHNIQUE, -1);
}
