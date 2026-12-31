/* A hero in the battle who was hurt: falling, lying, and the number of points that heal. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/tile_window.h"
#include "effect/battle_effects.h"
#include "gba/oam.h"
#include "gfx/archive.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "script/battle_values.h"
#include "script/script_vars.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_sound.h"
#include "struct/battle_work.h"
#include "struct/game_vars.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/hardware.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* The number of number_popup or heal_popup_spawn, from World.nodePool */
struct PopupNode
{
    struct PopupNode *next;
    s32 x; /* screen position, 8.8 fixed point */
    s32 y;
    u8 *out; /* 1 while the number shows, then 0; may be NULL */
    s16 vx;  /* speed per frame, 8.8 fixed point */
    s16 vy;
    u8 filler14[2];
    s16 life; /* frames left in the current step */
    s16 kind; /* OBJ palette (POPUP_PAL_*) */
};

static void heal_popup_rest(struct TaskNode *task);
static void hero_dropped_lie(struct Actor *obj);

void heal_popup_rise(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    node->y += node->vy;
    draw_number((u32)task->obj, node->x / ONE_PIXEL, node->y / ONE_PIXEL, 14, 0);
    gWorld->popupBusy = 1;

    node->life -= 1;
    if (node->life == 0)
    {
        node->life = 30;
        task->fn = heal_popup_rest;
    }
}

static void heal_popup_rest(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    draw_number((u32)task->obj, node->x / ONE_PIXEL, node->y / ONE_PIXEL, 14, 0);
    gWorld->popupBusy = 1;

    if (node->life > 0)
    {
        node->life--;
    }

    else
    {
        node->vy = 0;
        node->life = 22;
        task->fn = heal_popup_fly_off;
    }
}

/* Task: waits until the bro has landed. */
void hero_hurt_land(struct TaskNode *task)
{
    if (!hero_hurt_fall(task->obj))
        hero_hurt_end(task);
}

/* Lets the bro fall for one frame. Returns 0 once he is on the ground. */
bool hero_hurt_fall(struct Actor *obj)
{
    bool inAir;

    if (obj->baseZ <= 0)
    {
        inAir = false;
    }
    else
    {
        obj->dh -= 0x5E;
        obj->pos.z = obj->baseZ + obj->dh;
        if (obj->pos.z <= 0)
        {
            obj->dh = 0;
            obj->pos.z = 0;
            inAir = false;
        }
        else
        {
            inAir = true;
        }
    }

    return inAir;
}

/* Task: the bro stays down, and the scripts learn that he is out. */
void hero_ko_lie(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (obj->sprite->animDone)
    {
        if (obj->part->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, KO_LIE, SPRITE_MARIO_KO, 0);
            play_sound(SE_MARIO_KO, -1);
        }
        else
        {
            sprite_set_action(obj, KO_LIE, SPRITE_LUIGI_KO, 0);
            play_sound(SE_LUIGI_KO, -1);
        }

        obj->sprite->endMode = ANIM_LOOP;
        battle_raise_events_and_pause(BATTLE_EVENT_BRO_DOWN);
        obj->part->goingDown = 0;
        task->fn = NULL;
    }
}

/* Once the bro has hit the ground he collapses. */
void hero_dropped_fall(struct Actor *obj)
{
    u32 anim;

    if (path_step(obj) == 0)
    {
        if (obj->part->id == PART_ID_MARIO)
            anim = SPRITE_MARIO_KO;
        else
            anim = SPRITE_LUIGI_KO;

        sprite_set_action(obj, KO_DROP_COLLAPSE, anim, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        effect_spawn_at(EFFECT_FALL_FLAT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = hero_dropped_lie;
    }
}

/* The bro stays down. */
static void hero_dropped_lie(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->part->id == PART_ID_MARIO)
            sprite_set_action(obj, KO_LIE, SPRITE_MARIO_KO, 0);
        else
            sprite_set_action(obj, KO_LIE, SPRITE_LUIGI_KO, 0);

        obj->sprite->endMode = ANIM_LOOP;
        obj->state = NULL;
    }
}
