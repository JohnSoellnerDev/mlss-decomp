/* The battle's sprites from frame to frame: battlers and actors in their slots, palette animations, and what
 * is drawn for actors that show their sprite several times. */

#include "global.h"
#include "struct/palette_fader.h"
#include "struct/battle_work.h"
#include "struct/frame_rec.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/part_template.h"
#include "struct/slot_entry.h"
#include "struct/sprite_node.h"
#include "struct/task.h"
#include "struct/actor_part.h"
#include "gfx/archive.h"
#include "system/ram_routines.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "text/text_window.h"
#include "battle/battle_display.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "script/part_cmds.h"
#include "system/agb_main.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/game_vars.h"
#include "menu/menu_objects.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/obj_list_head.h"
#include "actor/actor_inline.h"

/* How an enemy that is down shakes: x, y and the last frame for this offset; -1 as the frame ends the table */
extern const s16 gDownShakeSteps[];

/* Moves the sprites of the battle to where their actors are, once a frame: the parts of an enemy follow
 * its main part, attached actors their owner, and while a bro carries the other one both stay together.
 * An enemy that is down shakes (gDownShakeSteps). */
void battle_update_sprites(void)
{
    s32 i;
    struct Actor *node;

    gWorld->mode.bits.pressOpen &= ~gWorld->mode.bits.pressDone;
    gWorld->mode.bits.pressDone = 0;

    for (i = 0; i < 8; i++)
    {
        u32 bit = 1 << i;

        if (gWorld->fader->slots[i].kind.bits.state == 0)
            gWorld->paletteAnims &= ~bit;
        else
            gWorld->paletteAnims |= bit;
    }

    for (i = 0; i < 8; i++)
    {
        struct Sprite *sprite = gWorld->sprites[i];

        if (!sprite->flags.bits.hidden)
        {
            if (sprite->flags.bits.animDone)
                sprite_release_palettes(sprite);
        }
    }

    for (i = 0; i < 8; i++)
    {
        struct ActorPart *grp = gWorld->slots[i];
        struct ActorPart *ring = grp->link;

        if (ring != NULL && grp->template != NULL && grp->template->status.bits.mainPart)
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
            if (child->flags.bits.attached)
            {
                child->posX += dx;
                child->posY += dy;
                child->posZ += dz;
            }
        }
    }

    if (gWorld->brosFlags.bits.carrying)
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
            if (SPRITE_ID(spr) == 0x206D)
                followHero->body.drawDepth = leadHero->body.drawDepth + 1;
            else if (SPRITE_ID(spr) == 0x206E)
            {
                if (spr->anim == 1 && spr->frame <= 9)
                    followHero->body.drawDepth = leadHero->body.drawDepth + 1;
                else
                    dst->drawDepth = src->drawDepth - 1;
            }
            else if (SPRITE_ID(spr) == 0x2075)
            {
                if (spr->anim == 0)
                    followHero->body.drawDepth = leadHero->body.drawDepth + 1;
                else
                    followHero->body.drawDepth = leadHero->body.drawDepth - 1;
            }
            else if (SPRITE_ID(spr) != 0x206C)
                followHero->body.drawDepth = leadHero->body.drawDepth - 1;
            else if ((spr->anim == 2 && spr->frame > 3) || spr->anim == 3 ||
                     (spr->anim == 5 && spr->frame > 1))
                dst->drawDepth = src->drawDepth - 1;
            else
                dst->drawDepth = src->drawDepth + 1;
        }
        else
        {
            struct ActorPart *followHero;

            followHero = gWorld->slots[SLOT_LUIGI];
            src = &followHero->body;
            dst = &leadHero->body;
            spr = dst->sprite;
            if (SPRITE_ID(spr) == 0x203E)
                leadHero->body.drawDepth = followHero->body.drawDepth + 1;
            else if (SPRITE_ID(spr) == 0x203F)
            {
                if (spr->anim == 1 && spr->frame <= 9)
                    leadHero->body.drawDepth = followHero->body.drawDepth + 1;
                else
                    dst->drawDepth = src->drawDepth - 1;
            }
            else if (SPRITE_ID(spr) == 0x2046)
            {
                if (spr->anim == 0)
                    leadHero->body.drawDepth = followHero->body.drawDepth + 1;
                else
                    leadHero->body.drawDepth = followHero->body.drawDepth - 1;
            }
            else if (SPRITE_ID(spr) != 0x203D)
                leadHero->body.drawDepth = followHero->body.drawDepth - 1;
            else if ((spr->anim == 2 && spr->frame > 3) || spr->anim == 3 ||
                     (spr->anim == 5 && spr->frame > 1))
                dst->drawDepth = src->drawDepth - 1;
            else
                dst->drawDepth = src->drawDepth + 1;
        }
        dst->posX = src->posX;
        dst->posY = src->posY;
        dst->posZ = src->posZ;
        dst->sprite->scaleX = src->sprite->scaleX;
        dst->sprite->scaleY = src->sprite->scaleY;
        dst->sprite->stretchX = src->sprite->stretchX;
        dst->sprite->stretchY = src->sprite->stretchY;
        dst->sprite->rotation = src->sprite->rotation;
        dst->sprite->oam.flip.x = src->sprite->oam.flip.x;
        dst->sprite->oam.flip.y = src->sprite->oam.flip.y;
        dst->sprite->flags.bits.mode = src->sprite->flags.bits.mode;
        dst->sprite->flags.bits.hold = src->sprite->flags.bits.hold;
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
        if (spr == NULL || spr->flags.bits.hidden)
            continue;
        if (node->node != 0)
        {
            spr->x = 0x78;
            node->sprite->y = 0x50;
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
                if (child->flags.bits.attached)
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
                        if (child->flags.bits.attached)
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

/* Colours the hammer in the palettes of the two bros' sprites after the hammer they own (flags 0x203 to
 * 0x205), brighter on a Game Boy Player. A poisoned bro gets a poisoned palette first. */
void hammer_sprites_set_colour(void)
{
    u32 palBase = (u32)OBJ_PALETTE(0);
    u32 level;
    s32 i;
    struct Sprite *obj;
    u32 bit;
    u8 *pal;
    struct ActorPart *hero;

    if (test_flag(gGameVars->roomFlags, NULL, 0x205) == 0)
    {
        if (test_flag(gGameVars->roomFlags, NULL, 0x204) == 0)
        {
            level = test_flag(gGameVars->roomFlags, NULL, 0x203) != 0;
        }
        else
        {
            level = 2;
        }
    }
    else
    {
        level = 3;
    }
    if (level == 0)
    {
        return;
    }
    for (i = 0; i < 2; i++)
    {
        obj = gWorld->hammerSprites[i];
        if (obj == NULL || obj->loadFlags.bits.palReady != 0)
        {
            continue;
        }
        gWorld->hammerSprites[i] = NULL;
        bit = 0;
        while (((obj->palMask >> bit) & 1) == 0)
        {
            bit++;
        }
        pal = (u8 *)((bit << 5) + palBase);
        hero = gWorld->slots[SLOT_MARIO];
        if (hero->body.sprite != obj)
        {
            hero = gWorld->slots[SLOT_LUIGI];
            if (hero->status & STATUS_POISON)
            {
                MEM_COPY(battle_picture_palette(0x19), pal, 0x20);
            }
            else if (hero->status & STATUS_POISON_SHORT)
            {
                MEM_COPY(battle_picture_palette(0x17), pal, 0x20);
            }
        }
        else if (hero->status & STATUS_POISON)
        {
            MEM_COPY(battle_picture_palette(0x15), pal, 0x20);
        }
        else if (hero->status & STATUS_POISON_SHORT)
        {
            MEM_COPY(battle_picture_palette(0x13), pal, 0x20);
        }
        if (gSys.gbPlayer == 0)
        {
            if (level == 1)
            {
                ((u16 *)pal)[1] = 0x214A;
            }
            else if (level == 2)
            {
                ((u16 *)pal)[1] = 0x56F7;
            }
            else if (level == 3)
            {
                ((u16 *)pal)[1] = 0x33BF;
            }
        }
        else if (level == 1)
        {
            ((u16 *)pal)[1] = 0x14E6;
        }
        else if (level == 2)
        {
            ((u16 *)pal)[1] = 0x4A93;
        }
        else if (level == 3)
        {
            ((u16 *)pal)[1] = 0x275B;
        }
    }
}

/* The numbers of the fixed actors for scripts */
#define FIXED_ACTOR_FIRST 8
#define FIXED_ACTOR_LAST 15

/* fixed_actor_init's height for an actor that stands on the ground */
#define ACTOR_HEIGHT_NONE 0xFFFFFF00

/* Runs the tasks of the models drawn as sprites. The sprite stands in the middle of the screen, and the
 * task ends when its time is up; a negative time waits for the end of the animation. */
void model_tasks_step(void)
{
    s32 visible;
    struct TaskNode *task;
    struct Sprite *sprite;
    u32 linkFlags;

    for (task = gWorld->modelTasks; task != NULL; task = task->next)
    {
        s16 timer;
        sprite = task->obj;
        timer = --task->timer;

        if (timer != 0)
        {
            linkFlags = sprite->flags.byte;
            if (timer >= 0 || !(8 & linkFlags))
            {
                sprite->x = 0x78;
                sprite->y = 0x50;
                visible = 0x20;
                visible &= linkFlags;
                if (visible)
                {
                    sprite_show(sprite);
                    task->fn(task);
                }
                continue;
            }
        }
        hidden_sprite_release(sprite);
        if (task->data != NULL)
        {
            heap_free(task->data);
        }
        task->fn = NULL;
    }
}

/* GEAR_EFFECT_MUSHROOM_LUCK: raises the stache of a hero by 0x33, 0x33, 0x4C and 0x66 / 0x100 for each of the
 * first four items (the Mushrooms) carried (0xFF: never had one), at most 999. */
static inline void part_add_bonus(struct ActorPart *h)
{
    if (h != NULL && h->gearEffect[1] == GEAR_EFFECT_MUSHROOM_LUCK)
    {
        s32 acc = ((gParty->items[0] != 0xFF) ? gParty->items[0] * 51 : 0) +
                  ((gParty->items[1] != 0xFF) ? gParty->items[1] * 51 : 0) +
                  ((gParty->items[2] != 0xFF) ? gParty->items[2] * 0x4C : 0);
        s32 val;
        u32 base = gParty->bros[~h->id].stache;

        if (gParty->items[3] != 0xFF)
            val = acc + gParty->items[3] * 0x66;
        else
            val = acc;
        h->stache = base + val / 256;
        if ((s16)(u16)h->stache > 999)
            h->stache = 999;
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
    struct SpritePrioBits prio;

    part = gWorld->slots[slot];
    gWorld->savedPart.sprite = part->sprite;
    gWorld->savedPart.hp = part->hp;
    gWorld->savedPart.bp = part->bp;
    gWorld->savedPart.turns.bits.dropState = part->turns.bits.dropState;
    status_copy(part, &gWorld->savedPart);
    part_release(part);
    part_leave_ring(part);
    MEM_FILL(0, part, 0x130);
    part->body.part = part;
    part->sprite = gWorld->savedPart.sprite;
    part->slot = slot;
    part->attackFlags.bits.flip = flipX;
    part->id = id;
    part->homeX = part->body.baseX = part->body.posX = x << 8;
    part->homeY = part->body.baseY = part->body.posY = y << 8;
    part->homeZ = part->body.baseZ = part->body.posZ = z << 8;
    part->body.baseSpeed = 0x100;

    if (id < 0)
    {
        struct Sprite *sprite;

        if (id == -2)
        {
            stats = &gParty->bros[1];
            heroSetup = &gPartSetupA;
        }
        if (id == -1)
        {
            stats = &gParty->bros[0];
            heroSetup = &gPartSetupB;
        }
        sprite = gWorld->savedPart.sprite;
        if (stats->hp != 0)
        {
            u32 kind;
            u32 pick;

            part->body.next = gWorld->layers;
            gWorld->layers = &part->body;
            part->body.mode.bits.side = SIDE_HERO;
            hidden_sprite_set_id(sprite, heroSetup->spriteId);
            sprite_set_anim(sprite, 0, -1, NULL, 0);
            kind = sprite->frameCount;
            pick = rand_below(kind, mt19937_next());
            sprite_set_anim(sprite, 0, pick, NULL, 0);
            prio = sprite->priority.bits;
            prio.prio0 = 2;
            prio.prio1 = 2;
            prio.prio2 = 2;
            sprite->priority.bits = prio;
        }
        else
        {
            part->body.mode.bits.side = 3;
            prio = sprite->priority.bits;
            prio.prio0 = 0;
            prio.prio1 = 0;
            prio.prio2 = 0;
            sprite->priority.bits = prio;
            sprite->depth = 0;
        }
        sprite->oam.flip.x = part->attackFlags.bits.flip;
        sprite->scaleY = 0x100;
        sprite->scaleX = 0x100;
        part->level = stats->level;
        part->hp = stats->hp;
        part->maxHp = stats->maxHp;
        part->speed = stats->speed;
        part->pow = stats->pow;
        part->def = stats->def;
        part->stache = stats->stache;
        part->bp = stats->bp;
        part->maxBp = stats->maxBp;
        part->body.showFlags.bits.shadow = 1;
        part->setup = heroSetup;
        part->turnScript = 0;
        part->body.sprite = sprite;
        part->gearEffect[0] = stats->gearStat[1] + 1;
        part->gearEffect[1] = stats->gearStat[3] + 1;
        part->gearEffect[2] = stats->gearStat[4] + 1;
        part_add_bonus(part);
        if (part->gearEffect[2] == GEAR_EFFECT_DOUBLE_DAMAGE)
            gWorld->flags.bits.doubleDamage = 1;
    }
    else
    {
        part->body.next = gWorld->layers;
        gWorld->layers = &part->body;
        template = &gPartTemplates[id];
        setup = template->setup;
        part->body.mode.bits.side = SIDE_ENEMY;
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
            part->body.showFlags.bits.shadow = setup->shadow - 1;
        else
            part->body.flags.bits.noShadow = 1;
        part->setup = setup;
        part->turnScript = template->turnScript;
        part->template = gWorkBuf->templates + slot;
        *(gWorkBuf->templates + slot) = gPartTemplates[id];
        setupH = part->setup->spriteId;
        if (setupH != 0)
        {
            struct Sprite *sprite;
            u32 kind;
            u32 pick;

            sprite = gWorld->savedPart.sprite;
            hidden_sprite_set_id(sprite, setupH);
            sprite_set_anim(sprite, 0, -1, NULL, 0);
            kind = sprite->frameCount;
            pick = rand_below(kind, mt19937_next());
            sprite_set_anim(sprite, 0, pick, NULL, 0);
            prio = sprite->priority.bits;
            prio.prio0 = 2;
            prio.prio1 = 2;
            prio.prio2 = 2;
            sprite->priority.bits = prio;
            sprite->oam.flip.x = part->attackFlags.bits.flip;
            sprite->scaleY = 0x100;
            sprite->scaleX = 0x100;
            part->body.sprite = sprite;
        }
        if (gWorld->mode.bits.phase != 0 && template->init != NULL)
        {
            template->init(part);
            while (part->body.state != NULL)
                part->body.state(&part->body);
        }
    }

    part->powScale = 0x100;
    part->defScale = 0x100;
    part->speedScale = 0x100;
    part->body.ofsX = part->setup->ofsX;
    part->body.ofsY = part->setup->ofsY;
    part->body.ofsZ = part->setup->ofsZ;
    if (keep == 1)
    {
        part->hp = gWorld->savedPart.hp;
        part->attackFlags.bits.hadTurn = gWorld->savedPart.attackFlags.bits.hadTurn;
        part->bp = gWorld->savedPart.bp;
        part->turns.bits.dropState = gWorld->savedPart.turns.bits.dropState;
        status_copy(&gWorld->savedPart, part);
    }
    if (part->body.mode.bits.side == 1)
        gWorld->heroesLeft++;
    else if (part->body.mode.bits.side == 2)
        gWorld->enemiesLeft++;
    battle_script_set_enemies_left(gWorld->cur, gWorld->enemiesLeft);
    if (id < 0)
    {
        switch (part->gearEffect[1])
        {
        case GEAR_EFFECT_LIGHT:
            status_try_light(part, 0xC8);
            part->turns.bits.weight = 0;
            break;
        case GEAR_EFFECT_HEAVY:
            status_try_heavy(part, 0xC8);
            part->turns.bits.weight = 0;
            break;
        case GEAR_EFFECT_RANDOM_WEIGHT:
            switch (rand_below(3, mt19937_next()))
            {
            case 0:
                status_try_light(part, 0xC8);
                part->turns.bits.weight = 0;
                break;
            case 1:
                status_try_heavy(part, 0xC8);
                part->turns.bits.weight = 0;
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

        if (part->body.mode.bits.side == SIDE_HERO)
        {
            gWorld->heroesLeft--;
        }
        else if (part->body.mode.bits.side == SIDE_ENEMY)
        {
            gWorld->enemiesLeft--;
        }
        for (child = &part->body; child != NULL; child = child->child)
        {
            contact_list_remove(child);
        }
        battle_script_set_enemies_left(gWorld->cur, gWorld->enemiesLeft);
        part->body.mode.bits.side = SIDE_OUT;
        part->body.mode.bits.hold = 0;
        if (part->gearEffect[2] == GEAR_EFFECT_DOUBLE_DAMAGE)
        {
            gWorld->flags.bits.doubleDamage = 0;
        }
    }
}

/* Puts a battler in a slot, at the place of this slot in the battle's layout. An enemy taken away for it
 * counts as beaten if countBeaten is set. */
struct ActorPart *place_part_by_layout(s32 slot, s32 id, s32 countBeaten)
{
    struct ActorPart *old = gWorld->slots[slot];
    const struct MotionEntry *place;

    if (old == NULL)
        return NULL;
    if (id >= 0 && old->template != NULL && countBeaten != 0)
    {
        gWorld->expGain += old->template->exp;
        gWorld->coinGain += old->template->coins;
    }
    place = &gBattleLayouts[gWorld->pickedBattle->layout][slot];
    return place_part_in_slot(slot, id, place->x, place->y, place->z, place->flag, 0);
}

/* Task: starts the palette animation of a sprite as soon as its palette is loaded, unless the palette has
 * one already. */
void sprite_palette_anim_start(struct TaskNode *task)
{
    struct Sprite *sprite;
    u32 entryKey;
    s32 palIndex;
    s32 i;
    s32 freeSlot;

    sprite = task->obj;
    if (sprite->flags.bits.hidden)
    {
        task->fn = NULL;
        return;
    }
    if (sprite->loadFlags.bits.palReady)
        return;
    if (gWorld->mode.bits.phase <= 1)
        return;
    if (sprite->palMask == 0)
    {
        task->fn = NULL;
        return;
    }
    entryKey = palette_anim_find((u32)gWorld->fader, SPRITE_ID(sprite));
    palIndex = 0;
    while (((((u16)(sprite->palMask >> palIndex)) ^ 1) & 1) != 0)
        palIndex++;
    for (i = 0; i <= 7; i++)
    {
        if (((((u16)(gWorld->paletteAnims >> i)) ^ 1) & 1) == 0 &&
            gWorld->fader->slots[i].rows.bits.row == palIndex && gWorld->fader->slots[i].kind.bits.state != 0)
        {
            task->fn = NULL;
            return;
        }
    }
    freeSlot = 0;
    while ((gWorld->paletteAnims >> freeSlot) & 1)
        freeSlot++;
    gWorld->paletteAnims |= 1 << freeSlot;
    palette_anim_start(gWorld->fader, freeSlot, entryKey, palIndex + 0x10, 0xFFFF, 0xFFFF);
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
    if (sprite->flags.bits.hidden)
    {
        task->fn = NULL;
        return;
    }
    if (sprite->loadFlags.bits.palReady)
        return;
    if (gWorld->mode.bits.phase <= 1)
        return;
    if (sprite->palMask == 0)
    {
        task->fn = NULL;
        return;
    }
    key = (u32)task->data; /* which animation, as palette_anim_find returns it */
    palIndex = 0;
    while (((((u16)(sprite->palMask >> palIndex)) ^ 1) & 1) != 0)
        palIndex++;
    for (i = 0; i <= 7; i++)
    {
        if (((((u16)(gWorld->paletteAnims >> i)) ^ 1) & 1) == 0 &&
            gWorld->fader->slots[i].rows.bits.row == palIndex && gWorld->fader->slots[i].kind.bits.state != 0)
        {
            palette_anim_stop(gWorld->fader, i, 0);
            palette_anim_start(gWorld->fader, i, key, palIndex + 0x10, 0xFFFF, 0xFFFF);
            task->fn = NULL;
            return;
        }
    }
    freeSlot = 0;
    while ((gWorld->paletteAnims >> freeSlot) & 1)
        freeSlot++;
    gWorld->paletteAnims |= 1 << freeSlot;
    palette_anim_start(gWorld->fader, freeSlot, key, palIndex + 0x10, 0xFFFF, 0xFFFF);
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
                if (gWorld->fader->slots[slot].rows.bits.row == bitIndex &&
                    gWorld->fader->slots[slot].kind.bits.state != 0)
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
    {
        return;
    }
    if (!sprite->flags.bits.hidden)
    {
        return;
    }
    sprite_list_push(sprite);
    if (SPRITE_PALETTE(sprite) != 0x600000)
    {
        u16 oldMask = sprite->palMask;
        u32 slotBits = sprite->loadFlags.bits.palReady;
        u32 bankBits;
        u16 code;
        u32 found;
        u16 newMask;
        u16 dirtyMask;
        struct Sprite *other;
        struct TaskNode *task;
        void (*taskFn)(struct TaskNode *);

        sprite_turn_on(sprite);
        if (slotBits != 0)
        {
            sprite->loadFlags.bits.palReady = slotBits;
        }
        newMask = sprite->palMask;
        if (oldMask != newMask)
        {
            dirtyMask = gWorld->usedPalettes;
            gWorld->usedPalettes = dirtyMask | newMask;
        }
        code = sprite->paletteId;
        bankBits = sprite->banks.byte << 28;
        if (((code | ((bankBits >> 16) + 0x1000)) - 0x2000) <= 1)
        {
            if (gWorld->hammerSprites[0] == NULL)
            {
                gWorld->hammerSprites[0] = sprite;
            }
            else if (gWorld->hammerSprites[0] != sprite)
            {
                gWorld->hammerSprites[1] = sprite;
            }
        }
        else
        {
            found = palette_anim_find((u32)gWorld->fader, (((bankBits >> 28) + 1) << 12) | sprite->spriteId);
            if ((found << 16) == 0xFFFF0000)
            {
                return;
            }
            for (other = gModelCtx->first; other != NULL; other = other->next)
            {
                if (!other->flags.bits.hidden && other != sprite && other->palMask == sprite->palMask &&
                    other->loadFlags.bits.palReady != 0)
                    return;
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
        {
            return;
        }
        sprite->flags.bits.hidden = 0;
        sprite->flags.bits.mode = ANIM_LOOP;
        sprite->palMask = 0x7800;
        sprite->loadFlags.bits.palReady = 0;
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
    {
        return;
    }
    if (rec->flags.bits.hidden)
    {
        return;
    }
    mask = rec->palMask;
    if (mask == 0)
    {
        return;
    }
    firstSlot = 0;
    while (((mask ^ 1) & 1) != 0)
    {
        mask >>= 1;
        firstSlot++;
    }

    if (rec->gfx.bits.ownPalette)
    {
        for (other = gModelCtx->first; other != NULL; other = other->next)
        {
            if (!other->flags.bits.hidden && other != rec && ((other->palMask >> firstSlot) & 1))
            {
                /* a palette of its own is in use by another sprite: hang */
                for (;;)
                {
                }
            }
        }
        for (i = firstSlot; mask != 0; mask >>= 1, i++)
        {
            if (((mask ^ 1) & 1) == 0)
            {
                gModelCtx->palSlots[i] |= 0xFFFF;
            }
        }
        rec->palMask = 0;
    }

    if (SPRITE_PALETTE(rec) == 0x600000)
    {
        rec->flags.bits.hidden = 1;
        return;
    }

    for (i = 0; i <= 7; i++)
    {
        if (gWorld->fader->slots[i].rows.bits.row == firstSlot &&
            gWorld->fader->slots[i].kind.bits.state != 0)
        {
            for (other = gModelCtx->first;; other = other->next)
            {
                if (other == NULL)
                {
                    palette_anim_stop(gWorld->fader, i, 0);
                    break;
                }
                if (!other->flags.bits.hidden && other != rec && ((other->palMask >> firstSlot) & 1))
                {
                    break;
                }
            }
            break;
        }
    }

    sprite_turn_off(rec);
}

/* Takes an actor from the pool and puts it at (x, y, z) in pixels. It belongs to `parent`, if there is
 * one, and shows sprite spriteId, if that is not 0. flipX mirrors it. */
struct Actor *actor_spawn(struct ActorPart *parent, u32 spriteId, s32 x, s32 y, s32 z, u32 flipX, u32 extra)
{
    struct Sprite *sprite;
    struct Actor *actor;
    u16 id;

    id = spriteId;
    actor = gWorkBuf->objPool;
    while (actor->mode.bits.side)
    {
        actor++;
    }
    sprite = actor->sprite;
    MEM_FILL(0, actor, 0xD0);
    actor->sprite = sprite;
    actor->part = parent;
    actor->next = gWorld->layers;
    gWorld->layers = actor;
    if (id != 0)
    {
        sprite_release_palettes(sprite);
        sprite->loadFlags.bits.ownsTiles = 0;
        sprite->loadFlags.bits.ownsTileMap = 0;
        sprite_change(sprite, 0, id, 1, -1, -1, -1, -1);
        sprite->loadFlags.bits.ownsTiles = 1;
        sprite->loadFlags.bits.ownsTileMap = 1;
        sprite_set_anim(sprite, 0, -1, NULL, 0);
        sprite_list_remove(sprite);
        sprite_set_anim(sprite, 0, -1, NULL, 0);
        sprite_show(sprite);
        sprite->priority.bits.prio0 = 2;
        sprite->priority.bits.prio1 = 2;
        sprite->priority.bits.prio2 = 2;
        sprite->priority.bits.prio3 = 2;
        sprite->oam.bits.flipX = flipX & 1;
    }
    actor->mode.bits.side = SIDE_ENEMY;
    actor->posX = x << 8;
    actor->baseX = x << 8;
    actor->posY = y << 8;
    actor->baseY = y << 8;
    actor->posZ = z << 8;
    actor->baseZ = z << 8;
    actor->baseSpeed = 0x100;
    if (parent != NULL)
    {
        actor->hitStatus = parent->body.hitStatus;
        actor->statusArg.bits.value = parent->body.statusArg.bits.value;
        actor->statusExtra = parent->body.statusExtra;
    }
    actor->statusArg.bits.keep = 0;
    return actor;
}

/* Makes an actor that belongs to the same battler as src, at the place of `at` (NULL: of src). It takes
 * over the attack, the target and the variables of src. */
struct Actor *actor_spawn_child(struct Actor *src, u16 spriteId, struct Actor *at)
{
    struct Actor *child;

    if (at == NULL)
    {
        at = src;
    }
    child = actor_spawn(src->part, spriteId, BASE_PX(at), src->sprite->oam.bits.flipX, 1);
    child->child = src->child;
    src->child = child;
    child->mode.bits.side = src->mode.bits.side;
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
    {
        return NULL;
    }
    if (slot > FIXED_ACTOR_LAST)
    {
        return NULL;
    }
    actor = WORK_SLOT_ACTOR(slot);
    if (actor->mode.bits.side == SIDE_OUT)
    {
        return NULL;
    }
    sprite = actor->sprite;
    MEM_FILL(0, actor, sizeof(struct Actor));
    actor->sprite = sprite;
    actor->next = gWorld->layers;
    gWorld->layers = actor;
    actor->mode.bits.side = SIDE_OUT;
    actor->baseSpeed = 0x100;
    sprite->animSpeed = 0x10;
    sprite->priority.bits.prio0 = 2;
    sprite->priority.bits.prio1 = 2;
    sprite->priority.bits.prio2 = 2;
    sprite->priority.bits.prio3 = 2;
    if (height != ACTOR_HEIGHT_NONE)
    {
        actor->ofsZ = height;
    }
    return actor;
}

/* Gives an actor back, with everything that is attached to it. onEnd is called first. */
void actor_release(struct Actor *actor)
{
    struct SpriteNode *node;
    struct Sprite *sprite;
    u32 poolOfs;
    if (actor != NULL)
    {
        u32 onRelease;

        actor->mode.bits.hold = 0;
        contact_list_remove(actor);
        onRelease = (u32)actor->onEnd;
        if (onRelease != 0 && onRelease != (u32)actor_release)
        {
            ((void (*)(void *))onRelease)(actor);
        }
        if (actor->part != NULL)
        {
            if (actor == &actor->part->body)
            {
                struct Actor *child = actor->child;

                while (child != NULL)
                {
                    struct Actor *next = child->child;

                    if (child->flags.bits.attached)
                    {
                        actor_release(child);
                    }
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
        {
            node = sprite_node_release(node);
        }
        if (actor->node != NULL)
        {
            actor->node->sprite = NULL;
            actor->node = NULL;
        }
        sprite = actor->sprite;

        sprite->animSpeed = 0x10;
        sprite->scaleX = 0x100;
        sprite->scaleY = 0x100;
        sprite->stretchX = 0x100;
        sprite->stretchY = 0x100;
        sprite->rotation = 0;
        sprite->oam.bits.objMode = 0;
        sprite->oam.bits.mosaic = 0;
        sprite->oam.bits.colors256 = 0;
        sprite->oam.bits.flipX = 0;
        sprite->oam.bits.flipY = 0;
        sprite->flags.bits.hold = 0;
        sprite->gfx.bits.callAlways = 0;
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
        poolOfs = (u32)actor - (u32)((struct BattleWork *)0)->objPool;

        if (poolOfs - (u32)gWorkBuf <= sizeof(gWorkBuf->objPool) - 1)
        {
            actor->mode.bits.side = 0;
        }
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
    u32 oamAttr;
    u32 hidden;
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oamCursor;

    prev = NULL;
    oamLayer = gWorld->affine.bits.affineNext;
    for (node = gWorld->nodeUsed; node != NULL; node = next)
    {
        next = node->next;
        sprite = node->sprite;
        if (sprite != NULL)
        {
            prev = node;
            oamCursor = sprite->oamNodes;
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
            oam_nodes_copy_affine(oamCursor, oamCount, oamLayer);
            oamLayer--;
        }
        else
        {
            oam_nodes_copy(oamCursor, oamCount);
        }
        for (child = node->chain; child != NULL; child = child->next)
        {
            hidden = child->flags.byte & 0x80;
            if (hidden != 0)
                continue;
            x = child->x / 256;
            y = child->y / 256;
            z = child->z / 256;
            battle_map_world_to_screen(gWorld->battleMap, &x, &y, &z, hidden);
            oamAttr = child->flags.bits.mode << 10;
            oam_rows_draw(&oamCursor, oamCount, x, y, z << 14, oamAttr, child->flags.bits.flip);
            if (!anyPlaced)
            {
                oamCursor = gModelCtx->oamCur;
                anyPlaced = 1;
            }
        }
        if (anyPlaced)
            gModelCtx->oamCur = oamCursor;
    }
    gWorld->affine.bits.affineNext = oamLayer;
}

/* Draws the OBJs in BattleWork.oamRows (see oam_nodes_copy) at (x, y). oamList points to the next free
 * struct OamNode and moves on; zBits is their key without the priority. */
void oam_rows_draw(void *oamList, u32 count, s32 x, s32 y, u32 zBits, u32 attr0Bits, u32 flipX)
{
    u16 attr0 = attr0Bits;
    u16 *pt;
    u16 coord;

    if (x < -0x40 || y < -0x40 || x > 0x130 || y > 0xE0)
        return;
    pt = (u16 *)gWorkBuf->oamRows;
    if (flipX == 0)
    {
        while (count-- != 0)
        {
            u16 *oam = (u16 *)*(u32 *)oamList;

            coord = (*pt++ + y) & 0xFF;
            oam[0] = coord | *pt++ | attr0;
            coord = (*pt++ + x) & 0x1FF;
            oam[1] = coord | *pt++;
            oam[2] = *pt;
            coord = *pt++ & 0xC00;
            *(u32 *)(oam + 4) = (coord << 20) | zBits;
            oam[3] = 0;
            *(u32 *)oamList = *(u32 *)(*(u32 *)oamList + 0x10);
        }
    }
    else
    {
        while (count-- != 0)
        {
            u16 *entry = (u16 *)*(u32 *)oamList;
            u16 *oam;
            u32 affine;

            coord = (*pt++ + y) & 0xFF;
            affine = *pt & 0x100;
            oam = entry;
            if (affine)
            {
                oam[0] = coord | *pt++ | attr0;
                coord = (x - *pt++) & 0x1FF;
                oam[1] = coord | *pt++;
            }
            else
            {
                oam[0] = coord | *pt++ | attr0;
                coord = (x - *pt++) & 0x1FF;
                oam[1] = coord | (*pt++ ^ 0x1000);
            }
            entry[2] = *pt;
            coord = *pt++ & 0xC00;
            *(u32 *)(oam + 4) = (coord << 20) | zBits;
            oam[3] = 0;
            *(u32 *)oamList = *(u32 *)(*(u32 *)oamList + 0x10);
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
    u16 lowBits;
    u8 noScale;
    s32 offX;
    s32 offY;
    struct OamAffineParams *affine;

    if (gWorld->mode.bits.phase == 0)
        return out;
    level = gWorld->affine.bits.affineNext;
    for (obj = gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->sprite == NULL)
            continue;
        if (obj->sprite->flags.bits.hidden)
            continue;
        if (obj->flags.bits.noShadow)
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
                screenX = child->x / 256;
                screenY = child->y / 256;
                screenZ = 0;
                battle_map_world_to_screen(gWorld->battleMap, &screenX, &screenY, &screenZ, 0);
                if (screenX < -64 || screenY < -64 || screenX > 304 || screenY > 224)
                    continue;
                src = gWorld->shadows[obj->showFlags.bits.shadow];
                left = *src++;
                for (left--; left != -1; left--)
                {
                    lowBits = (src[0] + screenY) & 0xFF;
                    out[0] = lowBits | src[1];
                    lowBits = (src[2] + screenX) & 0x1FF;
                    out[1] = lowBits | src[3];
                    out[2] = src[4];
                    out += 4;
                    src += 5;
                }
            }
            continue;
        }

        if (obj->baseZ < 0)
            continue;
        entryX = obj->baseX / 256 + obj->biasX;
        entryY = obj->baseY / 256;
        entryZ = 0;
        battle_map_world_to_screen(gWorld->battleMap, &entryX, &entryY, &entryZ, 0);
        if (entryX < -64 || entryY < -64 || entryX > 304 || entryY > 224)
            continue;
        frame = gWorld->shadows[obj->showFlags.bits.shadow];
        quadCount = *frame++;
        if (obj->baseZ == 0 || (noScale = obj->flags.byte & 2) != 0)
        {
            for (quadCount--; quadCount != -1; quadCount--)
            {
                lowBits = (frame[0] + entryY) & 0xFF;
                out[0] = lowBits | frame[1];
                lowBits = (frame[2] + entryX) & 0x1FF;
                out[1] = lowBits | frame[3];
                out[2] = frame[4];
                out += 4;
                frame += 5;
            }
            continue;
        }
        scale = obj->baseZ / 128 + 0x100;
        if (scale > 0x200)
            scale = 0x200;
        affine = OAM_AFFINE(level);
        affine->pa = scale;
        affine->pb = noScale;
        affine->pc = noScale;
        affine->pd = scale;
        if (quadCount == 1)
        {
            lowBits = (frame[0] + entryY) & 0xFF;
            out[0] = lowBits | frame[1] | 0x100;
            lowBits = (frame[2] + entryX) & 0x1FF;
            out[1] = lowBits | frame[3] | (level << 9);
            out[2] = frame[4];
            out += 4;
        }
        else
        {
            for (quadCount--; quadCount != -1; quadCount--)
            {
                offX = (s16)frame[0];
                offY = (s16)frame[2];
                if (offX != 0)
                    offX = DIV(offX << 8, scale);
                if (offY != 0)
                    offY = DIV(offY << 8, scale);
                out[0] = ((entryY + offX) & 0xFF) | frame[1] | 0x100;
                out[1] = ((entryX + offY) & 0x1FF) | frame[3] | (level << 9);
                out[2] = frame[4];
                out += 4;
                frame += 5;
            }
        }
        level--;
    }
    gWorld->affine.bits.affineNext = level;
    return out;
}
