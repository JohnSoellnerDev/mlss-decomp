/* Companion that seeks a free hero: pairs with it, its strike and rise animations, and the
 * barrage of shots aimed at the heroes. */

#include "global.h"
#include "struct/hero_work.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/half_bit0.h"
#include "struct/body_flag_bits.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_flag_bits.h"
#include "struct/sprite_flag_bits.h"
#include "structs.h"
#include "ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/companion_hero_seek.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_parts.h"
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

/* HeroSprite.unkE: a sprite's draw order; SPRITE_ORDER_DEFAULT unless placed against another. */
#define SPRITE_ORDER_DEFAULT 0x400

/* Actor.flags bit: state_stack_advance_progress has reached the end (progress > 0x3FFF) */
#define BODY_FLAG_PROGRESS_DONE 0x20
#define PROGRESS_FULL 0x4000

struct ModeByte
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct LinkBits11
{
    u8 filler0[0x11];
    u8 lo2 : 2;
    u8 mode : 2;
    u8 hi : 4;
};

typedef void (*BodyFunc)(struct Actor *);

u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
extern u16 gUnk_0200004A; /* WINOUT shadow in EWRAM (REG_BUF_WINOUT) */
extern u16 gUnk_02000052; /* BLDALPHA shadow in EWRAM (REG_BUF_BLDALPHA) */
extern const u16 gActionCodes[];
extern u32 gPoseTable[];

extern struct World *gWorld;

/* Once start_anim4_fx's animation has finished: holds action 5 of 0x40BE and spawns two linked
 * children with art 0x40C0, one per hero (unk20 = 0 / 1), each starting on its hero's first pose
 * record in gPoseTable (rows of 18 pointers per hero) and running init_random_timer. Then plays sound
 * 0x15D, spawns effect 0x2C7D at the body and goes on to random_timers_init. */
void spawn_two_children(struct Actor *body)
{
    BodyFunc childInit;
    struct Actor *child;
    u32 childArt;

    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 5, 0x40BE, 0);
        body->sprite->flags.bits.mode = 1;
        childArt = 0x40C0;

        child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, childArt, (struct PoolObj *)0);
        ((struct HalfBit0 *)&child->flags)->bit0 = 1;
        ((struct HalfBit2 *)&child->flags)->bit2 = 1;
        childInit = init_random_timer;
        child->state = (void (*)(struct Actor *))(void (*))childInit;
        childInit(child);
        child->heroNode = (struct HeroNode *)gPoseTable[0];          /* hero 0's first pose record */
        child->subTimer = 0;

        child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, childArt, (struct PoolObj *)0);
        ((struct HalfBit0 *)&child->flags)->bit0 = 1;
        ((struct HalfBit2 *)&child->flags)->bit2 = 1;
        child->state = (void (*)(struct Actor *))(void (*))childInit;
        childInit(child);
        child->heroNode = (struct HeroNode *)gPoseTable[18];         /* hero 1's first pose record */
        child->subTimer = 1;

        set_slot_value(0x15D, -1);
        effect_spawn_at(0x2C7D, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        body->state = (void (*)(struct Actor *))random_timers_init;
    }
}

/*
 * Idle loop of a body with up to two children (the child and its child); ends when there is no child.
 * Plays sound 0x15D every 30-69 frames and effect 0x2C7D every 50-59 frames. A child carrying an
 * attached sprite (unkA8) is drawn just in front of its partner with the attached sprite just behind
 * it, at the same spot. When only one of the two has one, the other is ordered against it by y; when
 * neither has one, both take SPRITE_ORDER_DEFAULT.
 */
void update_pose_timers(struct Actor *body)
{
    struct Actor *child;
    struct Actor *grand;
    struct PoseTimer *attached;
    s32 soundTimer;
    s32 placed;

    if (body->child == 0)
    {
        body->state = 0;
        return;
    }
    soundTimer = (u16)HERO_WORK(body)->timing - 1;
    HERO_WORK(body)->timing = soundTimer;
    if ((soundTimer << 16) < 0)
    {
        set_slot_value(0x15D, -1);
        HERO_WORK(body)->timing = rand_below(40, mt19937_next()) + 30;
    }
    if (--body->paramA8 < 0)
    {
        effect_spawn_at(0x2C7D, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        body->paramA8 = rand_below(10, mt19937_next()) + 50;
    }
    /* bit 0: the child was placed by its attached sprite, bit 1: the grandchild */
    placed = 0;
    child = body->child;
    attached = (struct PoseTimer *)child->paramA8;
    if (attached != 0)
    {
        u16 partnerOrder = (child->owner)->sprite->unkE;

        child->sprite->unkE = partnerOrder + 1;
        attached->unkE = partnerOrder - 1;
        attached->unk0 = child->sprite->x;
        attached->unk2 = child->sprite->y;
        placed = 1;
    }
    grand = (body->child)->child;
    if (grand != 0 && grand->paramA8 != 0)
    {
        struct PoseTimer *grandAttached = (struct PoseTimer *)grand->paramA8;
        u16 grandPartnerOrder = (grand->owner)->sprite->unkE;

        grand->sprite->unkE = grandPartnerOrder + 1;
        grandAttached->unkE = grandPartnerOrder - 1;
        grandAttached->unk0 = grand->sprite->x;
        grandAttached->unk2 = grand->sprite->y;
        placed |= 2;
    }
    switch (placed)
    {
    case 0:
        (body->child)->sprite->unkE = SPRITE_ORDER_DEFAULT;
        if ((body->child)->child != 0)
            ((body->child)->child)->sprite->unkE = SPRITE_ORDER_DEFAULT;
        break;
    case 1:
        if ((body->child)->child != 0)
        {
            if ((body->child)->posY < ((body->child)->child)->posY)
                ((body->child)->child)->sprite->unkE = (body->child)->sprite->unkE - 3;
            else
                ((body->child)->child)->sprite->unkE = (body->child)->sprite->unkE + 1;
        }
        break;
    case 2:
        if (((body->child)->child)->posY < (body->child)->posY)
            (body->child)->sprite->unkE = ((body->child)->child)->sprite->unkE - 3;
        else
            (body->child)->sprite->unkE = ((body->child)->child)->sprite->unkE + 1;
        break;
    }
}

/* Sets the hero body up to wait: no partner, sprite action 0 with flags 0x40C0, mode 1, and a
   random timer in unk1C (0x14 plus a random value from mt19937). Its state becomes
   hide_and_reset_slot, with unk74 at 0x7F. */
void init_random_timer(struct Actor *body)
{
    body->owner = 0;
    body->paramA8 = 0;
    sprite_set_action((struct SpriteObj *)body, 0, 0x40C0, 0);
    body->sprite->flags.bits.mode = 1;
    body->rate = rand_below(0, mt19937_next()) + 0x14;
    body->unk1E = 0;
    body->drawGroup = 0x7F;
    body->state = (void (*)(struct Actor *))hide_and_reset_slot;
}

/* Looks for a free hero close to this body (in the two hero slots 6 and 7): when one is near enough and not yet attached, it pairs with the hero and spawns the link sprite. Without a partner, a body with the pose flag set rolls a new pose from its pose table, or starts its pose-change action once the countdown runs out. */
void seek_hero(struct Actor *body)
{
    s32 i;
    struct ActorPart *hero;
    struct Actor *heroBody;
    struct Sprite *link;
    u32 frame;
    u32 moveMode;

    if (body->owner != 0)
        return;
    step_motion(body);
    for (i = 0; i < 2; i++)
    {
        s32 dx;
        s32 dy;
        s32 dx16;
        s32 dy8;
        s32 dist;

        hero = gWorld->slots[HERO_SLOT_A + i];
        heroBody = &hero->body;
        if ((heroBody->mode & 6) != 2)
            continue;
        if (heroBody->baseZ < 0)
            continue;
        dx = body->baseX - heroBody->baseX;
        if (dx < 0)
            dx += 0xF;
        dx16 = dx >> 4;
        dy = body->baseY - heroBody->baseY;
        if (dy < 0)
            dy += 7;
        dy8 = dy >> 3;
        dist = dx16 * dx16 + dy8 * dy8;
        if (dist > 0x6400 || heroBody->baseZ != 0)
            continue;
        if ((BodyFunc)(void (*)(struct Actor *))heroBody->state == 0 || (s16)heroBody->dh > 0)
            heroBody->dh = 0;
        link = (struct Sprite *)spawn_obj_by_id(0x40C1, 0, 2, 1);
        sprite_entry_update((struct SpriteEnt *)link);
        frame = ((u8 *)body->sprite)[0x23] + 1;
        if (frame == ((u8 *)body->sprite)[0x25])
            frame = 0;
        obj_load_record((struct RecObj *)link, 0, frame, (void (*)(void *, s32))0, 0);
        body->paramA8 = (s32)link;
        ((struct LinkBits11 *)link)->mode = 1;
        link->x = body->sprite->x;
        link->y = body->sprite->y;
        link->unkE = heroBody->sprite->unkE - 1;
        gUnk_02000052 = 0x1000;
        body->owner = heroBody;
        heroBody->owner = body;
        heroBody->motionSpeed = body->motionSpeed;
        moveMode = heroBody->mode & 6;
        if (moveMode == 2 || moveMode == 4)
            heroBody->state = (void (*)(struct Actor *))fall_and_release;
        break;
    }
    if (body->flags & 0x20)
    {
        if (body->rate != 0)
        {
            u8 *poseList = (u8 *)body->heroNode;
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
                        u32 poseOff = (*entry << 2) + (s16)body->subTimer * 0x48;
                        body->heroNode = (struct HeroNode *)*(u32 *)(poseOff + poseTable);
                    }
                    entry++;
                    count++;
                } while (*entry != 0xFF);
            }
            body->rate--;
            body->unk1E = 0;
            moveMode = body->mode & 6;
            if (moveMode == 2 || moveMode == 4)
                body->state = (void (*)(struct Actor *))follow_focus_then_pose;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body, 2, 0x40C0, 0);
            body->sprite->flags.bits.mode = 1;
            body->state = (void (*)(struct Actor *))draw_if_visible;
        }
    }
}

/* A hero dropped onto its partner falls under gravity (unkB2 is its fall speed). Once its sprite is
 * 0x20 below the partner's, both heroes are let go of: their sprites are detached from the active
 * list (both of them when the link flag in gWorld->unkC is set), the partner's attached sprite is
 * released, and the body switches to place_at_focus_y. */
void fall_and_release(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *partner = body->owner;

    body->posZ += (s16)body->dh;
    body->dh -= 0x33;
    if (body->sprite->y >= partner->sprite->y + 0x20)
    {
        obj_detach_active(body->sprite);
        if (gWorld->flagsC.byte & 0x80)
        {
            struct Actor *otherHero = heroB;

            if (body != heroA)
                otherHero = heroA;
            obj_detach_active(otherHero->sprite);
        }
        obj_release_node((void *)partner->paramA8);
        partner->paramA8 = 0;
        body->owner = (struct Actor *)((u8 *)partner->part + 8);
        partner->owner = 0;
        body->state = (void (*)(struct Actor *))place_at_focus_y;
    }
}

/* Waits until the partner's child is gone, then sets BLDALPHA (gUnk_02000052) to an even 8/8 blend,
   starts the body's idle action (gActionCodes row 1 when World.unkC bit 7, the two-hero mode, is set),
   lifts the body to the focus object's y plus its data height and, while it has HP, aims it at its
   current target before moving on to update_pair_link. */
void place_at_focus_y(struct Actor *body)
{
    struct World **pworld = &gWorld;
    struct World *world = *pworld;
    u32 spriteFlags;

    if ((body->owner)->child == NULL)
    {
        gUnk_02000052 = 0x808; /* EVB 8, EVA 8 */
        sprite_set_action((struct SpriteObj *)body, 0, gActionCodes[(world->flagsC.byte >> 7) * 18] + ~(body->part)->slot, 0);
        spriteFlags = body->sprite->flags.byte;
        body->sprite->flags.byte = spriteFlags | 0x10;
        body->baseZ = body->posZ = ((s32)(obj_last_y((*pworld)->focus24C) << 16) >> 8) + (body->part)->targetY;
        if ((body->part)->hp != 0)
        {
            place_targets(body, body->baseX / 0x100, body->baseY / 0x100, 0, -1);
            set_motion_speed_aux(body, 0, 0x66);
        }
        body->state = (void (*)(struct Actor *))update_pair_link;
    }
}

/* Body state that waits for its progress to finish, then links the body to its partner
   (partner_link_update with mode 0xFF) and switches the body to clear_state. */
void update_pair_link(struct Actor *body)
{
    struct Actor *partner = body->owner;

    step_motion_scaled(body);
    if (body->flags & BODY_FLAG_PROGRESS_DONE)
    {
        partner_link_update((struct PartnerObj *)partner, (struct PartnerObj *)body, 0xFF);
        body->state = (void (*)(struct Actor *))clear_state;
    }
}

/* Once the hero's sprite has finished its animation (flag 8), the hero's body is released. */
void draw_if_visible(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
        obj_release((struct PoolObj *)body);
}

/* Places the body by the focused hero: while the body still has HP it goes to the focus's last
   position plus the x and y offsets in unk34 (bytes 1 and 2) and the motion is reset. Then its
   motion starts after (unk34 byte 0 << 2) frames and it goes on to seek_hero. */
void follow_focus_then_pose(struct Actor *body)
{
    struct World *world = gWorld;
    u8 *follow = (u8 *)body->heroNode;

    if ((body->part)->hp != 0)
    {
        u8 offX = follow[1];
        u8 offY = follow[2];
        s32 x = (s16)obj_last_x(world->focus24C) + offX;
        s32 y = (s16)obj_last_y(focus_obj()) + offY;

        place_targets(body, x, y, 0, -1);
        set_motion_start(body, 0);
    }
    set_motion_start(body, follow[0] << 2);
    body->state = (void (*)(struct Actor *))seek_hero;
}

/* If the body's sprite has flag bit 3 set, it gets action 1 (code 0x40C0) and its mode is
   cleared, slot 0x8C is set to -1, the window shadow gUnk_0200004A (WINOUT) becomes 0xC0FF,
   and the body goes on to follow_focus_then_pose. */
void hide_and_reset_slot(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 1, 0x40C0, 0);
        body->sprite->flags.bits.mode = 0;
        set_slot_value(0x8C, -1);
        gUnk_0200004A = 0xC0FF;
        body->state = (void (*)(struct Actor *))follow_focus_then_pose;
    }
}

/* Once the body's sprite is idle (flags bit 3), sets it to sprite 0x40BE in mode 0 and picks
   two random pose timers: unkAE in 30..69 and unkA8 in 50..59. Then the body goes to
   update_pose_timers. */
void random_timers_init(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 0, 0x40BE, 0);
        body->sprite->flags.bits.mode = 0;
        HERO_WORK(body)->timing = rand_below(0x28, mt19937_next()) + 0x1E;
        body->paramA8 = rand_below(0xA, mt19937_next()) + 0x32;
        body->state = (void (*)(struct Actor *))update_pose_timers;
    }
}

/* Part step: resets the body's sub-state and its progress speed (unk7C, 0x100 = one step a frame), then starts the animation (start_anim_mode2). */
u32 part_step_start_anim_mode2(struct Actor *body)
{
    body->savedState = 0;
    body->state = (void (*)(struct Actor *))start_anim_mode2;
    body->motionSpeed = 0x100;
    return 1;
}

/* Body state that does nothing: clears body->state, so the body stops running a state function. */
void clear_state(struct Actor *body)
{
    body->state = 0;
}

/* Body state: plays action 2 of sprite 0x40BE, sets the sprite's mode to 1 and waits for the sprite to
 * finish in start_anim_mode3. */
void start_anim_mode2(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 2, 0x40BE, 0);
    body->sprite->flags.bits.mode = 1;
    body->state = (void (*)(struct Actor *))start_anim_mode3;
}

/* When the body's sprite has flag bit 3 set, starts action 3 (argument 0x40BE), sets the sprite's mode
 * to 1 and hands the body over to start_anim4_fx. */
void start_anim_mode3(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 3, 0x40BE, 0);
        body->sprite->flags.bits.mode = 1;
        body->state = (void (*)(struct Actor *))start_anim4_fx;
    }
}

/* Body state: once the current animation has finished (sprite flags bit 3), plays action 4, sets the
   sprite's mode to 1, spawns effect 0x11B8 at the body and hands the body to spawn_two_children. */
void start_anim4_fx(struct Actor *body)
{
    if (body->sprite->flags.byte & 8)
    {
        sprite_set_action((struct SpriteObj *)body, 4, 0x40BE, 0);
        body->sprite->flags.bits.mode = 1;
        effect_spawn_at(0x11B8, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        body->state = (void (*)(struct Actor *))spawn_two_children;
    }
}

/* Starts a hero body's animation: if its unk9C is set, plays action 2 when its partner is hero A and
 * action 5 otherwise (sprite mode 1). Then spawns effect 0x11E6 on the body and hands over to
 * follow_hero_anim. */
void start_anim_by_hero(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *partner = body->owner;

    if ((s32)body->param9C != 0)
    {
        if (partner == heroA)
        {
            sprite_set_action((struct SpriteObj *)body, 2, 0x40BF, 0);
            body->sprite->flags.bits.mode = 1;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body, 5, 0x40BF, 0);
            body->sprite->flags.bits.mode = 1;
        }
    }
    effect_spawn_at(0x11E6, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
    body->state = (void (*)(struct Actor *))(void (*))(BodyFunc)follow_hero_anim;
}

/* Starts the attack or hit animation on the sprite that body's partner is pushing, when that sprite is active
 * and the partner is still alive: player A's partner plays action 4, anyone else's plays action 7. */
void start_anim_by_partner(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *partner = body->owner;

    if (body->sprite->flags.byte & 8)
    {
        if (partner == heroA)
        {
            sprite_set_action((struct SpriteObj *)body, 4, 0x40BF, 0);
            body->sprite->flags.bits.mode = 1;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body, 7, 0x40BF, 0);
            body->sprite->flags.bits.mode = 1;
        }
        if ((body->part)->hp != 0)
        {
            body->motionStart = PROGRESS_FULL;
            body->progress = 0;
            ((struct BodyFlagBits *)&body->flags)->active = 0; /* BODY_FLAG_PROGRESS_DONE */
        }
        body->state = (void (*)(struct Actor *))fx_then_stop;
    }
}

/*
 * State after start_anim_by_partner: steps the timed progress; once it is done it spawns effect
 * 0x11F0 and, while the body still has HP, starts a new progress run of 40 frames, then goes on to
 * spawn_child_anim.
 */
void fx_then_stop(struct Actor *body)
{
    state_stack_advance_progress(body);
    if (body->flags & BODY_FLAG_PROGRESS_DONE)
    {
        effect_spawn_at(0x11F0, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        if ((body->part)->hp != 0)
        {
            body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(PROGRESS_FULL, 40);
            body->progress = 0;
            ((struct BodyFlagBits *)&body->flags)->active = 0; /* BODY_FLAG_PROGRESS_DONE */
        }
        body->state = (void (*)(struct Actor *))(void (*))(BodyFunc)spawn_child_anim;
    }
}

/* Steps the timed progress and, once a finished animation is due, goes back to action 0. When the
 * progress is done (flags bit 5) it turns to the other hero, if that one is still in play (unk76
 * mode 1): it becomes the partner and gets a linked 0x40C2 child that starts in rise_stop at once.
 * Either way wait_child_gone takes over. */
void choose_hero_target(struct Actor *body)
{
    u8 unused[4];
    struct Actor *heroA = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *heroB = &gWorld->slots[HERO_SLOT_B]->body;
    struct Actor *target = body->owner;

    state_stack_advance_progress(body);
    if (body->sprite->anim != 0 && (body->sprite->flags.byte & 8))
        sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
    if (body->flags & 0x20)
    {
        if (target == heroA && ((struct ModeByte *)&heroB->mode)->mode == 1)
            target = heroB;
        else if (target == heroB && ((struct ModeByte *)&heroA->mode)->mode == 1)
            target = heroA;
        else
            target = 0;
        if (target != 0)
        {
            struct Actor *child;
            BodyFunc firstState;

            body->owner = target;
            child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40C2, (struct PoolObj *)target);
            firstState = rise_stop;
            child->state = (void (*)(struct Actor *))(void (*))firstState;
            firstState(child);
        }
        body->state = (void (*)(struct Actor *))wait_child_gone;
    }
}

/* End of a hero's rise: nudges y by 0x100 and sets z to the 0x2600 hover height. A living hero
   (data->hp != 0) restarts its progress, which runs over 24 frames, then it moves on to start_anim1. */
void rise_stop(struct Actor *body)
{
    body->posY += 0x100;
    body->posZ = 0x2600;
    if ((body->part)->hp != 0)
    {
        body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(PROGRESS_FULL, 24);
        body->progress = 0;
        ((struct BodyFlagBits *)&body->flags)->active = 0; /* BODY_FLAG_PROGRESS_DONE */
    }
    body->state = (void (*)(struct Actor *))(void (*))(BodyFunc)start_anim1;
}

/* Waits for the body's sprite to be set up (unk21 != 0) and its animation to end (flags bit 3), then
 * resets it to action 0. Once the body has no child left, it goes idle (state 0). */
void wait_child_gone(struct Actor *body)
{
    if (body->sprite->anim != 0)
    {
        if ((body->sprite->flags.byte & 8) == 0)
            return;
        sprite_set_action((struct SpriteObj *)body, 0, 0, 0);
    }
    if (body->child == 0)
        body->state = 0;
}


/* Once the motion has started (flags bit 5 set), spawns the rising child (art 0x40C2) linked
   to the partner and starts its rise. A body with an effect gives up its handle and active flag,
   then moves on to choose_hero_target. */
void spawn_child_anim(struct Actor *body)
{
    struct Actor *partner = body->owner;
    struct Actor *child;
    void (*riseAnim)(struct Actor *body);

    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        child = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40C2, (struct PoolObj *)partner);
        riseAnim = rise_anim1;
        child->state = (void (*))riseAnim;
        riseAnim(child);
        if (body->part->hp != 0)
        {
            body->motionStart = 0x4000;
            body->progress = 0;
            ((struct ActorFlagBits *)&body->flags)->bit5 = 0;
        }
        body->state = (void (*))(void (*))choose_hero_target;
    }
}

/* Once the body's link timer has run out, or its sprite has bit 3 set, clear slot 0x65 and
 * start the follow animation: anim 3 when the partner is hero A, anim 6 otherwise. Either
 * way the sprite's mode is set to 1 and the state becomes start_anim_by_partner. */
void follow_hero_anim(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[HERO_SLOT_A]->body;
    struct Actor *partner = body->owner;

    if ((u32)body->param9C == 0 || (((struct ActorSprite *)body->sprite)->flags & 0x8))
    {
        set_slot_value(0x65, -1);
        if (partner == hero_a)
        {
            sprite_set_action((struct SpriteObj *)body, 3, 0x40BF, 0);
            ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
            body->state = (void (*))(void (*))start_anim_by_partner;
        }
        else
        {
            sprite_set_action((struct SpriteObj *)body, 6, 0x40BF, 0);
            ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
            body->state = (void (*))(void (*))start_anim_by_partner;
        }
    }
}

/* Actor.flags: set by state_stack_advance_progress once the motion has finished */
#define ACTOR_FLAG_MOTION_DONE 0x20

/* ActorSprite.flags: set by the sprite's animation once it has played out */
#define SPRITE_FLAG_ANIM_OVER 0x8

/* the art (sprite set) of the strike attach_to_heroes drops on each hero */
#define ART_HERO_STRIKE 0x40C2
s32 rand_below(s32 range, u32 seed);

/* Part step: switches the body to start_anim_by_hero at normal speed (0x100) and returns 1 to say it changed state. */
u32 part_step_start_anim_by_hero(struct Actor *body)
{
    body->savedState = 0;
    body->state = (void (*))(void (*))start_anim_by_hero;
    body->motionSpeed = 0x100;
    return 1;
}

/* Advances the body's motion (state_stack_advance_progress). Once that motion has finished (flags
   0x20), plays animation 1 with flag 0x40C2 and sprite mode 1, clears slot 0x15D to -1 and moves
   on to fx_at_partner_a. */
void start_anim1(struct Actor *body)
{
    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        sprite_set_action((struct SpriteObj *)body, 1, 0x40C2, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        set_slot_value(0x15D, -1);
        body->state = (void (*))fx_at_partner_a;
    }
}

/* Rising step: lifts the body by 0x100 and sets its height to 0x2600, plays animation 1 with art 0x40C2
 * and sprite mode 1, clears slot 0x15D to -1, and moves on to fx_at_partner_b. */
void rise_anim1(struct Actor *body)
{
    body->posY += 0x100;
    body->posZ = 0x2600;
    sprite_set_action((struct SpriteObj *)body, 1, 0x40C2, 0);
    ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
    set_slot_value(0x15D, -1);
    body->state = (void (*))fx_at_partner_b;
}

/* Once the body's sprite has its bit 3 set (the strike has landed), plays the strike art (0x40C2) on the
 * body, spawns effect 0x1202 at the partner's position and hands over to link_anim3_a. */
void fx_at_partner_a(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 2, 0x40C2, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        body->state = (void (*)(struct Actor *))link_anim3_a;
    }
}

/* Once the sprite is flagged (bit 3), plays the hero strike art on this body, switches its
 * sprite mode to 1, spawns the partner's hit effect at the partner's position, and moves on to link_anim3_b. */
void fx_at_partner_b(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 2, ART_HERO_STRIKE, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        body->state = (void (*)(struct Actor *))link_anim3_b;
    }
}

/* Link attack, first half: once the partner is at its link-pose height (targetZ 0, mode 2) the body is
 * linked to it. When the body's sprite has its bit 3 set (the strike has landed), it plays the hero
 * strike art, switches its sprite mode to 1 and moves on to draw_if_visible_b. */
void link_anim3_a(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (partner->baseZ == 0 && (partner->mode & 0x3E) == 2)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 3, ART_HERO_STRIKE, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        body->state = (void (*))draw_if_visible_b;
    }
}

/* Partner-link step: when the partner is linked (targetZ 0, mode bits 1-5 equal 2) it updates the link
   with mode 0xFF. Once the sprite reaches its end flag (bit 3), it plays action 3 and switches to
   draw_if_visible_c. */
void link_anim3_b(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (partner->baseZ == 0 && (partner->mode & 0x3E) == 2)
    {
        partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
    }
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 3, 0x40C2, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        body->state = (void (*))draw_if_visible_c;
    }
}

/* Releases the actor once its sprite's animation has played out (flag 0x8). */
void draw_if_visible_b(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & SPRITE_FLAG_ANIM_OVER)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* State handler: once the body's sprite has its done bit (0x8) set, release the body. */
void draw_if_visible_c(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Waits until the body's sprite is visible, then starts action 0xA (with flag 0x40BF) and sets the
   sprite's mode to 1. A body with an effect also drops its handle and clears its active flag. Then it
   goes on to attach_to_heroes. */
void start_anim10(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 0xA, 0x40BF, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        if (body->part->hp != 0)
        {
            body->motionStart = 0x4000;
            body->progress = 0;
            ((struct ActorFlagBits *)&body->flags)->bit5 = 0;
        }
        body->state = (void (*))attach_to_heroes;
    }
}

/* Once the caster's motion has finished: plays effect 0x11F0 at its position and drops a strike
 * (ART_HERO_STRIKE, starting in rise_stop_b) on each hero whose mode is 2, making that hero the
 * caster's partner; then waits for the strikes to end (wait_child_idle). */
void attach_to_heroes(struct Actor *body)
{
    struct ActorPart *heroA = gWorld->slots[HERO_SLOT_A];
    struct Actor *bodyA = &heroA->body;
    struct ActorPart *heroB = gWorld->slots[HERO_SLOT_B];
    struct Actor *bodyB = &heroB->body;
    struct Actor *strike;
    void (*firstState)(struct Actor *body);

    state_stack_advance_progress(body);
    if (body->flags & ACTOR_FLAG_MOTION_DONE)
    {
        effect_spawn_at(0x11F0, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        if ((heroA->body.mode & 6) == 2)
        {
            body->owner = bodyA;
            strike = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, ART_HERO_STRIKE, (struct PoolObj *)bodyA);
            firstState = rise_stop_b;
            strike->state = (void (*))firstState;
            firstState(strike);
        }
        if ((heroB->body.mode & 6) == 2)
        {
            body->owner = bodyB;
            strike = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, ART_HERO_STRIKE, (struct PoolObj *)bodyB);
            firstState = rise_stop_b;
            strike->state = (void (*))firstState;
            firstState(strike);
        }
        body->state = (void (*))wait_child_idle;
    }
}

// Once the body's sprite is ready (flags bit 3), plays its ART_HERO_STRIKE action 2 and spawns
// effect 0x1202 at the partner. A partner that's on the ground and idle in mode 2 is linked to
// the body (mask 0xFF), then the body moves on to start_anim3_c.
void fx_at_partner_link(struct Actor *body)
{
    struct Actor *partner = body->owner;

    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 2, ART_HERO_STRIKE, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        if (partner->baseZ == 0 && (partner->mode & 0x3E) == 2)
        {
            partner_link_update((struct PartnerObj *)body, (struct PartnerObj *)partner, 0xFF);
        }
        body->state = (void (*))start_anim3_c;
    }
}

/* Once the body's sprite is ready (flags bit 3), plays its ART_HERO_STRIKE action 3 and moves on to
   draw_if_visible_d. */
void start_anim3_c(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 3, ART_HERO_STRIKE, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        body->state = (void (*))draw_if_visible_d;
    }
}

/* Ends the rise: lifts the body one step (0x100), holds it at height 0x2600,
 * and for bodies whose data has an effect, sets a progress step of
 * PROGRESS_FULL / 40 and clears the active flag. Then hands over to start_anim1_b. */
void rise_stop_b(struct Actor *body)
{
    body->posY += 0x100;
    body->posZ = 0x2600;
    if (body->part->hp != 0)
    {
        body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x28);
        body->progress = 0;
        ((struct ActorFlagBits *)&body->flags)->bit5 = 0;
    }
    body->state = (void (*))start_anim1_b;
}

/* Waits for the body's sprite to go idle. For a sprite of kind != 0 whose animation has ended (flag
 * 8), it plays action 0 (param 0x40BF) and sets the sprite mode to 0. Once the body has no child
 * left, its state is cleared. */
void wait_child_idle(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->kind != 0)
    {
        if ((((struct ActorSprite *)body->sprite)->flags & 0x8) == 0)
        {
            return;
        }
        sprite_set_action((struct SpriteObj *)body, 0, 0x40BF, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 0;
    }
    if (body->child == 0)
    {
        body->state = 0;
    }
}

/* Part step that hands the body over to animation step 8 (fx_anim8), clearing unk50 and setting unk7C to 0x100 first. Returns 1. */
u32 part_step_fx_anim8(struct Actor *body)
{
    body->savedState = 0;
    body->state = (void (*))fx_anim8;
    body->motionSpeed = 0x100;
    return 1;
}

/* Once the sprite's current animation has ended, releases the body (the name says "draw", but it only frees). */
void draw_if_visible_d(struct Actor *body)
{
    if (((struct ActorSprite *)body->sprite)->flags & SPRITE_FLAG_ANIM_OVER)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Advances the body's progress. Once the motion has finished (flags bit 5), it starts action 1 on the sprite, sets the
 * sprite's mode to 1, sets slot 0x15D to -1 and hands over to fx_at_partner_link. */
void start_anim1_b(struct Actor *body)
{
    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        sprite_set_action((struct SpriteObj *)body, 1, 0x40C2, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        set_slot_value(0x15D, -1);
        body->state = (void (*))fx_at_partner_link;
    }
}

/* Animation step 8: when the body has a linked timer, plays art 0x40BF with sprite mode 1; then
 * always spawns effect 0x11E6 at the body's position and moves on to start_anim9. */
void fx_anim8(struct Actor *body)
{
    if ((u32)body->param9C != 0)
    {
        sprite_set_action((struct SpriteObj *)body, 8, 0x40BF, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
    }
    effect_spawn_at(0x11E6, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
    body->state = (void (*)(struct Actor *))start_anim9;
}

/* Animation step 9: once the body's timeLink is gone (or its sprite has flag bit 3 set), plays sound
 * 0x65, plays art 0x40BF with sprite mode 1, then moves on to start_anim10. */
void start_anim9(struct Actor *body)
{
    if ((u32)body->param9C == 0 || (((struct ActorSprite *)body->sprite)->flags & 0x8))
    {
        set_slot_value(0x65, -1);
        sprite_set_action((struct SpriteObj *)body, 9, 0x40BF, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        body->state = (void (*))start_anim10;
    }
}

/* Once the sprite's animation has ended, detaches it and sets up wander_step's barrage: a shot
 * period of 70-89 frames, hero A's first shot a random part of it away and hero B's half a period
 * after that, each with 3 + rand_below(1) shots, and the first untargeted shot in 35-49 frames.
 * If the data has an effect, the handle is reset to 0x4000 / 0x20 and the active bit cleared. */
void start_wander_timers(struct Actor *body)
{
    s32 period;
    s32 phase;
    s32 half;
    s32 phaseB;

    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        obj_detach_active((struct ActorSprite *)body->sprite);
        if (body->part->hp != 0)
        {
            body->motionStart = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(0x4000, 0x20);
            body->progress = 0;
            ((struct ActorFlagBits *)&body->flags)->bit5 = 0;
        }
        period = rand_below(20, mt19937_next()) + 70;
        phase = rand_below(period, mt19937_next());
        body->rate = ((rand_below(1, mt19937_next()) + 3) << 8) | (period - phase);
        half = period / 2;
        phaseB = phase - half;
        if (phase < half)
        {
            phaseB = phase + half;
        }
        phase = phaseB;
        body->unk1E = ((rand_below(1, mt19937_next()) + 3) << 8) | (period - phase);
        body->subTimer = rand_below(15, mt19937_next()) + 35;
        body->state = (void (*))wander_step;
    }
}

/* Each frame of the barrage: counts down the shot timers and, when one runs out, launches a projectile
   (art 0x40C4) that flies in from the right at hero A, at hero B or at no one (set_focus_pos_a/b/c),
   pushing the untargeted shot back by 35-49 frames. Once all shots are spent it waits for them to end
   (free_data_done). */
void wander_step(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *shot;
    void (*launch)(struct Actor *body);
    s32 frames;
    s32 delay;
    u16 rawFrames;

    heroA = &gWorld->slots[HERO_SLOT_A]->body;
    heroB = &gWorld->slots[HERO_SLOT_B]->body;
    state_stack_advance_progress(body);
    if (body->flags & 0x20)
    {
        if ((u8)body->rate != 0)
        {
            body->rate = body->rate - 1;
        }
        else if (body->rate & 0xFF00)
        {
            body->rate = body->rate - 0x100;
            delay = rand_below(20, mt19937_next()) + 70;
            body->rate = delay + body->rate;
            delay = rand_below(15, mt19937_next()) + 35;
            body->subTimer = delay + body->subTimer;
            body->owner = heroA;
            shot = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40C4, (struct PoolObj *)0);
            launch = set_focus_pos_a;
            shot->state = (void (*))launch;
            launch(shot);
        }
        if ((u8)body->unk1E != 0)
        {
            body->unk1E = body->unk1E - 1;
        }
        else if ((s16)body->unk1E & 0xFF00)
        {
            body->unk1E = body->unk1E - 0x100;
            delay = rand_below(20, mt19937_next()) + 70;
            body->unk1E = delay + body->unk1E;
            delay = rand_below(15, mt19937_next()) + 35;
            body->subTimer = delay + body->subTimer;
            body->owner = heroB;
            shot = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40C4, (struct PoolObj *)0);
            launch = set_focus_pos_b;
            shot->state = (void (*))launch;
            launch(shot);
        }
        rawFrames = body->subTimer;
        frames = body->subTimer;
        if (frames != 0)
        {
            body->subTimer = rawFrames - 1;
        }
        else if (body->rate != 0 && (s16)body->unk1E != 0)
        {
            delay = rand_below(15, mt19937_next()) + 35;
            body->subTimer = delay + body->subTimer;
            body->owner = NULL;
            shot = (struct Actor *)obj_spawn_linked((struct PoolObj *)body, 0x40C4, (struct PoolObj *)0);
            launch = set_focus_pos_c;
            shot->state = (void (*))launch;
            launch(shot);
        }
        if ((body->rate | (s16)body->unk1E | body->subTimer) == 0)
        {
            body->state = (void (*))free_data_done;
        }
    }
}

/* First state of a barrage shot aimed at hero A (spawned by wander_step): puts the shot 256 px right
 * of the camera (gWorld->focus) at height 120, flies it towards hero A's lane (camera + 224, 92,
 * height 60) when the data has an effect, plays sounds 0x88 and 0x8D (set_slot_value) and goes on to
 * the next leg (fx_only_c). */
void set_focus_pos_a(struct Actor *body)
{
    s32 destX;
    s32 destY;
    s32 startX;
    s32 keepVolume;

    startX = (s16)obj_last_x(gWorld->focus24C) * 0x100 + 0x10000;
    body->posX = startX;
    body->baseX = startX;
    body->posZ = 0x7800;
    body->baseZ = 0x7800;
    body->flags78 = (body->flags78 & 0x1F) | 0x20;
    if (body->part->hp != 0)
    {
        destX = (s16)obj_last_x(gWorld->focus24C) + 0xE0;
        destY = (s16)obj_last_y(gWorld->focus24C) + 0x5C;
        place_targets(body, destX, destY, 0x3C, -1);
        set_motion_start(body, 0x140);
    }
    keepVolume = -1;
    set_slot_value(0x88, keepVolume);
    set_slot_value(0x8D, keepVolume);
    body->state = (void (*))fx_only_c;
}

static inline void *world_focus(struct World *world)
{
    return world->focus24C;
}

/* Per-frame update while the actor is being released: steps its motion and, once its release
 * flag (0x20) is set, detaches the partner, puts the release effect on the focus object (when
 * the data asks for one) and switches to the off-screen state. */
void release_fx_a(struct Actor *body)
{
    struct World **world = &gWorld;
    struct Actor *partner = body->owner;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (partner != NULL)
        {
            obj_list_push_arg((struct SpriteObj *)body, 0);
        }
        if (body->part->hp != 0)
        {
            s32 fx_x = (s16)obj_last_x(world_focus(*world)) + 0x36;
            s32 fx_y = (s16)obj_last_y(world_focus(*world)) + 0x5c;
            place_targets(body, fx_x, fx_y, 10, -1);
            set_motion_start(body, 0x2c0);
        }
        body->state = (void (*))check_offscreen_b;
    }
}

/* Puts the body 256 px right of the focus object's last x, 120 px up (z), and, while its data has
   an effect, sends it at speed 0x140 to (focus x + 210, focus y + 124) at height 60. Plays sounds
   0x88 and 0x8D (set_slot_value), then waits in fx_only_b. */
void set_focus_pos_b(struct Actor *body)
{
    s32 x;
    s32 y;
    s32 startX;
    s32 keepVolume;

    /* positions are 24.8 fixed point */
    startX = (s16)obj_last_x(gWorld->focus24C) * 0x100 + 0x10000;
    body->posX = startX;
    body->baseX = startX;
    body->posZ = 0x7800;
    body->baseZ = 0x7800;
    if (body->part->hp != 0)
    {
        x = (s16)obj_last_x(gWorld->focus24C) + 0xD2;
        y = (s16)obj_last_y(gWorld->focus24C) + 0x7C;
        place_targets(body, x, y, 0x3C, -1);
        set_motion_start(body, 0x140);
    }
    keepVolume = -1;
    set_slot_value(0x88, keepVolume);
    set_slot_value(0x8D, keepVolume);
    body->state = (void (*))fx_only_b;
}

void release_fx_b(struct Actor *body)
{
    struct World **world = &gWorld;
    struct Actor *partner = body->owner;

    /* Steps the effect. Once its release flag (0x20) is set, it notifies the partner if there is one, moves to the spot over the focus if it has an effect, then hands over to check_offscreen. */
    step_motion(body);
    if (body->flags & 0x20)
    {
        if (partner != NULL)
        {
            obj_list_push_arg((struct SpriteObj *)body, 0);
        }
        if (body->part->hp != 0)
        {
            s32 spotX = (s16)obj_last_x(world_focus(*world)) + 0x28;
            s32 spotY = (s16)obj_last_y(world_focus(*world)) + 0x7c;
            place_targets(body, spotX, spotY, 10, -1);
            set_motion_start(body, 0x2c0);
        }
        body->state = (void (*))check_offscreen;
    }
}

/* Puts the body 256 px right of the focus object's last x, 120 px up (z), and, while its data has
   an effect, sends it at speed 0xC0 to (focus x + 217, focus y + 108) at height 60. Plays sounds
   0x88 and 0x8D (set_slot_value), then flies on in fx_only_a. */
void set_focus_pos_c(struct Actor *body)
{
    s32 x;
    s32 y;
    s32 startX;
    s32 keepVolume;

    /* positions are 24.8 fixed point */
    startX = (s16)obj_last_x(gWorld->focus24C) * 0x100 + 0x10000;
    body->posX = startX;
    body->baseX = startX;
    body->posZ = 0x7800;
    body->baseZ = 0x7800;
    if (body->part->hp != 0)
    {
        x = (s16)obj_last_x(gWorld->focus24C) + 0xD9;
        y = (s16)obj_last_y(gWorld->focus24C) + 0x6C;
        place_targets(body, x, y, 0x3C, -1);
        set_motion_start(body, 0xC0);
    }
    keepVolume = -1;
    set_slot_value(0x88, keepVolume);
    set_slot_value(0x8D, keepVolume);
    body->state = (void (*))fx_only_a;
}

/* Steps the body's motion. While its flag 0x20 is set, it places the effect at the focus's last position
 * (offset to the effect's spot), starts its motion, and then follows the focus while the effect plays. */
void fx_only_a(struct Actor *body)
{
    struct World **world = &gWorld;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->part->hp != 0)
        {
            s32 x = (s16)obj_last_x(world_focus(*world)) + 0xb1;
            s32 y = (s16)obj_last_y(world_focus(*world)) + 0x6c;
            place_targets(body, x, y, 0x18, -1);
            set_motion_start(body, 0x100);
        }
        body->state = (void (*))follow_focus_while_effect;
    }
}

/* Steps the body's motion, then releases the body once its sprite's offset plus unk45 is no longer
   positive (the sprite has gone off screen). */
void check_offscreen(struct Actor *body)
{
    step_motion_d(body);
    if (((struct ActorSprite *)body->sprite)->unk0 + (s8)body->unk45 <= 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Steps the body's motion. Once its flag 0x20 is set, and its data has an effect, places it at the focus
 * object's last position plus (0xAA, 0x7C), then waits in place_on_focus_a. */
void fx_only_b(struct Actor *body)
{
    struct World **world = &gWorld;
    s32 focusX;
    s32 focusY;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->part->hp != 0)
        {
            focusX = (s16)obj_last_x(world_focus(*world)) + 0xaa;
            focusY = (s16)obj_last_y(world_focus(*world)) + 0x7c;
            place_targets(body, focusX, focusY, 0x18, -1);
            set_motion_start(body, 0x180);
        }
        body->state = (void (*))place_on_focus_a;
    }
}

/* Steps the body's motion, then releases the body once its sprite position plus unk45 is
   at or past the screen edge (<= 0). Same as check_offscreen. */
void check_offscreen_b(struct Actor *body)
{
    step_motion_d(body);
    if (((struct ActorSprite *)body->sprite)->unk0 + (s8)body->unk45 <= 0)
    {
        obj_release((struct PoolObj *)body);
    }
}

/* Steps the effect's motion. When it has finished and its data asks for an effect, it places the effect
   targets at the focus object's last position (offset +0xB8, +0x5C), starts a 0x180 motion, then hands
   over to place_on_focus_b. */
void fx_only_c(struct Actor *body)
{
    struct World **world = &gWorld;
    s32 focusX;
    s32 focusY;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->part->hp != 0)
        {
            focusX = (s16)obj_last_x(world_focus(*world)) + 0xb8;
            focusY = (s16)obj_last_y(world_focus(*world)) + 0x5c;
            place_targets(body, focusX, focusY, 0x18, -1);
            set_motion_start(body, 0x180);
        }
        body->state = (void (*))place_on_focus_b;
    }
}

/* Final state of a body whose child has gone: releases its data object and removes that object from the task list. */
void free_data_done(struct Actor *body)
{
    if (body->child == 0)
    {
        release_object((struct SpriteEntry *)body->part);
        task_list_remove((struct RingNode *)body->part);
    }
}

/* Part step: switches the body to set_anim_0b_mode1 at normal speed (0x100) and returns 1 to say it changed state. */
u32 part_step_set_anim_0b_mode1(struct Actor *body)
{
    body->savedState = 0;
    body->state = (void (*))set_anim_0b_mode1;
    body->motionSpeed = 0x100;
    return 1;
}

/* Follows the focus while the body's flag 0x20 is set: if its data has an effect, places the body's targets
 * at the focus's last position (+137, +108) and starts a motion at speed 0x140. Then the body moves on to
 * place_on_focus_c. */
void follow_focus_while_effect(struct Actor *body)
{
    struct World **world = &gWorld;
    s32 spotX;
    s32 spotY;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->part->hp != 0)
        {
            spotX = (s16)obj_last_x(world_focus(*world)) + 0x89;
            spotY = (s16)obj_last_y(world_focus(*world)) + 0x6c;
            place_targets(body, spotX, spotY, 10, -1);
            set_motion_start(body, 0x140);
        }
        body->state = (void (*))place_on_focus_c;
    }
}

/* Steps the body's motion. While its flag 0x20 is set, it places the effect at the focus's last position
 * (offset to the effect's spot), starts its motion, and then hands the body to release_fx_b. */
void place_on_focus_a(struct Actor *body)
{
    struct World **worldRef = &gWorld;
    s32 x;
    s32 y;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->part->hp != 0)
        {
            x = (s16)obj_last_x(world_focus(*worldRef)) + 0x82;
            y = (s16)obj_last_y(world_focus(*worldRef)) + 0x7c;
            place_targets(body, x, y, 10, -1);
            set_motion_start(body, 0x200);
        }
        body->state = (void (*))release_fx_b;
    }
}

/* Steps the body's motion. Once its flag 0x20 is set, and its data has an effect, places it at the
 * focus object's last position plus (0x90, 0x5C) and sets its motion speed to 0x200. Then waits in
 * release_fx_a. */
void place_on_focus_b(struct Actor *body)
{
    struct World **world = &gWorld;
    s32 targetX;
    s32 targetY;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->part->hp != 0)
        {
            targetX = (s16)obj_last_x(world_focus(*world)) + 0x90;
            targetY = (s16)obj_last_y(world_focus(*world)) + 0x5c;
            place_targets(body, targetX, targetY, 10, -1);
            set_motion_start(body, 0x200);
        }
        body->state = (void (*))release_fx_a;
    }
}

/* Starts action 0xB on the body's sprite (key 0x40BF), sets the sprite's flag mode to 1, and hands the
 * body to anim_0c_fx_at_pos, which waits for the animation to end. */
void set_anim_0b_mode1(struct Actor *body)
{
    sprite_set_action((struct SpriteObj *)body, 0xB, 0x40BF, 0);
    ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
    body->state = (void (*))anim_0c_fx_at_pos;
}

/* Steps the body's motion. Once its flag 0x20 is set, and its data has an effect, places it at the focus
 * object's last position plus (0x2F, 0x6C), then waits in remove_when_expired. */
void place_on_focus_c(struct Actor *body)
{
    struct World **worldPtr = &gWorld;
    s32 focusX;
    s32 focusY;

    step_motion(body);
    if (body->flags & 0x20)
    {
        if (body->part->hp != 0)
        {
            focusX = (s16)obj_last_x(world_focus(*worldPtr)) + 0x2F;
            focusY = (s16)obj_last_y(world_focus(*worldPtr)) + 0x6C;
            place_targets(body, focusX, focusY, 10, -1);
            set_motion_start(body, 0x14C);
        }
        body->state = (void (*))remove_when_expired;
    }
}

void anim_0c_fx_at_pos(struct Actor *body)
{
    /* Once the sprite's animation is over (flag 8), takes action 0xC, switches the
       sprite to mode 1, sets slot 0xD5 to -1, plays effect 0x1B78 at the body's
       position, then goes on to start_wander_timers. */
    if (((struct ActorSprite *)body->sprite)->flags & 0x8)
    {
        sprite_set_action((struct SpriteObj *)body, 0xC, 0x40BF, 0);
        ((struct SpriteFlagBits *)&((struct ActorSprite *)body->sprite)->flags)->mode = 1;
        set_slot_value(0xD5, -1);
        effect_spawn_at(0x1B78, body->posX / 0x100, body->posY / 0x100, body->posZ / 0x100, body);
        body->state = (void (*)(struct Actor *))start_wander_timers;
    }
}

/* Steps the body's motion each frame. Releases the body once its sprite's unk0 plus the body's
 * unk45 (its remaining lifetime) is 0 or less. */
void remove_when_expired(struct Actor *body)
{
    step_motion_d(body);
    if (((struct ActorSprite *)body->sprite)->unk0 + (s8)body->unk45 <= 0)
    {
        obj_release((struct PoolObj *)body);
    }
}
