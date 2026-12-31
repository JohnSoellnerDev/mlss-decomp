/* The core of the battle: the sprites from frame to frame, numbers that pop up, the VBlank and scanline
 * tasks, how the bros and enemies are hurt, the contact list, button and word sprites, and the task lists. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/mushroom_gear.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/status.h"
#include "battle/tile_window.h"
#include "effect/battle_effects.h"
#include "gba/oam.h"
#include "gfx/archive.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "script/battle_threads.h"
#include "script/battle_values.h"
#include "script/script_vars.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_sound.h"
#include "struct/battle_work.h"
#include "struct/game_vars.h"
#include "struct/hero_sprite.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/tile_window.h"
#include "struct/world.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* How an enemy that is down shakes: x, y and the last frame for this offset; -1 as the frame ends the
 * table */
extern const s16 gDownShakeSteps[];

/* The numbers of the fixed actors for scripts */
#define FIXED_ACTOR_FIRST 8

#define FIXED_ACTOR_LAST 15

/* fixed_actor_init's height for an actor that stands on the ground */
#define ACTOR_HEIGHT_NONE 0xFFFFFF00

#define IRQ_SLOT_VCOUNT 3 /* for set_irq_callback */

/* OBJ palettes of the number popups (number_popup's kind) */
#define POPUP_PAL_NUMBER 11

#define POPUP_PAL_SPECIAL 14 /* OBJ_PALETTE(14), loaded before use */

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

/* Takes a cleared node for a popup number from the pool. */
static struct PopupNode *popup_node_alloc(void)
{
    struct PopupNode *node = gWorld->popupPool;

    gWorld->popupPool = node->next;
    MEM_FILL(0, node, sizeof(struct PopupNode));
    return node;
}

struct SpriteNode;

/* The bits of `mask` that are set in a byte-sized flag set. */
static u8 flags_test(u8 flags, u8 mask)
{
    return flags & mask;
}

static void sprite_release_palettes(struct Sprite *rec);
static void number_popup_fly_right(struct TaskNode *task);
static void number_popup_rest_right(struct TaskNode *task);
static struct TaskNode *number_popup_left(u32 value, s32 x, s32 y, s32 z, s32 kind);
static void number_popup_fly_left(struct TaskNode *task);
static void number_popup_rest_left(struct TaskNode *task);
static void oam_nodes_copy_affine(struct OamNode *row, u32 count, u32 layer);
static void number_popup_wait_right(struct TaskNode *task);
static void number_popup_wait_left(struct TaskNode *task);
static void heal_popup_wait(struct TaskNode *task);
static void draw_number_scaled(u32 digits, s32 x, s32 y, s32 scale, s32 centred);
static void raster_frame_nop(void);
static void raster_irq_vcount(void);
static s32 in_hblank(void);
static void enemy_hurt_wait(struct TaskNode *task);
static void hero_hurt_step(struct TaskNode *task);
static void hero_ko_move(struct TaskNode *task);
static void hero_dropped_start(struct Actor *obj);

/* Moves the sprites of the battle to where their actors are, once a frame: the parts of an enemy follow
 * its main part, attached actors their owner, and while a bro carries the other one both stay together.
 * An enemy that is down shakes (gDownShakeSteps). */
void battle_update_sprites(void)
{
    s32 i;
    struct Actor *node;

    gWorld->pressOpen &= ~gWorld->pressDone;
    gWorld->pressDone = 0;

    for (i = 0; i < 8; i++)
    {
        u32 bit = 1 << i;

        if (gWorld->fader->slots[i].state == 0)
            gWorld->paletteAnims &= ~bit;
        else
            gWorld->paletteAnims |= bit;
    }

    for (i = 0; i < 8; i++)
    {
        struct Sprite *sprite = gWorld->sprites[i];

        if (!sprite->hidden)
        {
            if (sprite->animDone)
                sprite_release_palettes(sprite);
        }
    }

    for (i = 0; i < 8; i++)
    {
        struct ActorPart *grp = gWorld->slots[i];
        struct ActorPart *ring = grp->link;

        if (ring != NULL && grp->tmpl != NULL && (grp->tmpl->status & IS_MAIN_PART))
        {
            s32 dx = grp->body.posX - grp->body.baseX;
            s32 dy = grp->body.posY - grp->body.baseY;
            s32 dz = grp->body.posZ - grp->body.baseZ;

            for (; ring != grp; ring = ring->link)
            {
                ring->body.posX += dx;
                ring->body.posY += dy;
                ring->body.posZ += dz;
            }
        }
    }

    for (i = 0; i < 8; i++)
    {
        struct ActorPart *grp = gWorld->slots[i];
        s32 dx = grp->body.posX - grp->body.baseX;
        s32 dy = grp->body.posY - grp->body.baseY;
        s32 dz = grp->body.posZ - grp->body.baseZ;
        struct Actor *child;

        for (child = grp->body.child; child != NULL; child = child->child)
        {
            if (child->attached)
            {
                child->posX += dx;
                child->posY += dy;
                child->posZ += dz;
            }
        }
    }

    if (gWorld->carrying)
    {
        struct ActorPart *leadHero = gWorld->slots[SLOT_MARIO];
        struct Actor *src;
        struct Actor *dst;
        struct Sprite *spr;

        if (leadHero->hp != 0)
        {
            struct ActorPart *followHero;

            src = &leadHero->body;
            followHero = gWorld->slots[SLOT_LUIGI];
            dst = &followHero->body;

            spr = dst->sprite;
            if ((spr->spriteId | ((spr->bank + 1) << 12)) == SPRITE_LUIGI_ON_BACK_DOWN)
            {
                followHero->body.drawDepth = leadHero->body.drawDepth + 1;
            }
            else if ((spr->spriteId | ((spr->bank + 1) << 12)) == SPRITE_LUIGI_ON_BACK_TRIPPED)
            {
                if (spr->anim == TRIPPED_SLIP && spr->frame <= 9)
                    followHero->body.drawDepth = leadHero->body.drawDepth + 1;
                else
                    dst->drawDepth = src->drawDepth - 1;
            }
            else if ((spr->spriteId | ((spr->bank + 1) << 12)) == SPRITE_LUIGI_ON_BACK_FLEE)
            {
                if (spr->anim == FLEE_LOOK_BACK)
                    followHero->body.drawDepth = leadHero->body.drawDepth + 1;
                else
                    followHero->body.drawDepth = leadHero->body.drawDepth - 1;
            }
            else if ((spr->spriteId | ((spr->bank + 1) << 12)) != SPRITE_LUIGI_ON_BACK_HAMMER)
            {
                followHero->body.drawDepth = leadHero->body.drawDepth - 1;
            }
            else if ((spr->anim == HAMMER_POSE_SWING && spr->frame > 3) || spr->anim == HAMMER_POSE_REST ||
                     (spr->anim == HAMMER_POSE_DROP && spr->frame > 1))
            {
                dst->drawDepth = src->drawDepth - 1;
            }
            else
            {
                dst->drawDepth = src->drawDepth + 1;
            }
        }
        else
        {
            struct ActorPart *followHero;

            followHero = gWorld->slots[SLOT_LUIGI];
            src = &followHero->body;
            dst = &leadHero->body;

            spr = dst->sprite;
            if ((spr->spriteId | ((spr->bank + 1) << 12)) == SPRITE_MARIO_ON_BACK_DOWN)
            {
                leadHero->body.drawDepth = followHero->body.drawDepth + 1;
            }
            else if ((spr->spriteId | ((spr->bank + 1) << 12)) == SPRITE_MARIO_ON_BACK_TRIPPED)
            {
                if (spr->anim == TRIPPED_SLIP && spr->frame <= 9)
                    leadHero->body.drawDepth = followHero->body.drawDepth + 1;
                else
                    dst->drawDepth = src->drawDepth - 1;
            }
            else if ((spr->spriteId | ((spr->bank + 1) << 12)) == SPRITE_MARIO_ON_BACK_FLEE)
            {
                if (spr->anim == FLEE_LOOK_BACK)
                    leadHero->body.drawDepth = followHero->body.drawDepth + 1;
                else
                    leadHero->body.drawDepth = followHero->body.drawDepth - 1;
            }
            else if ((spr->spriteId | ((spr->bank + 1) << 12)) != SPRITE_MARIO_ON_BACK_HAMMER)
            {
                leadHero->body.drawDepth = followHero->body.drawDepth - 1;
            }
            else if ((spr->anim == HAMMER_POSE_SWING && spr->frame > 3) || spr->anim == HAMMER_POSE_REST ||
                     (spr->anim == HAMMER_POSE_DROP && spr->frame > 1))
            {
                dst->drawDepth = src->drawDepth - 1;
            }
            else
            {
                dst->drawDepth = src->drawDepth + 1;
            }
        }

        dst->posX = src->posX;
        dst->posY = src->posY;
        dst->posZ = src->posZ;
        dst->sprite->scaleX = src->sprite->scaleX;

        dst->sprite->scaleY = src->sprite->scaleY;
        dst->sprite->stretchX = src->sprite->stretchX;
        dst->sprite->stretchY = src->sprite->stretchY;
        dst->sprite->rotation = src->sprite->rotation;
        dst->sprite->flipX = src->sprite->flipX;
        dst->sprite->flipY = src->sprite->flipY;

        dst->sprite->endMode = src->sprite->endMode;
        dst->sprite->hold = src->sprite->hold;
        dst->sprite->animSpeed = src->sprite->animSpeed;
    }

    for (node = gWorld->layers; node != NULL; node = node->next)
    {
        struct Sprite *spr;
        struct ActorPart *owner;
        struct ActorPart *hero;

        node->baseX = node->posX;
        node->baseY = node->posY;
        node->baseZ = node->posZ;
        spr = node->sprite;
        if (spr == NULL || spr->hidden)
            continue;

        if (node->node != 0)
        {
            spr->x = 120;
            node->sprite->y = 80;
            continue;
        }

        owner = node->part;
        if (owner == NULL || &owner->body != node)
        {
            gWorld->battleMap->place_actor_sprite(node);
            continue;
        }

        if (owner->setup->spriteId == 0)
            continue;

        gWorld->battleMap->place_actor_sprite(node);
        hero = node->part;
        if (hero == NULL || &hero->body != node || hero->id < 0)
            continue;

        if (hero->status & STATUS_DOWN)
        {
            const s16 *step;
            s32 frame;
            struct Actor *child;
            struct ActorPart *ring;

            step = gDownShakeSteps;
            frame = hero->shakeFrame++;
            while (step[2] < frame)
            {
                step += 3;
                if (step[2] == -1)
                {
                    step = gDownShakeSteps;
                    hero->shakeFrame = 0;
                    break;
                }
            }

            hero->body.biasX = step[0];
            hero->body.sprite->x += step[0];
            hero->body.sprite->y += step[1];

            for (child = hero->body.child; child != NULL; child = child->child)
            {
                if (child->attached)
                {
                    child->sprite->x += step[0];
                    child->sprite->y += step[1];
                }
            }

            if (hero->link != NULL)
            {
                for (ring = hero->link; ring != hero; ring = ring->link)
                {
                    ring->body.sprite->x += step[0];
                    ring->body.sprite->y += step[1];

                    for (child = ring->body.child; child != NULL; child = child->child)
                    {
                        if (child->attached)
                        {
                            child->sprite->x += step[0];
                            child->sprite->y += step[1];
                        }
                    }
                }
            }
        }
        else
        {
            hero->shakeFrame = 0;
        }
    }
}

/* Colours the hammer in the palettes of the two bros' sprites after the hammer they own, a little darker on a
 * Game Boy Player. A poisoned bro gets a poisoned palette first. */
void hammer_sprites_set_colour(void)
{
    u32 level;
    s32 i;
    struct Sprite *obj;
    u32 bit;
    u16 *pal;
    struct ActorPart *hero;

    /* The hammers the bros have: 0 none, 1 normal, 2 super, 3 ultra. */
    if (!test_flag(gGameVars->roomFlags, NULL, FLAG_ULTRA_HAMMERS))
    {
        if (!test_flag(gGameVars->roomFlags, NULL, FLAG_SUPER_HAMMERS))
            level = test_flag(gGameVars->roomFlags, NULL, FLAG_HAMMERS) != 0;
        else
            level = 2;
    }
    else
    {
        level = 3;
    }

    if (level == 0)
        return;

    for (i = 0; i < 2; i++)
    {
        obj = gWorld->hammerSprites[i];
        if (obj == NULL || obj->palReady != 0)
            continue;

        gWorld->hammerSprites[i] = NULL;
        bit = 0;
        while (((obj->palMask >> bit) & 1) == 0)
            bit++;

        pal = OBJ_PALETTE(bit);

        hero = gWorld->slots[SLOT_MARIO];
        if (hero->body.sprite != obj)
        {
            hero = gWorld->slots[SLOT_LUIGI];
            if (hero->status & STATUS_POISON)
            {
                MEM_COPY((u8 *)gBattlePictures +
                             *(gBattlePictures + gBattlePictureIds[25 + (gSys.gbPlayer != 0)]),
                         pal, PALETTE_SIZE);
            }
            else if (hero->status & STATUS_POISON_SHORT)
            {
                MEM_COPY((u8 *)gBattlePictures +
                             *(gBattlePictures + gBattlePictureIds[23 + (gSys.gbPlayer != 0)]),
                         pal, PALETTE_SIZE);
            }
        }
        else if (hero->status & STATUS_POISON)
        {
            MEM_COPY((u8 *)gBattlePictures +
                         *(gBattlePictures + gBattlePictureIds[21 + (gSys.gbPlayer != 0)]),
                     pal, PALETTE_SIZE);
        }
        else if (hero->status & STATUS_POISON_SHORT)
        {
            MEM_COPY((u8 *)gBattlePictures +
                         *(gBattlePictures + gBattlePictureIds[19 + (gSys.gbPlayer != 0)]),
                     pal, PALETTE_SIZE);
        }

        if (gSys.gbPlayer == 0)
        {
            if (level == 1)
                pal[1] = RGB(10, 10, 8);
            else if (level == 2)
                pal[1] = RGB(23, 23, 21);
            else if (level == 3)
                pal[1] = RGB(31, 29, 12);
        }
        else if (level == 1)
        {
            pal[1] = RGB(6, 7, 5);
        }
        else if (level == 2)
        {
            pal[1] = RGB(19, 20, 18);
        }
        else if (level == 3)
        {
            pal[1] = RGB(27, 26, 9);
        }
    }
}

/* Runs the tasks of the models drawn as sprites. The sprite stands in the middle of the screen, and the
 * task ends when its time is up; a negative time waits for the end of the animation. */
void model_tasks_step(void)
{
    struct TaskNode *task;
    struct Sprite *sprite;

    for (task = gWorld->modelTasks; task != NULL; task = task->next)
    {
        s16 timer;

        sprite = task->obj;
        timer = --task->timer;

        if (timer != 0)
        {
            if (timer >= 0 || !sprite->animDone)
            {
                sprite->x = 120;
                sprite->y = 80;

                if (sprite->hidden)
                {
                    sprite_show(sprite);
                    task->fn(task);
                }
                continue;
            }
        }

        hidden_sprite_release(sprite);
        if (task->data != NULL)
            heap_free(task->data);
        task->fn = NULL;
    }
}

/* Puts a battler in a slot at (x, y, z) in pixels: an enemy id, or -1 and -2 for the bros. flipX is the
 * direction it looks in. keep set: the HP, BP and states of the one who was there stay. */
struct ActorPart *place_part_in_slot(u32 slot, s32 id, s32 x, s32 y, s32 z, s32 flipX, s32 keep)
{
    struct ActorPart *part;
    struct BroStats *stats;
    const struct PartTemplate *tmpl;
    struct PartSetup *heroSetup;
    struct PartSetup *setup;
    s16 sum;
    s32 i;

    part = gWorld->slots[slot];
    gWorld->savedPart.sprite = part->sprite;
    gWorld->savedPart.hp = part->hp;
    gWorld->savedPart.bp = part->bp;
    gWorld->savedPart.turns.dropState = part->turns.dropState;
    status_copy(part, &gWorld->savedPart);

    part_release(part);
    part_leave_ring(part);
    MEM_FILL(0, part, sizeof(struct ActorPart));
    part->body.part = part;
    part->sprite = gWorld->savedPart.sprite;
    part->slot = slot;
    part->flip = flipX;
    part->id = id;

    part->homeX = part->body.baseX = part->body.posX = PIXELS(x);
    part->homeY = part->body.baseY = part->body.posY = PIXELS(y);
    part->homeZ = part->body.baseZ = part->body.posZ = PIXELS(z);
    part->body.baseSpeed = FIXED(1);

    if (id < 0)
    {
        struct Sprite *sprite;

        if (id == -2)
        {
            stats = &gParty->bros[PARTY_LUIGI];
            heroSetup = &gLuigiSetup;
        }

        if (id == -1)
        {
            stats = &gParty->bros[PARTY_MARIO];
            heroSetup = &gMarioSetup;
        }

        sprite = gWorld->savedPart.sprite;

        if (stats->hp != 0)
        {
            part->body.next = gWorld->layers;
            gWorld->layers = &part->body;
            part->body.side = SIDE_HERO;
            hidden_sprite_set_id(sprite, heroSetup->spriteId);
            sprite_set_anim(sprite, 0, -1, NULL, 0);
            sprite_set_anim(sprite, 0, rand_below(sprite->frameCount, mt19937_next()), NULL, 0);

            sprite->prio0 = 2;
            sprite->prio1 = 2;
            sprite->prio2 = 2;
        }
        else
        {
            part->body.side = SIDE_OUT;

            sprite->prio0 = 0;
            sprite->prio1 = 0;
            sprite->prio2 = 0;
            sprite->depth = 0;
        }

        sprite->flipX = part->flip;

        sprite->scaleY = FIXED(1);
        sprite->scaleX = FIXED(1);

        part->level = stats->level;
        part->hp = stats->hp;
        part->maxHp = stats->maxHp;
        part->speed = stats->speed;
        part->pow = stats->pow;
        part->def = stats->def;
        part->stache = stats->stache;
        part->bp = stats->bp;
        part->maxBp = stats->maxBp;
        part->body.shadow = 1;
        part->setup = heroSetup;
        part->turnScript = 0;
        part->body.sprite = sprite;

        part->gearEffect[WORN_BADGE] = stats->gearStat[WORN_BADGE_EFFECT] + 1;
        part->gearEffect[WORN_PANTS] = stats->gearStat[WORN_PANTS_EFFECT] + 1;
        part->gearEffect[WORN_ACCESSORY] = stats->gearStat[WORN_ACCESSORY_EFFECT] + 1;
        hero_add_mushroom_luck(part);
        if (part->gearEffect[WORN_ACCESSORY] == GEAR_EFFECT_DOUBLE_DAMAGE)
            gWorld->doubleDamage = 1;
    }
    else
    {
        part->body.next = gWorld->layers;
        gWorld->layers = &part->body;

        tmpl = &gPartTemplates[id];
        setup = tmpl->setup;
        part->body.side = SIDE_ENEMY;
        part->body.drawDepth = setup->drawDepth;
        part->level = tmpl->level;
        part->hp = tmpl->hp;
        part->maxHp = tmpl->hp;
        part->speed = tmpl->speed;
        part->hp = tmpl->hp;
        part->maxHp = tmpl->hp;
        part->speed = tmpl->speed;
        part->def = tmpl->def;

        sum = 0;
        for (i = part->level - 1; i >= 0; i--)
            sum += gLevelExpTable[0][i].inc[4] + gLevelExpTable[1][i].inc[4];

        part->stache = sum / 2;

        if (setup->shadow != 0)
            part->body.shadow = setup->shadow - 1;
        else
            part->body.noShadow = 1;

        part->setup = setup;
        part->turnScript = tmpl->turnScript;
        part->tmpl = gWorkBuf->templates + slot;
        gWorkBuf->templates[slot] = gPartTemplates[id];

        u16 spriteId = part->setup->spriteId;
        if (spriteId != 0)
        {
            struct Sprite *sprite;

            sprite = gWorld->savedPart.sprite;
            hidden_sprite_set_id(sprite, spriteId);
            sprite_set_anim(sprite, 0, -1, NULL, 0);
            sprite_set_anim(sprite, 0, rand_below(sprite->frameCount, mt19937_next()), NULL, 0);

            sprite->prio0 = 2;
            sprite->prio1 = 2;
            sprite->prio2 = 2;

            sprite->flipX = part->flip;

            sprite->scaleY = FIXED(1);
            sprite->scaleX = FIXED(1);
            part->body.sprite = sprite;
        }

        if (gWorld->phase != BATTLE_PHASE_SETUP && tmpl->init != NULL)
        {
            tmpl->init(part);
            while (part->body.state != NULL)
                part->body.state(&part->body);
        }
    }

    part->powScale = FIXED(1);
    part->defScale = FIXED(1);
    part->speedScale = FIXED(1);
    part->body.ofsX = part->setup->ofsX;
    part->body.ofsY = part->setup->ofsY;
    part->body.ofsZ = part->setup->ofsZ;

    if (keep == 1)
    {
        part->hp = gWorld->savedPart.hp;
        part->hadTurn = gWorld->savedPart.hadTurn;
        part->bp = gWorld->savedPart.bp;
        part->turns.dropState = gWorld->savedPart.turns.dropState;
        status_copy(&gWorld->savedPart, part);
    }

    if (part->body.side == SIDE_HERO)
        gWorld->heroesLeft++;
    else if (part->body.side == SIDE_ENEMY)
        gWorld->enemiesLeft++;

    gWorld->cur->set_enemies_left(gWorld->enemiesLeft);

    if (id < 0)
    {
        switch (part->gearEffect[WORN_PANTS])
        {
        case GEAR_EFFECT_LIGHT:
            status_try_light(part, 200);
            part->turns.weight = 0;
            break;

        case GEAR_EFFECT_HEAVY:
            status_try_heavy(part, 200);
            part->turns.weight = 0;
            break;

        case GEAR_EFFECT_RANDOM_WEIGHT:
            switch (rand_below(3, mt19937_next()))
            {
            case 0:
                status_try_light(part, 200);
                part->turns.weight = 0;
                break;

            case 1:
                status_try_heavy(part, 200);
                part->turns.weight = 0;
                break;
            }
            break;
        }
    }

    return part;
}

/* Takes a battler out of the battle; its slot stays for the next one. */
void part_release(struct ActorPart *part)
{
    if (part != NULL)
    {
        struct Actor *child;

        if (part->body.side == SIDE_HERO)
            gWorld->heroesLeft--;
        else if (part->body.side == SIDE_ENEMY)
            gWorld->enemiesLeft--;

        for (child = &part->body; child != NULL; child = child->child)
            contact_list_remove(child);

        gWorld->cur->set_enemies_left(gWorld->enemiesLeft);
        part->body.side = SIDE_OUT;
        part->body.hold = 0;

        if (part->gearEffect[WORN_ACCESSORY] == GEAR_EFFECT_DOUBLE_DAMAGE)
            gWorld->doubleDamage = 0;
    }
}

/* Puts a battler in a slot, at the place of this slot in the battle's layout. An enemy taken away for it
 * counts as beaten if countBeaten is set. */
struct ActorPart *place_part_by_layout(s32 slot, s32 id, s32 countBeaten)
{
    struct ActorPart *old = gWorld->slots[slot];
    const struct BattlePlace *place;

    if (old == NULL)
        return NULL;

    if (id >= 0 && old->tmpl != NULL && countBeaten != 0)
    {
        gWorld->expGain += old->tmpl->exp;
        gWorld->coinGain += old->tmpl->coins;
    }

    place = &gBattleLayouts[gWorld->pickedBattle->layout][slot];
    return place_part_in_slot(slot, id, place->x, place->y, place->z, place->flipX, 0);
}

/* Task: starts the palette animation of a sprite as soon as its palette is loaded, unless the palette has
 * one already. */
static void sprite_palette_anim_start(struct TaskNode *task)
{
    struct Sprite *sprite;
    u32 anim;
    s32 palIndex;
    s32 i;
    s32 freeSlot;

    sprite = task->obj;
    if (sprite->hidden)
    {
        task->fn = NULL;
        return;
    }

    if (sprite->palReady)
        return;
    if (gWorld->phase <= BATTLE_PHASE_OPENING)
        return;

    if (sprite->palMask == 0)
    {
        task->fn = NULL;
        return;
    }

    anim = gWorld->fader->anim_find(sprite->spriteId | ((sprite->bank + 1) << 12));
    palIndex = 0;
    while (!(sprite->palMask & (1 << palIndex)))
        palIndex++;

    for (i = 0; i <= 7; i++)
    {
        bool unused = !(gWorld->paletteAnims & (1 << i));

        if (!unused && gWorld->fader->slots[i].row == palIndex && gWorld->fader->slots[i].state != 0)
        {
            task->fn = NULL;
            return;
        }
    }

    freeSlot = 0;
    while (gWorld->paletteAnims & (1 << freeSlot))
        freeSlot++;

    gWorld->paletteAnims |= 1 << freeSlot;
    gWorld->fader->anim_start(freeSlot, anim, palIndex + 16, ALL_PALETTES, ALL_PALETTES);
    task->fn = NULL;
}

/* The same with the animation in task->data, which takes the place of one that runs. */
void sprite_palette_anim_replace(struct TaskNode *task)
{
    struct Sprite *sprite;
    u32 key;
    s32 palIndex;
    s32 i;
    s32 freeSlot;

    sprite = task->obj;
    if (sprite->hidden)
    {
        task->fn = NULL;
        return;
    }

    if (sprite->palReady)
        return;
    if (gWorld->phase <= BATTLE_PHASE_OPENING)
        return;

    if (sprite->palMask == 0)
    {
        task->fn = NULL;
        return;
    }

    key = task->data; /* which animation, as PaletteFader::anim_find returns it */
    palIndex = 0;
    while (!(sprite->palMask & (1 << palIndex)))
        palIndex++;

    for (i = 0; i <= 7; i++)
    {
        bool unused = !(gWorld->paletteAnims & (1 << i));

        if (!unused && gWorld->fader->slots[i].row == palIndex && gWorld->fader->slots[i].state != 0)
        {
            gWorld->fader->anim_stop(i, 0);
            gWorld->fader->anim_start(i, key, palIndex + 16, ALL_PALETTES, ALL_PALETTES);
            task->fn = NULL;
            return;
        }
    }

    freeSlot = 0;
    while (gWorld->paletteAnims & (1 << freeSlot))
        freeSlot++;

    gWorld->paletteAnims |= 1 << freeSlot;
    gWorld->fader->anim_start(freeSlot, key, palIndex + 16, ALL_PALETTES, ALL_PALETTES);
    task->fn = NULL;
}

/* Stops the animations of the palettes a sprite uses. restore set: the palettes get their old colours
 * back. */
void sprite_palette_anim_stop(struct Sprite *sprite, s32 restore)
{
    u16 mask = sprite->palMask;
    u32 bitIndex = 0;

    while (mask != 0)
    {
        if ((mask & 1) == 1)
        {
            s32 slot;

            for (slot = 0; slot <= 7; slot++)
            {
                if (gWorld->fader->slots[slot].row == bitIndex && gWorld->fader->slots[slot].state != 0)
                {
                    gWorld->fader->anim_stop(slot, restore);
                    break;
                }
            }
        }

        mask >>= 1;
        bitIndex++;
    }
}

/* Runs every task of a list in order. */
void run_task_list(struct TaskNode **list)
{
    /* Runs every task of a list in order. The nodes whose fn is NULL afterwards go back to the pool. */
    struct TaskNode *prev;
    struct TaskNode *node;
    struct TaskNode *next;
    prev = NULL;
    node = *list;
    while (node != NULL)
    {
        next = node->next;

        if (node->fn != NULL)
            node->fn(node);
        if (node->fn != NULL)
        {
            prev = node;
        }
        else
        {
            if (prev != NULL)
            {
                prev->next = next;
            }
            else if (*list == node)
            {
                *list = next;
            }
            else
            {
                struct TaskNode *cur = *list;

                do
                {
                    prev = cur;
                    cur = prev->next;
                } while (cur != node);

                prev->next = next;
            }

            node->next = gWorld->taskFree;
            gWorld->taskFree = node;
        }

        node = next;
    }
}

struct TaskNode *task_list_add(struct TaskNode **list, void *fn)
{
    struct TaskNode *node;

    node = gWorld->taskFree;
    gWorld->taskFree = node->next;
    node->next = *list;
    node->fn = fn;
    node->timer = 0;
    *list = node;

    return node;
}

struct TaskNode *blocking_task_add(void *fn)
{
    return task_list_add(&gWorld->blockingTasks, fn);
}

struct TaskNode *model_task_add(void *fn)
{
    return task_list_add(&gWorld->modelTasks, fn);
}

struct TaskNode *draw_task_add(void *fn, void *obj)
{
    struct TaskNode *node = task_list_add(&gWorld->drawTasks, fn);

    node->obj = obj;
    return node;
}

struct TaskNode *late_task_add(void *fn, void *obj)
{
    struct TaskNode *node = task_list_add(&gWorld->lateTasks, fn);

    node->obj = obj;
    return node;
}

/* Shows a hidden sprite again: it goes back on the active list, gets palettes and starts its palette
 * animation, unless another sprite with these palettes has just done that. The sprites with the bros'
 * hammers are kept for hammer_sprites_set_colour. Those of palette bank 6 that use no palette of their
 * own take palettes 11 to 14. */
void sprite_show(struct Sprite *sprite)
{
    if (sprite == NULL)
        return;
    if (!sprite->hidden)
        return;

    sprite_list_push(sprite);
    if ((sprite->paletteId != 0 || sprite->paletteBank != 6))
    {
        u16 oldMask = sprite->palMask;
        u32 slotBits = sprite->palReady;
        u16 code;
        u16 found;
        struct Sprite *other;
        struct TaskNode *task;
        void (*taskFn)(struct TaskNode *);

        sprite_turn_on(sprite);
        if (slotBits != 0)
            sprite->palReady = slotBits;

        if (oldMask != sprite->palMask)
        {
            gWorld->usedPalettes |= sprite->palMask;
        }

        code = sprite->paletteId;
        if ((code | ((sprite->bank + 1) << 12)) == SPRITE_MARIO ||
            (code | ((sprite->bank + 1) << 12)) == SPRITE_MARIO + 1)
        {
            if (gWorld->hammerSprites[0] == NULL)
                gWorld->hammerSprites[0] = sprite;
            else if (gWorld->hammerSprites[0] != sprite)
                gWorld->hammerSprites[1] = sprite;
        }
        else
        {
            found = gWorld->fader->anim_find(sprite->spriteId | ((sprite->bank + 1) << 12));
            if (found == NO_PALETTE_ANIM)
                return;

            for (other = gActiveObjList->first; other != NULL; other = other->next)
            {
                if (!other->hidden && other != sprite && other->palMask == sprite->palMask &&
                    other->palReady != 0)
                {
                    return;
                }
            }

            taskFn = sprite_palette_anim_start;

            task = late_task_add(taskFn, sprite);
        }
    }
    else
    {
        if (sprite->palettes == NULL)
            return;

        sprite->hidden = 0;
        sprite->endMode = ANIM_LOOP;
        sprite->palMask = 1 << 11 | 1 << 12 | 1 << 13 | 1 << 14;
        sprite->palReady = 0;
    }
}

/* Hides a sprite and gives its palettes back, with their animation, when no other sprite uses them. */
static void sprite_release_palettes(struct Sprite *rec)
{
    u16 mask;
    s32 firstSlot;
    struct Sprite *other;
    s32 i;

    if (rec == NULL)
        return;
    if (rec->hidden)
        return;

    mask = rec->palMask;
    if (mask == 0)
        return;

    firstSlot = 0;
    while (!(mask & 1))
    {
        mask >>= 1;
        firstSlot++;
    }

    if (rec->ownPalette)
    {
        for (other = gActiveObjList->first; other != NULL; other = other->next)
        {
            if (!other->hidden && other != rec && (other->palMask & (1 << firstSlot)))
            {
                /* a palette of its own is in use by another sprite: hang */
                for (;;)
                {
                }
            }
        }

        for (i = firstSlot; mask != 0; mask >>= 1, i++)
        {
            bool unused = !(mask & 1);

            if (!unused)
                gActiveObjList->palSlots[i] |= OBJ_SLOT_FREE;
        }

        rec->palMask = 0;
    }

    if (rec->paletteId == 0 && rec->paletteBank == 6)
    {
        rec->hidden = 1;
        return;
    }

    for (i = 0; i <= 7; i++)
    {
        if (gWorld->fader->slots[i].row == firstSlot && gWorld->fader->slots[i].state != 0)
        {
            for (other = gActiveObjList->first;; other = other->next)
            {
                if (other == NULL)
                {
                    gWorld->fader->anim_stop(i, 0);
                    break;
                }

                if (!other->hidden && other != rec && (other->palMask & (1 << firstSlot)))
                    break;
            }
            break;
        }
    }

    sprite_turn_off(rec);
}

/* The task runs in the VBlank. The functions below do the same for the other lists; see struct World for
 * when they run. */
struct TaskNode *vblank_task_add(void *fn, void *obj)
{
    struct TaskNode *node = task_list_add(&gWorld->frameTasks, fn);

    node->obj = obj;
    return node;
}

static void actor_motion_task(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    obj->taskMoves = 0;
    if (obj->motionLeft != 0 && !motion_step(obj))
        obj->taskMoves = 1;
    if (obj->dhStep != 0 && !actor_fall_step(obj))
        obj->taskMoves = 1;
    if (!obj->taskMoves)
        task->fn = NULL;
}

/* Lets a task move the actor until it has arrived and landed. */
void actor_start_motion_task(struct Actor *obj)
{
    obj->taskMoves = 1;
    task_list_add(&gWorld->lateTasks, actor_motion_task)->obj = obj;
}

/* Takes a part out of its ring and releases its body. Parts that showed its sprite get their own back. */
void part_leave_ring(struct ActorPart *head)
{
    if (head != NULL)
    {
        struct ActorPart *first = head->link;

        if (first != NULL)
        {
            struct ActorPart *node = first;
            struct ActorPart *next;

            for (;;)
            {
                if (node->body.sprite == head->sprite)
                    node->body.sprite = node->sprite;

                next = node->link;
                if (next == head)
                    break;
                node = next;
            }

            node->link = first;
            head->link = NULL;
        }

        actor_release(&head->body);
    }
}

/* Joins the rings of two parts of one enemy. A part without a sprite of its own shows the sprite of the
 * first part in the ring that has one. */
void part_rings_join(struct ActorPart *head_a, struct ActorPart *head_b)
{
    struct ActorPart *next_a = head_a->link;
    struct ActorPart *link_b = head_b->link;
    struct ActorPart *node;

    if (next_a == NULL || link_b == NULL)
    {
        if (next_a == NULL)
            next_a = head_a;
        if (link_b == NULL)
            link_b = head_b;

        head_b->link = next_a;
        head_a->link = link_b;
    }

    node = head_a;
    for (;;)
    {
        if (node->setup->spriteId != 0)
            break;

        node = node->link;
        if (node == head_a)
            return;
    }

    if (head_a->setup->spriteId == 0)
        head_a->body.sprite = node->sprite;
    if (head_b->setup->spriteId == 0)
        head_b->body.sprite = node->sprite;
}

/* How many battlers of a side can be aimed at. */
u32 count_targets_on_side(u32 side)
{
    u32 count = 0;
    struct ActorPart **slots = gWorld->slots;
    s32 i;

    for (i = 0; i < 8; i++)
    {
        struct ActorPart *part = slots[i];

        if (part->body.side == side && !part->untargetable)
            count++;
    }

    return count;
}

/* The slot of the first enemy that is hidden and has the given id (any id when it is negative), or -1. */
s32 find_enemy_slot(s32 id)
{
    struct World *world = gWorld;
    s32 i = 0;
    const struct BattleEnemy *enemies = world->pickedBattle->enemies;
    struct ActorPart **parts = world->slots;
    struct ActorPart *part;

    for (; i < 6; i++)
    {
        if (enemies[i].gfx >= 0 && enemies[i].gfx <= 2)
        {
            part = parts[i];
            if (part->body.sprite->hidden)
            {
                if (id < 0)
                    return i;
                if (part->id == id)
                    return i;
            }
        }
    }

    return -1;
}

/* Puts a sprite at a point of the battle. */
void sprite_place_at(struct Sprite *sprite, u32 x, u32 y, u32 z, u32 unused)
{
    gWorld->battleMap->place_sprite(sprite, x, y, z, unused);
}

/* Puts the actor's sprite where the actor is. */
void actor_place_sprite(struct Actor *actor)
{
    gWorld->battleMap->place_actor_sprite(actor);
}

/* Turns a point of the battle into a screen position (x, y) and a drawing depth (z). hide is not used. */
void world_to_screen(s32 *x, s32 *y, s32 *z, u32 hide)
{
    gWorld->battleMap->world_to_screen(x, y, z, hide);
}

/* Turns a point on the battle's map into a screen position. */
void map_point_to_screen(s32 *x, s32 *y, s32 *z, u32 w)
{
    gWorld->battleMap->point_to_screen(x, y, z, w);
}

void hidden_sprite_set_id(struct Sprite *obj, u32 spriteId)
{
    sprite_release_palettes(obj);
    obj->ownsTiles = 0;
    obj->ownsTileMap = 0;
    sprite_change(obj, 0, spriteId, 1, -1, -1, -1, -1);
    obj->ownsTiles = 1;
    obj->ownsTileMap = 1;
    sprite_set_anim(obj, 0, -1, NULL, 0);
    sprite_list_remove(obj);
}

/* Takes an actor from the pool and puts it at (x, y, z) in pixels. It belongs to `parent`, if there is
 * one, and shows sprite spriteId, if that is not 0. flipX mirrors it. */
struct Actor *actor_spawn(struct ActorPart *parent, u16 spriteId, s32 x, s32 y, s32 z, u32 flipX, u32 extra)
{
    struct Sprite *sprite;
    struct Actor *actor;

    actor = gWorkBuf->objPool;
    while (actor->side != SIDE_NONE)
        actor++;

    sprite = actor->sprite;
    MEM_FILL(0, actor, sizeof(struct Actor));
    actor->sprite = sprite;
    actor->part = parent;
    actor->next = gWorld->layers;
    gWorld->layers = actor;

    if (spriteId != 0)
    {
        hidden_sprite_set_id(sprite, spriteId);
        sprite_set_anim(sprite, 0, -1, NULL, 0);
        sprite_show(sprite);

        sprite->prio0 = 2;
        sprite->prio1 = 2;
        sprite->prio2 = 2;
        sprite->prio3 = 2;
        sprite->flipX = flipX;
    }

    actor->side = SIDE_ENEMY;
    actor->posX = PIXELS(x);
    actor->baseX = PIXELS(x);
    actor->posY = PIXELS(y);
    actor->baseY = PIXELS(y);
    actor->posZ = PIXELS(z);
    actor->baseZ = PIXELS(z);
    actor->baseSpeed = FIXED(1);

    if (parent != NULL)
    {
        actor->hitStatus = parent->body.hitStatus;
        actor->statusArg = parent->body.statusArg;
        actor->statusExtra = parent->body.statusExtra;
    }

    actor->keepStatus = 0;
    return actor;
}

/* Makes an actor that belongs to the same battler as src, at the place of `at` (NULL: of src). It takes
 * over the attack, the target and the variables of src. */
struct Actor *actor_spawn_child(struct Actor *src, u16 spriteId, struct Actor *at)
{
    struct Actor *child;

    if (at == NULL)
        at = src;

    child = actor_spawn(src->part, spriteId, TO_PIXELS(at->baseX), TO_PIXELS(at->baseY), TO_PIXELS(at->baseZ),
                        src->sprite->flipX, 1);
    child->child = src->child;
    src->child = child;
    child->side = src->side;
    child->hitOnce = src->hitOnce;
    child->skipHurt = src->skipHurt;

    child->attack = src->attack;
    child->target = src->target;
    child->state = NULL;
    child->onEnd = NULL;
    child->motionSpeed = src->motionSpeed;

    child->work[0] = src->work[0];
    child->work[1] = src->work[1];
    child->work[2] = src->work[2];
    child->work[3] = src->work[3];

    return child;
}

/* Takes one of the eight fixed actors for a script. height is its height, or ACTOR_HEIGHT_NONE. NULL when
 * it is taken already. */
struct Actor *fixed_actor_init(s32 slot, u32 height)
{
    struct Actor *actor;
    struct Sprite *sprite;

    if (slot <= FIXED_ACTOR_FIRST - 1)
        return NULL;
    if (slot > FIXED_ACTOR_LAST)
        return NULL;

    actor = gWorkBuf->fixedObjs + slot - 8;
    if (actor->side == SIDE_OUT)
        return NULL;

    sprite = actor->sprite;
    MEM_FILL(0, actor, sizeof(struct Actor));
    actor->sprite = sprite;
    actor->next = gWorld->layers;
    gWorld->layers = actor;
    actor->side = SIDE_OUT;
    actor->baseSpeed = FIXED(1);
    sprite->animSpeed = ANIM_SPEED(1);

    sprite->prio0 = 2;
    sprite->prio1 = 2;
    sprite->prio2 = 2;
    sprite->prio3 = 2;

    if (height != ACTOR_HEIGHT_NONE)
        actor->ofsZ = height;
    return actor;
}

/* Takes a sprite off the active list, so that it is only shown where something draws it. */
void sprite_hide(void *obj)
{
    /* Frees the object's slots, then takes it off the active list. */
    sprite_release_palettes(obj);
    sprite_list_remove(obj);
}

/* Gives an actor back, with everything that is attached to it. onEnd is called first. */
void actor_release(struct Actor *actor)
{
    struct SpriteNode *node;
    struct Sprite *sprite;

    if (actor != NULL)
    {
        actor->hold = 0;
        contact_list_remove(actor);
        if (actor->onEnd != NULL && actor->onEnd != actor_release)
            actor->onEnd(actor);
        if (actor->part != NULL)
        {
            if (actor == &actor->part->body)
            {
                struct Actor *child = actor->child;

                while (child != NULL)
                {
                    struct Actor *next = child->child;

                    if (child->attached)
                        actor_release(child);
                    child = next;
                }
            }
            else
            {
                struct Actor *prev;

                for (prev = &actor->part->body; prev->child != NULL; prev = prev->child)
                {
                    if (actor == prev->child)
                    {
                        prev->child = actor->child;
                        actor->child = NULL;
                        break;
                    }
                }
            }
        }

        node = actor->nodes;

        while (node != NULL)
            node = sprite_node_release(node);

        if (actor->node != NULL)
        {
            actor->node->sprite = NULL;
            actor->node = NULL;
        }

        sprite = actor->sprite;

        sprite->animSpeed = ANIM_SPEED(1);

        sprite->scaleX = FIXED(1);
        sprite->scaleY = FIXED(1);
        sprite->stretchX = FIXED(1);
        sprite->stretchY = FIXED(1);
        sprite->rotation = 0;
        sprite->objMode = 0;
        sprite->mosaic = 0;
        sprite->colors256 = 0;
        sprite->flipX = 0;
        sprite->flipY = 0;
        sprite->hold = 0;
        sprite->callAlways = 0;
        sprite->callback = 0;
        sprite->callbackArg = 0;

        sprite_hide(sprite);

        struct Actor *prev = NULL;
        struct Actor *cur = gWorld->layers;

        for (;;)
        {
            if (cur == NULL)
                break;
            if (cur != actor)
            {
                prev = cur;
                cur = prev->next;
                continue;
            }

            if (prev != NULL)
                prev->next = actor->next;
            else
                gWorld->layers = actor->next;
            break;
        }

        if ((u32)actor - (u32)gWorkBuf->objPool < sizeof(gWorkBuf->objPool))
            actor->side = 0;
        actor->onHit = NULL;
    }
}

/* Draws the actors that show their sprite several times: once at each point of their draw node's chain. */
void draw_nodes_step(void)
{
    struct DrawNode *prev;
    struct DrawNode *node;
    struct DrawNode *next;
    struct SpriteNode *child;
    struct Sprite *sprite;
    u32 oamLayer;
    u32 oamCount;
    u32 anyPlaced;
    u16 oamAttr;
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;

    prev = NULL;
    oamLayer = gWorld->affineNext;
    for (node = gWorld->nodeUsed; node != NULL; node = next)
    {
        next = node->next;
        sprite = node->sprite;
        if (sprite != NULL)
        {
            prev = node;
            oam = sprite->oamNodes;
            oamCount = sprite_count_parts(sprite);
            anyPlaced = 0;
        }
        else
        {
            if (prev != NULL)
                prev->next = next;
            else
                gWorld->nodeUsed = next;

            node->next = gWorld->nodeFree;
            gWorld->nodeFree = node;
            continue;
        }

        if (oamCount == 0)
            continue;

        if (node->layer != 0)
        {
            node->layer = oamLayer;
            oam_nodes_copy_affine(oam, oamCount, oamLayer);
            oamLayer--;
        }
        else
        {
            oam_nodes_copy(oam, oamCount);
        }

        for (child = node->chain; child != NULL; child = child->next)
        {
            if (child->hidden)
                continue;

            x = TO_PIXELS(child->x);
            y = TO_PIXELS(child->y);
            z = TO_PIXELS(child->z);
            gWorld->battleMap->world_to_screen(&x, &y, &z, 0);
            oamAttr = child->mode << 10;
            oam_rows_draw(&oam, oamCount, x, y, z << 14, oamAttr, child->flip);

            if (!anyPlaced)
            {
                oam = gActiveObjList->oamCur;
                anyPlaced = 1;
            }
        }

        if (anyPlaced)
            gActiveObjList->oamCur = oam;
    }

    gWorld->affineNext = oamLayer;
}

/* Draws the OBJs in BattleWork.oamRows (see oam_nodes_copy) at (x, y) and moves the cursor on. zBits is
 * their key without the priority. */
void oam_rows_draw(struct OamNode **cursor, u32 count, s32 x, s32 y, u32 zBits, u16 attr0, u32 flipX)
{
    u16 *row;
    u16 coord;

    if (x < -64 || y < -64 || x > SCREEN_WIDTH + 64 || y > SCREEN_HEIGHT + 64)
        return;

    row = gWorkBuf->oamRows[0];

    if (flipX == 0)
    {
        while (count-- != 0)
        {
            u16 *attrs = (u16 *)*(u32 *)cursor;

            coord = OAM_Y(*row++ + y);
            attrs[0] = coord | *row++ | attr0;
            coord = OAM_X(*row++ + x);
            attrs[1] = coord | *row++;
            attrs[2] = *row;
            coord = *row++ & OAM_PRIORITY(3);
            ((struct OamNode *)attrs)->key = (coord << 20) | zBits;
            attrs[3] = 0;
            *(u32 *)cursor = (u32)((struct OamNode *)*(u32 *)cursor)->next;
        }
    }
    else
    {
        while (count-- != 0)
        {
            u16 *node = (u16 *)*(u32 *)cursor;
            u16 *oam;
            u32 affine;

            coord = OAM_Y(*row++ + y);
            affine = *row & OAM_AFFINE_ON;
            oam = node;

            if (affine)
            {
                oam[0] = coord | *row++ | attr0;
                coord = OAM_X(x - *row++);
                oam[1] = coord | *row++;
            }
            else
            {
                oam[0] = coord | *row++ | attr0;
                coord = OAM_X(x - *row++);
                oam[1] = coord | (*row++ ^ OAM_HFLIP);
            }

            node[2] = *row;
            coord = *row++ & OAM_PRIORITY(3);
            ((struct OamNode *)oam)->key = (coord << 20) | zBits;
            oam[3] = 0;
            *(u32 *)cursor = (u32)((struct OamNode *)*(u32 *)cursor)->next;
        }
    }
}

/* Draws the shadows of the battlers on the ground. The higher one is, the smaller is its shadow. Returns
 * the next free OAM entry. */
u16 *shadows_draw(u16 *oam)
{
    u16 *out = oam;
    u32 level;
    struct Actor *obj;
    struct DrawNode *kids;
    struct SpriteNode *child;
    u16 *frame;
    s32 screenX;
    s32 screenY;
    s32 screenZ;
    s32 entryX;
    s32 entryY;
    s32 entryZ;
    s32 scale;
    s32 quadCount;
    s32 offX;
    s32 offY;
    struct OamAffineParams *affine;

    if (gWorld->phase == BATTLE_PHASE_SETUP)
        return out;

    level = gWorld->affineNext;
    for (obj = gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->sprite == NULL)
            continue;
        if (obj->sprite->hidden)
            continue;
        if (obj->noShadow)
            continue;

        kids = obj->node;
        if (kids != NULL)
        {
            if (kids->noShadow)
                continue;

            for (child = kids->chain; child != NULL; child = child->next)
            {
                u16 *src;
                s32 left;

                if (child->z < 0)
                    continue;

                screenX = TO_PIXELS(child->x);
                screenY = TO_PIXELS(child->y);
                screenZ = 0;

                gWorld->battleMap->world_to_screen(&screenX, &screenY, &screenZ, 0);
                if (screenX < -64 || screenY < -64 || screenX > SCREEN_WIDTH + 64 ||
                    screenY > SCREEN_HEIGHT + 64)
                {
                    continue;
                }

                src = gWorld->shadows[obj->shadow];
                left = *src++;
                for (left--; left != -1; left--)
                {
                    u16 place = OAM_Y(src[0] + screenY);

                    out[0] = place | src[1];
                    place = OAM_X(src[2] + screenX);
                    out[1] = place | src[3];
                    out[2] = src[4];
                    out += 4;
                    src += 5;
                }
            }
            continue;
        }

        if (obj->baseZ < 0)
            continue;

        entryX = TO_PIXELS(obj->baseX) + obj->biasX;
        entryY = TO_PIXELS(obj->baseY);
        entryZ = 0;
        gWorld->battleMap->world_to_screen(&entryX, &entryY, &entryZ, 0);
        if (entryX < -64 || entryY < -64 || entryX > SCREEN_WIDTH + 64 || entryY > SCREEN_HEIGHT + 64)
            continue;

        frame = gWorld->shadows[obj->shadow];
        quadCount = *frame++;

        if (obj->baseZ == 0 || obj->flatShadow)
        {
            for (quadCount--; quadCount != -1; quadCount--)
            {
                u16 place = OAM_Y(frame[0] + entryY);

                out[0] = place | frame[1];
                place = OAM_X(frame[2] + entryX);
                out[1] = place | frame[3];
                out[2] = frame[4];
                out += 4;
                frame += 5;
            }
            continue;
        }

        scale = obj->baseZ / 128 + FIXED(1);
        if (scale > FIXED(2))
            scale = FIXED(2);

        affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + level;
        affine->pa = scale;
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = scale;

        if (quadCount == 1)
        {
            out[0] = OAM_Y(frame[0] + entryY) | frame[1] | OAM_AFFINE_ON;
            out[1] = OAM_X(frame[2] + entryX) | frame[3] | (level << 9);
            out[2] = frame[4];
            out += 4;
        }
        else
        {
            for (quadCount--; quadCount != -1; quadCount--)
            {
                offY = (s16)frame[0];
                offX = (s16)frame[2];
                if (offY != 0)
                    offY = DIV(offY << 8, scale);
                if (offX != 0)
                    offX = DIV(offX << 8, scale);

                out[0] = OAM_Y(entryY + offY) | frame[1] | OAM_AFFINE_ON;
                out[1] = OAM_X(entryX + offX) | frame[3] | (level << 9);
                out[2] = frame[4];
                out += 4;
                frame += 5;
            }
        }

        level--;
    }

    gWorld->affineNext = level;
    return out;
}

/* Shows `value` as a number that flies off from the world point (x, y, z), to the left for side 1, else
 * to the right. kind is its OBJ palette (POPUP_PAL_*); *out is 1 until it is gone. */
struct TaskNode *number_popup(u32 value, s32 x, s32 y, s32 z, s32 side, s32 kind, u8 *out)
{
    struct TaskNode *task;
    struct PopupNode *node;

    if (side == 1)
        return number_popup_left(value, x, y, z, kind);

    task = task_list_add(&gWorld->drawTasks, number_popup_wait_right);
    node = popup_node_alloc();

    /* world point to screen */
    gWorld->battleMap->world_to_screen(&x, &y, &z, 0);
    if (out != NULL)
        *out = 1;
    node->out = out;
    node->x = PIXELS(x + 8);
    node->vx = FIXED(1);
    node->y = PIXELS(y - 16);
    node->vy = -FIXED(2.4);
    node->kind = kind;
    node->life = 14;

    task->fn = number_popup_fly_right;
    task->obj = (u8 *)to_bcd(value);
    task->data = node;

    return task;
}

/* After 14 frames of flying the number rests for 24 frames. */
static void number_popup_fly_right(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    /* Moves and draws a flying number: it slows down sideways and falls ever faster. */
    node->vx = (node->vx * 250) / 256;
    node->vy += FIXED(0.24);
    node->x += node->vx;
    node->y += node->vy;
    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), node->kind, 0);
    gWorld->popupBusy = 1;

    if (--node->life == 0)
    {
        node->life = 24;
        task->fn = number_popup_rest_right;
    }
}

/* Gives the node of a popup back and ends its task */
static void popup_free(struct PopupNode *node, struct TaskNode *task)
{
    if (node != NULL)
    {
        node->next = gWorld->popupPool;
        gWorld->popupPool = node;
    }

    task->fn = NULL;
}

static void number_popup_rest_right(struct TaskNode *task)
{
    /* Draws the number where it is until its time is over, then ends it. */
    struct PopupNode *node = task->data;
    u8 *out;
    s16 life;
    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), node->kind, 0);
    gWorld->popupBusy = 1;
    life = node->life = node->life - 1;
    if (life != 0)
        return;

    out = node->out;
    if (out != NULL)
        *out = 0;

    popup_free(node, task);
}

/* number_popup's side 1. It has no `out`. */
static struct TaskNode *number_popup_left(u32 value, s32 x, s32 y, s32 z, s32 kind)
{
    struct TaskNode *task;
    struct PopupNode *node;

    task = task_list_add(&gWorld->drawTasks, number_popup_wait_left);
    node = popup_node_alloc();

    /* world point to screen */
    gWorld->battleMap->world_to_screen(&x, &y, &z, 0);
    node->x = PIXELS(x - 12);
    node->vx = -FIXED(0.8);
    node->y = PIXELS(y - 24);
    node->vy = -FIXED(1.4);
    node->kind = kind;
    node->life = 14;

    task->fn = number_popup_fly_left;
    task->obj = (u8 *)to_bcd(value);
    task->data = node;

    return task;
}

static void number_popup_fly_left(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    /* Moves and draws a flying number: it slows down sideways and falls ever faster. */
    node->vx = (node->vx * 250) / 256;
    node->vy += FIXED(0.24);
    node->x += node->vx;
    node->y += node->vy;
    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), node->kind, 0);
    gWorld->popupBusy = 1;

    if (--node->life == 0)
    {
        node->life = 24;
        task->fn = number_popup_rest_left;
    }
}

static void number_popup_rest_left(struct TaskNode *task)
{
    /* Draws the number where it is until its time is over, then ends it. */
    struct PopupNode *node = task->data;
    u8 *out;
    s16 life;
    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), node->kind, 0);
    gWorld->popupBusy = 1;
    life = node->life = node->life - 1;
    if (life != 0)
        return;

    out = node->out;
    if (out != NULL)
        *out = 0;

    popup_free(node, task);
}

/* Shows `value` as healed points: the number waits for 10 frames, rises for 20, rests for 30, then flies
 * off to the top while it shrinks. flag is not used. */
struct TaskNode *heal_popup_spawn(u32 digit, s32 x, s32 y, s32 z, u32 flag)
{
    struct PopupNode *node;
    struct TaskNode *task;

    MEM_COPY((u8 *)gBattlePictures + *(gBattlePictures + gBattlePictureIds[13 + (gSys.gbPlayer != 0)]),
             OBJ_PALETTE(14), PALETTE_SIZE);
    gSys.objPalDirty |= 1 << 14;
    task = task_list_add(&gWorld->drawTasks, heal_popup_wait);
    node = popup_node_alloc();
    gWorld->battleMap->world_to_screen(&x, &y, &z, 0);

    if (digit <= 9)
        node->x = x + 4;
    else
        node->x = x + 8;

    node->x = PIXELS(node->x);
    node->y = PIXELS(y);
    node->vy = -FIXED(1);
    node->life = 10;
    task->obj = (u8 *)to_bcd(digit);
    task->data = node;

    return task;
}

/* The number speeds up and shrinks, and ends above the screen. */
void heal_popup_fly_off(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    node->vy -= 180;
    node->y += node->vy;
    node->life--;
    draw_number_scaled((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), node->life * 12, 0);
    gWorld->popupBusy = 1;

    if (TO_PIXELS(node->y) <= -16)
    {
        popup_free(node, task);
    }
}

void hidden_sprite_release(struct Sprite *obj)
{
    if (obj != NULL)
    {
        sprite_release_palettes(obj);
        obj->ownsTiles = 0;
        obj->ownsTileMap = 0;
        sprite_list_push(obj);
        sprite_delete(obj);
    }
}

/* Takes a cleared point from the pool. */
struct SpriteNode *sprite_node_alloc_empty(void)
{
    struct SpriteNode *node = gWorld->nodePool;

    gWorld->nodePool = node->next;
    MEM_FILL(0, node, sizeof(struct SpriteNode));
    return node;
}

/* Takes a cleared point at (x, y, z) from the pool. */
struct SpriteNode *sprite_node_alloc(s32 x, s32 y, s32 z)
{
    struct SpriteNode *node = sprite_node_alloc_empty();

    node->x = x;
    node->y = y;
    node->z = z;

    return node;
}

/* Gives a point back to the pool and returns the next one of its chain. */
struct SpriteNode *sprite_node_release(struct SpriteNode *node)
{
    struct SpriteNode *rest;

    if (node == NULL)
        return NULL;

    rest = node->next;
    node->next = gWorld->nodePool;
    gWorld->nodePool = node;

    return rest;
}

/* One of the 8 actors that are always there. */
struct Actor *fixed_actor(u32 slot)
{
    return &gWorkBuf->fixedObjs[slot];
}

/* Takes a draw node from the free ones. */
struct DrawNode *draw_node_take(void)
{
    struct DrawNode *node = gWorld->nodeFree;

    gWorld->nodeFree = node->next;
    node->next = gWorld->nodeUsed;
    gWorld->nodeUsed = node;
    node->layer = 0;

    return node;
}

/* Takes a draw node that shows the actor's sprite at each point of its chain. */
struct DrawNode *draw_node_take_for_actor(struct Actor *actor)
{
    struct DrawNode *node;

    node = draw_node_take();
    actor->node = node;
    node->sprite = actor->sprite;
    node->chain = (struct SpriteNode *)&actor->nodes;

    return node;
}

/* The same for sprites without an affine slot. */
void oam_nodes_copy(struct OamNode *row, u32 count)
{
    u16 *dst;
    u16 attr;

    dst = (u16 *)gWorkBuf->oamRows;
    while (--count != -1)
    {
        attr = row->attr0;
        *dst++ = OAM_Y(attr) - 80;
        *dst++ = OAM_WITHOUT_Y(attr);
        attr = row->attr1;
        *dst++ = OAM_X(attr) - 120;
        *dst++ = OAM_WITHOUT_X(attr);
        *dst++ = row->attr2;
        row->attr3 = 1;
        row = row->next;
    }
}

/* Writes a list of OAM nodes to BattleWork.oamRows, five halfwords each with the position from the middle
 * of the screen, as sprites with affine slot `layer`. The nodes count as drawn then. */
static void oam_nodes_copy_affine(struct OamNode *row, u32 count, u32 layer)
{
    u16 *out;
    u32 layerBits;
    u16 yAttr;
    u16 xAttr;

    out = (u16 *)gWorkBuf->oamRows;
    layerBits = layer << 9;
    while (--count != -1)
    {
        yAttr = row->attr0;
        *out++ = OAM_Y(row->attr0) - 80;
        *out++ = OAM_WITHOUT_Y(yAttr) | OAM_AFFINE_ON;
        xAttr = row->attr1;
        *out++ = OAM_X(xAttr) - 120;
        *out++ = (xAttr & 0xC000) | layerBits;
        *out++ = row->attr2;
        row->attr3 = 1;
        row = row->next;
    }
}

/* The popups start with the flight, so nothing runs this wait. */
static void number_popup_wait_right(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), node->kind, 0);
    gWorld->popupBusy = 1;

    if (--node->life == 0)
    {
        node->life = 14;
        task->fn = number_popup_fly_right;
    }
}

static void number_popup_wait_left(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    draw_number((u32)task->obj, TO_PIXELS(node->x), TO_PIXELS(node->y), node->kind, 0);
    gWorld->popupBusy = 1;

    if (--node->life == 0)
    {
        node->life = 14;
        task->fn = number_popup_fly_left;
    }
}

static void heal_popup_wait(struct TaskNode *task)
{
    struct PopupNode *node = task->data;

    gWorld->popupBusy = 1;

    if (--node->life == 0)
    {
        node->life = 20;
        task->fn = heal_popup_rise;
    }
}

/* Draws a BCD number whose last digit ends at x. With centred set x is its middle. */
void draw_number(u32 digits, s32 x, s32 y, u32 palette, u32 centred)
{
    u16 *oam;

    if (centred != 0)
        x = number_right_edge(digits, x);

    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (digits & 0xF) * 2 + 73;

        x = OAM_X(x - 8);
        oam[0] = y | OAM_TALL;
        oam[1] = x;
        oam[2] = tile | OAM_PALETTE(palette);
        oam += 4;
        digits >>= 4;
    } while (digits != 0);

    gSys.oamCur = oam;
}

/* Draws a BCD number at (x, y) at scale / 256 of its size; from 256 on at full size. With centred
 * set x is its middle. */
static void draw_number_scaled(u32 digits, s32 x, s32 y, s32 scale, s32 centred)
{
    u16 *oam;
    s32 affineSlot;
    s32 invScale;
    struct OamAffineParams *params;

    if (scale <= 0)
        return;
    if (scale >= FIXED(1))
    {
        draw_number(digits, x, y, 14, 0);
        return;
    }

    oam = gSys.oamCur;
    affineSlot = gWorld->affineNext--;
    invScale = DIV(FIXED(1) * 256, scale);
    params = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + affineSlot;
    params->pa = invScale;
    params->pb = 0;
    params->pc = 0;
    params->pd = scale;

    y = OAM_Y(y - 8);
    x -= 4;

    if (centred != 0)
        x = number_right_edge(digits, x);
    do
    {
        s32 tile = (digits & 0xF) * 2 + 73;

        x = OAM_X(x - 8);
        oam[0] = y | (OAM_TALL | OAM_AFFINE_DOUBLE);
        oam[1] = x | OAM_MATRIX(affineSlot);
        oam[2] = tile | OAM_PALETTE(14);
        oam += 4;
        digits >>= 4;
    } while (digits != 0);

    gSys.oamCur = oam;
}

/* Calls `handler` in every frame when the screen reaches scanline `line`. frameFn runs once a frame, and
 * the node ends when it sets node->fn to NULL; without one it stays. Nodes with the same line run in the
 * order they came. */
struct RasterNode *raster_line_add(void *handler, s32 line, void *frameFn)
{
    struct RasterNode *node;
    struct RasterNode *cur;
    struct RasterNode *prev;

    set_irq_callback(IRQ_SLOT_VCOUNT, raster_irq_vcount);
    REG_IME = 0;
    REG_BUF_DISPSTAT &= 0xFF; /* clear the VCOUNT line setting */
    REG_BUF_DISPSTAT |= DISPSTAT_VCOUNT_IRQ;
    REG_IE |= IRQ_VCOUNT;
    REG_IF |= IRQ_VCOUNT;
    REG_IME = 1;

    node = (struct RasterNode *)gWorld->taskFree;
    gWorld->taskFree = gWorld->taskFree->next;

    cur = gWorld->rasterList;
    prev = NULL;
    while (1)
    {
        if (cur == NULL || line < cur->line)
        {
            node->next = cur;
            if (prev == NULL)
                gWorld->rasterList = node;
            else
                prev->next = node;
            break;
        }

        prev = cur;
        cur = cur->next;
    }

    if (frameFn != NULL)
        node->fn = frameFn;
    else
        node->fn = (void *)raster_frame_nop;

    node->handler = handler;
    node->line = line;
    return node;
}

static void raster_frame_nop(void) {}

/* The battle's VBlank callback: runs the VBlank tasks and what the raster nodes do once a frame, sends
 * the tile window's changes, and sets the VCOUNT interrupt up for the first raster line. */
void battle_vblank(void)
{
    struct RasterNode *first;

    if (gWorld->frameHook != NULL)
        gWorld->frameHook();

    struct TaskNode **list = &gWorld->frameTasks;
    run_task_list(list);

    if (gWorld->tileWindow != NULL)
        gWorld->tileWindow->flush();

    if (gWorld->rasterList != NULL)
    {
        list = (struct TaskNode **)&gWorld->rasterList;
        run_task_list(list);

        first = gWorld->rasterList;
        if (first != NULL)
        {
            REG_IME = 0;
            REG_DISPSTAT &= 0xFF;
            REG_DISPSTAT = (first->line << DISPSTAT_VCOUNT_SHIFT) | DISPSTAT_VCOUNT_IRQ | REG_DISPSTAT;
            REG_IE |= IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = 1;
            gWorld->rasterCur = first;
        }
        else
        {
            set_irq_callback(IRQ_SLOT_VCOUNT, NULL);
            REG_IME = 0;
            REG_BUF_DISPSTAT &= ~DISPSTAT_VCOUNT_IRQ;
            REG_IE &= ~IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = 1;
        }
    }
}

/* VCOUNT interrupt: runs the raster nodes of this line and sets the interrupt up for the next line. It
 * waits for the HBlank before that, so what the handlers of the next line do starts between two lines. */
static void raster_irq_vcount(void)
{
    struct RasterNode *node;
    struct RasterNode *next;
    s32 line;
    s32 nextLine;
    u32 dispstat;
    s32 (*hblankFlag)(void);

    node = gWorld->rasterCur;
    line = node->line;
    hblankFlag = in_hblank;
    for (;;)
    {
        if (node->handler != NULL)
            node->handler(node);

        next = node->next;
        if (next == NULL)
            return;

        nextLine = next->line;
        if (line < nextLine)
        {
            gWorld->rasterCur = next;
            dispstat = nextLine << DISPSTAT_VCOUNT_SHIFT;

            while (hblankFlag() == 0)
                ;

            REG_IME = 0;
            REG_DISPSTAT = REG_DISPSTAT & 0xFF;
            dispstat |= DISPSTAT_VCOUNT_IRQ;
            dispstat |= REG_DISPSTAT;
            REG_DISPSTAT = dispstat;
            REG_IE |= IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = 1;
            return;
        }

        node = next;
    }
}

/* Nonzero during the HBlank. */
static s32 in_hblank(void)
{
    return REG_DISPSTAT & DISPSTAT_HBLANK_FLAG;
}

/* Pops `value` up at the actor's position plus (x, y, z). Nothing for a negative value. */
void actor_show_number(struct Actor *obj, s32 value, s32 kind, s32 x, s32 y, s32 z)
{
    if (value < 0)
        return;

    x += TO_PIXELS(obj->baseX) + obj->ofsX;
    y += TO_PIXELS(obj->baseY) + obj->ofsY;
    z += TO_PIXELS(obj->baseZ) + obj->ofsZ;

    switch (kind)
    {
    case 0:
    case 1:
    case 2:
        if (obj->part->id < 0)
            number_popup(value, x, y, z, 1, POPUP_PAL_NUMBER, &obj->popupShown);
        else
            number_popup(value, x, y, z, 0, POPUP_PAL_NUMBER, &obj->popupShown);
        break;

    case 4:
        gWorld->usedPalettes |= 1 << 14;

        if (obj->part->id < 0)
            number_popup(value, x, y, z, 1, POPUP_PAL_SPECIAL, &obj->popupShown);
        else
            number_popup(value, x, y, z, 0, POPUP_PAL_SPECIAL, &obj->popupShown);

        MEM_COPY((u8 *)gBattlePictures + *(gBattlePictures + gBattlePictureIds[17 + (gSys.gbPlayer != 0)]),
                 OBJ_PALETTE(14), PALETTE_SIZE);
        gSys.objPalDirty |= 1 << 14;
        break;

    case 3:
        if (obj->part->id < 0)
            heal_popup_spawn(value, x, y, z, 1);
        else
            heal_popup_spawn(value, x, y, z, 0);
        break;
    }
}

/* Shows what the last hit did: the number at the point it was given, then the hurt pose of a bro, or for
 * an enemy the hit effect and its hurt action, and the word for a lucky or critical hit. */
void actor_show_hit(struct Actor *obj)
{
    u32 pose;
    s32 popupValue;
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 kind;
    struct ActorPart *ring;
    s8 action;
    s32 shift;

    pose = obj->hitEffect;
    popupValue = obj->damage;
    posX = obj->popupX;
    posY = obj->popupY;
    posZ = obj->popupZ;
    kind = obj->popupKind;
    ring = obj->part;

    if (popupValue >= 0 && !obj->noPopup)
    {
        switch (kind)
        {
        case 0:
        case 1:
        case 2:
            if (ring->id < 0)
                number_popup(popupValue, posX, posY, posZ, 1, POPUP_PAL_NUMBER, &obj->popupShown);
            else
                number_popup(popupValue, posX, posY, posZ, 0, POPUP_PAL_NUMBER, &obj->popupShown);
            break;

        case 4:
            gWorld->usedPalettes |= 1 << 14;

            if (ring->id < 0)
                number_popup(popupValue, posX, posY, posZ, 1, POPUP_PAL_SPECIAL, &obj->popupShown);
            else
                number_popup(popupValue, posX, posY, posZ, 0, POPUP_PAL_SPECIAL, &obj->popupShown);

            MEM_COPY((u8 *)gBattlePictures +
                         *(gBattlePictures + gBattlePictureIds[17 + (gSys.gbPlayer != 0)]),
                     OBJ_PALETTE(14), PALETTE_SIZE);
            gSys.objPalDirty |= 1 << 14;
            break;

        case 3:
            if (ring->id < 0)
                heal_popup_spawn(popupValue, posX, posY, posZ, 1);
            else
                heal_popup_spawn(popupValue, posX, posY, posZ, 0);
            break;
        }
    }

    if (pose != 0 && !obj->noPose)
    {
        if (ring->id < 0)
        {
            /* A bro without HP who carries the other one drops him */
            if (gWorld->carrying && ring->hp == 0)
            {
                gWorld->carrying = 0;
                if (ring->id == PART_ID_MARIO)
                    gWorld->slots[SLOT_LUIGI]->body.state = hero_dropped_start;
                else
                    gWorld->slots[SLOT_MARIO]->body.state = hero_dropped_start;
            }

            late_task_add(hero_hurt_step, obj);
            shift = ring->id + 1;
            sprite_set_action(obj, ONLY_ACTION, pose - shift, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;

            obj->hold = 1;
        }
        else
        {
            if (!ring->tossed)
                effect_spawn_at(pose, posX, posY, posZ, obj);

            if (!obj->sprite->hidden)
            {
                if (ring->tossed)
                {
                    struct TaskNode *task;

                    action = ring->setup->tossedAction;
                    task = late_task_add(enemy_hurt_wait, obj);
                    task->timer = 12;
                }
                else
                {
                    action = ring->setup->hurtAction;
                }

                if (action != REST_ACTION)
                    sprite_set_action(obj, action, SAME_SPRITE, 0);
                ring->tossed = 0;
                obj->hold = 1;
            }
        }
    }

    switch (kind)
    {
    case POPUP_NORMAL:
        break;
    case POPUP_LUCKY:
        battle_word_show(WORD_LUCKY, obj, -32, -19);
        break;
    case POPUP_CRITICAL:
        battle_word_show(WORD_CRITICAL, obj, -32, -19);
        break;
    case POPUP_HEALS:
        break;
    case POPUP_POISON:
        break;
    }

    obj->noPopup = obj->noPopupNext;
    obj->noPose = obj->noPoseNext;
    obj->attacker = 0;
}

/* Lets a bro show the status (enum BattleStatus) a hit has given him. */
void hero_hurt_start(struct Actor *obj, s32 status)
{
    struct ActorPart *ring = obj->part;

    switch (status)
    {
    case STATUS_DOWN:
        if (ring->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, DOWN_SPIN, SPRITE_MARIO_DOWN, 0);
            play_sound(SE_MARIO_DOWN, -1);
        }
        else
        {
            sprite_set_action(obj, DOWN_SPIN, SPRITE_LUIGI_DOWN, 0);
            play_sound(SE_LUIGI_DOWN, -1);
        }
        break;

    case STATUS_TRIPPED:
        if (ring->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, TRIPPED_SLIP, SPRITE_MARIO_TRIPPED, 0);
            play_sound(SE_MARIO_OUCH, -1);
        }
        else
        {
            sprite_set_action(obj, TRIPPED_SLIP, SPRITE_LUIGI_TRIPPED, 0);
            play_sound(SE_LUIGI_TRIPPED, -1);
        }
        break;

    case STATUS_POISON_SHORT:
        if (ring->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, ONLY_ACTION, SPRITE_MARIO_POISONED_SHORT, 0);
            play_sound(SE_HERO_POISONED, -1);
        }
        else
        {
            sprite_set_action(obj, ONLY_ACTION, SPRITE_LUIGI_POISONED_SHORT, 0);
            play_sound(SE_BURNT, -1);
        }
        break;

    case STATUS_POISON:
        if (ring->id == PART_ID_MARIO)
        {
            sprite_set_action(obj, ONLY_ACTION, SPRITE_MARIO_POISONED, 0);
            play_sound(SE_HERO_POISONED, -1);
        }
        else
        {
            sprite_set_action(obj, ONLY_ACTION, SPRITE_LUIGI_POISONED, 0);
            play_sound(SE_BURNT, -1);
        }
        break;

    default:
        return;
    }

    obj->sprite->endMode = ANIM_LOOP;
    obj->hold = 1;
    obj->hitEffect = 0;
    late_task_add(hero_hurt_step, obj);

    /* A bro without HP who carries the other one drops him */
    if (gWorld->carrying && ring->hp == 0)
    {
        gWorld->carrying = 0;
        if (ring->id == PART_ID_MARIO)
            gWorld->slots[SLOT_LUIGI]->body.state = hero_dropped_start;
        else
            gWorld->slots[SLOT_MARIO]->body.state = hero_dropped_start;
    }
}

/* Task: the bro is over the hit. He gets up, or is knocked out when he has no HP left. */
void hero_hurt_end(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    obj->hold = 0;

    if (obj->part->hp == 0)
    {
        obj->part->goingDown = 1;
        hero_ko_start(task);
        load_effect_sprites(EFFECT_KNOCKED_OUT);
        return;
    }

    if (obj->part->id == PART_ID_MARIO)
        sprite_set_action(obj, HERO_STAND, SPRITE_MARIO, 0);
    else
        sprite_set_action(obj, HERO_STAND, SPRITE_LUIGI, 0);

    if (obj->part->status & STATUS_TRIPPED)
    {
        if (obj->part->id == PART_ID_MARIO)
            play_sound(SE_KNOCK, -1);
        else
            play_sound(SE_KNOCK, -1);
    }

    task->fn = NULL;
}

/* Task: knocks a bro out. He flies 22 pixels back. */
void hero_ko_start(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    part_release(obj->part);
    obj->state = NULL;
    obj->onEnd = NULL;

    if (obj->part->id == PART_ID_MARIO)
    {
        sprite_set_action(obj, DOWN_SPIN, SPRITE_MARIO_DOWN, 0);
        play_sound(SE_HERO_KO, -1);
    }
    else
    {
        sprite_set_action(obj, DOWN_SPIN, SPRITE_LUIGI_DOWN, 0);
        play_sound(SE_HERO_KO, -1);
    }

    obj->sprite->endMode = ANIM_LOOP;
    path_set_end(obj, TO_PIXELS(obj->baseX) - 22, TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ), FIXED(1));
    path_set_speed(obj, FIXED(0.5));
    task->fn = hero_ko_move;
}

/* The same for all BG palettes and those of OBJ palettes 13 and 14 that are in use. */
void battle_fade_start_background(u32 kind, u16 colour, u32 frames)
{
    gWorld->fader->fade_start(kind, colour, frames, 255, gSys.objPalDirty & 0x6000, NULL, NULL);
}

/* Fades the palettes in the masks to or from a colour (see PaletteFader::fade_start). */
void battle_fade_start(u32 kind, u16 colour, u32 frames, u16 bgMask, u16 objMask)
{
    gWorld->fader->fade_start(kind, colour, frames, bgMask, objMask, NULL, NULL);
}

/* Goes on with a reverse that is on hold; reverse set: in the other direction. */
void battle_fade_resume(u32 reverse, s32 unused)
{
    gWorld->fader->fade_resume(reverse);
}

/* Holds the running fade where it is. */
void battle_fade_hold(void)
{
    gWorld->fader->fade_hold();
}

/* Task: ends the enemy's hold after a while and lets it stand again once it is near the ground. */
static void enemy_hurt_wait(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (task->timer > 0)
    {
        if (--task->timer == 0)
            obj->hold = 0;
    }
    else if (obj->baseZ >= obj->posZ && obj->baseZ <= PIXELS(12))
    {
        sprite_set_action(obj, ENEMY_STANDS, SAME_SPRITE, 0);
        task->fn = NULL;
    }
}

/* Task: waits for the end of the hurt pose, and for the bro to land. */
static void hero_hurt_step(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    u8 inAir = hero_hurt_fall(obj);

    if (obj->sprite->animDone)
    {
        if (inAir == 0)
            hero_hurt_end(task);
        else
            task->fn = hero_hurt_land;
    }
}

/* Task: once the bro has landed he collapses. */
static void hero_ko_move(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (path_step(obj) == 0)
    {
        if (obj->part->id == PART_ID_MARIO)
            sprite_set_action(obj, KO_COLLAPSE, SPRITE_MARIO_KO, 0);
        else
            sprite_set_action(obj, KO_COLLAPSE, SPRITE_LUIGI_KO, 0);

        obj->sprite->endMode = ANIM_HOLD_LAST;
        effect_spawn_at(EFFECT_FALL_FLAT, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ),
                        obj);
        task->fn = hero_ko_lie;
    }
}

/* The bro who was carried falls, as the other one is knocked out now. */
static void hero_dropped_start(struct Actor *obj)
{
    sprite_set_action(obj, KO_DROP, obj->part->id == PART_ID_MARIO ? SPRITE_MARIO_KO : SPRITE_LUIGI_KO, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    path_set_end(obj, TO_PIXELS(obj->baseX) - 24, TO_PIXELS(obj->baseY) + 6, 0, FIXED(1));
    path_set_jump(obj, PIXELS(4), 16);
    obj->state = hero_dropped_fall;
}

/* Puts an enemy on the contact list that jumps and hammers can hit. */
void contact_list_add_enemy(struct Actor *obj)
{
    if (obj->activeNext == NULL)
    {
        obj->activeNext = gWorld->objs;
        gWorld->objs = obj;
        obj->handlers[0] = enemy_attack_hit;
        obj->handlers[1] = enemy_hit_by_jump;
        obj->handlers[2] = enemy_hit_by_hammer;
        obj->contact = CONTACT_BODY;
    }
}

/* Puts an actor on the contact list; handler is called for a jump and for the tools. */
void contact_list_add(struct Actor *obj, ContactHandler handler)
{
    if (obj->activeNext == NULL)
    {
        obj->activeNext = gWorld->objs;
        gWorld->objs = obj;
        obj->handlers[0] = enemy_attack_hit;
        obj->handlers[1] = handler;
        obj->handlers[2] = handler;
        obj->handlers[3] = handler;
        obj->contact = CONTACT_BODY;
    }
}

/* Takes an actor off the contact list. */
void contact_list_remove(struct Actor *obj)
{
    struct Actor *prev;
    struct Actor *cur;
    struct Actor *next;

    prev = NULL;
    cur = gWorld->objs;
    if (cur != NULL)
    {
        do
        {
            next = cur->activeNext;

            if (cur == obj)
            {
                if (prev != NULL)
                    prev->activeNext = next;
                else
                    gWorld->objs = next;

                obj->handlers[0] = NULL;
                obj->handlers[1] = NULL;
                obj->handlers[2] = NULL;
                obj->handlers[3] = NULL;
                obj->activeNext = NULL;
                break;
            }

            prev = cur;
            cur = next;
        } while (cur != NULL);
    }
}

/* Checks an object of the contact list against a bro. How the bro meets it (part->contact) picks
 * the handler. If he doesn't fend it off, handlers[CONTACT_BODY] runs too: the object hits the bro. An effect
 * that follows an actor (hitbox_follow) stands for that actor. */
static void contact_check_hero(struct Actor *obj, struct Actor *part)
{
    struct Actor *owner;
    ContactHandler handler;
    u32 contact;
    s32 face;
    s32 result;
    u32 heroBit;

    if (obj->state == hitbox_follow)
        owner = obj->child;
    else
        owner = obj;

    contact = part->contact;
    handler = owner->handlers[contact];
    if (part->hold)
        return;
    if (owner->skipHurt && part->hurt)
        return;

    if (owner->hitOnce)
    {
        if (part->part->id == PART_ID_LUIGI)
        {
            if (owner->hitLuigi)
                return;
        }
        else if (part->part->id == PART_ID_MARIO)
        {
            if (owner->hitMario)
                return;
        }
    }

    face = actors_touch(obj, part);
    if (face == FACE_NONE)
        return;

    if (owner != obj)
        owner->onHit = NULL;

    if (contact != CONTACT_BODY && handler != NULL)
    {
        if (contact != CONTACT_JUMP)
        {
            result = handler(owner, part, face);
            if (result == CONTACT_IGNORED)
                return;

            if (result == CONTACT_PARRIED)
            {
                contact_list_remove(obj);
            }

            if (result <= CONTACT_PARRIED)
                return;
        }
        else
        {
            if (part == &gWorld->slots[SLOT_MARIO]->body)
                heroBit = 1;
            else
                heroBit = 2;

            if (gWorld->heroDone & heroBit)
                return;

            result = handler(owner, part, face);
            if (result == CONTACT_IGNORED)
                return;

            if (result == CONTACT_PARRIED)
            {
                contact_list_remove(obj);

                gWorld->heroDone |= heroBit;
            }

            if (result <= CONTACT_PARRIED)
            {
                if (face != FACE_TOP)
                    return;

                if (part->dhStep > -48)
                    part->dhStep = -48;
                part->dh = -part->dhStep * 10;
                sprite_set_action(part, HERO_STOMP, OWN_SPRITE, 0);
                return;
            }
        }
    }

    if (owner->handlers[CONTACT_BODY] != NULL)
        owner->handlers[CONTACT_BODY](owner, &part->part->body, face);
}

/* The same for a bro's tool, like his hammer. Returns 1 when the tool's handler ran and the object left
 * the list. */
static s32 contact_check_tool(struct Actor *obj, struct Actor *part)
{
    struct Actor *owner;
    ContactHandler handler;
    s32 face;

    if (part->contact != CONTACT_BODY)
    {
        if (obj->state == hitbox_follow)
            owner = obj->child;
        else
            owner = obj;

        handler = owner->handlers[part->contact];
        if (handler != NULL)
        {
            face = actors_touch(obj, part);
            if (face != FACE_NONE)
            {
                if (owner != obj)
                    owner->onHit = NULL;

                if (handler(owner, part, face) == CONTACT_PARRIED)
                {
                    contact_list_remove(obj);

                    return 1;
                }
            }
        }
    }

    return 0;
}

/* Checks every object of the contact list against both bros, or first against the tool a bro uses. */
void contact_list_update(void)
{
    s32 i;
    struct Actor *obj;
    struct Actor *next;
    struct ActorPart *slot;
    struct Actor *link;

    gWorld->heroDone = 0;
    obj = gWorld->objs;
    while (obj != NULL)
    {
        next = obj->activeNext; /* contact_check_tool may unlink obj */

        for (i = 0; i < 2; i++)
        {
            slot = gWorld->heroes[i];
            if (slot != NULL && slot->body.side == SIDE_HERO)
            {
                link = slot->body.child;
                if (link == NULL || link->side != SIDE_HERO)
                    contact_check_hero(obj, &slot->body);
                else if (contact_check_tool(obj, link) == 0)
                    contact_check_hero(obj, &slot->body);
            }
        }

        obj = next;
    }
}

/* Draws the front and the back of the actor's box, for looking at the boxes. slot is the first free
 * affine slot; returns the next one. */
s32 draw_actor_box(struct Actor *obj, s32 slot)
{
    u16 *oam;
    s32 x, y, z;
    s32 w, depthY, h;

    oam = gSys.oamCur;
    y = obj->boxMaxY;
    z = obj->boxMaxZ;
    w = obj->boxMaxX - obj->boxMinX;
    depthY = y - obj->boxMinY;
    h = z - obj->boxMinZ;

    if (obj->sprite->flipX)
        x = -obj->boxMaxX;
    else
        x = obj->boxMinX;

    x += TO_PIXELS(obj->baseX);
    y += TO_PIXELS(obj->baseY);
    z += TO_PIXELS(obj->baseZ);
    gWorld->battleMap->world_to_screen(&x, &y, &z, 0);

    if (w <= 8 && h <= 32)
    {
        struct OamAffineParams *affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + slot;

        affine->pa = DIV(PIXELS(8), w);
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = DIV(PIXELS(32), h);
        x = OAM_X(x - (8 - w) / 2);
        y = OAM_Y(y - (32 - h) / 2);
        oam[0] = y | (OAM_TALL | OAM_BLEND | OAM_AFFINE_ON);
        oam[1] = OAM_MATRIX(slot) | x | OAM_SIZE(1);
        oam[2] = OAM_PALETTE(11) | OAM_PRIORITY(2) | BOX_TILE;
        y = OAM_Y(y - depthY);
        oam[4] = y | (OAM_TALL | OAM_BLEND | OAM_AFFINE_ON);
        oam[5] = OAM_MATRIX(slot) | x | OAM_SIZE(1);
        slot--;
        oam[6] = OAM_PALETTE(12) | OAM_PRIORITY(2) | BOX_TILE;
    }
    else if (w <= 16)
    {
        struct OamAffineParams *affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + slot;

        affine->pa = DIV(PIXELS(8), w);
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = DIV(PIXELS(32), h);
        x = OAM_X(x - (16 - w) / 2);
        y = OAM_Y(y - (64 - h) / 2);
        oam[0] = y | (OAM_TALL | OAM_BLEND | OAM_AFFINE_DOUBLE);
        oam[1] = OAM_MATRIX(slot) | x | OAM_SIZE(1);
        oam[2] = OAM_PALETTE(11) | OAM_PRIORITY(2) | BOX_TILE;
        y = OAM_Y(y - depthY);
        oam[4] = y | (OAM_TALL | OAM_BLEND | OAM_AFFINE_DOUBLE);
        oam[5] = OAM_MATRIX(slot) | x | OAM_SIZE(1);
        slot--;
        oam[6] = OAM_PALETTE(12) | OAM_PRIORITY(2) | BOX_TILE;
    }
    else if (w <= 32)
    {
        struct OamAffineParams *affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + slot;

        affine->pa = DIV(PIXELS(16), w);
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = DIV(PIXELS(32), h);
        x = OAM_X(x - (32 - w) / 2);
        y = OAM_Y(y - (64 - h) / 2);
        oam[0] = y | (OAM_TALL | OAM_BLEND | OAM_AFFINE_DOUBLE);
        oam[1] = OAM_MATRIX(slot) | x | OAM_SIZE(2);
        oam[2] = OAM_PALETTE(11) | OAM_PRIORITY(2) | BOX_TILE;
        y = OAM_Y(y - depthY);
        oam[4] = y | (OAM_TALL | OAM_BLEND | OAM_AFFINE_DOUBLE);
        oam[5] = OAM_MATRIX(slot) | x | OAM_SIZE(2);
        slot--;
        oam[6] = OAM_PALETTE(12) | OAM_PRIORITY(2) | BOX_TILE;
    }
    else if (w <= 64)
    {
        struct OamAffineParams *affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + slot;

        affine->pa = DIV(PIXELS(32), w);
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = DIV(PIXELS(32), h);
        x = OAM_X(x - (64 - w) / 2);
        y = OAM_Y(y - (64 - h) / 2);
        oam[0] = y | (OAM_BLEND | OAM_AFFINE_DOUBLE);
        oam[1] = OAM_MATRIX(slot) | x | OAM_SIZE(2);
        oam[2] = OAM_PALETTE(11) | OAM_PRIORITY(2) | BOX_TILE;
        y = OAM_Y(y - depthY);
        oam[4] = y | (OAM_BLEND | OAM_AFFINE_DOUBLE);
        oam[5] = OAM_MATRIX(slot) | x | OAM_SIZE(2);
        slot--;
        oam[6] = OAM_PALETTE(12) | OAM_PRIORITY(2) | BOX_TILE;
    }
    else
    {
        oam -= 8;
    }

    gSys.oamCur = oam + 8;
    return slot;
}

/* Darkens the background at once by depth / 256; it takes `frames` frames to get bright again. Only while the
 * bros' move dims at all. */
void bros_dim_background(u32 depth, u32 frames)
{
    if (gWorld->dims)
    {
        if (gWorld->fader->fade_state() == PALETTE_FADES_IN)
        {
            u16 savedFrames = gWorld->fader->fadeFrames;

            gWorld->fader->fade_resume(1);
            gWorld->fader->fadeFrames = savedFrames;
        }
        else
        {
            if (gWorld->fader->fade_state() != PALETTE_FADE_NONE)
                return;
            gWorld->fader->fade_start(PALETTE_FADE_OUT, RGB_BLACK,
                                      UDIV((frames << 8) + ((s32)depth / 2), depth), 255, 0, NULL, NULL);
        }

        gWorld->fader->fadeLevel = frames;
        gWorld->fader->blend_rows(gWorld->fader->palettes, BG_PALETTE(0),
                                  UDIV(gWorld->fader->fadeLevel << 5, gWorld->fader->fadeFrames),
                                  gWorld->fader->fadeBgMask, gWorld->fader->fadeColour, 0);
        gSys.bgPalDirty |= gWorld->fader->fadeBgMask;
        gWorld->fader->fade_hold();
        gWorld->dimmed = 1;
    }
}

/* Lets the background get bright again after bros_dim_background. */
void bros_undim_background(void)
{
    if (gWorld->dimmed)
    {
        gWorld->fader->fade_resume(1);
        gWorld->dimmed = 0;
    }
}

/* Shows which button a bro has to press: a mark at the bro (A or B) and, at (dx, dy) from him, the picture of
 * the button. kind is the key mask, both buttons for one after the other, or a BUTTON_... constant; way is an
 * enum ButtonWay. */
void hero_show_button(struct Actor *body, s32 kind, s32 dx, s32 dy, s32 way)
{
    struct Sprite *button;
    struct Sprite *glow;
    s32 side;
    s32 picture;
    s32 direction;

    glow = gWorld->buttonGlows[body->part->id + 2];

    if ((kind & BUTTON_IF_LEARNT) == BUTTON_IF_LEARNT)
    {
        if (gWorld->advance == ADVANCE_KNOWN)
        {
            kind &= ~BUTTON_IF_LEARNT;
        }
        else
        {
            kind = BUTTON_NOTHING;
            if (gWorld->advance == ADVANCE_HINT)
                kind++;
        }
    }

    side = -1;

    if (kind != BUTTON_ONLY_HINT)
    {
        if (kind == A_BUTTON)
            side = 0;
        else if (kind == B_BUTTON)
            side = 1;

        if (side != -1)
        {
            if (glow == NULL)
            {
                glow = sprite_create(SPRITE_BUTTON_GLOW, side, 0, 1);
                sprite_show(glow);

                glow->prio0 = body->sprite->prio0;
                glow->prio1 = body->sprite->prio1;
                glow->prio2 = body->sprite->prio2;
                glow->prio3 = body->sprite->prio3;
                glow->depth = body->sprite->depth + 255;
            }
            else if (glow->anim != side)
            {
                sprite_set_anim(glow, side, -1, NULL, 0);
                sprite_show(glow);
            }
        }
    }

    if (kind != BUTTON_NOTHING)
    {
        glow->x = body->sprite->x;
        glow->y = body->sprite->y;
        gWorld->buttonGlows[body->part->id + 2] = glow;
    }

    if (!gWorld->showButtons)
        return;

    button = gWorld->buttons[body->part->id + 2];

    if ((kind & BUTTON_IF_LEARNT) == BUTTON_IF_LEARNT)
    {
        if (gWorld->advance == ADVANCE_KNOWN)
        {
            kind &= ~BUTTON_IF_LEARNT;
        }
        else
        {
            if (gWorld->advance != ADVANCE_HINT)
                return;
            kind = BUTTON_ONLY_HINT;
        }
    }

    if (kind == BUTTON_ONLY_HINT)
    {
        s32 angle = atan2_angle(dx, dy);

        direction = ((angle / 16 + 5) / 2) & 7;

        if (button == NULL)
        {
            button = sprite_create(SPRITE_BUTTON_HINT, direction, 0, 1);
            sprite_show(button);
            button->depth = 0;
        }
        else if ((button->spriteId | ((button->bank + 1) << 12)) != SPRITE_BUTTON_HINT)
        {
            sprite_release_palettes(button);
            button->ownsTiles = 0;
            button->ownsTileMap = 0;
            sprite_change(button, 0, SPRITE_BUTTON_HINT, 1, kind, kind, kind, kind);
            button->ownsTiles = 1;
            button->ownsTileMap = 1;
            sprite_set_anim(button, 0, kind, NULL, 0);
            sprite_list_remove(button);

            sprite_set_anim(button, direction, kind, NULL, 0);
            sprite_show(button);
        }
        else if (button->anim != direction)
        {
            sprite_set_anim(button, direction, kind, NULL, 0);
            sprite_show(button);
        }
    }
    else
    {
        picture = 0;

        switch (kind)
        {
        case A_BUTTON:
            picture = BUTTON_PICTURE_TAP_A;
            break;
        case B_BUTTON:
            picture = BUTTON_PICTURE_TAP_B;
            break;
        case A_BUTTON | B_BUTTON:
            picture = BUTTON_PICTURE_A_AND_B - way * 2;
            break;
        case 0:
            picture = BUTTON_PICTURE_NONE;
            break;
        case DPAD_UP:
            picture = BUTTON_PICTURE_UP;
            break;
        case DPAD_RIGHT:
            picture = BUTTON_PICTURE_RIGHT;
            break;
        case DPAD_DOWN:
            picture = BUTTON_PICTURE_DOWN;
            break;
        case DPAD_LEFT:
            picture = BUTTON_PICTURE_LEFT;
            break;
        case DPAD_UP | DPAD_RIGHT:
            picture = BUTTON_PICTURE_UP_RIGHT;
            break;
        case DPAD_UP | DPAD_DOWN:
            picture = BUTTON_PICTURE_UP_DOWN;
            break;
        case DPAD_UP | DPAD_LEFT:
            picture = BUTTON_PICTURE_UP_LEFT;
            break;
        case DPAD_DOWN | DPAD_RIGHT:
            picture = BUTTON_PICTURE_DOWN_RIGHT;
            break;
        case DPAD_LEFT | DPAD_RIGHT:
            picture = BUTTON_PICTURE_LEFT_RIGHT;
            break;
        case DPAD_DOWN | DPAD_LEFT:
            picture = BUTTON_PICTURE_DOWN_LEFT;
            break;
        case DPAD_ANY & ~DPAD_LEFT:
            picture = BUTTON_PICTURE_NOT_LEFT;
            break;
        case DPAD_ANY & ~DPAD_DOWN:
            picture = BUTTON_PICTURE_NOT_DOWN;
            break;
        case DPAD_ANY & ~DPAD_RIGHT:
            picture = BUTTON_PICTURE_NOT_RIGHT;
            break;
        case DPAD_ANY & ~DPAD_UP:
            picture = BUTTON_PICTURE_NOT_UP;
            break;
        case DPAD_ANY:
            picture = BUTTON_PICTURE_ALL_WAYS;
            break;
        }

        picture += way * 2;

        if (button == NULL)
        {
            button = sprite_create(SPRITE_BUTTONS, picture, 0, 1);
            sprite_show(button);
            button->depth = 0;
        }
        else if (button->anim != picture)
        {
            sprite_set_anim(button, picture, -1, NULL, 0);
            sprite_show(button);
        }
    }

    button->x = body->sprite->x + dx;
    button->y = body->sprite->y + dy;
    gWorld->buttons[body->part->id + 2] = button;
}

/* Takes away what hero_show_button shows. */
void hero_hide_button(struct Actor *obj)
{
    struct Sprite *part;

    part = gWorld->buttonGlows[obj->part->id + 2];
    if (part != NULL)
    {
        hidden_sprite_release(part);
        gWorld->buttonGlows[obj->part->id + 2] = NULL;
    }

    part = gWorld->buttons[obj->part->id + 2];
    if (part != NULL)
    {
        hidden_sprite_release(part);
        gWorld->buttons[obj->part->id + 2] = NULL;
    }
}

/* Shows a word like the ones for a well timed press at (x, y) from the actor, in the game's language, and
 * plays its sound. WORD_GREAT also marks the attack as perfect, and with the advanced
 * form of a move the bro knows that form from now on. */
void battle_word_show(u32 word, struct Actor *body, s32 x, s32 y)
{
    struct Sprite *part;
    s32 z;
    s32 halfWidth;

    part = gWorld->sprites[body->part->slot];
    if (word == WORD_MISS && !part->hidden)
        return;

    u8 pictures[8] = { 0, 0, 1, 2, 4, 5, 3, 6 };
    u16 sounds[8] = { 143, 143, 144, 143, 143, 143, 50, 341 };
    u8 halfWidths[8] = { 20, 20, 24, 16, 24, 26, 20, 26 };
    u16 sprites[5][8] = { { 8324, 8324, 8324, 8324, 8325, 8326, 8324, 8328 },
                          { 8351, 8351, 8351, 8351, 8352, 8353, 8351, 8354 },
                          { 8347, 8347, 8347, 8347, 8348, 8349, 8347, 8350 },
                          { 8343, 8343, 8343, 8343, 8344, 8345, 8343, 8346 },
                          { 8355, 8355, 8355, 8355, 8356, 8357, 8355, 8358 } };

    z = TO_PIXELS(body->posZ) - y + 64;
    x += TO_PIXELS(body->posX);
    y = TO_PIXELS(body->posY) + 64;

    halfWidth = halfWidths[word];
    gWorld->battleMap->world_to_screen(&x, &y, &z, 0);
    if (x < halfWidth)
        x = halfWidth;
    else if (240 - halfWidth < x)
        x = 240 - halfWidth;

    if (y < 28)
        y = 28;

    if ((part->spriteId | ((part->bank + 1) << 12)) != sprites[UMOD(gSys.lang, 5)][word])
    {
        u16 key = sprites[gSys.lang][word];

        hidden_sprite_set_id(part, key);
    }

    sprite_set_anim(part, pictures[word], -1, NULL, 0);
    sprite_show(part);
    part->x = x;
    part->y = y;
    part->depth = z;
    part->endMode = ANIM_HOLD_LAST;

    play_sound(sounds[word], -1);
    if (word == WORD_GREAT)
    {
        gWorld->perfect = 1;

        if (gWorld->advance == ADVANCE_RUNNING)
        {
            switch (gWorld->brosMove)
            {
            case BROS_SPLASH:
                gParty->bros[0].advancedJump |= 1;
                gParty->bros[0].hintJump &= ~1;
                break;
            case BROS_SWING:
                gParty->bros[0].advancedJump |= 2;
                gParty->bros[0].hintJump &= ~2;
                break;
            case BROS_CHOPPER:
                gParty->bros[0].advancedHammer |= 1;
                gParty->bros[0].hintHammer &= ~1;
                break;
            case BROS_FIRE:
                gParty->bros[0].advancedHand |= 1;
                gParty->bros[0].hintHand &= ~1;
                break;
            case BROS_BOUNCE:
                gParty->bros[1].advancedJump |= 1;
                gParty->bros[1].hintJump &= ~1;
                break;
            case BROS_KNOCKBACK:
                gParty->bros[1].advancedHammer |= 1;
                gParty->bros[1].hintHammer &= ~1;
                break;
            case BROS_CYCLONE:
                gParty->bros[1].advancedHammer |= 2;
                gParty->bros[1].hintHammer &= ~2;
                break;
            case BROS_THUNDER:
                gParty->bros[1].advancedHand |= 1;
                gParty->bros[1].hintHand &= ~1;
                break;
            }
        }
    }
}

/* Counts how often the bros move that just ended was done perfectly. Returns the number of the hint for
 * its advanced form when it is time for it, else 0. */
u16 bros_move_count_perfect(void)
{
    s32 count;

    if (!gWorld->perfect)
        return 0;

    u8 counterIds[8] = { 12, 15, 13, 14, 16, 17, 19, 18 };
    u8 thresholds[8] = { 20, 10, 32, 28, 8, 43, 21, 18 };
    u8 indices[8] = { 1, 1, 1, 1, 1, 1, 2, 1 };
    count = 0;

    if (gWorld->active->id == PART_ID_MARIO)
    {
        switch (gWorld->lastPick[LIST_BROS][PARTY_MARIO])
        {
        case MARIO_SPLASH_BROS:
            count = var_count_up(counterIds[BROS_SPLASH] + VAR16_FIRST);
            break;
        case MARIO_SWING_BROS:
            count = var_count_up(counterIds[BROS_SWING] + VAR16_FIRST);
            break;
        case MARIO_CHOPPER_BROS:
            count = var_count_up(counterIds[BROS_CHOPPER] + VAR16_FIRST);
            break;
        case MARIO_FIRE_BROS:
            count = var_count_up(counterIds[BROS_FIRE] + VAR16_FIRST);
            break;
        }
    }
    else
    {
        switch (gWorld->lastPick[LIST_BROS][PARTY_LUIGI])
        {
        case LUIGI_BOUNCE_BROS:
            count = var_count_up(counterIds[BROS_BOUNCE] + VAR16_FIRST);
            break;
        case LUIGI_KNOCKBACK_BROS:
            count = var_count_up(counterIds[BROS_KNOCKBACK] + VAR16_FIRST);
            break;
        case LUIGI_CYCLONE_BROS:
            count = var_count_up(counterIds[BROS_CYCLONE] + VAR16_FIRST);
            break;
        case LUIGI_THUNDER_BROS:
            count = var_count_up(counterIds[BROS_THUNDER] + VAR16_FIRST);
            break;
        }
    }

    if (!test_flag(gGameVars->roomFlags, NULL, FLAG_ADVANCED_HINTS))
        return 0;

    if (gWorld->active->id == PART_ID_MARIO)
    {
        switch (gWorld->lastPick[LIST_BROS][PARTY_MARIO])
        {
        case MARIO_SPLASH_BROS:

            if (indices[BROS_SPLASH] != 0 && (gParty->bros[PARTY_MARIO].hintJump & 1) == 0 &&
                (gParty->bros[PARTY_MARIO].advancedJump & 1) == 0 && thresholds[BROS_SPLASH] <= count)
            {
                gParty->bros[PARTY_MARIO].hintJump |= 1;
                return indices[BROS_SPLASH];
            }

            break;
        case MARIO_SWING_BROS:

            if (indices[BROS_SWING] != 0 && !(gParty->bros[PARTY_MARIO].hintJump & 2) &&
                !(gParty->bros[PARTY_MARIO].advancedJump & 2) && thresholds[BROS_SWING] <= count)
            {
                gParty->bros[PARTY_MARIO].hintJump |= 2;
                return indices[BROS_SWING];
            }

            break;
        case MARIO_CHOPPER_BROS:

            if (indices[BROS_CHOPPER] != 0 && (gParty->bros[PARTY_MARIO].hintHammer & 1) == 0 &&
                !flags_test(gParty->bros[PARTY_MARIO].advancedHammer, 1) && thresholds[BROS_CHOPPER] <= count)
            {
                gParty->bros[PARTY_MARIO].hintHammer |= 1;
                return indices[BROS_CHOPPER];
            }

            break;
        case MARIO_FIRE_BROS:

            if (indices[BROS_FIRE] != 0 && (gParty->bros[PARTY_MARIO].hintHand & 1) == 0 &&
                !flags_test(gParty->bros[PARTY_MARIO].advancedHand, 1) && thresholds[BROS_FIRE] <= count)
            {
                gParty->bros[PARTY_MARIO].hintHand |= 1;
                return indices[BROS_FIRE];
            }

            break;
        }
    }
    else
    {
        switch (gWorld->lastPick[LIST_BROS][PARTY_LUIGI])
        {
        case LUIGI_BOUNCE_BROS:

            if (indices[BROS_BOUNCE] != 0 && (gParty->bros[PARTY_LUIGI].hintJump & 1) == 0 &&
                (gParty->bros[PARTY_LUIGI].advancedJump & 1) == 0 && thresholds[BROS_BOUNCE] <= count)
            {
                gParty->bros[PARTY_LUIGI].hintJump |= 1;
                return indices[BROS_BOUNCE];
            }

            break;
        case LUIGI_KNOCKBACK_BROS:

            if (indices[BROS_KNOCKBACK] != 0 && (gParty->bros[PARTY_LUIGI].hintHammer & 1) == 0 &&
                !flags_test(gParty->bros[PARTY_LUIGI].advancedHammer, 1) &&
                thresholds[BROS_KNOCKBACK] <= count)
            {
                gParty->bros[PARTY_LUIGI].hintHammer |= 1;
                return indices[BROS_KNOCKBACK];
            }

            break;
        case LUIGI_CYCLONE_BROS:

            if (indices[BROS_CYCLONE] != 0 && !(gParty->bros[PARTY_LUIGI].hintHammer & 2) &&
                !flags_test(gParty->bros[PARTY_LUIGI].advancedHammer, 2) && thresholds[BROS_CYCLONE] <= count)
            {
                gParty->bros[PARTY_LUIGI].hintHammer |= 2;
                return indices[BROS_CYCLONE];
            }

            break;
        case LUIGI_THUNDER_BROS:

            if (indices[BROS_THUNDER] != 0 && (gParty->bros[PARTY_LUIGI].hintHand & 1) == 0 &&
                !flags_test(gParty->bros[PARTY_LUIGI].advancedHand, 1) && thresholds[BROS_THUNDER] <= count)
            {
                gParty->bros[PARTY_LUIGI].hintHand |= 1;
                return indices[BROS_THUNDER];
            }

            break;
        }
    }

    return 0;
}

/* Damages victim (or, when it has no sprite, the body of its part). Returns -1 when that defeats it, else
 * 0. */
s32 enemy_take_damage(void *attacker, struct Actor *victim, u32 damage)
{
    struct ActorPart *owner;
    struct Actor *body;

    body = victim;
    owner = victim->part;
    if (owner == NULL)
        return 0;

    if (victim->sprite == NULL)
        body = &owner->body;
    hit_apply(attacker, body, damage, 0, TO_PIXELS(body->posX) + body->ofsX,
              TO_PIXELS(body->posZ) + body->ofsZ, 0);
    body->hitEffect = HIT_EFFECT_DEFAULT;

    if (owner->staysUp)
        return 0;
    if (owner->hp != 0)
        return 0;

    enemy_defeat(&owner->body);
    return -1;
}
