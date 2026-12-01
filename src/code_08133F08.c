#include "global.h"
#include "ram_routines.h"

struct SysHead0
{
    u16 unk0;
};

struct PartSprite
{
    u8 filler0[0xC];
    u16 anim;
    u8 filler0E[0x11 - 0x0E];
    u8 flags11;
    u8 flags12;
    u8 filler13[0x20 - 0x13];
    u8 frame20;
    u8 filler21[0x2C - 0x21];
    s16 unk2C;
};

struct Part
{
    u8 filler0[0x4];
    u32 unk4;
    struct PartSprite *sprite;
    struct SpriteNode *spriteNodes;
    s32 posA;
    s32 posB;
    s32 height;
    u8 filler1C[0x28 - 0x1C];
    struct Part *owner;
    struct Part *link;
    struct Part *next;
    u8 filler34[0x38 - 0x34];
    s32 baseA;
    s32 baseB;
    s32 baseH;
    s32 unk44;
    s32 unk48;
    void (*state)(struct Part *);
    u8 filler50[0x54 - 0x50];
    void (*ownerState)(struct Part *);
    u8 filler58[0x5C - 0x58];
    void *handler5C;
    void *handler60;
    void *handler64;
    void (*callback68)(struct Part *);
    u32 link6C;
    u8 filler70[0x74 - 0x70];
    u8 kind74;
    u8 filler75[0x76 - 0x75];
    u8 flags76;
    u8 flags77;
    u8 flags78;
    u8 flags79;
    u16 step7A;
    u16 size7C;
    struct Part *cand80;
    s32 targetA;
    s32 targetB;
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    s32 stepH;
    u8 filler98[0x9C - 0x98];
    s32 flag9C;
    s32 limA0;
    s32 limA4;
    s32 countA8;
    u16 timer;
    s16 velA;
    s16 velB;
    u16 velH;
    u8 filler0B4[0xD8 - 0xB4];
    s32 unkD8;
    s32 unkDC;
    s32 unkE0;
    u8 filler0E4[0xEC - 0xE4];
    s16 unkEC;
    u8 filler0EE[0x113 - 0xEE];
    u8 flag113;
};

struct SpriteNode
{
    struct SpriteNode *next;
    s32 x;
    s32 y;
    s32 h;
};

/* The task part_setup_render starts (task_create_list_48) to run part_refresh_tiles. */
struct PartTileTask
{
    u8 filler0[4];
    u32 active;             /* 0 ends the task */
    struct Part *part;
};

struct TileMap
{
    u8 filler0[0xC];
    u16 cells[16];          /* owner of each OBJ palette: 0xFFFF free, 0x1FFF lent to place_layer_tile */
};

extern u8 *gWorkBuf;
extern u8 gUnk_02000460[];
extern u8 gSys[];
extern struct TileMap *gModelCtx;

u32 query_contact(struct Part *obj);
void sprite_set_action(void *obj, u32 action, u32 arg, u32 extra);
s32 is_state_busy(void);
void wait_for_index(struct Part *obj);
void start_motion(struct Part *obj);
void sound_stop_song(u32 id);
void offset_three_words_camera(s32 *a, s32 *b, s32 *c, u32 d);
void set_slot_value(u32 id, s32 value);
void obj_list_remove(struct Part *obj);
void obj_release(struct Part *obj);
struct Part *obj_spawn(struct Part *part, u32 type, s32 x, s32 y, s32 h, u32 a, u32 b);
void effect_spawn_at(u32 id, s32 x, s32 y, s32 h, struct Part *owner);
struct SpriteNode *sprite_node_alloc(s32 x, s32 y, s32 h);
void part_setup_render(struct Part *obj);
void part_anim_wait(struct Part *obj);
void refresh_slot_flags(void);
void place_layer_tile(s32 x, s32 y, s32 z, s32 flag, u32 tile);

void part_land_check(struct Part *obj);
void part_owner_watch(struct Part *obj);
void part_owner_idle(struct Part *obj);
void part_offscreen(struct Part *obj);
void part_unlinked_idle(struct Part *obj);
void part_wait_ready_2(struct Part *obj);
void part_setup_sprite(struct Part *obj);
void part_motion_wait(struct Part *obj);
void part_update_nodes(struct Part *obj);

/* State of the shot part_launch_c fires: each frame it moves velA left and takes the y on the line
 * from its launch point (limA4, countA8) to its target (targetA, targetB). Once it is more than 32 px
 * past the left edge of the screen it is put back at x 0xF600 by its owner, taken off the object list
 * and goes on to part_land_check. */
void part_track(struct Part *obj)
{
    s32 screen[3];
    s32 spanX = obj->limA4 - obj->targetA;
    s32 spanY = obj->countA8 - obj->targetB;
    register s16 *speed asm("r4") = &obj->velA;

    obj->posA -= *speed;
    obj->posB = (obj->posA - obj->limA4) * spanY / spanX + obj->countA8;
    screen[0] = obj->posA / 0x100;
    screen[1] = obj->posB / 0x100;
    screen[2] = obj->height / 0x100;
    offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    if (screen[0] < -0x20)
    {
        obj->posA = 0xF600;
        obj->posB = obj->owner->unk44 - 0x600;
        obj->height = obj->owner->unk48 + 0x2A00;
        obj_list_remove(obj);
        obj->state = part_land_check;
    }
}

/* Checks the part for contact. With nothing touched it lands: halves velA, clears velB and velH, sets
   its action to 1 and plays slot 0x11F, puts its owner in action 0xC and the watch state, and the part
   goes to part_offscreen. Returns the contact result (0 when it landed). */
u32 part_check_contact(struct Part *obj)
{
    u32 contact = query_contact(obj);
    u32 ret;

    if (contact == 0)
    {
        obj->velA = obj->velA / 2;
        obj->velB = contact;
        obj->velH = contact;
        sprite_set_action(obj, 1, 0, 0);
        set_slot_value(0x11F, -1);
        sprite_set_action(&obj->owner->sprite, 0xC, 0, 0);
        obj->owner->ownerState = part_owner_watch;
        obj->state = part_offscreen;
        ret = 0;
    }
    else
    {
        ret = contact;
    }
    return ret;
}

/* Falling part: each frame it drops posA by its velocity. Once posA is 10 pixels (0xA00 in 8.8) below
 * the owner's base height, the owner plays action 0xA, sets slot 0x2E to -1, goes idle, and the part is
 * released. */
void part_land_check(struct Part *part)
{
    part->posA -= part->velA;
    if (part->posA <= part->owner->baseH - 0xA00)
    {
        sprite_set_action(&part->owner->sprite, 0xA, 0, 0);
        set_slot_value(0x2E, -1);
        part->owner->ownerState = part_owner_idle;
        obj_release(part);
    }
}

/* Watches the part's sprite. While the sprite's flag bit 3 is clear, plays sound 0x7E when its animation
 * code (unk2C / 16) is 0x28. Once bit 3 is set the sprite is done: tells the owner (flag113), sets
 * flag bit 4 on the sprite and stops watching (state 0). */
void part_owner_watch(struct Part *obj)
{
    if ((obj->sprite->flags12 & 8) == 0)
    {
        if (obj->sprite->unk2C / 16 == 0x28)
        {
            set_slot_value(0x7E, -1);
        }
    }
    else
    {
        obj->owner->flag113 = 1;
        {
            u8 flags = obj->sprite->flags12;

            obj->sprite->flags12 = flags | 0x10;
        }
        obj->state = 0;
    }
}

/* Once the owner's sprite animation has finished (flags12 bit 3), plays action 0xD and moves on to
 * wait_for_index. */
void part_owner_idle(struct Part *owner)
{
    if (owner->sprite->flags12 & 8)
    {
        sprite_set_action(owner, 0xD, 0, 0);
        owner->state = wait_for_index;
    }
}

/* Once the part's sprite animation has finished (flags12 bit 3), plays action 0xD and moves on to
 * part_unlinked_idle. */
void part_owner_idle_b(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        obj->state = part_unlinked_idle;
    }
}

/* Clears the owner's flag113, sets flag9C from whether the linked part's owner has no
 * unkEC (-1 means none), then moves on to part_wait_ready_2. */
u32 part_check_link(struct Part *obj)
{
    obj->owner->flag113 = 0;
    if (obj->link->owner->unkEC == -1)
    {
        obj->flag9C = 0;
    }
    else
    {
        obj->flag9C = 1;
    }
    obj->state = part_wait_ready_2;
    return 1;
}

/*
 * Moves a flying part one frame: its position follows its base and velocity, and its vertical
 * velocity gains 0x20 each frame (gravity). Once its screen position is off the bottom edge (below
 * y 0x110) or the left edge (left of x -0x10), the part is released.
 */
void part_offscreen(struct Part *obj)
{
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    obj->posA = obj->baseA - obj->velA;
    obj->height = obj->baseH - (s16)obj->velH;
    obj->velH += 0x20;
    screenX = obj->posA / 0x100;
    screenY = obj->posB / 0x100;
    screenZ = obj->height / 0x100;
    offset_three_words_camera(&screenX, &screenY, &screenZ, 0);
    if (screenY > 0x110)
    {
        obj_release(obj);
    }
    else if (screenX < -0x10)
    {
        obj_release(obj);
    }
}

/* Waits while the part is still in its list (next is set). Once it has been unlinked, plays action 0xD
 * and moves on to wait_for_index. */
void part_unlinked_idle(struct Part *obj)
{
    if (obj->next == 0)
    {
        sprite_set_action(obj, 0xD, 0, 0);
        obj->state = wait_for_index;
    }
}

/* Waits until no state is busy, then starts the part's ready action (2) and moves on to part_setup_sprite. */
void part_wait_ready_2(struct Part *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = part_setup_sprite;
    }
}

/* Once the part's sprite animation has ended (flags12 bit 3), moves the part to the fixed targets
 * 0x8800 / 0x6800 at its base height, flags79 bit 5 set, speed 0x180, starts action 3, sets slot
 * value 0x6C to -1 and goes on to part_motion_wait. */
void part_setup_sprite(struct Part *obj)
{
    if (obj->sprite->flags12 & 8)
    {
        u8 *flags;
        obj->targetA = 0x8800;
        obj->targetB = 0x6800;
        obj->targetH = obj->baseH;
        flags = &obj->flags79;
        *flags |= 0x20;
        obj->size7C = 0x180;
        obj->step7A = 0;
        start_motion(obj);
        sprite_set_action(obj, 3, 0, 0);
        set_slot_value(0x6c, -1);
        obj->state = part_motion_wait;
    }
}

/* Waits while the part's candidate (cand80) is still set. Once it is gone, stops the 0x6C song and
   starts the rest pose: action 4, or action 7 when flag9C is set. Sets a 10-frame timer, frame 0x10,
   and slot value 0x117 to -1, then goes on to part_anim_wait. */
void part_motion_wait(struct Part *obj)
{
    if (obj->cand80 == 0)
    {
        sound_stop_song(0x6C);
        if (obj->flag9C == 0)
        {
            sprite_set_action(obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 7, 0, 0);
        }
        obj->timer = 0xA;
        obj->sprite->frame20 = 0x10;
        set_slot_value(0x117, -1);
        obj->state = part_anim_wait;
    }
}

/*
 * Falls under gravity (targetH is the vertical speed, stepH the gravity, all
 * 8.8 fixed point). On reaching the ground: spawns effect 0x273D and sets
 * slot 0x8B, spawns a chain object 20 px left and 8 px up of the base
 * position with 19 sprite nodes (run by part_update_nodes), then plays
 * action 0xF and goes on to part_setup_render.
 */
void part_fly_drop(struct Part *obj)
{
    struct Part *chain;
    struct SpriteNode *node;
    struct SpriteNode *head;
    u16 *timer;
    s32 i;

    obj->height += obj->targetH;
    obj->targetH -= obj->stepH;
    if (obj->height <= 0)
    {
        effect_spawn_at(0x273D, obj->baseA / 0x100, obj->baseB / 0x100 + 2, obj->baseH / 0x100, obj);
        set_slot_value(0x8B, -1);

        chain = obj_spawn(obj->owner, 0, obj->baseA / 0x100 - 0x14, obj->baseB / 0x100 - 8,
                          obj->baseH / 0x100, 1, 1);
        chain->next = obj->next;
        obj->next = chain;
        chain->limA4 = 0;
        chain->link6C = obj->link6C;
        chain->link = obj->link;
        chain->targetA = chain->posA;
        chain->targetB = chain->posB;
        chain->velA = 0;
        timer = &obj->timer;
        /* push 19 nodes, all at the chain's base position */
        for (i = 0; i < 19; i++)
        {
            node = sprite_node_alloc(chain->baseA, chain->baseB, chain->baseH);
            head = chain->spriteNodes;
            node->next = head;
            chain->spriteNodes = node;
        }
        chain->state = part_update_nodes;

        sprite_set_action(obj, 0xF, 0, 0);
        *timer = 1;
        obj->state = part_setup_render;
    }
}

/* Task started by part_setup_render. While the part has chain objects (part->next list), redraws
   the background under each chain and under each of its trail nodes as sprites (place_layer_tile,
   two tiles each from tile 0x200). Once the chains are gone, it restores OBJ palette 15
   (gUnk_02000460, saved in gWorkBuf + 0x3CD0) and the palette owners part_setup_render changed,
   frees the palettes place_layer_tile borrowed, and ends. */
void part_refresh_tiles(struct PartTileTask *task)
{
    struct Part *part;
    struct Part *chain;
    struct SpriteNode *node;
    u32 tile;
    s32 i;

    part = task->part;
    if (part->next != 0)
    {
        tile = 0x200;
        refresh_slot_flags();
        for (chain = part->next; chain != 0; chain = chain->next)
        {
            /* the chain itself starts like a node (spriteNodes, then its position) */
            for (node = (struct SpriteNode *)&chain->spriteNodes; node != 0; node = node->next)
            {
                place_layer_tile(node->x / 0x100, node->y / 0x100, node->h / 0x100, 1, tile);
                tile += 2;
            }
        }
    }
    else
    {
        MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(gWorkBuf + 0x3CD0, gUnk_02000460, 0x20);
        ((struct SysHead0 *)gSys)->unk0 |= 0x8000;
        gModelCtx->cells[15] = gModelCtx->cells[14];
        gModelCtx->cells[14] = gModelCtx->cells[13];
        for (i = 0; i < 15; i++)
        {
            if (gModelCtx->cells[i] == 0x1FFF)
            {
                gModelCtx->cells[i] = 0xFFFF;
            }
        }
        task->active = 0;
    }
}

/* After the drop, every limA0 frames (counted in countA8) spawns one more chain object 20 px left
   and 8 px up of the base position with 19 sprite nodes (run by part_update_nodes), counting the
   chains in timer; once timer passes flag9C, plays action 0x10 and goes on to wait_for_index. */
void part_spawn_timed(struct Part *obj)
{
    struct Part *chain;
    struct SpriteNode *node;
    struct SpriteNode *head;
    s32 i;

    obj->countA8 += 1;
    if (obj->countA8 >= obj->limA0)
    {
        obj->countA8 = 0;
        obj->timer += 1;
        if ((s16)obj->timer <= obj->flag9C)
        {
            chain = obj_spawn(obj->owner, 0, obj->baseA / 0x100 - 0x14, obj->baseB / 0x100 - 8,
                              obj->baseH / 0x100, 1, 1);
            chain->next = obj->next;
            obj->next = chain;
            chain->flag9C = 0;
            chain->limA0 = 0;
            chain->limA4 = 0;
            chain->link6C = obj->link6C;
            chain->link = obj->link;
            chain->targetA = chain->posA;
            chain->targetB = chain->posB;
            chain->velA = 0;
            /* push 19 nodes, all at the chain's base position */
            for (i = 0; i < 19; i++)
            {
                node = sprite_node_alloc(chain->baseA, chain->baseB, chain->baseH);
                head = chain->spriteNodes;
                node->next = head;
                chain->spriteNodes = node;
            }
            chain->state = part_update_nodes;
        }
        else
        {
            sprite_set_action(obj, 0x10, 0, 0);
            obj->state = wait_for_index;
        }
    }
}


struct SpriteNode *sprite_node_release(struct SpriteNode *node);
void partner_link_update(struct Part *obj, struct Part *other, u32 mode);
struct Part *active_candidate(struct Part *owner);
/* One frame of a chain's orbit: its radius (flag9C, 8.8) grows by its speed (velA, +0x14 a frame),
   and the trail nodes are laid out on an ellipse around the orbit centre, trimmed where a node's y
   reaches 0x4000. The orbit links the object to its partner (or the partner's active candidate) when
   the radius reaches the partner's distance, and the object is released once the radius passes 0xC7. */
void part_update_nodes(struct Part *obj)
{
    struct SpriteNode *node;
    struct SpriteNode *prev;
    struct Part *partner;
    struct Part *cand;
    s32 *centerX;
    s32 *centerY;
    s32 radius;
    s32 i;
    s32 angle;
    s32 dxp;
    s32 dyp;
    s32 dist;
    u16 *radiusSpeed;

    radiusSpeed = (u16 *)&obj->velA;
    *radiusSpeed += 0x14;
    obj->flag9C += obj->velA;
    radius = obj->flag9C / 0x100;
    node = (struct SpriteNode *)&obj->spriteNodes;
    prev = node;
    if (radius == 10)
    {
        set_slot_value(0x8C, -1);
    }
    centerX = &obj->targetA;
    centerY = &obj->targetB;
    i = 0;
    while (node != 0)
    {
        angle = MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(i * 0x60, 0x14) + 0x50;
        node->x = obj->targetA + radius * (gCosineTable[angle & 0xFF] / 0x40);
        node->y = *centerY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2;
        if (node->y <= 0x4000)
        {
            prev->next = 0;
            if (node != 0)
            {
                do
                {
                    node = sprite_node_release(node);
                } while (node != 0);
            }
            break;
        }
        i++;
        prev = node;
        node = node->next;
    }

    partner = obj->link;
    dxp = (partner->baseA - *centerX) / 0x100;
    dyp = (partner->baseB - *centerY) / 0x100;
    dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
    if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseH >= 0 && partner->baseH <= 0x7FF && obj->limA0 == 0)
    {
        partner_link_update(obj, partner, 0xFF);
        obj->limA0 = 1;
    }
    cand = active_candidate(partner->owner);
    if (cand != 0)
    {
        partner = (struct Part *)((u8 *)cand + 8);
        dxp = (partner->baseA - *centerX) / 0x100;
        dyp = (partner->baseB - *centerY) / 0x100;
        dist = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt)(dxp * dxp + dyp * (dyp << 2));
        if (dist - 8 < radius && radius < dist - 8 + 0x10 && partner->baseH >= 0 && partner->baseH <= 0x7FF && obj->limA4 == 0)
        {
            partner_link_update(obj, partner, 0xFF);
            obj->limA4 = 1;
        }
    }
    if (radius > 0xC7)
    {
        obj_release(obj);
    }
}

