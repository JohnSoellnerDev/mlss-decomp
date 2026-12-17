#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/hero_sprite.h"
#include "struct/model_ctx.h"
#include "struct/body_data.h"
#include "struct/half_bit0.h"
#include "struct/trail_node.h"
#include "struct/body_flag_bits.h"
#include "struct/sprite_bit4.h"
#include "struct/world.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/companion_hero_seek.h"
#include "actor/companion_hop.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_parts.h"
#include "hero/focus_follow.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "hero/hero_inline.h"

/* A sprite attached to a body (kept in its unkA8), drawn at the body's sprite position. */
struct PoseTimer
{
    u16 unk0;                   /* screen x */
    u16 unk2;                   /* screen y */
    u8 filler4[0x0E - 0x04];
    u16 unkE;                   /* draw order, like HeroSprite.unkE */
};

/* HeroSprite.flags: the current animation has ended */
#define POSE_FLAG_ANIM_END 8

/* HeroSprite.unkE: a sprite's draw order; SPRITE_ORDER_DEFAULT unless placed against another. */
#define SPRITE_ORDER_DEFAULT 0x400

/* HeroBody.flags bit: state_stack_advance_progress has reached the end (progress > 0x3FFF) */
#define BODY_FLAG_PROGRESS_DONE 0x20
#define PROGRESS_FULL 0x4000

struct ModeByte
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

/* HeroBody.style bits, read through the body pointer */
struct StyleBits
{
    u8 filler0[0x77];
    u8 low : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct LinkBits11
{
    u8 filler0[0x11];
    u8 lo2 : 2;
    u8 mode : 2;
    u8 hi : 4;
};

struct HeroBody;

typedef void (*BodyFunc)(struct HeroBody *);

struct HeroBody
{
    u8 filler0[0x08];
    struct HeroSprite *sprite;
    void **parts;   // list of extra sprite parts (each node starts with its next pointer)
    s32 x;
    s32 y;
    s32 z;
    s16 unk1C;
    s16 unk1E;
    u16 unk20;
    u8 filler22[0x28 - 0x22];
    struct BodyData *data;
    struct HeroBody *partner;
    struct HeroBody *child;
    u8 *unk34;
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler44[0x4C - 0x44];
    BodyFunc state;
          BodyFunc subState;  /* the state run_sub_state calls each frame */
    u8 filler54[0x58 - 0x54];
    BodyFunc unk58;
    BodyFunc unk5C;
    BodyFunc unk60;
    u8 filler64[0x68 - 0x64];
    BodyFunc spriteCallback;
    u32 unk6C;
    u8 filler70[0x74 - 0x70];
    u8 unk74;
    u8 filler75;
    u8 unk76;
    u8 style;
    u8 unk78;
    u8 flags;           /* BODY_FLAG_* */
    u16 progressStep;   /* added to progress each frame (scaled by unk7C / 0x100) */
    u16 unk7C;
    u16 progress;       /* state_stack_advance_progress: 0 up to 0x4000 */
    u8 filler80[0x84 - 0x80];
    s32 startX;
    s32 startY;
    s32 unk8C;
    u8 filler90[0x94 - 0x90];
    u32 unk94;
    u32 unk98;
    s32 unk9C;
    s32 unkA0;
    s32 unkA4;
    s32 unkA8;
    u16 counter;
    s16 unkAE;
    s16 unkB0;
    u16 unkB2;
};

u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
extern u16 gUnk_0200004A; /* WINOUT shadow in EWRAM (REG_BUF_WINOUT) */
extern u16 gUnk_02000052; /* BLDALPHA shadow in EWRAM (REG_BUF_BLDALPHA) */
extern const u16 gActionCodes[];
extern u32 gPoseTable[];

extern struct ModelCtx *gModelCtx;
extern u8 *gWorkBuf;
extern u8 gUnk_02000460[];

struct Hero;

struct Hero
{
    u8 filler0[0x08];
    struct HeroBody body;
};

extern struct World *gWorld;

/* Once start_anim4_fx's animation has finished: holds action 5 of 0x40BE and spawns two linked
 * children with art 0x40C0, one per hero (unk20 = 0 / 1), each starting on its hero's first pose
 * record in gPoseTable (rows of 18 pointers per hero) and running init_random_timer. Then plays sound
 * 0x15D, spawns effect 0x2C7D at the body and goes on to random_timers_init. */
void spawn_two_children(struct HeroBody *body)
{
    BodyFunc childInit;
    struct HeroBody *child;
    u32 childArt;

    if (body->sprite->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 5, 0x40BE, 0);
        ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        childArt = 0x40C0;

        child = (struct HeroBody *)obj_spawn_linked((struct PoolObj *)body, childArt, (struct PoolObj *)0);
        ((struct HalfBit0 *)&child->flags)->bit0 = 1;
        ((struct HalfBit2 *)&child->flags)->bit2 = 1;
        childInit = init_random_timer;
        child->state = childInit;
        childInit(child);
        child->unk34 = (u8 *)gPoseTable[0];          /* hero 0's first pose record */
        child->unk20 = 0;

        child = (struct HeroBody *)obj_spawn_linked((struct PoolObj *)body, childArt, (struct PoolObj *)0);
        ((struct HalfBit0 *)&child->flags)->bit0 = 1;
        ((struct HalfBit2 *)&child->flags)->bit2 = 1;
        child->state = childInit;
        childInit(child);
        child->unk34 = (u8 *)gPoseTable[18];         /* hero 1's first pose record */
        child->unk20 = 1;

        set_slot_value(0x15D, -1);
        effect_spawn_at(0x2C7D, body->x / 0x100, body->y / 0x100, body->z / 0x100, (struct ActorObj *)body);
        body->state = random_timers_init;
    }
}

/*
 * Idle loop of a body with up to two children (the child and its child); ends when there is no child.
 * Plays sound 0x15D every 30-69 frames and effect 0x2C7D every 50-59 frames. A child carrying an
 * attached sprite (unkA8) is drawn just in front of its partner with the attached sprite just behind
 * it, at the same spot. When only one of the two has one, the other is ordered against it by y; when
 * neither has one, both take SPRITE_ORDER_DEFAULT.
 */
void update_pose_timers(struct HeroBody *body)
{
    struct HeroBody *child;
    struct HeroBody *grand;
    struct PoseTimer *attached;
    s32 soundTimer;
    s32 placed;

    if (body->child == 0)
    {
        body->state = 0;
        return;
    }
    soundTimer = (u16)body->unkAE - 1;
    body->unkAE = soundTimer;
    if ((soundTimer << 16) < 0)
    {
        set_slot_value(0x15D, -1);
        body->unkAE = rand_below(40, mt19937_next()) + 30;
    }
    if (--body->unkA8 < 0)
    {
        effect_spawn_at(0x2C7D, body->x / 0x100, body->y / 0x100, body->z / 0x100, (struct ActorObj *)body);
        body->unkA8 = rand_below(10, mt19937_next()) + 50;
    }
    /* bit 0: the child was placed by its attached sprite, bit 1: the grandchild */
    placed = 0;
    child = body->child;
    attached = (struct PoseTimer *)child->unkA8;
    if (attached != 0)
    {
        u16 partnerOrder = child->partner->sprite->unkE;

        child->sprite->unkE = partnerOrder + 1;
        attached->unkE = partnerOrder - 1;
        attached->unk0 = child->sprite->unk0;
        attached->unk2 = child->sprite->unk2;
        placed = 1;
    }
    grand = body->child->child;
    if (grand != 0 && grand->unkA8 != 0)
    {
        struct PoseTimer *grandAttached = (struct PoseTimer *)grand->unkA8;
        u16 grandPartnerOrder = grand->partner->sprite->unkE;

        grand->sprite->unkE = grandPartnerOrder + 1;
        grandAttached->unkE = grandPartnerOrder - 1;
        grandAttached->unk0 = grand->sprite->unk0;
        grandAttached->unk2 = grand->sprite->unk2;
        placed |= 2;
    }
    switch (placed)
    {
    case 0:
        body->child->sprite->unkE = SPRITE_ORDER_DEFAULT;
        if (body->child->child != 0)
            body->child->child->sprite->unkE = SPRITE_ORDER_DEFAULT;
        break;
    case 1:
        if (body->child->child != 0)
        {
            if (body->child->y < body->child->child->y)
                body->child->child->sprite->unkE = body->child->sprite->unkE - 3;
            else
                body->child->child->sprite->unkE = body->child->sprite->unkE + 1;
        }
        break;
    case 2:
        if (body->child->child->y < body->child->y)
            body->child->sprite->unkE = body->child->child->sprite->unkE - 3;
        else
            body->child->sprite->unkE = body->child->child->sprite->unkE + 1;
        break;
    }
}

/* Sets the hero body up to wait: no partner, sprite action 0 with flags 0x40C0, mode 1, and a
   random timer in unk1C (0x14 plus a random value from mt19937). Its state becomes
   hide_and_reset_slot, with unk74 at 0x7F. */
void init_random_timer(struct HeroBody *body)
{
    body->partner = 0;
    body->unkA8 = 0;
    sprite_set_action((struct SpriteObj *)body, 0, 0x40C0, 0);
    ((struct ModeByte *)&body->sprite->flags)->mode = 1;
    body->unk1C = rand_below(0, mt19937_next()) + 0x14;
    body->unk1E = 0;
    body->unk74 = 0x7F;
    body->state = hide_and_reset_slot;
}

/* Looks for a free hero close to this body (in the two hero slots 6 and 7): when one is near enough and not yet attached, it pairs with the hero and spawns the link sprite. Without a partner, a body with the pose flag set rolls a new pose from its pose table, or starts its pose-change action once the countdown runs out. */
void seek_hero(struct HeroBody *body)
{
    s32 i;
    struct Hero *hero;
    struct HeroBody *heroBody;
    struct HeroSprite *link;
    u32 frame;
    u32 moveMode;

    if (body->partner != 0)
        return;
    step_motion((struct Actor *)body);
    for (i = 0; i < 2; i++)
    {
        s32 dx;
        s32 dy;
        s32 dx16;
        s32 dy8;
        s32 dist;

        hero = gWorld->slots[HERO_SLOT_A + i];
        heroBody = &hero->body;
        if ((heroBody->unk76 & 6) != 2)
            continue;
        if (heroBody->targetZ < 0)
            continue;
        dx = body->targetX - heroBody->targetX;
        if (dx < 0)
            dx += 0xF;
        dx16 = dx >> 4;
        dy = body->targetY - heroBody->targetY;
        if (dy < 0)
            dy += 7;
        dy8 = dy >> 3;
        dist = dx16 * dx16 + dy8 * dy8;
        if (dist > 0x6400 || heroBody->targetZ != 0)
            continue;
        if (heroBody->state == 0 || (s16)heroBody->unkB2 > 0)
            heroBody->unkB2 = 0;
        link = (struct HeroSprite *)spawn_obj_by_id(0x40C1, 0, 2, 1);
        sprite_entry_update((struct SpriteEnt *)link);
        frame = ((u8 *)body->sprite)[0x23] + 1;
        if (frame == ((u8 *)body->sprite)[0x25])
            frame = 0;
        obj_load_record((struct RecObj *)link, 0, frame, (void (*)(void *, s32))0, 0);
        body->unkA8 = (s32)link;
        ((struct LinkBits11 *)link)->mode = 1;
        link->unk0 = body->sprite->unk0;
        link->unk2 = body->sprite->unk2;
        link->unkE = heroBody->sprite->unkE - 1;
        gUnk_02000052 = 0x1000;
        body->partner = heroBody;
        heroBody->partner = body;
        heroBody->unk7C = body->unk7C;
        moveMode = heroBody->unk76 & 6;
        if (moveMode == 2 || moveMode == 4)
            heroBody->state = fall_and_release;
        break;
    }
    if (body->flags & 0x20)
    {
        if (body->unk1C != 0)
        {
            u8 *poseList = body->unk34;
            u32 count = 1;

            if (poseList[3] != 0xFF)
            {
                u32 poseTable = (u32)gPoseTable;
                u8 *entry = poseList + 3;

                do
                {
                    u32 rnd = mt19937_next();

                    if (rand_below(count, rnd) == 0)
                    {
                        u32 poseOff = (*entry << 2) + (s16)body->unk20 * 0x48;
                        body->unk34 = (u8 *)*(u32 *)(poseOff + poseTable);
                    }
                    entry++;
                    count++;
                } while (*entry != 0xFF);
            }
            body->unk1C--;
            body->unk1E = 0;
            moveMode = body->unk76 & 6;
            if (moveMode == 2 || moveMode == 4)
                body->state = follow_focus_then_pose;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body, 2, 0x40C0, 0);
            ((struct ModeByte *)&body->sprite->flags)->mode = 1;
            body->state = draw_if_visible;
        }
    }
}

/* A hero dropped onto its partner falls under gravity (unkB2 is its fall speed). Once its sprite is
 * 0x20 below the partner's, both heroes are let go of: their sprites are detached from the active
 * list (both of them when the link flag in gWorld->unkC is set), the partner's attached sprite is
 * released, and the body switches to place_at_focus_y. */
void fall_and_release(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct HeroBody *partner = body->partner;

    body->z += (s16)body->unkB2;
    body->unkB2 -= 0x33;
    if (body->sprite->unk2 >= partner->sprite->unk2 + 0x20)
    {
        obj_detach_active(body->sprite);
        if (gWorld->flagsC.byte & 0x80)
        {
            struct HeroBody *otherHero = heroB;

            if (body != heroA)
                otherHero = heroA;
            obj_detach_active(otherHero->sprite);
        }
        obj_release_node((void *)partner->unkA8);
        partner->unkA8 = 0;
        body->partner = (struct HeroBody *)((u8 *)partner->data + 8);
        partner->partner = 0;
        body->state = place_at_focus_y;
    }
}

/* Waits until the partner's child is gone, then sets BLDALPHA (gUnk_02000052) to an even 8/8 blend,
   starts the body's idle action (gActionCodes row 1 when World.unkC bit 7, the two-hero mode, is set),
   lifts the body to the focus object's y plus its data height and, while it has HP, aims it at its
   current target before moving on to update_pair_link. */
void place_at_focus_y(struct HeroBody *body)
{
    struct World **pworld = &gWorld;
    struct World *world = *pworld;
    u32 spriteFlags;

    if (body->partner->child == NULL)
    {
        gUnk_02000052 = 0x808; /* EVB 8, EVA 8 */
        sprite_set_action((struct SpriteObj *)body, 0, gActionCodes[(world->flagsC.byte >> 7) * 18] + ~body->data->pose, 0);
        spriteFlags = body->sprite->flags;
        body->sprite->flags = spriteFlags | 0x10;
        body->targetZ = body->z = ((s32)(obj_last_y((*pworld)->focus24C) << 16) >> 8) + body->data->targetY;
        if (body->data->hp != 0)
        {
            place_targets((struct Actor *)body, body->targetX / 0x100, body->targetY / 0x100, 0, -1);
            set_motion_speed_aux((struct Actor *)body, 0, 0x66);
        }
        body->state = update_pair_link;
    }
}

/* Body state that waits for its progress to finish, then links the body to its partner
   (partner_link_update with mode 0xFF) and switches the body to clear_state. */
void update_pair_link(struct HeroBody *body)
{
    struct HeroBody *partner = body->partner;

    step_motion_scaled((struct Actor *)body);
    if (body->flags & BODY_FLAG_PROGRESS_DONE)
    {
        partner_link_update((struct PartnerObj *)partner, (struct PartnerObj *)body, 0xFF);
        body->state = clear_state;
    }
}

/* Once the hero's sprite has finished its animation (flag 8), the hero's body is released. */
void draw_if_visible(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
        obj_release((struct PoolObj *)body);
}

/* Places the body by the focused hero: while the body still has HP it goes to the focus's last
   position plus the x and y offsets in unk34 (bytes 1 and 2) and the motion is reset. Then its
   motion starts after (unk34 byte 0 << 2) frames and it goes on to seek_hero. */
void follow_focus_then_pose(struct HeroBody *body)
{
    struct World *world = gWorld;
    u8 *follow = body->unk34;

    if (body->data->hp != 0)
    {
        u8 offX = follow[1];
        u8 offY = follow[2];
        s32 x = (s16)obj_last_x(world->focus24C) + offX;
        s32 y = (s16)obj_last_y(focus_obj()) + offY;

        place_targets((struct Actor *)body, x, y, 0, -1);
        set_motion_start((struct Actor *)body, 0);
    }
    set_motion_start((struct Actor *)body, follow[0] << 2);
    body->state = seek_hero;
}

/* If the body's sprite has flag bit 3 set, it gets action 1 (code 0x40C0) and its mode is
   cleared, slot 0x8C is set to -1, the window shadow gUnk_0200004A (WINOUT) becomes 0xC0FF,
   and the body goes on to follow_focus_then_pose. */
void hide_and_reset_slot(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 1, 0x40C0, 0);
        ((struct ModeByte *)&body->sprite->flags)->mode = 0;
        set_slot_value(0x8C, -1);
        gUnk_0200004A = 0xC0FF;
        body->state = follow_focus_then_pose;
    }
}

/* Once the body's sprite is idle (flags bit 3), sets it to sprite 0x40BE in mode 0 and picks
   two random pose timers: unkAE in 30..69 and unkA8 in 50..59. Then the body goes to
   update_pose_timers. */
void random_timers_init(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0x40BE, 0);
        ((struct ModeByte *)&body->sprite->flags)->mode = 0;
        body->unkAE = rand_below(0x28, mt19937_next()) + 0x1E;
        body->unkA8 = rand_below(0xA, mt19937_next()) + 0x32;
        body->state = update_pose_timers;
    }
}

/* Part step: resets the body's sub-state and its progress speed (unk7C, 0x100 = one step a frame), then starts the animation (start_anim_mode2). */
u32 part_step_start_anim_mode2(struct HeroBody *body)
{
    body->subState = 0;
    body->state = start_anim_mode2;
    body->unk7C = 0x100;
    return 1;
}

/* Body state that does nothing: clears body->state, so the body stops running a state function. */
void clear_state(struct HeroBody *body)
{
    body->state = 0;
}

/* Body state: plays action 2 of sprite 0x40BE, sets the sprite's mode to 1 and waits for the sprite to
 * finish in start_anim_mode3. */
void start_anim_mode2(struct HeroBody *body)
{
    sprite_set_action((struct SpriteObj *)body, 2, 0x40BE, 0);
    ((struct ModeByte *)&body->sprite->flags)->mode = 1;
    body->state = start_anim_mode3;
}

/* When the body's sprite has flag bit 3 set, starts action 3 (argument 0x40BE), sets the sprite's mode
 * to 1 and hands the body over to start_anim4_fx. */
void start_anim_mode3(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 3, 0x40BE, 0);
        ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        body->state = start_anim4_fx;
    }
}

/* Body state: once the current animation has finished (sprite flags bit 3), plays action 4, sets the
   sprite's mode to 1, spawns effect 0x11B8 at the body and hands the body to spawn_two_children. */
void start_anim4_fx(struct HeroBody *body)
{
    if (body->sprite->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 4, 0x40BE, 0);
        ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        effect_spawn_at(0x11B8, body->x / 0x100, body->y / 0x100, body->z / 0x100, (struct ActorObj *)body);
        body->state = spawn_two_children;
    }
}

/* Starts a hero body's animation: if its unk9C is set, plays action 2 when its partner is hero A and
 * action 5 otherwise (sprite mode 1). Then spawns effect 0x11E6 on the body and hands over to
 * follow_hero_anim. */
void start_anim_by_hero(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *partner = body->partner;

    if (body->unk9C != 0)
    {
        if (partner == heroA)
        {
            sprite_set_action((struct SpriteObj *)body, 2, 0x40BF, 0);
            ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body, 5, 0x40BF, 0);
            ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        }
    }
    effect_spawn_at(0x11E6, body->x / 0x100, body->y / 0x100, body->z / 0x100, (struct ActorObj *)body);
    body->state = (BodyFunc)follow_hero_anim;
}

/* Starts the attack or hit animation on the sprite that body's partner is pushing, when that sprite is active
 * and the partner is still alive: player A's partner plays action 4, anyone else's plays action 7. */
void start_anim_by_partner(struct HeroBody *body)
{
    struct HeroBody *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *partner = body->partner;

    if (body->sprite->flags & 8)
    {
        if (partner == heroA)
        {
            sprite_set_action((struct SpriteObj *)body, 4, 0x40BF, 0);
            ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body, 7, 0x40BF, 0);
            ((struct ModeByte *)&body->sprite->flags)->mode = 1;
        }
        if (body->data->hp != 0)
        {
            body->progressStep = PROGRESS_FULL;
            body->progress = 0;
            ((struct BodyFlagBits *)&body->flags)->active = 0; /* BODY_FLAG_PROGRESS_DONE */
        }
        body->state = fx_then_stop;
    }
}

/*
 * State after start_anim_by_partner: steps the timed progress; once it is done it spawns effect
 * 0x11F0 and, while the body still has HP, starts a new progress run of 40 frames, then goes on to
 * spawn_child_anim.
 */
void fx_then_stop(struct HeroBody *body)
{
    state_stack_advance_progress((struct Actor *)body);
    if (body->flags & BODY_FLAG_PROGRESS_DONE)
    {
        effect_spawn_at(0x11F0, body->x / 0x100, body->y / 0x100, body->z / 0x100, (struct ActorObj *)body);
        if (body->data->hp != 0)
        {
            body->progressStep = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(PROGRESS_FULL, 40);
            body->progress = 0;
            ((struct BodyFlagBits *)&body->flags)->active = 0; /* BODY_FLAG_PROGRESS_DONE */
        }
        body->state = (BodyFunc)spawn_child_anim;
    }
}

/* Steps the timed progress and, once a finished animation is due, goes back to action 0. When the
 * progress is done (flags bit 5) it turns to the other hero, if that one is still in play (unk76
 * mode 1): it becomes the partner and gets a linked 0x40C2 child that starts in rise_stop at once.
 * Either way wait_child_gone takes over. */
void choose_hero_target(struct HeroBody *body)
{
    u8 unused[4];
    struct HeroBody *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct HeroBody *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct HeroBody *target = body->partner;

    state_stack_advance_progress((struct Actor *)body);
    if (body->sprite->unk21 != 0 && (body->sprite->flags & 8))
        sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
    if (body->flags & 0x20)
    {
        if (target == heroA && ((struct ModeByte *)&heroB->unk76)->mode == 1)
            target = heroB;
        else if (target == heroB && ((struct ModeByte *)&heroA->unk76)->mode == 1)
            target = heroA;
        else
            target = 0;
        if (target != 0)
        {
            struct HeroBody *child;
            BodyFunc firstState;

            body->partner = target;
            child = (struct HeroBody *)obj_spawn_linked((struct PoolObj *)body, 0x40C2, (struct PoolObj *)target);
            firstState = rise_stop;
            child->state = firstState;
            firstState(child);
        }
        body->state = wait_child_gone;
    }
}

/* End of a hero's rise: nudges y by 0x100 and sets z to the 0x2600 hover height. A living hero
   (data->hp != 0) restarts its progress, which runs over 24 frames, then it moves on to start_anim1. */
void rise_stop(struct HeroBody *body)
{
    body->y += 0x100;
    body->z = 0x2600;
    if (body->data->hp != 0)
    {
        body->progressStep = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(PROGRESS_FULL, 24);
        body->progress = 0;
        ((struct BodyFlagBits *)&body->flags)->active = 0; /* BODY_FLAG_PROGRESS_DONE */
    }
    body->state = (BodyFunc)start_anim1;
}

/* Waits for the body's sprite to be set up (unk21 != 0) and its animation to end (flags bit 3), then
 * resets it to action 0. Once the body has no child left, it goes idle (state 0). */
void wait_child_gone(struct HeroBody *body)
{
    if (body->sprite->unk21 != 0)
    {
        if ((body->sprite->flags & 8) == 0)
            return;
        sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
    }
    if (body->child == 0)
        body->state = 0;
}
