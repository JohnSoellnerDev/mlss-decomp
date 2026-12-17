#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/hero_data.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/world.h"
#include "struct/hero_body.h"
#include "struct/hero.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "hero/pair_arrive.h"
#include "hero/place_actions.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "hero/body_speed.h"
#include "hero/body_steps.h"
#include "hero/world_mode.h"
#include "struct/sys.h"

extern struct Sys gSys;

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

/* HeroBody.flags bit step_motion sets when the body has reached its motion target. */
#define HERO_FLAG_MOTION_DONE 0x20

/* HeroBody.timer bits 0-11 count how often the current move has repeated; the upper bits are flags. */
#define HERO_TIMER_COUNT_MASK 0xFFF

extern struct World *gWorld;



/* Once hero B's sprite has flag 8 set, each active hero jumps back to its home position
   (an arc 0x28 above it, duration 0x7CC) and starts action 4; sound 0x2B plays in between.
   (song_play_at_volume would fit set_slot_value: it queues a song and sets player 0's volume.) */
void hero_pair_settle(void)
{
    struct HeroBody *hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *hero_b = &gWorld->slots[HERO_SLOT_B]->body;

    if ((hero_b->sprite->flags & 8) != 0)
    {
        if (HERO_MODE_ACTIVE(hero_a->mode))
        {
            place_targets((struct Actor *)hero_a, hero_a->data->targetX / 0x100, hero_a->data->targetY / 0x100,
                          hero_a->data->targetH / 0x100, -1);
            hero_a->height = hero_a->targetZ / 0x100 + 0x28;
            set_motion_offsets((struct Actor *)hero_a, 0x7CC);
        }
        if (HERO_MODE_ACTIVE(hero_a->mode))
        {
            hero_a->state = 0;
            start_action_4((struct Actor *)hero_a);
        }
        set_slot_value(0x2B, -1);
        if (HERO_MODE_ACTIVE(hero_b->mode))
        {
            place_targets((struct Actor *)hero_b, hero_b->data->targetX / 0x100, hero_b->data->targetY / 0x100,
                          hero_b->data->targetH / 0x100, -1);
            hero_b->height = hero_b->targetZ / 0x100 + 0x28;
            set_motion_offsets((struct Actor *)hero_b, 0x7CC);
        }
        if (HERO_MODE_ACTIVE(hero_b->mode))
        {
            hero_b->state = 0;
            start_action_4((struct Actor *)hero_b);
        }
    }
}
