/* The battle's sprites from frame to frame: battlers and actors in their slots, palette animations, and what
 * is drawn for actors that show their sprite several times. */

#include "global.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_sprites.h"
#include "battle/status.h"
#include "gba/oam.h"
#include "gfx/archive.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "script/battle_threads.h"
#include "script/script_vars.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_work.h"
#include "struct/game_vars.h"
#include "struct/hero_sprite.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"

/* How an enemy that is down shakes: x, y and the last frame for this offset; -1 as the frame ends the
 * table */
extern const s16 gDownShakeSteps[];

/* Moves the sprites of the battle to where their actors are, once a frame: the parts of an enemy follow
 * its main part, attached actors their owner, and while a bro carries the other one both stay together.
 * An enemy that is down shakes (gDownShakeSteps). */
void battle_update_sprites(void)
{
    s32 i;
    struct Actor *node;

    gWorld->mode.pressOpen &= ~gWorld->mode.pressDone;
    gWorld->mode.pressDone = 0;

    for (i = 0; i < 8; i++)
    {
        u32 bit = 1 << i;

        if (gWorld->fader->slots[i].kind.state == 0)
            gWorld->paletteAnims &= ~bit;
        else
            gWorld->paletteAnims |= bit;
    }

    for (i = 0; i < 8; i++)
    {
        struct Sprite *sprite = gWorld->sprites[i];

        if (!sprite->flags.hidden)
        {
            if (sprite->flags.animDone)
                sprite_release_palettes(sprite);
        }
    }

    for (i = 0; i < 8; i++)
    {
        struct ActorPart *grp = gWorld->slots[i];
        struct ActorPart *ring = grp->link;

        if (ring != NULL && grp->template != NULL && (grp->template->status & IS_MAIN_PART))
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
            if (child->flags.attached)
            {
                child->posX += dx;
                child->posY += dy;
                child->posZ += dz;
            }
        }
    }

    if (gWorld->brosFlags.carrying)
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
            if (SPRITE_ID(spr) == SPRITE_LUIGI_ON_BACK_DOWN)
            {
                followHero->body.drawDepth = leadHero->body.drawDepth + 1;
            }
            else if (SPRITE_ID(spr) == SPRITE_LUIGI_ON_BACK_TRIPPED)
            {
                if (spr->anim == TRIPPED_SLIP && spr->frame <= 9)
                    followHero->body.drawDepth = leadHero->body.drawDepth + 1;
                else
                    dst->drawDepth = src->drawDepth - 1;
            }
            else if (SPRITE_ID(spr) == SPRITE_LUIGI_ON_BACK_FLEE)
            {
                if (spr->anim == FLEE_LOOK_BACK)
                    followHero->body.drawDepth = leadHero->body.drawDepth + 1;
                else
                    followHero->body.drawDepth = leadHero->body.drawDepth - 1;
            }
            else if (SPRITE_ID(spr) != SPRITE_LUIGI_ON_BACK_HAMMER)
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
            if (SPRITE_ID(spr) == SPRITE_MARIO_ON_BACK_DOWN)
            {
                leadHero->body.drawDepth = followHero->body.drawDepth + 1;
            }
            else if (SPRITE_ID(spr) == SPRITE_MARIO_ON_BACK_TRIPPED)
            {
                if (spr->anim == TRIPPED_SLIP && spr->frame <= 9)
                    leadHero->body.drawDepth = followHero->body.drawDepth + 1;
                else
                    dst->drawDepth = src->drawDepth - 1;
            }
            else if (SPRITE_ID(spr) == SPRITE_MARIO_ON_BACK_FLEE)
            {
                if (spr->anim == FLEE_LOOK_BACK)
                    leadHero->body.drawDepth = followHero->body.drawDepth + 1;
                else
                    leadHero->body.drawDepth = followHero->body.drawDepth - 1;
            }
            else if (SPRITE_ID(spr) != SPRITE_MARIO_ON_BACK_HAMMER)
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
        SPRITE_FLIP(dst->sprite)->x = SPRITE_FLIP(src->sprite)->x;
        SPRITE_FLIP(dst->sprite)->y = SPRITE_FLIP(src->sprite)->y;

        dst->sprite->flags.mode = src->sprite->flags.mode;
        dst->sprite->flags.hold = src->sprite->flags.hold;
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
        if (spr == NULL || spr->flags.hidden)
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
            battle_map_place_actor_sprite(gWorld->battleMap, node);
            continue;
        }

        if (owner->setup->spriteId == 0)
            continue;

        battle_map_place_actor_sprite(gWorld->battleMap, node);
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
                if (child->flags.attached)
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
                        if (child->flags.attached)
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
    u32 palBase = (u32)OBJ_PALETTE(0);
    u32 level;
    s32 i;
    struct Sprite *obj;
    u32 bit;
    u16 *pal;
    struct ActorPart *hero;

    GET_BEST_HAMMERS(level)
    if (level == 0)
        return;

    for (i = 0; i < 2; i++)
    {
        obj = gWorld->hammerSprites[i];
        if (obj == NULL || obj->loadFlags.palReady != 0)
            continue;

        gWorld->hammerSprites[i] = NULL;
        bit = 0;
        while (((obj->palMask >> bit) & 1) == 0)
            bit++;

        pal = (u16 *)((bit << 5) + palBase);
        hero = gWorld->slots[SLOT_MARIO];
        if (hero->body.sprite != obj)
        {
            hero = gWorld->slots[SLOT_LUIGI];
            if (hero->status & STATUS_POISON)
            {
                MEM_COPY(battle_picture_palette(25), pal, PALETTE_SIZE);
            }
            else if (hero->status & STATUS_POISON_SHORT)
            {
                MEM_COPY(battle_picture_palette(23), pal, PALETTE_SIZE);
            }
        }
        else if (hero->status & STATUS_POISON)
        {
            MEM_COPY(battle_picture_palette(21), pal, PALETTE_SIZE);
        }
        else if (hero->status & STATUS_POISON_SHORT)
        {
            MEM_COPY(battle_picture_palette(19), pal, PALETTE_SIZE);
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

/* The numbers of the fixed actors for scripts */
#define FIXED_ACTOR_FIRST 8
#define FIXED_ACTOR_LAST  15

/* fixed_actor_init's height for an actor that stands on the ground */
#define ACTOR_HEIGHT_NONE 0xFFFFFF00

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
            if (timer >= 0 || !sprite->flags.animDone)
            {
                sprite->x = 120;
                sprite->y = 80;

                if (sprite->flags.hidden)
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

/* GEAR_EFFECT_MUSHROOM_LUCK: raises the stache of a hero by 0.2, 0.2, 0.3 and 0.4 for each of the four
 * kinds of Mushrooms carried, at most 999. */
static inline void part_add_bonus(struct ActorPart *h)
{
    if (h != NULL && h->gearEffect[WORN_PANTS] == GEAR_EFFECT_MUSHROOM_LUCK)
    {
        s32 acc =
            ((gParty->items[ITEM_MUSHROOM] != ITEM_NEVER_HAD) ? gParty->items[ITEM_MUSHROOM] * FIXED(0.2)
                                                              : 0) +
            ((gParty->items[ITEM_SUPER_MUSHROOM] != ITEM_NEVER_HAD)
                 ? gParty->items[ITEM_SUPER_MUSHROOM] * FIXED(0.2)
                 : 0) +
            ((gParty->items[ITEM_ULTRA_MUSHROOM] != ITEM_NEVER_HAD)
                 ? gParty->items[ITEM_ULTRA_MUSHROOM] * FIXED(0.3)
                 : 0);
        s32 val;
        u32 base = gParty->bros[~h->id].stache;

        if (gParty->items[ITEM_MAX_MUSHROOM] != ITEM_NEVER_HAD)
            val = acc + gParty->items[ITEM_MAX_MUSHROOM] * FIXED(0.4);
        else
            val = acc;

        h->stache = base + val / 256;
        if ((s16)(u16)h->stache > STAT_MAX)
            h->stache = STAT_MAX;
    }
}

/* Puts a battler in a slot at (x, y, z) in pixels: an enemy id, or -1 and -2 for the bros. flipX is the
 * direction it looks in. keep set: the HP, BP and states of the one who was there stay. */
struct ActorPart *place_part_in_slot(u32 slot, s32 id, s32 x, s32 y, s32 z, s32 flipX, s32 keep)
{
    struct ActorPart *part;
    struct BroStats *stats;
    const struct PartTemplate *template;
    struct PartSetup *heroSetup;
    struct PartSetup *setup;
    s16 sum;
    s32 i;
    u16 setupH;
    struct SpritePriorities prio;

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
    part->attackFlags.flip = flipX;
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
            part->body.mode.side = SIDE_HERO;
            hidden_sprite_set_id(sprite, heroSetup->spriteId);
            sprite_set_anim(sprite, 0, -1, NULL, 0);
            sprite_set_anim(sprite, 0, rand_below(sprite->frameCount, mt19937_next()), NULL, 0);

            prio = sprite->priority;
            prio.prio0 = 2;
            prio.prio1 = 2;
            prio.prio2 = 2;
            sprite->priority = prio;
        }
        else
        {
            part->body.mode.side = SIDE_OUT;

            prio = sprite->priority;
            prio.prio0 = 0;
            prio.prio1 = 0;
            prio.prio2 = 0;
            sprite->priority = prio;
            sprite->depth = 0;
        }

        sprite_set_flip_x(sprite, part->attackFlags.flip);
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
        part->body.showFlags.shadow = 1;
        part->setup = heroSetup;
        part->turnScript = 0;
        part->body.sprite = sprite;

        part->gearEffect[WORN_BADGE] = stats->gearStat[WORN_BADGE_EFFECT] + 1;
        part->gearEffect[WORN_PANTS] = stats->gearStat[WORN_PANTS_EFFECT] + 1;
        part->gearEffect[WORN_ACCESSORY] = stats->gearStat[WORN_ACCESSORY_EFFECT] + 1;
        part_add_bonus(part);
        if (part->gearEffect[WORN_ACCESSORY] == GEAR_EFFECT_DOUBLE_DAMAGE)
            gWorld->flags.doubleDamage = 1;
    }
    else
    {
        part->body.next = gWorld->layers;
        gWorld->layers = &part->body;

        template = &gPartTemplates[id];
        setup = template->setup;
        part->body.mode.side = SIDE_ENEMY;
        part->body.drawDepth = setup->drawDepth;
        part->level = template->level;
        part->hp = template->hp;
        part->maxHp = template->hp;
        part->speed = template->speed;
        part->hp = template->hp;
        part->maxHp = template->hp;
        part->speed = template->speed;
        part->def = template->def;

        sum = 0;
        for (i = part->level - 1; i >= 0; i--)
            sum += gLevelExpTable[0][i].inc[4] + gLevelExpTable[1][i].inc[4];

        part->stache = sum / 2;

        if (setup->shadow != 0)
            part->body.showFlags.shadow = setup->shadow - 1;
        else
            part->body.flags.noShadow = 1;

        part->setup = setup;
        part->turnScript = template->turnScript;
        part->template = gWorkBuf->templates + slot;
        *(gWorkBuf->templates + slot) = gPartTemplates[id];

        setupH = part->setup->spriteId;
        if (setupH != 0)
        {
            struct Sprite *sprite;

            sprite = gWorld->savedPart.sprite;
            hidden_sprite_set_id(sprite, setupH);
            sprite_set_anim(sprite, 0, -1, NULL, 0);
            sprite_set_anim(sprite, 0, rand_below(sprite->frameCount, mt19937_next()), NULL, 0);

            prio = sprite->priority;
            prio.prio0 = 2;
            prio.prio1 = 2;
            prio.prio2 = 2;
            sprite->priority = prio;

            sprite_set_flip_x(sprite, part->attackFlags.flip);
            sprite->scaleY = FIXED(1);
            sprite->scaleX = FIXED(1);
            part->body.sprite = sprite;
        }

        if (gWorld->mode.phase != BATTLE_PHASE_SETUP && template->init != NULL)
        {
            template->init(part);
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
        part->attackFlags.hadTurn = gWorld->savedPart.attackFlags.hadTurn;
        part->bp = gWorld->savedPart.bp;
        part->turns.dropState = gWorld->savedPart.turns.dropState;
        status_copy(&gWorld->savedPart, part);
    }

    if (part->body.mode.side == SIDE_HERO)
        gWorld->heroesLeft++;
    else if (part->body.mode.side == SIDE_ENEMY)
        gWorld->enemiesLeft++;

    battle_script_set_enemies_left(gWorld->cur, gWorld->enemiesLeft);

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

        if (part->body.mode.side == SIDE_HERO)
            gWorld->heroesLeft--;
        else if (part->body.mode.side == SIDE_ENEMY)
            gWorld->enemiesLeft--;

        for (child = &part->body; child != NULL; child = child->child)
            contact_list_remove(child);

        battle_script_set_enemies_left(gWorld->cur, gWorld->enemiesLeft);
        part->body.mode.side = SIDE_OUT;
        part->body.mode.hold = 0;

        if (part->gearEffect[WORN_ACCESSORY] == GEAR_EFFECT_DOUBLE_DAMAGE)
            gWorld->flags.doubleDamage = 0;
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

    if (id >= 0 && old->template != NULL && countBeaten != 0)
    {
        gWorld->expGain += old->template->exp;
        gWorld->coinGain += old->template->coins;
    }

    place = &gBattleLayouts[gWorld->pickedBattle->layout][slot];
    return place_part_in_slot(slot, id, place->x, place->y, place->z, place->flipX, 0);
}

/* Task: starts the palette animation of a sprite as soon as its palette is loaded, unless the palette has
 * one already. */
void sprite_palette_anim_start(struct TaskNode *task)
{
    struct Sprite *sprite;
    u32 anim;
    s32 palIndex;
    s32 i;
    s32 freeSlot;

    sprite = task->obj;
    if (sprite->flags.hidden)
    {
        task->fn = NULL;
        return;
    }

    if (sprite->loadFlags.palReady)
        return;
    if (gWorld->mode.phase <= BATTLE_PHASE_OPENING)
        return;

    if (sprite->palMask == 0)
    {
        task->fn = NULL;
        return;
    }

    anim = palette_anim_find(gWorld->fader, SPRITE_ID(sprite));
    palIndex = 0;
    while (BIT_IS_CLEAR(sprite->palMask, palIndex))
        palIndex++;

    for (i = 0; i <= 7; i++)
    {
        if (!BIT_IS_CLEAR(gWorld->paletteAnims, i) && gWorld->fader->slots[i].rows.row == palIndex &&
            gWorld->fader->slots[i].kind.state != 0)
        {
            task->fn = NULL;
            return;
        }
    }

    freeSlot = 0;
    while ((gWorld->paletteAnims >> freeSlot) & 1)
        freeSlot++;

    gWorld->paletteAnims |= 1 << freeSlot;
    palette_anim_start(gWorld->fader, freeSlot, anim, palIndex + 16, ALL_PALETTES, ALL_PALETTES);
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
    if (sprite->flags.hidden)
    {
        task->fn = NULL;
        return;
    }

    if (sprite->loadFlags.palReady)
        return;
    if (gWorld->mode.phase <= BATTLE_PHASE_OPENING)
        return;

    if (sprite->palMask == 0)
    {
        task->fn = NULL;
        return;
    }

    key = (u32)task->data; /* which animation, as palette_anim_find returns it */
    palIndex = 0;
    while (BIT_IS_CLEAR(sprite->palMask, palIndex))
        palIndex++;

    for (i = 0; i <= 7; i++)
    {
        if (!BIT_IS_CLEAR(gWorld->paletteAnims, i) && gWorld->fader->slots[i].rows.row == palIndex &&
            gWorld->fader->slots[i].kind.state != 0)
        {
            palette_anim_stop(gWorld->fader, i, 0);
            palette_anim_start(gWorld->fader, i, key, palIndex + 16, ALL_PALETTES, ALL_PALETTES);
            task->fn = NULL;
            return;
        }
    }

    freeSlot = 0;
    while ((gWorld->paletteAnims >> freeSlot) & 1)
        freeSlot++;

    gWorld->paletteAnims |= 1 << freeSlot;
    palette_anim_start(gWorld->fader, freeSlot, key, palIndex + 16, ALL_PALETTES, ALL_PALETTES);
    task->fn = NULL;
}

/* Stops the animations of the palettes a sprite uses. restore set: the palettes get their old colours
 * back. */
void sprite_palette_anim_stop(struct Sprite *sprite, s32 restore)
{
    u32 mask = sprite->palMask;
    u32 bitIndex = 0;

    while (mask != 0)
    {
        if (mask & 1)
        {
            s32 slot;

            for (slot = 0; slot <= 7; slot++)
            {
                if (gWorld->fader->slots[slot].rows.row == bitIndex &&
                    gWorld->fader->slots[slot].kind.state != 0)
                {
                    palette_anim_stop(gWorld->fader, slot, restore);
                    break;
                }
            }
        }

        mask >>= 1;
        bitIndex++;
    }
}

/* Shows a hidden sprite again: it goes back on the active list, gets palettes and starts its palette
 * animation, unless another sprite with these palettes has just done that. The sprites with the bros'
 * hammers are kept for hammer_sprites_set_colour. Those of palette bank 6 that use no palette of their
 * own take palettes 11 to 14. */
void sprite_show(struct Sprite *sprite)
{
    if (sprite == NULL)
        return;
    if (!sprite->flags.hidden)
        return;

    sprite_list_push(sprite);
    if ((sprite->paletteId != 0 || sprite->banks.paletteBank != 6))
    {
        u16 oldMask = sprite->palMask;
        u32 slotBits = sprite->loadFlags.palReady;
        u16 code;
        u16 found;
        struct Sprite *other;
        struct TaskNode *task;
        void (*taskFn)(struct TaskNode *);

        sprite_turn_on(sprite);
        if (slotBits != 0)
            sprite->loadFlags.palReady = slotBits;

        if (oldMask != sprite->palMask)
        {
            gWorld->usedPalettes |= sprite->palMask;
        }

        code = sprite->paletteId;
        if ((code | ((sprite->banks.bank + 1) << 12)) == SPRITE_MARIO ||
            (code | ((sprite->banks.bank + 1) << 12)) == SPRITE_MARIO + 1)
        {
            if (gWorld->hammerSprites[0] == NULL)
                gWorld->hammerSprites[0] = sprite;
            else if (gWorld->hammerSprites[0] != sprite)
                gWorld->hammerSprites[1] = sprite;
        }
        else
        {
            found = palette_anim_find(gWorld->fader, SPRITE_ID(sprite));
            if (found == NO_PALETTE_ANIM)
                return;

            for (other = gModelCtx->first; other != NULL; other = other->next)
            {
                if (!other->flags.hidden && other != sprite && other->palMask == sprite->palMask &&
                    other->loadFlags.palReady != 0)
                {
                    return;
                }
            }

            taskFn = sprite_palette_anim_start;

            task = gWorld->taskFree;
            gWorld->taskFree = task->next;
            task->next = gWorld->lateTasks;
            task->fn = taskFn;
            task->timer = 0;
            gWorld->lateTasks = task;
            task->obj = sprite;
        }
    }
    else
    {
        if (sprite->palettes == NULL)
            return;

        sprite->flags.hidden = 0;
        sprite->flags.mode = ANIM_LOOP;
        sprite->palMask = 1 << 11 | 1 << 12 | 1 << 13 | 1 << 14;
        sprite->loadFlags.palReady = 0;
    }
}

/* Hides a sprite and gives its palettes back, with their animation, when no other sprite uses them. */
void sprite_release_palettes(struct Sprite *rec)
{
    u16 mask;
    s32 firstSlot;
    struct Sprite *other;
    s32 i;

    if (rec == NULL)
        return;
    if (rec->flags.hidden)
        return;

    mask = rec->palMask;
    if (mask == 0)
        return;

    firstSlot = 0;
    while (BIT_IS_CLEAR(mask, 0))
    {
        mask >>= 1;
        firstSlot++;
    }

    if (rec->gfx.ownPalette)
    {
        for (other = gModelCtx->first; other != NULL; other = other->next)
        {
            if (!other->flags.hidden && other != rec && ((other->palMask >> firstSlot) & 1))
            {
                /* a palette of its own is in use by another sprite: hang */
                for (;;)
                {
                }
            }
        }

        for (i = firstSlot; mask != 0; mask >>= 1, i++)
        {
            if (!BIT_IS_CLEAR(mask, 0))
                gModelCtx->palSlots[i] |= OBJ_SLOT_FREE;
        }

        rec->palMask = 0;
    }

    if (rec->paletteId == 0 && rec->banks.paletteBank == 6)
    {
        rec->flags.hidden = 1;
        return;
    }

    for (i = 0; i <= 7; i++)
    {
        if (gWorld->fader->slots[i].rows.row == firstSlot && gWorld->fader->slots[i].kind.state != 0)
        {
            for (other = gModelCtx->first;; other = other->next)
            {
                if (other == NULL)
                {
                    palette_anim_stop(gWorld->fader, i, 0);
                    break;
                }

                if (!other->flags.hidden && other != rec && ((other->palMask >> firstSlot) & 1))
                    break;
            }
            break;
        }
    }

    sprite_turn_off(rec);
}

/* Takes an actor from the pool and puts it at (x, y, z) in pixels. It belongs to `parent`, if there is
 * one, and shows sprite spriteId, if that is not 0. flipX mirrors it. */
struct Actor *actor_spawn(struct ActorPart *parent, u16 spriteId, s32 x, s32 y, s32 z, u32 flipX, u32 extra)
{
    struct Sprite *sprite;
    struct Actor *actor;

    actor = gWorkBuf->objPool;
    while (actor->mode.side != SIDE_NONE)
        actor++;

    sprite = actor->sprite;
    MEM_FILL(0, actor, sizeof(struct Actor));
    actor->sprite = sprite;
    actor->part = parent;
    actor->next = gWorld->layers;
    gWorld->layers = actor;

    if (spriteId != 0)
    {
        sprite_release_palettes(sprite);
        sprite->loadFlags.ownsTiles = 0;
        sprite->loadFlags.ownsTileMap = 0;
        sprite_change(sprite, 0, spriteId, 1, -1, -1, -1, -1);
        sprite->loadFlags.ownsTiles = 1;
        sprite->loadFlags.ownsTileMap = 1;

        sprite_set_anim(sprite, 0, -1, NULL, 0);
        sprite_list_remove(sprite);
        sprite_set_anim(sprite, 0, -1, NULL, 0);
        sprite_show(sprite);

        sprite->priority.prio0 = 2;
        sprite->priority.prio1 = 2;
        sprite->priority.prio2 = 2;
        sprite->priority.prio3 = 2;
        sprite->oam.flipX = flipX & 1;
    }

    actor->mode.side = SIDE_ENEMY;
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
        actor->statusArg.value = parent->body.statusArg.value;
        actor->statusExtra = parent->body.statusExtra;
    }

    actor->statusArg.keep = 0;
    return actor;
}

/* Makes an actor that belongs to the same battler as src, at the place of `at` (NULL: of src). It takes
 * over the attack, the target and the variables of src. */
struct Actor *actor_spawn_child(struct Actor *src, u16 spriteId, struct Actor *at)
{
    struct Actor *child;

    if (at == NULL)
        at = src;

    child = actor_spawn(src->part, spriteId, BASE_PX(at), src->sprite->oam.flipX, 1);
    child->child = src->child;
    src->child = child;
    child->mode.side = src->mode.side;
    pass_hit_flags(child, src);
    child->attack = src->attack;
    child->target = src->target;
    child->state = NULL;
    child->onEnd = NULL;
    child->motionSpeed = src->motionSpeed;
    pass_work(child, src);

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

    actor = WORK_SLOT_ACTOR(slot);
    if (actor->mode.side == SIDE_OUT)
        return NULL;

    sprite = actor->sprite;
    MEM_FILL(0, actor, sizeof(struct Actor));
    actor->sprite = sprite;
    actor->next = gWorld->layers;
    gWorld->layers = actor;
    actor->mode.side = SIDE_OUT;
    actor->baseSpeed = FIXED(1);
    sprite->animSpeed = ANIM_SPEED(1);

    sprite->priority.prio0 = 2;
    sprite->priority.prio1 = 2;
    sprite->priority.prio2 = 2;
    sprite->priority.prio3 = 2;

    if (height != ACTOR_HEIGHT_NONE)
        actor->ofsZ = height;
    return actor;
}

/* Gives an actor back, with everything that is attached to it. onEnd is called first. */
void actor_release(struct Actor *actor)
{
    struct SpriteNode *node;
    struct Sprite *sprite;

    if (actor != NULL)
    {
        actor->mode.hold = 0;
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

                    if (child->flags.attached)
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
        sprite->oam.objMode = 0;
        sprite->oam.mosaic = 0;
        sprite->oam.colors256 = 0;
        sprite->oam.flipX = 0;
        sprite->oam.flipY = 0;
        sprite->flags.hold = 0;
        sprite->gfx.callAlways = 0;
        sprite->callback = 0;
        sprite->callbackArg = 0;

        sprite_release_palettes(sprite);
        sprite_list_remove(sprite);

        {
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
        }

        if ((u32)actor - (u32)gWorkBuf->objPool < sizeof(gWorkBuf->objPool))
            actor->mode.side = 0;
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
    u32 hidden;
    s32 x;
    s32 y;
    s32 z;
    union OamCursor oam;

    prev = NULL;
    oamLayer = gWorld->affine.affineNext;
    for (node = gWorld->nodeUsed; node != NULL; node = next)
    {
        next = node->next;
        sprite = node->sprite;
        if (sprite != NULL)
        {
            prev = node;
            oam.node = sprite->oamNodes;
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
            oam_nodes_copy_affine(oam.node, oamCount, oamLayer);
            oamLayer--;
        }
        else
        {
            oam_nodes_copy(oam.node, oamCount);
        }

        for (child = node->chain; child != NULL; child = child->next)
        {
            if (child->flags.hidden)
                continue;

            x = TO_PIXELS(child->x);
            y = TO_PIXELS(child->y);
            z = TO_PIXELS(child->z);
            battle_map_world_to_screen(gWorld->battleMap, &x, &y, &z, 0);
            oamAttr = child->flags.mode << 10;
            oam_rows_draw(&oam, oamCount, x, y, z << 14, oamAttr, child->flags.flip);

            if (!anyPlaced)
            {
                oam.node = gModelCtx->oamCur;
                anyPlaced = 1;
            }
        }

        if (anyPlaced)
            gModelCtx->oamCur = oam.node;
    }

    gWorld->affine.affineNext = oamLayer;
}

/* Draws the OBJs in BattleWork.oamRows (see oam_nodes_copy) at (x, y) and moves the cursor on. zBits is
 * their key without the priority. */
void oam_rows_draw(union OamCursor *cursor, u32 count, s32 x, s32 y, u32 zBits, u16 attr0, u32 flipX)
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
            union OamCursor oam = *cursor;

            coord = OAM_Y(*row++ + y);
            oam.attrs[0] = coord | *row++ | attr0;
            coord = OAM_X(*row++ + x);
            oam.attrs[1] = coord | *row++;
            oam.attrs[2] = *row;
            coord = *row++ & OAM_PRIORITY(3);
            oam.node->key = (coord << 20) | zBits;
            oam.attrs[3] = 0;
            cursor->node = cursor->node->next;
        }
    }
    else
    {
        while (count-- != 0)
        {
            u16 *attrs = cursor->attrs;
            union OamCursor oam;
            u32 affine;

            coord = OAM_Y(*row++ + y);
            affine = *row & OAM_AFFINE_ON;
            oam.attrs = attrs;

            if (affine)
            {
                oam.attrs[0] = coord | *row++ | attr0;
                coord = OAM_X(x - *row++);
                oam.attrs[1] = coord | *row++;
            }
            else
            {
                oam.attrs[0] = coord | *row++ | attr0;
                coord = OAM_X(x - *row++);
                oam.attrs[1] = coord | (*row++ ^ OAM_HFLIP);
            }

            attrs[2] = *row;
            coord = *row++ & OAM_PRIORITY(3);
            oam.node->key = (coord << 20) | zBits;
            oam.attrs[3] = 0;
            cursor->node = cursor->node->next;
        }
    }
}

/* Puts one piece of a shadow at (x, y) into the list `out` and goes on to the next one: a piece is five
 * numbers, y, the rest of attribute 0, x, the rest of attribute 1, attribute 2. */
#define SHADOW_PIECE_PUT(out, piece, x, y)   \
    {                                        \
        u16 place = OAM_Y((piece)[0] + (y)); \
                                             \
        (out)[0] = place | (piece)[1];       \
        place = OAM_X((piece)[2] + (x));     \
        (out)[1] = place | (piece)[3];       \
        (out)[2] = (piece)[4];               \
        (out) += 4;                          \
        (piece) += 5;                        \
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

    if (gWorld->mode.phase == BATTLE_PHASE_SETUP)
        return out;

    level = gWorld->affine.affineNext;
    for (obj = gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->sprite == NULL)
            continue;
        if (obj->sprite->flags.hidden)
            continue;
        if (obj->flags.noShadow)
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

                battle_map_world_to_screen(gWorld->battleMap, &screenX, &screenY, &screenZ, 0);
                if (screenX < -64 || screenY < -64 || screenX > SCREEN_WIDTH + 64 ||
                    screenY > SCREEN_HEIGHT + 64)
                {
                    continue;
                }

                src = gWorld->shadows[obj->showFlags.shadow];
                left = *src++;
                for (left--; left != -1; left--)
                {
                    SHADOW_PIECE_PUT(out, src, screenX, screenY);
                }
            }
            continue;
        }

        if (obj->baseZ < 0)
            continue;

        entryX = TO_PIXELS(obj->baseX) + obj->biasX;
        entryY = TO_PIXELS(obj->baseY);
        entryZ = 0;
        battle_map_world_to_screen(gWorld->battleMap, &entryX, &entryY, &entryZ, 0);
        if (entryX < -64 || entryY < -64 || entryX > SCREEN_WIDTH + 64 || entryY > SCREEN_HEIGHT + 64)
            continue;

        frame = gWorld->shadows[obj->showFlags.shadow];
        quadCount = *frame++;

        if (obj->baseZ == 0 || obj->flags.flatShadow)
        {
            for (quadCount--; quadCount != -1; quadCount--)
            {
                SHADOW_PIECE_PUT(out, frame, entryX, entryY);
            }
            continue;
        }

        scale = obj->baseZ / 128 + FIXED(1);
        if (scale > FIXED(2))
            scale = FIXED(2);

        affine = OAM_AFFINE(level);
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

                out[0] = ((entryY + offY) & 0xFF) | frame[1] | OAM_AFFINE_ON;
                out[1] = OAM_X(entryX + offX) | frame[3] | (level << 9);
                out[2] = frame[4];
                out += 4;
                frame += 5;
            }
        }

        level--;
    }

    gWorld->affine.affineNext = level;
    return out;
}
