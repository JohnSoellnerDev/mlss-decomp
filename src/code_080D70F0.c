#include "global.h"
#include "struct/hero_work.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sprite.h"
#include "struct/hero_sprite_bits.h"
#include "struct/actor_part.h"
#include "struct/hero_flag_bits.h"
#include "struct/hero_span.h"
#include "struct/hero_mirror_bits.h"
#include "struct/hero_cc_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/hero.h"
#include "actor/owner_moves.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "hero/object_states.h"
#include "hero/pair_tracked.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"

/* Body mode bits 1-2: 2 or 4 means the body is active on the field. */
#define HERO_MODE_ACTIVE(mode) (((mode) & 6) == 2 || ((mode) & 6) == 4)

extern struct World *gWorld;
extern u8 *gParty;
extern const u8 gRoom149Layer1[];

// Sets the top two bits of the world's mode byte, then (when hero A is in mode 2 or 4) sends
// hero A 30 px back from its target point at speed 0x300 in its idle pose, facing right, and
// lets it finish its turn. Hero B copies positions next (hero_b_copy_pos).
void hero_a_mode_place_finish(struct Actor *body)
{
    struct Actor *body_a;
    s32 worldMode;

    worldMode = gWorld->mode.byte;
    worldMode |= 0xC0;
    gWorld->mode.byte = worldMode;
    body_a = &gWorld->slots[HERO_SLOT_A]->body;
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        place_targets(body_a, body_a->baseX / 0x100 + body_a->ofsX - 0x1E,
                      body_a->baseY / 0x100 + body_a->ofsY, 0, -1);
        set_motion_start(body_a, 0x300);
    }
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        if (body_a->part->slot == -1)
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2002, 0);
        else
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x204F, 0);
        {
            struct Sprite *sprite;
            s16 *span;
            s32 mirror;

            /* face by its span: mirrored unless span.a < span.b */
            sprite = body_a->sprite;
            mirror = 0;
            span = &HERO_WORK(body_a)->span.a;
            if (!(span[0] < span[1]))
                mirror = 1;
            ((struct HeroMirrorBits *)&sprite->mirror)->flip = mirror;
        }
        body_a->sprite->flags.bits.mode = 0;
    }
    ((struct HeroMirrorBits *)&body_a->sprite->mirror)->flip = 0;
    if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
    {
        body_a->state = 0;
        enter_finish_rebuild(body_a);
    }
    body->state = (void (*)(struct Actor *))(void (*)(struct Actor *))hero_b_copy_pos;
}

/* Waits until hero A has finished its turn (no state left). Then plays sound 0x2E, starts hero B's
   timed progress over 32 frames and hero A's action 0x2024 (each only if that hero can still act),
   and moves on to hero_b_step_window_d72e4. */
void hero_b_start_step32_then_next(struct Actor *body)
{
    struct World *world = gWorld;
    struct Actor *body_a = &world->slots[HERO_SLOT_A]->body;
    struct Actor *body_b = &world->slots[HERO_SLOT_B]->body;
    u32 stateA = (u32)(void (*)(struct Actor *))body_a->state;

    if (stateA == 0)
    {
        set_slot_value(0x2E, -1);
        if ((body_b->mode & 6) == 2 || (body_b->mode & 6) == 4)
        {
            body_b->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x20);
            body_b->progress = stateA; /* 0 */
            ((struct HeroFlagBits *)&body_b->flags)->active = 0;
        }
        if ((body_a->mode & 6) == 2 || (body_a->mode & 6) == 4)
        {
            sprite_set_action((struct SpriteObj *)body_a, 0, 0x2024, 0);
            body_a->sprite->flags.bits.mode = 1;
        }
        HERO_WORK(body_b)->timing = HERO_WORK(body_b)->timing & 0xFFF;
        body->state = (void (*)(struct Actor *))hero_b_step_window_d72e4;
    }
}
