#include "global.h"
#include "ram_routines.h"

struct TwBit4
{
    u8 lo : 4;
    u8 b4 : 1;
    u8 rest : 3;
};

struct TwBit5
{
    u8 lo : 5;
    u8 b5 : 1;
    u8 rest : 2;
};

struct Lo2Bits
{
    u8 lo2 : 2;
    u8 rest : 6;
};

/* A node in one of the task lists in TaskState (list40..list50). run_task_list calls fn(node) once per frame;
   a node whose fn is 0 is taken off its list and returned to freeList. */
struct TaskNode
{
    struct TaskNode *next;
    void *fn;    /* per-frame callback */
    void *obj;   /* object the callback works on */
    void *data;
    u16 timer;
};

/* A part's graphics info; tileBlockList is its list in the tile-block list table (load_table_entries). */
struct PartTable
{
    u8 filler0[2];
    u16 tileBlockList;
};

struct SpritePart
{
    u8 filler0[0x10];
    u8 *ptr10;
    u8 filler14[0x7E - 0x14];
    u8 mode;
    u8 filler7F[0xCD - 0x7F];
    s8 unkCD;
    u8 filler0CE[0xE4 - 0xCE];
    struct PartTable *table;
    u8 filler0E8[0xF0 - 0xE8];
    struct PartRunner *runner;
    u8 filler0F4[0x110 - 0xF4];
    u8 flags110;
};

struct PartRunner
{
    u8 filler0[0x10];
    void (*handler)(struct SpritePart *part);
    u8 filler14[0x1C - 0x14];
    u8 flags1C;
};

struct PartSlot
{
    u16 id;
    u8 flags;
    u8 pad3;
};

struct PartBlock
{
    u8 filler0[8];
    struct PartSlot slots[6];
};

struct SubInner
{
    u8 filler0[8];
    void *block8;
};

struct SubState
{
    u8 filler0[0x48];
    struct SubInner *inner48;
};

struct TaskState
{
    struct SubState *sub0;
    u8 filler4[0xA - 4];
    u8 unkA;
    u8 flagsB;
    u8 filler0C[0x1C - 0xC];
    u8 *unk1C;
    u8 filler20[0x3C - 0x20];
    struct TaskNode *freeList;
    struct TaskNode *list40;
    struct TaskNode *list44;
    struct TaskNode *list48;
    struct TaskNode *list4C;
    struct TaskNode *list50;
    u8 filler54[0x58 - 0x54];
    struct SpritePart *parts[8];
    u8 filler78[0x80 - 0x78];
    struct SpritePart *unk80;
    struct SpritePart *unk84;
    u8 filler88[0x1C0 - 0x88];
    u16 *unk1C0[8];
    u8 filler1E0[0x1F4 - 0x1E0];
    void *loadedBlocks; /* top of the loaded tile-block stack (gWorkBuf + 0x3660, growing down); NULL until set */
    u8 filler1F8[0x238 - 0x1F8];
    void *list238; /* free list of 16 0x10-byte nodes (gWorkBuf + 0x32E0) */
    u8 filler23C[0x240 - 0x23C];
    void *list240; /* free list of 128 0x1C-byte nodes (gWorkBuf + 0x24E0) */
    void *unk244;
    u32 unk248;
    void *unk24C;
    u8 *unk250;
    u8 filler254[0x25C - 0x254];
    u32 unk25C;
    u8 filler260[0x2B6 - 0x260];
    u16 unk2B6;
    u8 unk2B8;
    u8 unk2B9;
    u8 unk2BA;
    u8 unk2BB;
    u8 unk2BC;
    u8 unk2BD;
    u8 unk2BE;
    u8 flags2BF;
    u8 filler2C0[0x2D4 - 0x2C0];
    u16 unk2D4;
};

struct RingNode
{
    struct RingNode *next;
    u32 value;
    u8 filler8[8];
    u32 link;
    u8 filler14[0xE4 - 0x14];
    u16 *part;
};

struct RingHead
{
    u8 filler0[0xEC];
    s16 kind;
    u8 filler2[0x111 - 0xEE];
    u8 flags;
};

struct SpriteRec
{
    u8 filler0[0x12];
    u8 state;
};

struct RecBits
{
    u8 unk0 : 1;
    u8 mode : 2;
    u8 unk3 : 5;
};

struct SlideData
{
    u8 filler0[4];
    s32 posA; /* x, 1/256 px (oam_write_tiles takes it / 0x100) */
    s32 posB; /* y, 1/256 px, moved by step each frame */
    u8 filler0C[0x12 - 0x0C];
    s16 step;
    u8 filler14[0x16 - 0x14];
    u16 count;
};

struct SpriteObj
{
    u8 filler0[8];
    struct SpriteRec *rec;
    u8 filler0C[0x10 - 0x0C];
    s32 unk10;
    s32 unk14;
    s32 zSum;
    u8 filler1C[0x28 - 0x1C];
    struct RingHead *ring;
    u8 filler2C[0x38 - 0x2C];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    void *stateFn;
    u8 filler50[0x79 - 0x50];
    u8 flags;
    u8 filler7A[0x80 - 0x7A];
    u32 checkA;
    u8 filler84[0x94 - 0x84];
    u32 checkB;
    u8 filler98[0x9C - 0x98];
    u32 unk9C;
    u8 filler0A0[0xB2 - 0xA0];
    u16 stepZ;
};

extern struct TaskState *gWorld;

/* Free-list nodes in gWorkBuf (task_init_sprites links them) */
struct PoolNode1C
{
    struct PoolNode1C *next;
    u8 filler4[0x1C - 0x04];
};

struct PoolNode10
{
    struct PoolNode10 *next;
    u8 filler4[0x10 - 0x04];
};

void sprite_update_parts(struct TaskNode *task);
u32 lookup_or_alloc_13b4(u32 a, u16 id, s32 b, u32 c);
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
void task_begin_obj(struct TaskNode *task);
void obj_release(void *obj);
void task_wait_idle(struct TaskNode *task);
void obj_finish_anim(struct SpriteObj *obj);
void task_slide_back(struct TaskNode *task);
void popup_wave_step(void);
u8 motion_step(struct SpriteObj *obj);
u8 advance_height(struct SpriteObj *obj);
u8 step_motion(struct SpriteObj *obj);
void sprite_set_action(struct SpriteObj *obj, u32 action, u32 anim, u32 a3);
void effect_spawn_at(u32 type, s32 x, s32 y, s32 z, struct SpriteObj *owner);
void set_slot_value(u32 id, s32 value);
void set_cur_flags_pending(u32 flags);
void oam_write_tiles(void *tiles, s32 x, s32 y, u32 prio, u32 right);
u8 poll_flag_bd0(void);
u8 is_state_busy(void);
void release_block(void *block);
void set_flags_2_3(void *p);
u32 create_text_entry(void *obj, u32 a, u32 b, u32 c, u32 d);
void setup_bg_entry(void *obj, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g);
void reset_root_params(void *obj, u32 p);
void state_clear_mode_bit(void);
void run_obj_entry(u32 arg);
void state_set_flags_and_run(void);
void owner_wait_entry(void);
void state_show_and_scale(void);
void state_random_step(void);
void state_set_anim_and_draw(void);
void state_draw_pose(void);
extern const u8 gTaskPickTable[];
void reset_display(u32 a);
void load_table_entries(u32 code);
void clear_obj_bg_vram(void);
void destroy_map_obj(void *obj, u32 param);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void *create_map_object(void *mem, u32 prio, const void *tag, u32 cfg, u32 a, u32 b, u32 ptr);
extern const u8 gMapObjTag[];
void task_init_map(struct TaskNode *task);
extern u8 *gWorkBuf;
struct ModelCtx
{
    u8 filler0[8];
    u16 unk8;
    u8 filler0A[0x3C - 0xA];
    u8 *list3C;
};
extern struct ModelCtx *gModelCtx;
struct ObjBit2
{
    u8 lo2 : 2;
    u8 b2 : 1;
    u8 rest : 5;
};
void *create_obj_de4(u32 a, u32 id, u32 b, u32 c, u32 d, u32 e, u32 f);
void obj_load_record(void *rec, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *obj);
void obj_gfx_step(void *obj, void *list, u8 *count);
void release_obj_131c(void *obj);
extern u8 gSys[];
extern const u16 gTileHalfTable[];
extern const u8 gUnk_089F46B0[];
extern u8 gUnk_020003C0[];
void queue_display_entry(u32 kind, void *text, void *dst, u32 size, u32 a, u32 b);
void state_run_handler(void);

/* Counts the world's 8 battle parts whose mode (bits 1-2 of byte 0x7E: 1 = on the field, so
   targetable) is `mode`, leaving out those with flag 0x20 of flags110 set (skipped by every
   targeting loop as well). */
u32 count_parts_with_mode(u32 mode)
{
    u32 count = 0;
    struct TaskState *world = gWorld;
    s32 i;

    for (i = 0; i < 8; i++)
    {
        struct SpritePart *part = world->parts[i];

        if (((((u32)part->mode << 29) >> 30) == mode) && (part->flags110 & 0x20) == 0)
        {
            count++;
        }
    }
    return count;
}

/* Joins the rings headed by head_a and head_b (an empty ring's head stands in for its first node). Then finds
 * the first node of the joined ring whose part is set and copies its value into the link of each head whose
 * own part is clear. Returns early when no node's part is set. */
void list_splice_pair(struct RingNode *head_a, struct RingNode *head_b)
{
    struct RingNode *next_a = head_a->next;
    struct RingNode *link_b = head_b->next;
    struct RingNode *node;

    if (next_a == 0 || link_b == 0)
    {
        if (next_a == 0)
        {
            next_a = head_a;
        }
        if (link_b == 0)
        {
            link_b = head_b;
        }
        head_b->next = next_a;
        head_a->next = link_b;
    }

    node = head_a;
    for (;;)
    {
        if (*node->part != 0)
        {
            break;
        }
        node = node->next;
        if (node == head_a)
        {
            return;
        }
    }
    if (*head_a->part == 0)
    {
        head_a->link = node->value;
    }
    if (*head_b->part == 0)
    {
        head_b->link = node->value;
    }
}

/* Takes head out of its ring: every other node that links to head's value is pointed at its own value
   instead, the ring is closed up without head, and head's payload (at +8) is released. */
void task_list_remove(struct RingNode *head)
{
    if (head != 0)
    {
        struct RingNode *first = head->next;
        u8 *payload = (u8 *)head + 8;

        if (first != 0)
        {
            struct RingNode *node = first;
            struct RingNode *next;

            for (;;)
            {
                if (node->link == head->value)
                {
                    node->link = node->value;
                }
                next = node->next;
                if (next == head)
                {
                    break;
                }
                node = next;
            }
            node->next = first;
            head->next = 0;
        }
        obj_release(payload);
    }
}

/* Puts the sprite object into the idle-wait state: sets flag 0x10 and queues a task node running
   task_wait_idle on the list4C list, taken from the pool of free nodes. */
void task_spawn_wait_idle(struct SpriteObj *obj)
{
    u8 *flags = &obj->flags;
    struct TaskState *world;
    struct TaskNode *task;
    void *fn;

    *flags |= 0x10;
    world = gWorld;
    fn = (void *)task_wait_idle;
    task = world->freeList;
    world->freeList = task->next;
    task->next = world->list4C;
    task->fn = fn;
    task->timer = 0;
    world->list4C = task;
    task->obj = obj;
}

/* Runs the sprite's motion and height steps while their checks are set. Bit 4 of the flags
   stays set while a step is still going; once both have finished, the task ends. */
void task_wait_idle(struct TaskNode *task)
{
    u8 *flags;
    struct SpriteObj *obj = task->obj;
    u8 busy;

    flags = &obj->flags;
    ((struct TwBit4 *)flags)->b4 = 0;
    if (obj->checkA != 0)
    {
        if (motion_step(obj) == 0)
        {
            ((struct TwBit4 *)flags)->b4 = 1;
        }
    }
    if (obj->checkB != 0)
    {
        if (advance_height(obj) == 0)
        {
            ((struct TwBit4 *)&obj->flags)->b4 = 1;
        }
    }
    busy = obj->flags & 0x10;
    if (busy == 0)
    {
        task->fn = NULL;
    }
}

/* Takes a node from the free pool and pushes it onto the front of the list50 task list, with `next`
 * as its callback and `obj` as its owner. Returns the node. */
struct TaskNode *task_push_list_50(void *next, void *obj)
{
    struct TaskState *st = gWorld;
    struct TaskNode *node = st->freeList;

    st->freeList = node->next;
    node->next = st->list50;
    node->fn = next;
    node->timer = 0;
    st->list50 = node;
    node->obj = obj;
    return node;
}

/* Takes a node from the free pool and pushes it on the front of list4C, which run_task_list calls
   fn(node) on every frame. Returns the node so the caller can set timer and other fields. */
struct TaskNode *task_create_list_4c(void *fn, void *obj)
{
    struct TaskState *st = gWorld;
    struct TaskNode *node = st->freeList;

    st->freeList = node->next;
    node->next = st->list4C;
    node->fn = fn;
    node->timer = 0;
    st->list4C = node;
    node->obj = obj;
    return node;
}

/* Takes a free task node, sets its callback fn and owner obj, timer 0, and pushes it onto
   the list48 task list. Returns the new node. */
struct TaskNode *task_create_list_48(void *fn, void *obj)
{
    struct TaskState *world = gWorld;
    struct TaskNode *node = world->freeList;

    world->freeList = node->next;
    node->next = world->list48;
    node->fn = fn;
    node->timer = 0;
    world->list48 = node;
    node->obj = obj;
    return node;
}

/* Takes a node from the free pool, sets its per-frame callback fn and timer 0, and pushes it on
   the front of list44. Returns the node so the caller can set the owner and other fields. */
struct TaskNode *task_create_list_44(void *fn)
{
    struct TaskState *st = gWorld;
    struct TaskNode *node = st->freeList;

    st->freeList = node->next;
    node->next = st->list44;
    node->fn = fn;
    node->timer = 0;
    st->list44 = node;
    return node;
}

/* Takes a node off the free list, sets its per-frame callback to fn and its timer to 0, and pushes it
   onto the front of list40. */
struct TaskNode *task_create_list_40(void *fn)
{
    struct TaskState *tasks = gWorld;
    struct TaskNode *node = tasks->freeList;

    tasks->freeList = node->next;
    node->next = tasks->list40;
    node->fn = fn;
    node->timer = 0;
    tasks->list40 = node;
    return node;
}

/* Takes a node off the world's free list, sets its per-frame callback fn and timer, and pushes it onto the front of *list. */
struct TaskNode *list_add_task(struct TaskNode **list, void *fn)
{
    struct TaskState *world = gWorld;
    struct TaskNode *node = world->freeList;

    world->freeList = node->next;
    node->next = *list;
    node->fn = fn;
    node->timer = 0;
    *list = node;
    return node;
}

// Runs every task in the list in order. A task whose fn was cleared while it ran is unlinked
// from the list and pushed onto the world's free list.
void run_task_list(struct TaskNode **list)
{
    struct TaskNode *prev;
    struct TaskNode *node;
    struct TaskNode *next;

    prev = 0;
    node = *list;
    while (node != 0)
    {
        next = node->next;

        if (node->fn != 0)
        {
            ((void (*)(struct TaskNode *))node->fn)(node);
        }
        if (node->fn != 0)
        {
            prev = node;
        }
        else
        {
            if (prev != 0)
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
            {
                struct TaskState *pool = gWorld;

                node->next = pool->freeList;
                pool->freeList = node;
            }
        }
        node = next;
    }
}

/*
 * Once the sprite has stepped into place, starts its animation: action 0xC with the animation for
 * its ring kind (kind -1 has its own), sets the record's mode to 1, spawns effect 0x33 at the
 * sprite's position, and hands over to obj_finish_anim.
 */
void obj_start_anim(struct SpriteObj *obj)
{
    u32 anim;

    if (step_motion(obj) == 0)
    {
        s32 kind = obj->ring->kind;

        if (kind == -1)
        {
            anim = 0x2039;
        }
        else
        {
            anim = 0x2068;
        }
        sprite_set_action(obj, 0xC, anim, 0);
        ((struct RecBits *)&obj->rec->state)->mode = 1;
        effect_spawn_at(0x33, obj->posX / 0x100, obj->posY / 0x100, obj->posZ / 0x100, obj);
        obj->stateFn = (void *)obj_finish_anim;
    }
}

/* Ends a sprite's animation task once its record reports the animation done (state bit 3).
 * Starts the closing action for the sprite's ring kind (-1 has its own), sets the matching slot
 * value, clears the record's mode and the ring's bit 0, and drops the task's state function. */
void task_finish_anim(struct TaskNode *task)
{
    struct SpriteObj *obj = task->obj;

    if ((obj->rec->state & 8) != 0)
    {
        if (obj->ring->kind == -1)
        {
            sprite_set_action(obj, 1, 0x2039, 0);
            set_slot_value(0x14A, -1);
        }
        else
        {
            sprite_set_action(obj, 1, 0x2068, 0);
            set_slot_value(0x14E, -1);
        }
        ((struct RecBits *)&obj->rec->state)->mode = 0;
        set_cur_flags_pending(0x80000);
        ((struct RecBits *)&obj->ring->flags)->unk0 = 0;
        task->fn = 0;
    }
}

/* One frame of vertical motion: returns 1 while the object is in the air. Each frame the z step drops by
   0x5E and zSum = posZ + step; when zSum reaches the ground the step and zSum are cleared and it returns 0. */
u8 obj_step_z(struct SpriteObj *obj)
{
    u8 inAir;

    if (obj->posZ <= 0)
    {
        inAir = 0;
    }
    else
    {
        s32 newZ;

        obj->stepZ -= 0x5E;
        newZ = obj->posZ + (s16)obj->stepZ;
        obj->zSum = newZ;
        if (newZ <= 0)
        {
            obj->stepZ = 0;
            obj->zSum = 0;
            inAir = 0;
        }
        else
        {
            inAir = 1;
        }
    }
    return inAir;
}

/* Falls the task's object one frame (obj_step_z). Once it has landed the task moves on to
   task_begin_obj; while it is still in the air the task stays in this state. */
void task_step_z(struct TaskNode *task)
{
    if (obj_step_z(task->obj) == 0)
    {
        task_begin_obj(task);
    }
}

/* Slide task, first half: moves the object's y by step each frame and sets bit 1 of the world's
   flagsB while it moves. After count frames it turns to task_slide_back. */
void task_slide_step(struct TaskNode *task)
{
    struct SlideData *data = task->data;

    data->posB += data->step;
    oam_write_tiles(task->obj, data->posA / 0x100, data->posB / 0x100, 0xE, 0);
    {
        u8 *worldFlags = &gWorld->flagsB;

        *worldFlags |= 2;
    }
    data->count -= 1;
    if (data->count == 0)
    {
        data->count = 0x1E;
        task->fn = (void *)task_slide_back;
    }
}

/* Ends the object's current animation once bit 3 of its record state is set: plays the
 * idle action for this ring kind (-1 has its own), then clears the record's mode and the
 * object's state callback. */
void obj_finish_anim(struct SpriteObj *obj)
{
    if ((obj->rec->state & 8) != 0)
    {
        if (obj->ring->kind == -1)
        {
            sprite_set_action(obj, 1, 0x2039, 0);
        }
        else
        {
            sprite_set_action(obj, 1, 0x2068, 0);
        }
        ((struct RecBits *)&obj->rec->state)->mode = 0;
        obj->stateFn = 0;
    }
}

/* Slide task, second half: keeps the object drawn at its slid position and bit 1 of the world's
 * flagsB set while count runs down. Then it stops moving (step 0) and turns to popup_wave_step. */
void task_slide_back(struct TaskNode *task)
{
    struct SlideData *data = task->data;

    oam_write_tiles(task->obj, data->posA / 0x100, data->posB / 0x100, 0xE, 0);
    {
        u8 *worldFlags = &gWorld->flagsB;

        *worldFlags |= 2;
    }
    if ((s16)data->count > 0)
    {
        data->count = data->count - 1;
    }
    else
    {
        data->step = 0;
        data->count = 0x16;
        task->fn = (void *)popup_wave_step;
    }
}

void *menu_obj_init(void *obj, u32 kind, const void *tag, u32 flag);
void *init_sprite_object(void *obj);
void init_sprite_pools(void);
void clear_ewram_from_obj(void);
void set_irq_callback(u32 kind, void *cb);
void task_frame_update(void);
void task_wait_poll_flag(struct TaskNode *task);
extern const u8 gSpriteInitTag[];
extern const u8 gSpritePoolTag[];
void task_init_sprites(struct TaskNode *task)
{
    u32 *slot;
    u8 **sprites;
    s32 i;

    {
        u8 *sys = gSys;
        *(u32 *)(sys + 0x884) = 0;
    }
    slot = &gWorld->unk248;
    *slot = (u32)menu_obj_init(heap_alloc2(0x5C, 0, gSpriteInitTag, 0), 8, gSpriteInitTag, 8);
    gWorld->unk2D4 = 0;
    gWorld->unk2BC = 0x10;

    gWorld->freeList = (struct TaskNode *)(gWorkBuf + 0x1D00);
    for (i = 0; i < 71; i++)
    {
        struct PoolNode1C *pool = (struct PoolNode1C *)(gWorkBuf + 0x1D00);
        struct PoolNode1C *node = pool + i;

        node->next = &((struct PoolNode1C *)(gWorkBuf + 0x1D00))[i] + 1;
    }
    ((struct PoolNode1C *)(gWorkBuf + 0x1D00))[i].next = NULL;

    gWorld->list238 = gWorkBuf + 0x32E0;
    for (i = 0; i < 15; i++)
    {
        u8 *buf = gWorkBuf;
        u32 j = i * sizeof(struct PoolNode10);
        u32 offset = 0x32E0;

        *(struct PoolNode10 **)(buf + offset + j) = &((struct PoolNode10 *)(buf + 0x32E0))[i] + 1;
    }
    {
        u8 *buf = gWorkBuf;
        u32 j = i * sizeof(struct PoolNode10);
        u32 offset = 0x32E0;

        ((struct PoolNode10 *)(buf + offset + j))->next = NULL;
    }

    gWorld->list240 = gWorkBuf + 0x24E0;
    for (i = 0; i < 127; i++)
    {
        struct PoolNode1C *pool = (struct PoolNode1C *)(gWorkBuf + 0x24E0);
        struct PoolNode1C *node = pool + i;

        node->next = &((struct PoolNode1C *)(gWorkBuf + 0x24E0))[i] + 1;
    }
    ((struct PoolNode1C *)(gWorkBuf + 0x24E0))[i].next = NULL;

    {
        u8 *sys = gSys;
        gWorld->unk25C = *(u32 *)(sys + 0x8C4);
    }
    set_irq_callback(2, task_frame_update);
    sprites = &gWorld->unk250;
    *sprites = init_sprite_object(heap_alloc2(0x28C, 0, gSpritePoolTag, 0));
    init_sprite_pools();
    clear_ewram_from_obj();
    task->fn = (void *)task_wait_poll_flag;
}

/*
 * Waits until poll_flag_bd0 reports ready. Then it resets the display and the OBJ BG VRAM, replaces the
 * world's map object (freeing the old one) with a new one in the world's mode, and moves the task on to
 * task_init_map.
 */
void task_wait_poll_flag(struct TaskNode *task)
{
    if (poll_flag_bd0() == 0)
    {
        void **slot;
        void *mem;
        void *mapObj;
        u8 mode;

        reset_display((u32)gWorld->unk250);
        clear_obj_bg_vram();
        if (gWorld->unk24C != 0)
        {
            destroy_map_obj(gWorld->unk24C, 3);
        }
        slot = &gWorld->unk24C;
        mem = heap_alloc2(0x77C, 0, gMapObjTag, 0);
        mode = gWorld->unk2B8;
        mapObj = create_map_object(mem, 9, gMapObjTag, mode, 0x10, 0x50, gWorld->unk248);
        *slot = mapObj;
        task->fn = (void *)task_init_map;
    }
}

void *owner_init_state(void *owner, u32 prio, const void *data);
void free_task_state(void *state, u32 kind);
void set_flag_2_2(void *p);
void ensure_code_entry(u32 id);
void *alloc_list_entry(s32 kind, u32 size, u8 sub, u16 id);
u32 find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
extern const u8 gMapTableTag[];
extern u32 gTaskPickMaskTable[];

/* A gTaskPickMaskTable entry: the tile counts of the three part groups (kinds 0, 2 and 4). */
struct PickMask
{
    u32 tiles0 : 10;
    u32 tiles2 : 10;
    u32 tiles4 : 10;
    u32 unk30 : 2;
};
/* A battle part's template (0x2C bytes); tiles points at its tile-block list id first. */
struct PartTemplate
{
    u8 filler0[8];
    u16 *tiles;
    u8 fillerC[0x2C - 0xC];
};
extern const struct PartTemplate gPartTemplates[];
extern const u16 gPartSetupA;
extern const u16 gPartSetupB;

/* Sets up the map's task state: a random pick from gTaskPickTable (weighted by each entry's
   0x7F-masked first byte, the table index advancing as it goes), the three tile lists the
   pick's mask selects, and the part setups for the current block; then the task's update
   function. Does nothing when the map object already has its flag set. */
void task_init_map(struct TaskNode *task)
{
    void **slot;
    void *stateMem;
    u8 *pickTable;
    u8 *pickEntry;
    struct PartSlot *parts;
    struct PickMask maskCopy;
    u32 *worldMask;
    u32 *partTiles;
    u32 *maskPtr;
    s32 pickLeft;
    u32 pickWeight;
    u32 objSlotOut;
    s32 idx;

    if (*(s16 *)((u8 *)gWorld->unk24C + 0x1C) != 0)
    {
        return;
    }
    if (gWorld->unk244 != 0)
    {
        free_task_state(gWorld->unk244, 3);
    }
    slot = &gWorld->unk244;
    stateMem = heap_alloc2(0x34, 0, gMapTableTag, 0);
    *slot = owner_init_state(stateMem, 7, gMapTableTag);
    set_flag_2_2(gWorld->unk244);
    pickTable = (u8 *)gTaskPickTable + (gWorld->unk2B6 << 5);
    gWorld->unk1C = pickTable;
    pickWeight = pickTable[0] & 0x7F;
    pickLeft = 0x64;
    while (pickWeight < (u32)rand_below(pickLeft, mt19937_next()))
    {
        gWorld->unk2B6++;
        gWorld->unk1C += 0x20;
        pickLeft -= pickWeight;
        if (pickLeft < 0)
        {
            pickLeft = 0;
        }
        pickWeight = gWorld->unk1C[0] & 0x7F;
    }

    pickEntry = gWorld->unk1C;
    maskPtr = &gTaskPickMaskTable[pickEntry[2]];
    partTiles = (u32 *)((u8 *)gWorld + 0x2E0);
    parts = (struct PartSlot *)(pickEntry + 8);
    worldMask = (u32 *)((u8 *)gWorld + 0x2EC);
    *worldMask = *maskPtr;

    for (idx = 0;; idx++)
    {
        if ((parts[idx].flags & 0xE) == 0)
        {
            partTiles[0] = lookup_or_alloc_13b4(0, *gPartTemplates[parts[idx].id].tiles, ((struct PickMask *)maskPtr)->tiles0, 1);
            goto done1;
        }
        if (idx == 5)
        {
            partTiles[0] = (u32)alloc_list_entry(2, (((struct PickMask *)maskPtr)->tiles0 << 5) + 0x10, 0, 0);
            goto done1;
        }
    }
done1:

    for (idx = 0;; idx++)
    {
        if ((parts[idx].flags & 0xE) == 2)
        {
            partTiles[1] = lookup_or_alloc_13b4(0, *gPartTemplates[parts[idx].id].tiles, ((struct PickMask *)maskPtr)->tiles2, 1);
            goto done2;
        }
        if (idx == 5)
        {
            partTiles[1] = (u32)alloc_list_entry(2, (((struct PickMask *)maskPtr)->tiles2 << 5) + 0x10, 0, 0);
            goto done2;
        }
    }
done2:

    for (idx = 0, maskCopy = *(struct PickMask *)maskPtr;; idx++)
    {
        if ((parts[idx].flags & 0xE) == 4)
        {
            partTiles[2] = lookup_or_alloc_13b4(0, *gPartTemplates[parts[idx].id].tiles, maskCopy.tiles4, 1);
            goto done3;
        }
        if (idx == 5)
        {
            partTiles[2] = (u32)alloc_list_entry(2, (maskCopy.tiles4 << 5) + 0x10, 0, 0);
            goto done3;
        }
    }
done3:

    if (gWorld->unk2B9 != 3)
    {
        ensure_code_entry(gPartSetupB);
    }
    if (gWorld->unk2B9 != 2)
    {
        ensure_code_entry(gPartSetupA);
    }
    find_or_alloc_obj_slots(0, 0x7000, 0, 0, 0, &objSlotOut, 0xB);
    task->fn = (void *)sprite_update_parts;
}

void task_run_parts(struct TaskNode *task);
void place_from_table(u32 idx, u16 id, u32 flag);
void place_part_in_slot(u32 slot, s32 index, u32 x, u32 y, u32 a, u32 b, u32 c);
/*
 * Task step for the part sprites, skipped while a state is busy. It places every slot that is not
 * placed yet (flags bit 0 clear) from its table entry, then links the parts of each slot that has
 * flags 0x30 and whose runner is active into one ring with the other slots that share those flags.
 * Last it places the one or two parts that the world state (unk2B9) shows, sets unk80 and unk84 to
 * them, and hands the task on to task_run_parts.
 */
void sprite_update_parts(struct TaskNode *task)
{
    struct PartSlot *slots;
    struct SpritePart **parts;
    s32 i;
    s32 j;

    if (is_state_busy())
        return;
    slots = ((struct PartBlock *)gWorld->unk1C)->slots;
    for (i = 0; i < 6; i++)
    {
        if ((slots[i].flags & 1) == 0)
            place_from_table(i, slots[i].id, 1);
    }
    for (i = 0; i < 6; i++)
    {
        parts = gWorld->parts;
        if ((slots[i].flags & 0x30) != 0 && (parts[i]->runner->flags1C & 0x80) != 0)
        {
            for (j = 0; j < 6; j++)
            {
                if (i != j && (slots[j].flags & 0x30) == (slots[i].flags & 0x30))
                    list_splice_pair((struct RingNode *)parts[i], (struct RingNode *)parts[j]);
            }
        }
    }
    switch (gWorld->unk2B9)
    {
    case 0:
        place_part_in_slot(6, -1, 0x36, 0x5C, 0, 0, 0);
        place_part_in_slot(7, -2, 0x28, 0x7C, 0, 0, 0);
        gWorld->unk80 = gWorld->parts[6];
        gWorld->unk84 = gWorld->parts[7];
        break;
    case 1:
        place_part_in_slot(6, -1, 0x36, 0x5C, 0, 0, 0);
        place_part_in_slot(7, -2, 0x28, 0x7C, 0, 0, 0);
        gWorld->unk80 = gWorld->parts[6];
        gWorld->unk84 = gWorld->parts[7];
        break;
    case 2:
        place_part_in_slot(6, -1, 0x2F, 0x73, 0, 0, 0);
        gWorld->unk80 = gWorld->parts[6];
        gWorld->unk84 = 0;
        break;
    case 3:
        place_part_in_slot(7, -2, 0x2F, 0x73, 0, 0, 0);
        gWorld->unk80 = gWorld->parts[7];
        gWorld->unk84 = 0;
        break;
    }
    task->timer = 0;
    task->fn = (void *)task_run_parts;
}

u32 lookup_or_alloc_13b4(u32 a, u16 id, s32 b, u32 c);
void task_spawn_objects(struct TaskNode *task);
/* Task step after the part sprites are placed: runs the handler of each part that has one, one per
   step (the task resumes at the next part), then loads the picture palettes for the preview objects
   (gPictureArchive holds the pictures, gTileHalfTable their entry numbers) and hands on to task_spawn_objects. */
void task_run_parts(struct TaskNode *task)
{
    s32 index;
    struct SpritePart *part;
    void *next_fn;

    for (index = *(s16 *)&task->timer; index < 6; index++)
    {
        part = gWorld->parts[index];
        if (part->runner != 0 && part->runner->handler != 0)
        {
            part->runner->handler(part);
            task->timer = index + 1;
            task->data = (u8 *)part + 8;
            task->fn = (void *)state_run_handler;
            return;
        }
    }
    gWorld->sub0 = (struct SubState *)lookup_or_alloc_13b4(0, 0x700A, -1, 1);
    task->fn = (void *)task_spawn_objects;
    task->timer = 0;
    queue_display_entry(2, (u8 *)gUnk_089F46B0 + *(u32 *)(gUnk_089F46B0 + (gTileHalfTable[54] << 2)),
        (void *)0x06016800, 0x200, 0, 0);
    {
        void (*copy)(u8 *, u8 *, u32);
        u8 *paletteSrc;

        copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
        paletteSrc = (u8 *)gUnk_089F46B0 + *(u32 *)(gUnk_089F46B0 + (gTileHalfTable[(gSys[0x888] & 6) != 0 ? 56 : 55] << 2));
        copy(paletteSrc, gUnk_020003C0, 0x20);
    }
    *(u16 *)gSys |= 0x400;
    next_fn = (void *)task_spawn_objects;
    task->fn = next_fn;
}

void task_load_part_codes(struct TaskNode *task);
/* Waits until no state is busy, then builds the eight preview objects (sprites 0x700A..0x7011).
   Each one's frame list is copied into the table at gWorkBuf + 0x3A68, and the object is freed.
   The buffer's unk8 grows by the frames' span, and the parts that are in play (mode 2 or 4) get a
   random pose. Then the task moves on to task_load_part_codes. */
void task_spawn_objects(struct TaskNode *task)
{
    u8 frameCount;
    u32 span;
    u16 *out;
    s32 i;
    struct SpritePart *part;
    struct SpriteObj *pose;
    s32 poseFrames;
    s32 randomPose;

    if (is_state_busy() == 0)
    {
        out = (u16 *)(gWorkBuf + 0x3A68);
        for (i = 0; i < 8; i++)
        {
            u8 *obj = create_obj_de4(0, i + 0x700A, 0, -1, -1, -1, -1);

            obj_load_record(obj, 0, -1, 0, 0);
            sprite_update_cd0(obj);
            *(u16 *)obj = 0x78;
            *(u16 *)(obj + 2) = 0x50;
            frameCount = 0;
            obj_gfx_step(obj, gModelCtx->list3C, &frameCount);
            span = *(u16 *)(obj + 0x30);
            ((struct ObjBit2 *)(obj + 0x13))->b2 = 0;
            release_obj_131c(obj);
            gWorld->unk1C0[i] = out;
            *out = frameCount;
            out++;
            {
                u8 *frameRec = gModelCtx->list3C;

                frameCount--;
                if (frameCount != 0xFF)
                {
                    u16 attr;
                    u16 pos;

                    do
                    {
                        attr = *(u16 *)frameRec;
                        *out = *frameRec - 0x50;
                        out++;
                        *out = (attr & 0xFF00) | 0x400;
                        out++;
                        pos = *(u16 *)(frameRec + 2);
                        *out = (pos & 0x1FF) - 0x78;
                        out++;
                        *out = pos & 0xFE00;
                        out++;
                        *out = (*(s16 *)(frameRec + 4) & 0xFFF) | -0x4800;
                        out++;
                        frameRec = *(u8 **)(frameRec + 0x10);
                        frameCount--;
                    } while (frameCount != 0xFF);
                }
            }
        }
        gModelCtx->unk8 += span;
        release_block(gWorld->sub0);
        for (i = 0; i < 8; i += 2)
        {
            part = gWorld->parts[i];
            if ((part->mode & 6) == 4 || (part->mode & 6) == 2)
            {
                pose = (struct SpriteObj *)((u8 *)part + 8);
                poseFrames = *(u8 *)(part->ptr10 + 0x25);
                randomPose = rand_below(poseFrames, mt19937_next());
                sprite_set_action(pose, 0, 0, randomPose);
            }
            {
            s32 oddIndex = i + 1;

            part = gWorld->parts[oddIndex];
        }
            if ((part->mode & 6) == 4 || (part->mode & 6) == 2)
            {
                pose = (struct SpriteObj *)((u8 *)part + 8);
                poseFrames = *(u8 *)(part->ptr10 + 0x25);
                randomPose = rand_below(poseFrames, mt19937_next());
                sprite_set_action(pose, 0, 0, randomPose);
            }
        }
        task->fn = (void *)task_load_part_codes;
    }
}

/* Per hero (0/1), six rows of three action codes; ensure_code_entry loads each (code + 1 is its
   follow-up). */
extern const u16 gActionCodes[2][6][3];
void run_sequence(s32 index);
u32 lookup_or_alloc_14b8(u32 a, u32 id, s32 b, u32 c);
void state_fill_table_and_spawn(struct TaskNode *task);
/*
 * Loads the code entries (sprite and sound codes) the current stage needs, once the game state is
 * idle: the sequences of active parts, the common codes, the action codes for the first group
 * (unless world mode 3) and the +1 variants for the second group (unless world mode 2). Then it
 * loads the two tables and hands the task on to state_fill_table_and_spawn.
 */
void task_load_part_codes(struct TaskNode *task)
{
    s32 i;

    if (is_state_busy() == 0)
    {
        for (i = 0; i < 6; i++)
        {
            struct SpritePart *part = gWorld->parts[i];

            if ((part->mode & 6) == 4)
                run_sequence(*(s16 *)((u8 *)part + 0xEC));
        }
        ensure_code_entry(0x7001);
        ensure_code_entry(0x2083);
        if (gWorld->unk2B9 != 3)
        {
            s32 j;

            ensure_code_entry(0x2039);
            ensure_code_entry(0x2025);
            ensure_code_entry(0x203A);
            ensure_code_entry(0x203B);
            ensure_code_entry(0x203C);
            ensure_code_entry(0x203D);
            ensure_code_entry(0x2002);
            ensure_code_entry(0x2029);
            ensure_code_entry(0x203F);
            ensure_code_entry(0x2028);
            ensure_code_entry(0x203E);
            ensure_code_entry(0x202A);
            ensure_code_entry(0x202C);
            ensure_code_entry(0x2020);
            for (j = 0; j < 6; j++)
            {
                ensure_code_entry(gActionCodes[0][j][0]);
                ensure_code_entry(gActionCodes[0][j][1]);
                ensure_code_entry(gActionCodes[0][j][2]);
                ensure_code_entry(gActionCodes[1][j][0]);
                ensure_code_entry(gActionCodes[1][j][1]);
                ensure_code_entry(gActionCodes[1][j][2]);
            }
        }
        if (gWorld->unk2B9 != 2)
        {
            s32 k;

            ensure_code_entry(0x2068);
            ensure_code_entry(0x2054);
            ensure_code_entry(0x2069);
            ensure_code_entry(0x206A);
            ensure_code_entry(0x206B);
            ensure_code_entry(0x206C);
            ensure_code_entry(0x204F);
            ensure_code_entry(0x2058);
            ensure_code_entry(0x206E);
            ensure_code_entry(0x2057);
            ensure_code_entry(0x206D);
            ensure_code_entry(0x2059);
            ensure_code_entry(0x205B);
            ensure_code_entry(0x2021);
            for (k = 0; k < 6; k++)
            {
                ensure_code_entry(gActionCodes[0][k][0] + 1);
                ensure_code_entry(gActionCodes[0][k][1] + 1);
                ensure_code_entry(gActionCodes[0][k][2] + 1);
                ensure_code_entry(gActionCodes[1][k][0] + 1);
                ensure_code_entry(gActionCodes[1][k][1] + 1);
                ensure_code_entry(gActionCodes[1][k][2] + 1);
            }
        }
        load_table_entries(0x17B);
        load_table_entries(0x172);
        lookup_or_alloc_14b8(0, 0x8004, -1, 1);
        task->fn = (void *)state_fill_table_and_spawn;
    }
}

static inline u8 *task_pick_table(void)
{
    return (u8 *)gTaskPickTable;
}

/* Task step: once the state isn't busy, frees the sub-object's block, sets up the script owner
 * (unk244) again (two text entries in BG VRAM at 0x06004020 and 0x060082C0, its bg entry, flags2BF
 * bit 5 cleared), restarts it with word +4 of the gTaskPickTable entry picked earlier
 * (unk2B6, 0x20 bytes each) and moves the task on to state_clear_mode_bit. */
void task_free_blocks(struct TaskNode *task)
{
    s32 paramOffset = 4;
    u8 busy = is_state_busy();

    if (busy == 0)
    {
        struct TaskState **world = &gWorld;

        release_block((*world)->sub0->inner48->block8);
        set_flags_2_3((*world)->unk244);
        *(u32 *)((*world)->unk250 + 0x280) = create_text_entry((*world)->unk244, 0, 0x06004020, 0x3FE0, 0xC);
        *(u32 *)((*world)->unk250 + 0x284) = create_text_entry((*world)->unk244, 1, 0x060082C0, 0x3D40, 0xC);
        setup_bg_entry((*world)->unk244, 0, 2, 0xF, *(u32 *)((*world)->unk250 + 0x288), busy, 0x7000, 0xF);
        ((struct TwBit5 *)&(*world)->flags2BF)->b5 = 0;
        reset_root_params((*world)->unk244, *(u32 *)(task_pick_table() + paramOffset + ((*world)->unk2B6 << 5)));
        task->fn = (void *)state_clear_mode_bit;
    }
}

// Once the state isn't busy: takes parts[6] or parts[7] (by bit 0 of unk2BE) as the task's object
// when its mode is 1, then hands the task to the state handler chosen by unk2BA (0-5). With no
// object, index 0 or an index out of range it runs state_set_flags_and_run and waits for the owner.
void task_state_machine(struct TaskNode *task)
{
    u8 busy = is_state_busy();

    if (busy == 0)
    {
        struct SpritePart *part;
        u8 *partObj;
        struct SpriteObj *obj;
        u8 stateIndex;
        u32 animValue;
        u32 *animSlot;

        ((struct Lo2Bits *)&gWorld->unkA)->lo2 = 1;
        task->obj = (void *)(u32)busy; /* NULL */
        part = (gWorld->unk2BE & 1) == 0 ? gWorld->parts[6] : gWorld->parts[7];
        partObj = (u8 *)part + 8;
        if (((struct RecBits *)&part->mode)->mode == 1)
        {
            task->obj = partObj;
        }
        obj = task->obj;
        if (obj == 0)
        {
            goto wait_entry;
        }
        stateIndex = gWorld->unk2BA;
        if (stateIndex > 5)
        {
            goto default_entry;
        }
        else
        {
            switch (stateIndex)
            {
            case 0:
            wait_entry:
                task->fn = (void *)state_set_flags_and_run;
                run_obj_entry((u32)state_set_flags_and_run);
                task_create_list_4c(owner_wait_entry, 0);
                break;
            case 1:
                animSlot = &obj->unk9C;
                animValue = 0;
                goto anim_store;
            case 2:
                task->fn = (void *)state_show_and_scale;
                break;
            case 3:
                obj->unk9C = 0;
                task->fn = (void *)state_random_step;
                break;
            case 5:
                animSlot = &obj->unk9C;
                animValue = 1;
            anim_store:
                *animSlot = animValue;
                task->fn = (void *)state_set_anim_and_draw;
                break;
            case 4:
                task->fn = (void *)state_draw_pose;
                break;
            }
        }
    }
    return;
default_entry:
    task->fn = (void *)state_set_flags_and_run;
    run_obj_entry((u32)state_set_flags_and_run);
    task_create_list_4c(owner_wait_entry, 0);
}

/* Loads tile-block list 0x17B, then the list of every active world part (run_slot_script in
   code_08081DA4.c, inlined here and unrolled by two): parts 0-5 whose mode ((mode >> 1) & 3)
   is 1 or 2 and that have graphics info, once the loaded-block stack has been set up. */
void sprite_load_active_tables(void)
{
    s32 partIndex;

    load_table_entries(0x17B);
    for (partIndex = 0; partIndex <= 7; partIndex += 2)
    {
        if (gWorld->loadedBlocks != 0 && partIndex >= 0 && partIndex <= 5)
        {
            struct SpritePart *part = gWorld->parts[partIndex];
            u8 mode = part->mode & 6;

            if (mode == 4 || mode == 2)
            {
                if (part->table != 0)
                {
                    load_table_entries(part->table->tileBlockList);
                }
            }
        }
        {
            s32 nextIndex = partIndex + 1;

            if (gWorld->loadedBlocks != 0 && nextIndex >= 0 && nextIndex <= 5)
            {
                struct SpritePart *part = gWorld->parts[nextIndex];
                u8 mode = part->mode & 6;

                if (mode == 4 || mode == 2)
                {
                    if (part->table != 0)
                    {
                        load_table_entries(part->table->tileBlockList);
                    }
                }
            }
        }
    }
}

/* Centers obj on the world's six parts that are in mode 4 ((mode & 6) == 4): x and y become their
   average position, z the highest top among them (pose z plus the part's unkCD pixels). */
void sprite_sum_parts(struct SpriteObj *obj)
{
    s32 sumX = 0;
    s32 sumY = 0;
    s32 top = 0;
    s32 count = 0;
    s32 i;

    for (i = 0; i < 6; i++)
    {
        struct SpritePart *part = gWorld->parts[i];
        struct SpriteObj *pose = (struct SpriteObj *)((u8 *)part + 8);

        if ((part->mode & 6) == 4)
        {
            s32 partTop;

            sumX += pose->posX;
            sumY += pose->posY;
            partTop = pose->posZ + ((s32)part->unkCD << 8);
            if (top < partTop)
            {
                top = partTop;
            }
            count++;
        }
    }
    sumX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumX, count);
    sumY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumY, count);
    obj->unk10 = sumX;
    obj->posX = sumX;
    obj->unk14 = sumY;
    obj->posY = sumY;
    obj->zSum = top;
    obj->posZ = top;
}
