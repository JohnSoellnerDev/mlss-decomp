/* How a battle begins: the steps of its setup, the openings, and what gets loaded for an attack, an item or
 * an effect. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_task.h"
#include "battle/status.h"
#include "battle/tile_window.h"
#include "battle/turn.h"
#include "effect/battle_effects.h"
#include "gba/oam.h"
#include "gfx/archive.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "script/battle_script.h"
#include "script/battle_threads.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_work.h"
#include "struct/bros_attack.h"
#include "struct/emote.h"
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
#include "struct/unpack_job.h"
#include "struct/world.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/task.h"
#include "system/unpack.h"

extern const u8 gHeapTagBattleMap[];
extern const u8 gHeapTagBattleFader[];
extern const u8 gHeapTagTileWindow[];
extern const u8 gHeapTagBattleScript[];
extern const struct BattleGfxSizes gBattleGfxSizes[];
extern u16 gItemSpriteList[];

struct SpriteNode;

/* First step of a battle's setup: the fader, the pools of nodes, the VBlank callback, the tile window and
 * the sprites. Each step is a state of World.stateTask and hands on to the next one. */
void battle_setup_start(struct TaskNode *task)
{
    s32 i;

    {
        gSys.palMask = 0;
    }

    gWorld->fader = NEW(palette_fader_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagBattleFader, 0),
                                           8, gHeapTagBattleFader, 8));
    gWorld->tally = 0;
    gWorld->uploadState = 16;

    gWorld->taskFree = gWorkBuf->tasks;

    for (i = 0; i < 71; i++)
    {
        struct TaskNode *pool = gWorkBuf->tasks;
        struct TaskNode *node = pool + i;

        node->next = &gWorkBuf->tasks[i] + 1;
    }

    gWorkBuf->tasks[i].next = NULL;

    gWorld->nodeFree = gWorkBuf->drawNodes;

    for (i = 0; i < 15; i++)
        gWorkBuf->drawNodes[i].next = &gWorkBuf->drawNodes[i] + 1;

    gWorkBuf->drawNodes[i].next = NULL;

    gWorld->nodePool.points = gWorkBuf->spriteNodes;

    for (i = 0; i < 127; i++)
    {
        struct SpriteNode *pool = gWorkBuf->spriteNodes;
        struct SpriteNode *node = pool + i;

        node->next = &gWorkBuf->spriteNodes[i] + 1;
    }

    gWorkBuf->spriteNodes[i].next = NULL;

    {
        gWorld->frameHook = gSys.irqCallback;
    }

    set_irq_callback(IRQ_SLOT_VBLANK, battle_vblank);
    gWorld->tileWindow = NEW(tile_window_init(heap_new(sizeof(struct TileWindow), 0, gHeapTagTileWindow, 0)));
    battle_create_sprites();
    battle_fill_palettes();

    task->fn = battle_setup_load_map;
}

/* Makes the map of the battle's background. */
void battle_setup_load_map(struct TaskNode *task)
{
    if (!battle_setup_busy())
    {
        tile_window_show(gWorld->tileWindow);
        battle_clear_bg_vram();
        if (gWorld->battleMap != NULL)
            battle_map_destroy(gWorld->battleMap, 3);

        gWorld->battleMap =
            NEW(battle_map_init(heap_new(sizeof(struct BattleMap), 0, gHeapTagBattleMap, 0), 9,
                                gHeapTagBattleMap, gWorld->background, 16, 80, (u32)gWorld->fader));
        task->fn = battle_setup_pick_battle;
    }
}

/* the tiles of the first enemy that uses tile set `set`, or an empty block when there is none */
#define LOAD_ENEMY_TILES(set)                                                                              \
    {                                                                                                      \
        s32 i = 0;                                                                                         \
                                                                                                           \
        while (1)                                                                                          \
        {                                                                                                  \
            if (enemies[i].gfx == set)                                                                     \
            {                                                                                              \
                partTiles[set] = (u32)sprite_load_tiles(0, gPartTemplates[enemies[i].id].setup->spriteId,  \
                                                        sizes->size##set, 1);                              \
                break;                                                                                     \
            }                                                                                              \
                                                                                                           \
            if (i == 5)                                                                                    \
            {                                                                                              \
                partTiles[set] = (u32)sprite_block_alloc(BLOCK_TILES, (sizes->size##set << 5) + 16, 0, 0); \
                break;                                                                                     \
            }                                                                                              \
                                                                                                           \
            i++;                                                                                           \
        }                                                                                                  \
    }

/* Picks one of the battles that follow World.battle in gBattles by their chances, starts the script task
 * and loads the tiles of the enemies and of the bros. */
void battle_setup_pick_battle(struct TaskNode *task)
{
    const struct BattleEntry *first;
    const struct BattleEntry *entry;
    const struct BattleEnemy *enemies;
    u32 *partTiles;
    const struct BattleGfxSizes *sizes;
    s32 pickLeft;
    u32 pickWeight;
    u16 objSlotOut;

    if (gWorld->battleMap->phase != 0)
        return;

    if (gWorld->cur != NULL)
        battle_script_destroy(gWorld->cur, 3);

    gWorld->cur = NEW(battle_script_init(heap_new(sizeof(struct BattleScript), 0, gHeapTagBattleScript, 0), 7,
                                         gHeapTagBattleScript));
    task_pause(&gWorld->cur->task);
    first = &gBattles[gWorld->battle];
    gWorld->pickedBattle = first;

    pickWeight = first->flags & BATTLE_CHANCE;
    pickLeft = 100;
    while (pickWeight < rand_below(pickLeft, mt19937_next()))
    {
        gWorld->battle++;
        gWorld->pickedBattle++;
        pickLeft -= pickWeight;
        if (pickLeft < 0)
            pickLeft = 0;
        pickWeight = gWorld->pickedBattle->flags & BATTLE_CHANCE;
    }

    entry = gWorld->pickedBattle;
    sizes = &gBattleGfxSizes[entry->gfxSizes];
    partTiles = gWorld->partGfx;
    enemies = entry->enemies;
    gWorld->gfxSizes = *sizes;

    LOAD_ENEMY_TILES(0)
    LOAD_ENEMY_TILES(1)
    LOAD_ENEMY_TILES(2)

    if (gWorld->party != PARTY_LUIGI_ALONE)
        load_sprite_tiles(gMarioSetup.spriteId);
    if (gWorld->party != PARTY_MARIO_ALONE)
        load_sprite_tiles(gLuigiSetup.spriteId);

    obj_palettes_load(0, PALETTES_BATTLE_MARKS, 0, 0, 0, &objSlotOut, 11);
    task->fn = battle_setup_place_parts;
}

/* Puts the enemies and the bros in their slots and joins the parts of one enemy to rings. */
void battle_setup_place_parts(struct TaskNode *task)
{
    const struct BattleEnemy *slots;
    struct ActorPart **parts;
    s32 i;
    s32 j;

    if ((u8)is_unpacking())
        return;

    slots = gWorld->pickedBattle->enemies;
    for (i = 0; i < 6; i++)
    {
        if (!slots[i].later)
            place_part_by_layout(i, slots[i].id, 1);
    }

    for (i = 0; i < 6; i++)
    {
        parts = gWorld->slots;
        if (slots[i].ring != 0 && (parts[i]->template->status & IS_MAIN_PART))
        {
            for (j = 0; j < 6; j++)
            {
                if (i != j && slots[j].ring == slots[i].ring)
                    part_rings_join(parts[i], parts[j]);
            }
        }
    }

    switch (gWorld->party)
    {
    case PARTY_MARIO_LEADS:
        place_part_in_slot(SLOT_MARIO, PART_ID_MARIO, BRO_PLACE_X(true), BRO_PLACE_Y(true), 0, 0, 0);
        place_part_in_slot(SLOT_LUIGI, PART_ID_LUIGI, BRO_PLACE_X(false), BRO_PLACE_Y(false), 0, 0, 0);
        gWorld->heroes[0] = gWorld->slots[SLOT_MARIO];
        gWorld->heroes[1] = gWorld->slots[SLOT_LUIGI];
        break;

    case PARTY_LUIGI_LEADS:
        place_part_in_slot(SLOT_MARIO, PART_ID_MARIO, BRO_PLACE_X(true), BRO_PLACE_Y(true), 0, 0, 0);
        place_part_in_slot(SLOT_LUIGI, PART_ID_LUIGI, BRO_PLACE_X(false), BRO_PLACE_Y(false), 0, 0, 0);
        gWorld->heroes[0] = gWorld->slots[SLOT_MARIO];
        gWorld->heroes[1] = gWorld->slots[SLOT_LUIGI];
        break;

    case PARTY_MARIO_ALONE:
        place_part_in_slot(SLOT_MARIO, PART_ID_MARIO, LONE_BRO_PLACE, 0, 0);
        gWorld->heroes[0] = gWorld->slots[SLOT_MARIO];
        gWorld->heroes[1] = NULL;
        break;

    case PARTY_LUIGI_ALONE:
        place_part_in_slot(SLOT_LUIGI, PART_ID_LUIGI, LONE_BRO_PLACE, 0, 0);
        gWorld->heroes[0] = gWorld->slots[SLOT_LUIGI];
        gWorld->heroes[1] = NULL;
        break;
    }

    task->timer = 0;
    task->fn = battle_setup_init_parts;
}

/* Runs the init function of each part, one after the other (battle_setup_wait_part waits for it), then
 * loads the tiles of the shadows. */
void battle_setup_init_parts(struct TaskNode *task)
{
    s32 index;
    struct ActorPart *part;

    for (index = task->timer; index < 6; index++)
    {
        part = gWorld->slots[index];
        if (part->template != NULL && part->template->init != NULL)
        {
            part->template->init(part);
            task->timer = index + 1;
            task->data = &part->body;
            task->fn = battle_setup_wait_part;
            return;
        }
    }

    gWorld->screen.tiles = sprite_load_tiles(0, SPRITE_SHADOW, -1, 1);
    task->fn = battle_setup_make_shadows;
    task->timer = 0;
    queue_tile_upload(2, picture_entry(gPictureOffsets[54]), OBJ_TILES(832), 16 * TILE_SIZE_4BPP, NULL, 0);
    MEM_COPY(picture_entry(gPictureOffsets[gSys.gbPlayer != 0 ? 56 : 55]), OBJ_PALETTE(10), PALETTE_SIZE);
    gSys.objPalDirty |= 1 << 10;

    task->fn = battle_setup_make_shadows;
}

/* Makes the pictures of the eight sizes of shadows from sprites 0x700A to 0x7011, and lets the battlers
 * start at a random frame. */
void battle_setup_make_shadows(struct TaskNode *task)
{
    u8 frameCount;
    u32 span;
    u16 *out;
    s32 i;
    struct ActorPart *part;
    struct Actor *pose;
    s32 poseFrames;
    s32 randomPose;
    struct OamNode *node;

    if ((u8)is_unpacking() == 0)
    {
        out = gWorkBuf->frameLists;
        for (i = 0; i < 8; i++)
        {
            struct Sprite *obj = sprite_new(0, i + SPRITE_SHADOW, 0, -1, -1, -1, -1);

            sprite_set_anim(obj, 0, -1, NULL, 0);
            sprite_turn_on(obj);
            obj->x = 120;
            obj->y = 80;

            frameCount = 0;
            sprite_draw(obj, gModelCtx->oamNodes, &frameCount);
            span = obj->vramSize;
            obj->loadFlags.ownsTiles = 0;
            sprite_delete(obj);

            gWorld->shadows[i] = out;
            *out = frameCount;
            out++;
            node = gModelCtx->oamNodes;

            frameCount--;
            if (frameCount != 0xFF)
            {
                u16 attr;
                u16 pos;

                do
                {
                    attr = node->attr0;
                    *out = (u8)node->attr0 - 80;
                    out++;
                    *out = OAM_WITHOUT_Y(attr) | OAM_BLEND;
                    out++;
                    pos = node->attr1;
                    *out = OAM_X(pos) - 120;
                    out++;
                    *out = OAM_WITHOUT_X(pos);
                    out++;
                    *out = ((s16)node->attr2 & 0xFFF) | OAM_PALETTE(11) | OAM_PRIORITY(2);
                    out++;
                    node = node->next;
                    frameCount--;
                } while (frameCount != 0xFF);
            }
        }

        gModelCtx->vramEnd += span;
        sprite_block_free(gWorld->screen.tiles);

        for (i = 0; i < 8; i++)
        {
            part = gWorld->slots[i];
            if (part->body.mode.side == SIDE_ENEMY || part->body.mode.side == SIDE_HERO)
            {
                pose = &part->body;
                poseFrames = part->body.sprite->frameCount;
                randomPose = rand_below(poseFrames, mt19937_next());
                PLAY_SPRITE_FROM(pose, ENEMY_STANDS, SAME_SPRITE, randomPose);
            }
        }

        task->fn = battle_setup_load_sprites;
    }
}

/* Loads the sprites the enemies' templates name and those of the bros in this battle. */
void battle_setup_load_sprites(struct TaskNode *task)
{
    s32 i;

    if ((u8)is_unpacking() == 0)
    {
        for (i = 0; i < 6; i++)
        {
            struct ActorPart *part = gWorld->slots[i];

            if (part->body.mode.side == SIDE_ENEMY)
                load_template_sprites(part->id);
        }

        load_sprite_tiles(SPRITE_BATTLE_ICONS);
        load_sprite_tiles(SPRITE_BUTTONS);

        if (gWorld->party != PARTY_LUIGI_ALONE)
        {
            s32 j;

            load_sprite_tiles(SPRITE_MARIO_KO);
            load_sprite_tiles(SPRITE_MARIO_DODGE_HAMMER);
            load_sprite_tiles(SPRITE_MARIO_CARRIES);
            load_sprite_tiles(SPRITE_MARIO_ON_BACK);
            load_sprite_tiles(SPRITE_MARIO_CARRIES_HAMMER);
            load_sprite_tiles(SPRITE_MARIO_ON_BACK_HAMMER);

            load_sprite_tiles(SPRITE_MARIO_WALK);
            load_sprite_tiles(SPRITE_MARIO_TRIPPED);
            load_sprite_tiles(SPRITE_MARIO_ON_BACK_TRIPPED);
            load_sprite_tiles(SPRITE_MARIO_DOWN);
            load_sprite_tiles(SPRITE_MARIO_ON_BACK_DOWN);
            load_sprite_tiles(SPRITE_MARIO_POISONED_SHORT);
            load_sprite_tiles(SPRITE_MARIO_POISONED);
            load_sprite_tiles(SPRITE_MARIO_POISON_HURTS);

            for (j = 0; j < 6; j++)
            {
                load_sprite_tiles(gHeroPoseSprites[0][j][HURT_BACKWARDS]);
                load_sprite_tiles(gHeroPoseSprites[0][j][HURT_FORWARDS]);
                load_sprite_tiles(gHeroPoseSprites[0][j][HURT_UPWARDS]);
                load_sprite_tiles(gHeroPoseSprites[1][j][HURT_BACKWARDS]);
                load_sprite_tiles(gHeroPoseSprites[1][j][HURT_FORWARDS]);
                load_sprite_tiles(gHeroPoseSprites[1][j][HURT_UPWARDS]);
            }
        }

        if (gWorld->party != PARTY_MARIO_ALONE)
        {
            s32 k;

            load_sprite_tiles(SPRITE_LUIGI_KO);
            load_sprite_tiles(SPRITE_LUIGI_DODGE_HAMMER);
            load_sprite_tiles(SPRITE_LUIGI_CARRIES);
            load_sprite_tiles(SPRITE_LUIGI_ON_BACK);
            load_sprite_tiles(SPRITE_LUIGI_CARRIES_HAMMER);
            load_sprite_tiles(SPRITE_LUIGI_ON_BACK_HAMMER);

            load_sprite_tiles(SPRITE_LUIGI_WALK);
            load_sprite_tiles(SPRITE_LUIGI_TRIPPED);
            load_sprite_tiles(SPRITE_LUIGI_ON_BACK_TRIPPED);
            load_sprite_tiles(SPRITE_LUIGI_DOWN);
            load_sprite_tiles(SPRITE_LUIGI_ON_BACK_DOWN);
            load_sprite_tiles(SPRITE_LUIGI_POISONED_SHORT);
            load_sprite_tiles(SPRITE_LUIGI_POISONED);
            load_sprite_tiles(SPRITE_LUIGI_POISON_HURTS);

            for (k = 0; k < 6; k++)
            {
                load_sprite_tiles(gHeroPoseSprites[0][k][HURT_BACKWARDS] + 1);
                load_sprite_tiles(gHeroPoseSprites[0][k][HURT_FORWARDS] + 1);
                load_sprite_tiles(gHeroPoseSprites[0][k][HURT_UPWARDS] + 1);
                load_sprite_tiles(gHeroPoseSprites[1][k][HURT_BACKWARDS] + 1);
                load_sprite_tiles(gHeroPoseSprites[1][k][HURT_FORWARDS] + 1);
                load_sprite_tiles(gHeroPoseSprites[1][k][HURT_UPWARDS] + 1);
            }
        }

        load_effect_sprites(EFFECT_OPENING_HIT);
        load_effect_sprites(EFFECT_OPENING_HIT_STARS);
        sprite_load_tile_map(0, SPRITE_EMOTES, -1, 1);
        task->fn = battle_setup_make_sprites;
    }
}

/* Sets the text layer up and starts the script of the battle. */
void battle_setup_start_script(struct TaskNode *task)
{
    if (!(u8)is_unpacking())
    {
        sprite_block_free(gWorld->screen.sprite->tileJob->dst);
        task_resume(&gWorld->cur->task);
        gWorld->tileWindow->tileHeaps[0] =
            battle_script_create_text(gWorld->cur, 0, (u32)BG_TILES(1, 1), 511 * TILE_SIZE_4BPP, 12);
        gWorld->tileWindow->tileHeaps[1] =
            battle_script_create_text(gWorld->cur, 1, (u32)BG_TILES(2, 22), 490 * TILE_SIZE_4BPP, 12);
        battle_script_init_text_layer(gWorld->cur, 0, 2, 15, gWorld->tileWindow->tilemap, 0,
                                      896 * TILE_SIZE_4BPP, 15);

        gWorld->turnFlags.menuOpen = 0;
        battle_script_start_main(gWorld->cur, gBattles[gWorld->battle].script);

        task->fn = battle_setup_wait_script;
    }
}

/* Starts the opening World.opening names: how the bros ran into the enemies on the field. */
void battle_opening_start(struct TaskNode *task)
{
    if (!(u8)is_unpacking())
    {
        struct ActorPart *part;
        struct Actor *partObj;
        struct Actor *obj;

        gWorld->mode.phase = BATTLE_PHASE_OPENING;
        task->obj = NULL;
        part = !gWorld->status.luigiLeads ? gWorld->slots[SLOT_MARIO] : gWorld->slots[SLOT_LUIGI];
        partObj = &part->body;

        if (part->body.mode.side == SIDE_HERO)
            task->obj = partObj;
        obj = task->obj;
        if (obj == NULL)
        {
            task->fn = battle_opening_end;
            battle_fade_in();
            late_task_add(battle_start_music, NULL);
        }
        else
        {
            switch (gWorld->opening)
            {
            case BATTLE_START_TOUCH:
                task->fn = battle_opening_end;
                battle_fade_in();
                late_task_add(battle_start_music, NULL);
                break;

            case BATTLE_START_STOMP:
                obj->work.vars[0] = 0;
                task->fn = opening_jump_start;
                break;

            case BATTLE_START_HAMMER:
                task->fn = opening_stun_start;
                break;

            case BATTLE_START_SPIKED:
                obj->work.vars[0] = 0;
                task->fn = opening_hurt_start;
                break;

            case BATTLE_START_SPIKE_GEAR:
                obj->work.vars[0] = 1;
                task->fn = opening_jump_start;
                break;

            case BATTLE_START_CAUGHT:
                task->fn = opening_trip_start;
                break;

            default:
                task->fn = battle_opening_end;
                battle_fade_in();
                late_task_add(battle_start_music, NULL);
                break;
            }
        }
    }
}

/* Loads the hit effects of all battlers. */
void load_all_slot_effects(void)
{
    s32 partIndex;

    load_effect_sprites(EFFECT_OPENING_HIT);

    for (partIndex = 0; partIndex < 8; partIndex++)
    {
        if (gWorld->loadedBlocks != NULL && partIndex >= 0 && partIndex <= 5)
        {
            struct ActorPart *part = gWorld->slots[partIndex];

            if ((part->body.mode.side == SIDE_ENEMY || part->body.mode.side == SIDE_HERO) &&
                part->setup != NULL)
            {
                load_effect_sprites(part->setup->defeatEffect);
            }
        }
    }
}

/* Puts the actor above the middle of the enemies, at the height of the tallest one. */
void actor_move_above_enemies(struct Actor *obj)
{
    s32 sumX = 0;
    s32 sumY = 0;
    s32 top = 0;
    s32 count = 0;
    s32 i;

    for (i = 0; i < 6; i++)
    {
        struct ActorPart *part = gWorld->slots[i];
        struct Actor *pose = &part->body;

        if (part->body.mode.side == SIDE_ENEMY)
        {
            s32 partTop;

            sumX += pose->baseX;
            sumY += pose->baseY;
            partTop = pose->baseZ + PIXELS(part->body.ofsZ);
            if (top < partTop)
                top = partTop;
            count++;
        }
    }

    sumX = DIV(sumX, count);
    sumY = DIV(sumY, count);
    obj->posX = sumX;
    obj->baseX = sumX;
    obj->posY = sumY;
    obj->baseY = sumY;
    obj->posZ = top;
    obj->baseZ = top;
}

/* Resource ids (sprite_load_tile_map): bits 12-15 pick the bank ((id >> 12) - 1), bits 0-11 the entry. */
#define RES_BANK_MASK 0xF000

/* Banks whose resources aren't preloaded with sprite_load_tile_map. */
#define RES_BANK_PRELOADS(bank) ((bank) != 0x2000 && (bank) != 0xB000 && (bank) != 0x4000 && (bank) != 0x7000)

/* In a preload list: ends the resource groups; single resource ids follow. */
#define PRELOAD_GROUPS_END 0xFFFF

/* Ends the single ids of a preload list. */
#define PRELOAD_LIST_END 0

/* The bonus for the Mushrooms the bros carry: 0.2, 0.2, 0.25 and 0.3 for each of the four kinds. */
static inline s32 mushrooms_bonus(void)
{
    s32 first =
        (gParty->items[ITEM_MUSHROOM] != ITEM_NEVER_HAD) ? gParty->items[ITEM_MUSHROOM] * FIXED(0.2) : 0;
    s32 sum = first;
    s32 total;

    if (gParty->items[ITEM_SUPER_MUSHROOM] != ITEM_NEVER_HAD)
        sum += gParty->items[ITEM_SUPER_MUSHROOM] * FIXED(0.2);
    if (gParty->items[ITEM_ULTRA_MUSHROOM] != ITEM_NEVER_HAD)
        sum += gParty->items[ITEM_ULTRA_MUSHROOM] * FIXED(0.25);

    if (gParty->items[ITEM_MAX_MUSHROOM] != ITEM_NEVER_HAD)
        total = sum + gParty->items[ITEM_MAX_MUSHROOM] * FIXED(0.3);
    else
        total = sum;

    return total / 256;
}

/* Damage of an attack: (attack * 0.4 - defense * 0.2) / 2, at least 2. */
static inline s32 hit_damage(s32 attack, s32 defense)
{
    s32 damage = attack * FIXED(0.4);

    damage -= defense * FIXED(0.2);
    damage /= (2 * FIXED(1));
    if (damage < 2)
        damage = 2;

    return damage;
}

/* The first strike hits all enemies, twice as hard after a jump on spikes with the gear for it
 * (obj->work.vars[0]). */
void opening_hit_enemies(struct Actor *obj)
{
    s32 slot;
    struct ActorPart *slotPart;
    struct Actor *target;
    s32 damage;
    s8 hitAction;

    for (slot = 0; slot < 6; slot++)
    {
        slotPart = gWorld->slots[slot];
        target = &slotPart->body;

        if (slotPart->body.mode.side == SIDE_ENEMY)
        {
            damage = hit_damage(obj->part->pow, target->part->def);
            if (obj->work.vars[0] != 0)
                damage *= 2;
            if (obj->part->gearEffect[WORN_BADGE] == GEAR_EFFECT_MUSHROOM_POW)
                damage = (damage > 0) ? damage + mushrooms_bonus() : damage - mushrooms_bonus();
            if (gWorld->flags.doubleDamage)
                damage *= 2;

            if (target->part->hp <= damage)
            {
                target->part->hp = 0;
                enemy_defeat(target);
            }
            else
            {
                target->part->hp -= damage;
            }

            number_popup(damage, TO_PIXELS(target->baseX), TO_PIXELS(target->baseY),
                         TO_PIXELS(target->baseZ) + target->ofsZ, 0, 11, NULL);
            effect_spawn_at(EFFECT_OPENING_HIT, BASE_PX(target), target);
            hitAction = target->part->setup->hurtAction;
            if (hitAction != REST_ACTION)
                hitAction = ENEMY_HURT;
            PLAY(target, hitAction);
        }
    }
}

static inline void show_part_scaled(struct Actor *obj, s32 index)
{
    struct ActorPart *part = gWorld->slots[index];
    struct Actor *slotObj = &part->body;
    s32 objSize;
    s32 slotSize;
    s32 scale;
    s32 ratio;

    if (part->body.mode.side == SIDE_ENEMY)
    {
        objSize = obj->part->stache;
        slotSize = slotObj->part->stache;
        scale = (obj->part->id == -1) ? 120 : 140;
        ratio = (scale * objSize) / slotSize;
        status_try_down(slotObj->part, ratio);
        PLAY_SPRITE(slotObj, ENEMY_STANDS, OWN_SPRITE);
    }
}

/* Fades the battle in, with its music after that. */
static inline void opening_fade_in(void)
{
    battle_fade_in();
    late_task_add(battle_start_music, NULL);
    gWorld->holdTimer = 4;
    gSys.oamHold = 1;
}

/* Counts the timer down; the enemies are hit when it runs out. */
static inline void opening_count_to_hit(struct TaskNode *task, struct Actor *obj)
{
    if (task->timer > 0)
    {
        if (--task->timer == 0)
            opening_hit_enemies(obj);
    }
}

/* BATTLE_START_HAMMER: the bro has stunned the enemies. How likely each one stays down depends on his stache
 * and theirs. */
void opening_stun_start(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    s32 anim;
    s32 part;

    anim = !gWorld->status.luigiLeads ? SPRITE_MARIO_DODGE_HAMMER : SPRITE_LUIGI_DODGE_HAMMER;
    PLAY_SPRITE_LOOP(obj, HAMMER_POSE_REST, anim);
    effect_spawn_at(EFFECT_SHAKE, BASE_PX(obj), obj);

    for (part = 0; part < 6; part++)
        show_part_scaled(obj, part);

    task->timer = 30;
    task->fn = opening_stun_fade_in;
}

/* BATTLE_START_SPIKED: the enemies have hit the bro. It costs him 1 to 3 HP, and he bounces home from the
 * enemies in four hops. */
void opening_hurt_start(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    s32 damage;
    s32 hpLeft;
    s32 hopX;
    s32 hopY;
    s32 anim;
    s16 *hp;
    s32 three;
    s32 *homeX;
    s32 (*div)(s32, s32);

    actor_move_above_enemies(obj);
    damage = rand_below(3, mt19937_next()) + 1;
    if (gWorld->flags.doubleDamage)
        damage <<= 1;

    hp = &obj->part->hp;
    if (*hp <= damage)
        hpLeft = 0;
    else
        hpLeft = (u16)*hp - damage;

    *hp = hpLeft;
    number_popup(damage, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ) + obj->ofsZ, 1,
                 11, NULL);
    anim = gHeroPoseSprites[0][1][HURT_UPWARDS];

    if (gWorld->status.luigiLeads)
        anim++;
    PLAY_SPRITE_LOOP(obj, ONLY_ACTION, anim);
    task->timer = 4;

    /* first hop: (home + 3 * position) / 4 */
    div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    homeX = &obj->part->homeX;
    three = 3;
    hopX = div(TO_PIXELS(*homeX + obj->baseX * three), 4);
    hopY = DIV(TO_PIXELS(obj->part->homeY + obj->baseY * three), 4);
    path_set_end(obj, hopX, hopY, 0, FIXED(1));
    path_set_jump(obj, PIXELS(7), TO_PIXELS(obj->baseZ) + 24);
    task->timer--;

    task->fn = opening_hurt_fade_in;
}

/* Each hop takes the bro 1/n of the way that is left, n being the hops left (task->timer). */
void opening_hurt_hop_home(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    s32 hopsLeft;
    s32 hopX;
    s32 hopY;

    if (path_step(obj) != 0)
        return;

    if (task->timer != 0)
    {
        hopsLeft = task->timer;

        /* (home + position * (n - 1)) / n, in whole pixels */
        hopX = DIV(TO_PIXELS(obj->part->homeX + obj->baseX * (hopsLeft - 1)), hopsLeft);
        hopY = DIV(TO_PIXELS(obj->part->homeY + obj->baseY * (hopsLeft - 1)), hopsLeft);
        path_set_end(obj, hopX, hopY, 0, FIXED(1));
        path_set_jump(obj, PIXELS(7), TO_PIXELS(obj->baseZ) + 20);
        task->timer--;
    }
    else
    {
        task->timer = 20;
        task->fn = opening_hurt_arrive;
    }
}

/* The bro is home: the battle starts, unless he had no HP left. */
void opening_hurt_arrive(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    struct ActorPart *head = obj->part;

    if (head->hp == 0)
    {
        head->battleFlags.goingDown = 1;
        late_task_add(hero_ko_start, obj);
        task->fn = opening_hurt_wait_ko;
        task->timer = 0;
        gWorld->ko.state = KO_DOWN;
        gWorld->ko.hero = ~obj->part->id;
    }
    else if (task->timer > 0)
    {
        task->timer = task->timer - 1;
    }
    else
    {
        PLAY_SPRITE_LOOP(obj, HERO_STAND, OWN_SPRITE);
        task->fn = battle_opening_end;
    }
}

/* BATTLE_START_CAUGHT: the bro has tripped. */
void opening_trip_start(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    s32 effectType;

    status_try_tripped(obj->part, 200);
    effectType = !gWorld->status.luigiLeads ? EFFECT_MARIO_TRIPS : EFFECT_LUIGI_TRIPS;
    effect_spawn_at(effectType, BASE_PX(obj), obj);
    task->timer = 60;

    task->fn = opening_trip_fade_in;
}

/* Waits until the bro is out. */
void opening_hurt_wait_ko(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (!obj->part->battleFlags.goingDown)
        task->fn = battle_opening_end;
}

void opening_hurt_fade_in(struct TaskNode *task)
{
    opening_fade_in();
    task->fn = opening_hurt_hop_home;
}

void opening_stun_fade_in(struct TaskNode *task)
{
    opening_fade_in();
    task->fn = opening_stun_wait;
}

/* Openings 1 and 5: the bro jumps from above the enemies to his place, and the enemies are hit after 20
 * frames. */
void opening_jump_start(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    struct ActorPart *head;
    s32 x;
    s32 y;

    actor_move_above_enemies(obj);
    head = obj->part;
    x = TO_PIXELS(head->homeX);
    y = TO_PIXELS(head->homeY);
    path_set_end(obj, x, y, 0, FIXED(1));
    path_set_jump(obj, PIXELS(6), TO_PIXELS(obj->baseZ) + 32);
    PLAY_ONCE(obj, HERO_JUMP);
    task->timer = 20;

    task->fn = opening_jump_fade_in;
}

/* Loads the effects of a list up to 0xFFFF, then its sprites up to 0, and returns from the function there. id
 * is the first entry, list the rest */
#define LOAD_SPRITE_LIST(list, id)   \
    if (id == PRELOAD_LIST_END)      \
    {                                \
        return;                      \
    }                                \
                                     \
    while (id != PRELOAD_GROUPS_END) \
    {                                \
        load_effect_sprites(id);     \
        id = *list;                  \
        list++;                      \
                                     \
        if (id == PRELOAD_LIST_END)  \
        {                            \
            return;                  \
        }                            \
    }                                \
                                     \
    for (;;)                         \
    {                                \
        id = *list;                  \
        list++;                      \
                                     \
        if (id == PRELOAD_LIST_END)  \
        {                            \
            return;                  \
        }                            \
                                     \
        load_sprite_tiles(id);       \
    }

/* Loads the effects and sprites a part template needs. Its first list, up to 0xFFFF, is skipped. */
void load_template_sprites(s32 index)
{
    const struct PartTemplate *tpl = &gPartTemplates[index];
    u16 *list = tpl->sequence;
    u16 entry;

    if (list == NULL)
        return;

    do
    {
        entry = *list;
        list++;
        if (entry == PRELOAD_LIST_END)
            return;
    } while (entry != PRELOAD_GROUPS_END);

    entry = *list;
    list++;
    LOAD_SPRITE_LIST(list, entry)
}

/* Does nothing. */
void world_slot_cmd_nop(void)
{
}

/* Loads the effects and sprites of the actor's attack, whose list starts after its first word. */
void load_attack_sprites(struct Actor *obj)
{
    const u16 *cursor = obj->attack->codes + 1;
    u16 item;

    if (cursor == NULL)
        return;

    item = *cursor++;
    LOAD_SPRITE_LIST(cursor, item)
}

/* The same for a list without that word. */
void load_actor_sprites(struct Actor *obj)
{
    const u16 *cursor = obj->attack->codes;
    u16 id;

    if (cursor == NULL)
        return;

    id = *cursor++;
    LOAD_SPRITE_LIST(cursor, id)
}

/* Does nothing. */
void load_attack_nop(void)
{
}

/* Loads the sprites of the bros running away. */
void load_flee_sprites(void)
{
    load_sprite_tiles(SPRITE_MARIO_FLEE);
    load_sprite_tiles(SPRITE_MARIO_ON_BACK_FLEE);
    load_sprite_tiles(SPRITE_LUIGI_FLEE);
    load_sprite_tiles(SPRITE_LUIGI_ON_BACK_FLEE);
    load_sprite_tiles(SPRITE_COIN);
}

/* Loads the picture and the effects of the item in use. index is not used. */
void load_item_sprites(u32 index)
{
    u32 effectIndex;
    u16 *preload;
    u16 resId;

    effectIndex = gWorld->usedItem->icon;
    load_sprite_tiles(effectIndex + SPRITE_ITEM);
    effectIndex = gWorld->item;
    load_effect_sprites(gItemEffects[effectIndex]);
    load_effect_sprites(gItemEffects[effectIndex]);
    preload = gItemSpriteList;
    if (preload == NULL)
        return;

    resId = *preload;
    preload++;
    LOAD_SPRITE_LIST(preload, resId)
}

/* Loads the hit effects of the enemy in a slot. */
void load_slot_effects(s32 slot)
{
    struct ActorPart *part;

    if (gWorld->loadedBlocks == NULL)
        return;
    if (slot < 0)
        return;
    if (slot > 5)
        return;

    part = gWorld->slots[slot];
    if ((part->body.mode.side == SIDE_ENEMY || part->body.mode.side == SIDE_HERO) && part->setup != NULL)
        load_effect_sprites(part->setup->defeatEffect);
}

/* The scripts go on, and so does the battle. */
void battle_opening_end(struct TaskNode *task)
{
    task_resume(&gWorld->cur->task);
    task->fn = battle_begin_rounds;
    task->fn(task);
}

/* Loads the hit effects. What was loaded before stays for the whole battle (mark_loaded_tiles). */
void battle_setup_load_effects(struct TaskNode *task)
{
    if (!(u8)is_unpacking())
    {
        mark_loaded_tiles();
        load_all_slot_effects();
        task->fn = battle_opening_start;
    }
}

/* Waits until the battle's script lets the battle start. */
void battle_setup_wait_script(struct TaskNode *task)
{
    if (gWorld->turnFlags.menuOpen)
    {
        gWorld->turnFlags.menuOpen = 0;
        task_pause(&gWorld->cur->task);
        task->fn = battle_setup_load_effects;
        task->fn(task);
    }
}

/* Puts SPRITE_WEIGHT_MARKS in the place of the one that held World.screen. */
void battle_setup_swap_sprite(struct TaskNode *task)
{
    if (!(u8)is_unpacking())
    {
        struct Sprite *node = gWorld->screen.sprite;

        sprite_block_free(node->tileJob->dst);
        node = sprite_new(0, SPRITE_WEIGHT_MARKS, 0, -1, -1, -1, -1);
        sprite_set_anim(node, 0, -1, NULL, 0);
        gWorld->screen.sprite = node;

        task->fn = battle_setup_start_script;
    }
}

/* Makes the eight sprites for the words (battle_word_show). */
void battle_setup_make_sprites(struct TaskNode *task)
{
    s32 i;
    struct Sprite *sceneObj;

    if (!(u8)is_unpacking())
    {
        for (i = 0; i < 8; i++)
            gWorld->sprites[i] = sprite_create(SPRITE_WORDS, 0, 2, 1);

        sceneObj = sprite_new(0, SPRITE_STAT_MARKS, 0, -1, -1, -1, -1);
        sprite_set_anim(sceneObj, 0, -1, NULL, 0);
        gWorld->screen.sprite = sceneObj;
        task->fn = battle_setup_swap_sprite;
    }
}

/* Lets the actor's state function run until it is done, then the next part is set up. */
void battle_setup_wait_part(struct TaskNode *task)
{
    struct Actor *actor = task->data;

    if (actor->state != NULL)
    {
        actor->state(actor);
        if (actor->state != NULL)
            return;
    }

    task->fn = battle_setup_init_parts;
}

void opening_trip_fade_in(struct TaskNode *task)
{
    opening_fade_in();
    task->fn = opening_trip_wait;
}

/* Then the bro stands again and the battle starts. */
void opening_stun_wait(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if (task->timer > 0)
    {
        task->timer = task->timer - 1;
    }
    else
    {
        PLAY_SPRITE_LOOP(obj, HERO_STAND, OWN_SPRITE);
        task->fn = battle_opening_end;
    }
}

/* The timer stops at 1, so the enemies are hit in the first frame after the fade began. */
void opening_jump_fade_in(struct TaskNode *task)
{
    if (task->timer > 1)
        task->timer--;
    else
        task->timer = 1;

    opening_fade_in();
    task->fn = opening_jump_rise;
}

void opening_trip_wait(struct TaskNode *task)
{
    if (task->timer > 0)
        task->timer = task->timer - 1;
    else
        task->fn = battle_opening_end;
}

/* Until the bro is at the top of his jump. */
void opening_jump_rise(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    path_step(obj);

    opening_count_to_hit(task, obj);
    if (obj->baseZ >= obj->posZ)
    {
        PLAY_ONCE(obj, HERO_FALL);
        task->fn = opening_jump_fall;
    }
}

/* Until he lands. */
void opening_jump_fall(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    opening_count_to_hit(task, obj);
    if (!path_step(obj))
    {
        PLAY(obj, HERO_LAND);
        task->fn = opening_jump_land;
    }
}

/* Until he stands. */
void opening_jump_land(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    opening_count_to_hit(task, obj);
    if (obj->sprite->flags.animDone)
    {
        PLAY_LOOP(obj, HERO_STAND);
        task->fn = opening_jump_wait_numbers;
    }
}

/* Waits until the enemies' numbers are gone. */
void opening_jump_wait_numbers(struct TaskNode *task)
{
    struct Actor *obj = task->obj;
    u16 t = task->timer;

    if (task->timer > 0)
    {
        s32 left = t - 1;

        task->timer = left;
        if ((u16)left == 0)
            opening_hit_enemies(obj);
    }
    else if (gWorld->displayFlags.popupBusy)
    {
        gWorld->displayFlags.popupBusy = 0;
    }
    else
    {
        task->fn = battle_opening_end;
    }
}

/* Makes the sprites of the battlers, the fixed actors and the pool of actors, all hidden. */
void battle_create_sprites(void)
{
    struct ActorPart *parts;
    struct Actor *objs;
    s32 i;

    parts = gWorkBuf->parts;
    for (i = 0; i < 8; i++)
    {
        struct Sprite *sprite = sprite_new(0, -1, 1, -1, -1, -1, -1);

        sprite->gfx.ownPalette = 1;
        parts[i].sprite = sprite;
        parts[i].body.sprite = sprite;
        sprite_list_remove(sprite);
    }

    objs = gWorkBuf->fixedObjs;
    for (i = 0; i < 8; i++)
    {
        struct Sprite *sprite = sprite_new(0, -1, 1, -1, -1, -1, -1);

        objs[i].sprite = sprite;
        sprite_list_remove(sprite);
    }

    objs = gWorkBuf->objPool;
    for (i = 0; i < 16; i++)
    {
        struct Sprite *sprite = sprite_new(0, -1, 1, -1, -1, -1, -1);

        objs[i].sprite = sprite;
        sprite_list_remove(sprite);
    }
}

/* Once a frame: copies the OBJ palettes the fader changed, moves the topmost tile upload on by a step
 * (unpacking, then copying), and sees whether anything is being unpacked. startLine is not used. */
void battle_update_vram(u8 startLine)
{
    u32 dirty;
    u16 *palDst;
    u16 *palSrc;
    struct DispEntry *upload;
    s32 state;
    s32 i;

    if (palette_fade_state(gWorld->fader) != PALETTE_FADE_NONE)
    {
        /* the OBJ palettes */
        dirty = (gSys.palMask >> 16) & gSys.objPalDirty & gWorld->usedPalettes;
        palDst = OBJ_PALETTE(0);
        palSrc = &gWorld->fader->palettes[16 * 16];
        while (dirty != 0)
        {
            if ((dirty & 1) != 0)
            {
                MEM_COPY(palDst, palSrc, PALETTE_SIZE);
            }

            dirty >>= 1;
            palDst += 16;
            palSrc += 16;
        }
    }

    gWorld->usedPalettes = 0;
    upload = gWorld->uploadTop;
    if (upload != NULL)
    {
        state = upload->job.state;
        if (state != UNPACK_DONE)
        {
            if (state == UNPACK_PENDING)
                submit_unpack_job(&upload->job);
        }
        else
        {
            switch (upload->mode)
            {
            case UPLOAD_CPU:
                MEM_COPY((u8 *)upload->job.dst + upload->srcOffset, upload->dst,
                         upload->tiles * TILE_SIZE_4BPP);
                break;
            case UPLOAD_DMA: /* at the next VBlank */
                dma_copy_or_queue((u8 *)upload->job.dst + upload->srcOffset, upload->dst,
                                  upload->tiles * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
                break;
            case UPLOAD_NONE:
                break;
            }

            if (upload == gWorkBuf->uploads)
                gWorld->uploadTop = NULL;
            else
                gWorld->uploadTop--;
        }
    }

    gWorld->displayFlags.unpackBusy = 0;

    for (i = 0; i < 32; i++)
    {
        if (gUnpackQueue[i] != NULL)
        {
            gWorld->displayFlags.unpackBusy = 1;
            break;
        }
    }
}

/* Loads the tile maps of a list: effects up to PRELOAD_GROUPS_END, then sprites up to 0. */
void load_listed_tile_maps(u16 *list)
{
    s32 count;
    s32 stop;
    s32 none;
    u32 mask;
    u32 bank;
    const u16 *group;
    u16 code;
    u16 id;

    if (list == NULL)
        return;

    code = *list;
    list++;
    if (code == 0)
        return;

    if (code != PRELOAD_GROUPS_END)
    {
        none = -1;
        stop = PRELOAD_GROUPS_END;
        do
        {
            group = (const u16 *)fx_script_sprites(&count, code);
            count--;
            while (count != none)
            {
                id = group[count];
                if (id != 0)
                {
                    mask = RES_BANK_MASK;
                    bank = mask & id;

                    if (RES_BANK_PRELOADS(bank))
                        sprite_load_tile_map(0, id, -1, 1);
                }

                count--;
            }

            code = *list;
            list++;
            if (code == 0)
                return;
        } while (code != stop);
    }

    for (;;)
    {
        id = *list;
        list++;
        if (id == 0)
            return;

        mask = RES_BANK_MASK;
        bank = mask & id;

        if (RES_BANK_PRELOADS(bank))
            sprite_load_tile_map(0, id, -1, 1);
    }
}

/* Unpacks tiles and copies them to VRAM: `packed` goes to `unpackBuf` (NULL: World.tileBank), and from
 * srcOffset on to `dst` in the way `mode` says. With UPLOAD_NONE it is unpacked straight to `dst`. A
 * negative size means all of it. */
void queue_tile_upload(u32 mode, void *packed, void *dst, s32 size, void *unpackBuf, u32 srcOffset)
{
    struct DispEntry **top;
    struct DispEntry *next;
    struct DispEntry *entry;

    top = &gWorld->uploadTop;
    next = *top;
    if (next != NULL)
        next = next + 1;
    else
        next = gWorkBuf->uploads;

    *top = next;
    entry = gWorld->uploadTop;
    entry->mode = mode;
    entry->dst = dst;
    entry->srcOffset = srcOffset;
    entry->tiles = (size < 0 ? read_packed_length(packed) : size) >> 5;
    entry->job.src = packed;

    if (mode != UPLOAD_NONE)
    {
        if (unpackBuf == NULL)
            entry->job.dst = gWorld->tileBank;
        else
            entry->job.dst = unpackBuf;
    }
    else
    {
        entry->job.dst = dst;
    }

    entry->job.state = UNPACK_PENDING;
}

/* loads a block and puts it on the block list, unless it is there already */
static inline void load_listed_block(u32 id)
{
    struct BlockListEntry *entry;
    void *block;

    for (entry = &gWorkBuf->blocks[47]; entry->id != 0; entry--)
    {
        if (entry->id == id)
            return;
    }

    block = sprite_load_tiles(0, id, -1, 0);
    if (block != NULL && (u32)block < ROM_START)
    {
        entry->id = id;
        entry->block = block;
    }
}

/* Loads the tiles of all sprites an effect script uses. */
void load_effect_sprites(u16 code)
{
    s32 index;
    u16 id;
    const u16 *table = (const u16 *)fx_script_sprites(&index, code);

    for (index--; index != -1; index--)
    {
        id = table[index];
        if (id != 0)
            load_listed_block(id);
    }
}

/* Loads the tile maps of all sprites an effect script uses. */
void load_effect_tile_maps(u16 code)
{
    s32 count;
    const u16 *table;

    table = (const u16 *)fx_script_sprites(&count, code);
    count--;
    while (count != -1)
    {
        u32 item = table[count];

        if (item != 0)
        {
            if (RES_BANK_PRELOADS(item & RES_BANK_MASK))
                sprite_load_tile_map(0, item, -1, 1);
        }

        count--;
    }
}

/* Releases the tiles loaded since mark_loaded_tiles. */
void release_added_tiles(void)
{
    struct BlockListEntry *entry = gWorld->loadedBlocks;

    if (entry != NULL && entry->id != 0)
    {
        do
        {
            if (entry->block != NULL)
                sprite_block_free(entry->block);

            entry->id = 0;
            entry->block = NULL;
            entry--;
        } while (entry->id != 0);
    }
}

s32 always_true(void)
{
    return 1;
}

/* Releases the tiles of one sprite if they were loaded since mark_loaded_tiles. Returns whether they
 * were. */
bool release_sprite_tiles(u32 code)
{
    struct BlockListEntry *entry;
    struct BlockListEntry *head = gWorld->loadedBlocks;

    if (head != NULL)
    {
        for (entry = head; entry->id != 0; entry--)
        {
            if (entry->id == code)
            {
                struct BlockListEntry *prev;

                sprite_block_free(entry->block);
                while (entry->id != 0)
                {
                    prev = entry - 1;
                    entry->id = prev->id;
                    entry->block = prev->block;
                    entry = prev;
                }

                return true;
            }
        }
    }

    return false;
}

/* What is loaded now stays when release_added_tiles runs. Returns true, and does nothing, while something is
 * being unpacked. */
bool mark_loaded_tiles(void)
{
    struct BlockListEntry *freeEntry;

    if (gWorld->displayFlags.unpackBusy)
        return true;

    freeEntry = &gWorkBuf->blocks[47];
    while (freeEntry->id != 0)
        freeEntry--;

    gWorld->loadedBlocks = freeEntry;
    return false;
}

/* Loads the tile map of a sprite, unless its kind has none. */
void load_sprite_tile_map(u32 code)
{
    if (code != 0)
    {
        if (RES_BANK_PRELOADS(code & RES_BANK_MASK))
            sprite_load_tile_map(0, code, -1, 1);
    }
}

/* Loads the tiles of a sprite, unless they are there. */
void load_sprite_tiles(u32 key)
{
    struct BlockListEntry *entry;
    u32 block;

    if (key != 0)
    {
        for (entry = &gWorkBuf->blocks[47]; entry->id != 0; entry--)
        {
            if (entry->id == key)
                return;
        }

        block = (u32)sprite_load_tiles(0, key, -1, 0);

        if (block != 0)
        {
            if (block < ROM_START)
            {
                entry->id = key;
                entry->block = (void *)block;
            }
        }
    }
}

/* Whether tiles are still being unpacked. */
u32 is_unpacking(void)
{
    if (gWorld->displayFlags.unpackBusy)
        return 1;
    return 0;
}
