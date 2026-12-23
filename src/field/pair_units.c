/* How each technique is broken off when a battle begins. */

#include "global.h"
#include "field/bro_sounds.h"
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
    u32 last = step & 0x80;
    u8 recA = bro->sprite->anim;
    u8 recB = bro->sprite->frame;
    u32 entry = step & 0x7F;
    bro_set_sprite(bro, gRegrowSizes[entry + (bro->u.bro.statusIndex << 1)]);
    sprite_set_anim(bro->sprite, recA, recB, NULL, 0);
    bro->sprite->scaleY = gRegrowSizes[(entry + (bro->u.bro.statusIndex << 1)) + 1];
    if (last != 0)
    {
        room->gfxState = 0;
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

extern const u16 gMiniMarioSprites[]; /* 5 ids; a unit's position in it goes in the unit's status */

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
    obj_jump_to_height(bro, 0x18, 0x75, room->walkSpeed);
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
    room->back->action = room->front->action = BRO_BARREL_BATTLE;
    room->back->u.bro.busy = room->front->u.bro.busy = 1;
    room->back->spriteOfsY = room->front->spriteOfsY = 0;
    bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
    obj_jump_to_height(room->front, 0x18, 0x75, room->walkSpeed);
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
    shot_start(room->shots[0], 4, room->front, 0);
    bro->u.bro.counter = 0x46;
    play_sound(SOUND_SPRAY, -1);
}

/* Any other technique: the bro just looks normal again and blinks. */
void bro_drop_technique(struct Room *room, struct FieldObj *bro)
{
    s32 i;
    s32 id;
    struct Sprite *sprite;

    bro->action = BRO_BLINK;
    if (bro->u.bro.joined)
        bro->u.bro.partner->action = BRO_BLINK;
    for (i = 0; i < 8; i++)
        shot_end(room->shots[i]);
    if (bro->index == 0)
        id = BRO_SPRITE_MARIO;
    else
        id = BRO_SPRITE_LUIGI;
    bro_set_sprite(bro, id);
    sprite = bro->sprite;
    sprite->scaleY = 0x100; /* scale 1.0 */
    sprite->scaleX = 0x100;
    bro->spriteOfsY = 0;
    OBJ_CALL(bro, startBlink, 1);
    play_sound(SOUND_DROP_TECHNIQUE, -1);
}
