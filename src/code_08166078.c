#include "global.h"
#include "rope_jump.h"

extern u8 fill_rect_4bpp_clip[];
extern u8 span_fill_rows[];
extern u8 span_extents_line[];
extern u8 gUnk_08002BE8[];
extern u8 dot2x2_4bpp_clip[];
extern u8 gUnk_080026F0[];
extern u8 dot3x3_4bpp_clip[];
extern u8 line_3px_4bpp[];
extern u8 line_1px_4bpp[];

void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void dma_cancel_request(void *p);
void cpu_fast_set(const void *src, void *dst, u32 control);
void heap_free_b(void *p);
void obj_release_slots(u32 sprite);
void release_obj_131c(u32 handle);
void heap_free(void *p);
void text_state_free(void);
u32 smoothstep_lerp(s32 start, s32 end, s32 steps, s32 step);
u32 lerp_step_08164EE0(s32 start, s32 end, s32 steps, s32 step);
void write_var(u16 id, u16 value);
void tween_groups_set_flag_bit(u16 index, u8 value);
void obj_run_triples_free(void *obj, u32 flags);
void free_if_bit0(void *ptr, u32 flags);
void obj_run_children3_free(void *obj, u32 flags);
void obj_run_callbacks(void);
void set_flags_2_3(u8 *p);
void free_if_bit0_b(void *ptr, u32 flags);
void task_remove(void *node, u32 kind);
extern const u8 gClassEaf8[];
extern u8 gSys[];
extern u16 gUnk_02000050[]; // REG_BUF_BLDCNT; [2] is the copy of REG_BLDY
u8 timer_tick(void *timer);
void palette_fill(u32 v);
void slot_reset(u32 id);
void set_slot_target(u32 a, u32 b, u32 c);
void obj_copy_pos_to_shadow(void *src);
void obj_copy_end_points(struct Phase4Obj *obj);
void obj_key_state_update(struct Phase4Obj *obj);
void obj_phase4_step(struct Phase4Obj *obj);
void obj_set_mode_if_flag8(struct Phase4Obj *obj);
void obj_panel_sequence(u8 *obj);
void *heap_alloc2(u32 size, u32 flags, const u8 *tag, u32 zero);
void *obj_init_big(void *p, u32 kind);
void list_insert(void *list, void *node);
void obj_create_sprite_10(void *obj, u32 a, u32 b, u32 c, u32 d, u32 e);
void obj_set_table_and_init(void *obj, const void *table);
extern const u8 gClassEb28[];
extern const u8 gHeapTagFourChild0[];
extern const u8 gHeapTagFourChild1[];
extern const u8 gHeapTagFourChild2[];
extern const u8 gHeapTagFourChild3[];
extern const u8 gObjScript08216582[];
extern const u8 gObjScript08216578[];
extern const u8 gObjScript0821658c[];
extern const u8 gObjScript0821659a[];

/* An object made of four sprite children (art 0x5002); obj_create_four_children makes them in
 * the order A, B, C, D. */
struct FourChildObj
{
    void *childB;
    void *childA;
    void *childC;
    void *childD;
    const u8 *cls;
};

struct VtSlot
{
    s16 offset;
    u16 filler2;
    void (*fn)(void *, u32);
};
void obj_release_sprites(void *obj);
void obj_update_sprites(void *obj);
void obj_update_frame_flags(void *obj);
void obj_load_record(void *obj, u32 a, s32 b, u32 c, u32 d);
void obj_set_anim_from_offset(void *obj);
extern const u8 gFrameRecordOffsets[];
extern const u8 gKeyRecOffsets[];
u32 obj_dialog_step(u8 *obj);

/* One frame of a slide: returns 1 once the slide's frame counter (+0x9C) has passed its length
 * (+0x98). Otherwise it eases x and y from their start (+0x28, +0x2C) to their end (+0x90, +0x94)
 * with smoothstep_lerp, writes the negated results to the two sprites at +0x50 and +0x54, and counts
 * one frame. */
u32 obj_slide_advance(u8 *obj)
{
    if (*(s32 *)(obj + 0x9C) > *(s32 *)(obj + 0x98))
        return 1;
    *(s16 *)*(void **)(obj + 0x50) = -smoothstep_lerp(*(s32 *)(obj + 0x28), *(s32 *)(obj + 0x90), *(s32 *)(obj + 0x98), *(s32 *)(obj + 0x9C));
    *(s16 *)*(void **)(obj + 0x54) = -smoothstep_lerp(*(s32 *)(obj + 0x2C), *(s32 *)(obj + 0x94), *(s32 *)(obj + 0x98), *(s32 *)(obj + 0x9C));
    *(s32 *)(obj + 0x9C) += 1;
    return 0;
}

/* Sets up a slide for obj: its target position (obj+0x90 x, obj+0x94 y) is kept inside the screen,
 * with at least 4 px from the top-left and the object's width and height (obj+0x30, obj+0x34 in
 * 8 px tiles) inside 0xEC x 0x9C. Also sets the step count (obj+0x98), clears the progress
 * counter (obj+0x9C) and releases the two sprites the object holds. */
void obj_slide_setup(u8 *obj, s32 x, s32 y, s32 steps)
{
    s32 width;
    s32 height;

    *(s32 *)(obj + 0x9C) = 0;
    *(s32 *)(obj + 0x98) = steps;
    if (x <= 3)
        x = 4;
    if (y <= 3)
        y = 4;
    width = *(s32 *)(obj + 0x30) << 3;
    if (x + width > 0xEC)
        x = 0xEC - width;
    height = *(s32 *)(obj + 0x34) << 3;
    if (y + height > 0x9C)
        y = 0x9C - height;
    *(s32 *)(obj + 0x90) = x;
    *(s32 *)(obj + 0x94) = y;
    obj_release_slots(*(u32 *)obj);
    obj_release_slots(*(u32 *)(obj + 4));
}

static inline void obj_dma_flush(u8 *obj)
{
    dma_cancel_request(*(void **)(obj + 0x38));
    dma_copy_or_queue(*(void **)(obj + 0x20), *(void **)(obj + 0x38), 0x3000, 0x20, 0);
}

/* Runs one dialog step, then flushes the object's DMA copy (cancels its pending transfer and queues a new
   0x3000-byte copy). Returns the step's status. */
u32 obj_flush_anim(u8 *obj)
{
    u32 status;

    status = obj_dialog_step(obj);
    obj_dma_flush(obj);
    return status;
}

/* Clears a window's tile buffer (obj+0x20, 0x3000 bytes, filled with zero) and releases the two
 * tile slots the window holds (obj+0 and obj+4). */
void obj_release_tiles(u8 *win)
{
    u32 zero;

    zero = 0;
    cpu_fast_set(&zero, *(void **)(win + 0x20), 0x01000C00);
    obj_release_slots(*(u32 *)win);
    obj_release_slots(*(u32 *)(win + 4));
}

/* Releases a window's tile slots (obj_release_tiles) and, when flush is nonzero, also queues the
 * window's DMA flush (obj_dma_flush). Callers pass the window record (obj->win48 and similar). */
void obj_release_and_flush(u8 *win, u8 flush)
{
    obj_release_tiles(win);
    if (flush != 0)
        obj_dma_flush(win);
}

/* Flushes the object's tile buffer (obj+0x20) to VRAM at obj+0x38: cancels the transfer still
 * pending there and queues a new 0x3000-byte copy. */
void obj_flush_tiles(u8 *obj)
{
    dma_cancel_request(*(void **)(obj + 0x38));
    dma_copy_or_queue(*(void **)(obj + 0x20), *(void **)(obj + 0x38), 0x3000, 0x20, 0);
}

/* Returns p[1] + 2 kept within 3..12: the level of a state pair. The branch on p[1] is part of the original's code and has no effect on the result. */
s32 state_clamp_pair(u32 unused, u8 *p)
{
    s32 kind;
    s32 level;

    kind = p[1];
    if (kind == 2 || kind == 4 || kind == 5 || ++kind > 0xC)
    {
        level = p[1] + 2;
    }
    else
    {
        level = p[1] + 2;
    }
    if (level > 3)
    {
        if (level > 0xC)
            level = 0xC;
    }
    else
    {
        level = 3;
    }
    return level;
}

/* Returns state[0] + 4 kept within 3..30: the level of a state byte. The first argument is unused. */
s32 sub_08166200(u32 unused, u8 *state)
{
    s32 level;

    level = state[0] + 4;
    if (level > 3)
    {
        if (level > 0x1E)
            level = 0x1E;
    }
    else
    {
        level = 3;
    }
    return level;
}

/* Frees a text window (the win48 of a rope-jump object): clears its two tile counters, releases its
 * two object nodes (release_obj_131c) and the four heap blocks it owns, frees the shared text state,
 * and frees the window itself when flags bit 0 is set. */
void window_destroy(u8 *win, u32 flags)
{
    *(u16 *)*(void **)(win + 0x50) = 0;
    *(u16 *)*(void **)(win + 0x54) = 0;
    release_obj_131c(*(u32 *)win);
    release_obj_131c(*(u32 *)(win + 4));
    if (*(void **)(win + 0x48) != NULL)
        heap_free(*(void **)(win + 0x48));
    if (*(void **)(win + 0x44) != NULL)
        heap_free(*(void **)(win + 0x44));
    if (*(void **)(win + 0x1C) != NULL)
        heap_free(*(void **)(win + 0x1C));
    if (*(void **)(win + 0x24) != NULL)
        heap_free(*(void **)(win + 0x24));
    text_state_free();
    if ((flags & 1) != 0)
        heap_free_b(win);
}

/* When the object's flag at 0x34 is set, calls its span_fill_rows routine (found through the table
   pointer at 0x20, offset to span_fill_rows) with the sprite handles at +4 and +0xC and the low 16
   bits of arg as the mode. */
void rom_offset_call_a(u8 *obj, u32 arg)
{
    void (*draw)(void *, void *, u32);
    u32 mode;

    mode = (u16)arg;
    if (*(u8 *)(obj + 0x34) != 0)
    {
        draw = (void (*)(void *, void *, u32))(*(u8 **)(obj + 0x20) + ((u32)span_fill_rows - (u32)fill_rect_4bpp_clip));
        draw(*(void **)(obj + 4), *(void **)(obj + 0xc), mode);
    }
}

void rom_offset_call_b(u8 *obj, u32 base)
{
    /* When the object's flag at 0x34 is set, calls its draw routine (found through the table pointer at
       0x20, offset to the routine span_extents_line) three times at base, base + 8 and base + 0x10. */
    u32 routineOffset;

    if (*(u8 *)(obj + 0x34) != 0)
    {
        routineOffset = (u32)span_extents_line - (u32)fill_rect_4bpp_clip;
        ((void (*)(void *, u32))(*(u8 **)(obj + 0x20) + routineOffset))(*(void **)(obj + 0xc), base);
        ((void (*)(void *, u32))(*(u8 **)(obj + 0x20) + routineOffset))(*(void **)(obj + 0xc), base + 8);
        ((void (*)(void *, u32))(*(u8 **)(obj + 0x20) + routineOffset))(*(void **)(obj + 0xc), base + 0x10);
    }
}

/* If the object's flag byte at 0x34 is set, calls the routine at gUnk_08002BE8 in the object's copy of the
   4bpp drawing block (the copy's base is at 0x20) with the object's pointer from 0xC and the arguments
   10000 and -10000. */
void rom_offset_call_c(u8 *obj)
{
    void (*fn)(void *, u32, s32);

    if (*(u8 *)(obj + 0x34) != 0)
    {
        fn = (void (*)(void *, u32, s32))(*(u8 **)(obj + 0x20) + ((u32)gUnk_08002BE8 - (u32)fill_rect_4bpp_clip));
        fn(*(void **)(obj + 0xc), 10000, -10000);
    }
}

/* Writes entry `index` of the tilemap at obj+0x18. An entry packs three 5-bit fields into one halfword:
   tile (bits 0-4), pal (bits 5-9) and extra (bits 10-14). */
void tilemap_write_entry(u8 *obj, u32 index, u32 tile, u32 pal, u32 extra)
{
    u32 value;
    u16 *table;
    u16 *dst;

    value = (u16)tile;
    pal <<= 16;
    extra <<= 16;
    table = *(u16 **)(obj + 0x18);
    dst = (u16 *)((index << 1) + (u32)table);
    value |= pal >> 11;
    value |= extra >> 6;
    *dst = value;
}

/* Fills the 16-color palette at obj+0x18 with a ramp from black (color 0) toward (red, green, blue)
   in 16 steps, each color an RGB555 value from lerp_step_08164EE0; built two colors per loop pass
   on the stack and copied with one CpuFastSet of 8 words. */
void palette_fade16(u8 *obj, u32 red, u32 green, u32 blue)
{
    u16 colors[16];
    u32 red_end;
    u32 green_end;
    u32 blue_end;
    u32 step;
    u32 next;
    u16 *out;
    u32 r_even;
    u32 g_even;
    u32 b_even;
    u32 r_odd;
    u32 g_odd;
    u32 b_odd;

    red_end = (u16)red;
    green_end = (u16)green;
    blue_end = (u16)blue;
    step = 0;
    out = colors;
    do
    {
        r_even = lerp_step_08164EE0(0, red_end, 0x10, step);
        g_even = lerp_step_08164EE0(0, green_end, 0x10, step);
        b_even = lerp_step_08164EE0(0, blue_end, 0x10, step);
        g_even <<= 5;
        g_even |= r_even;
        *out = (b_even << 10) | g_even;
        next = step + 1;
        r_odd = lerp_step_08164EE0(0, red_end, 0x10, next);
        g_odd = lerp_step_08164EE0(0, green_end, 0x10, next);
        b_odd = lerp_step_08164EE0(0, blue_end, 0x10, next);
        g_odd <<= 5;
        g_odd |= r_odd;
        out[1] = (b_odd << 10) | g_odd;
        out += 2;
        step += 2;
    } while ((s32)step <= 15);
    cpu_fast_set(colors, *(void **)(obj + 0x18), 8);
}

/* Draws one 1-pixel line through the object's RAM copy of the 4bpp drawing code: line_1px_4bpp is
 * reached at its offset from fill_rect_4bpp_clip, from the code base at obj+0x20, and called with the
 * tile buffer (obj+4), a and b. */
void rom_offset_call_d(u8 *obj, u32 a, u16 b)
{
    void (*draw)(void *, u32, u32);

    draw = (void (*)(void *, u32, u32))(*(u8 **)(obj + 0x20) + ((u32)line_1px_4bpp - (u32)fill_rect_4bpp_clip));
    draw(*(void **)(obj + 4), a, b);
}

/* Draws one grid line through the grid child's routine copy: the routine is line_3px_4bpp, reached through the
   child's code base (+0x20) and called with the child's data (+4), args and kind. */
void obj_child_ram_call(u8 *grid, u32 args, u16 kind)
{
    void (*fn)(void *, u32, u32);

    fn = (void (*)(void *, u32, u32))(*(u8 **)(grid + 0x20) + ((u32)line_3px_4bpp - (u32)fill_rect_4bpp_clip));
    fn(*(void **)(grid + 4), args, kind);
}

/* Calls the dot2x2_4bpp_clip routine (4bpp 2x2 dot drawing) through the routine base at obj+0x20, passing obj's +4 pointer and the three args. */
void rom_offset_call_e(u8 *obj, u32 a, u32 b, u16 c)
{
    void (*fn)(void *, u32, u32, u32);

    fn = (void (*)(void *, u32, u32, u32))(*(u8 **)(obj + 0x20) + ((u32)dot2x2_4bpp_clip - (u32)fill_rect_4bpp_clip));
    fn(*(void **)(obj + 4), a, b, c);
}

/* Calls the 4bpp drawing routine gUnk_080026F0 (not named yet) with obj's drawing context (obj + 4) and
   a, b, c. The routine is found at its offset from fill_rect_4bpp_clip, the start of this code block, so
   the call still works where the block is loaded. */
void rom_offset_call_f(u8 *obj, u32 a, u32 b, u16 c)
{
    void (*fn)(void *, u32, u32, u32);

    fn = (void (*)(void *, u32, u32, u32))(*(u8 **)(obj + 0x20) + ((u32)gUnk_080026F0 - (u32)fill_rect_4bpp_clip));
    fn(*(void **)(obj + 4), a, b, c);
}

/* Calls dot3x3_4bpp_clip through the object's routine base (obj+0x20, relocated by the offset between
   dot3x3_4bpp_clip and fill_rect_4bpp_clip), with the object's context (obj+4) and the three arguments. */
void rom_offset_call_g(u8 *obj, u32 a, u32 b, u16 c)
{
    void (*fn)(void *, u32, u32, u32);

    fn = (void (*)(void *, u32, u32, u32))(*(u8 **)(obj + 0x20) + ((u32)dot3x3_4bpp_clip - (u32)fill_rect_4bpp_clip));
    fn(*(void **)(obj + 4), a, b, c);
}

// The original subtracts two symbol names that sit at the same ROM address; only one exists in
// config/symbols.txt, so the difference folds to 0 here.
extern void fill_rect_4bpp_clip_routine(void);

/* Calls fill_rect_4bpp_clip_routine through the object's routine base (obj+0x20), relocated by the
 * offset from fill_rect_4bpp_clip, with the object's context (obj+4) and the arguments a and b. */
void rom_offset_call_h(u8 *obj, u32 a, u16 b)
{
    void (*draw)(void *, u32, u32);

    draw = (void (*)(void *, u32, u32))(*(u8 **)(obj + 0x20) + ((u32)fill_rect_4bpp_clip_routine - (u32)fill_rect_4bpp_clip));
    draw(*(void **)(obj + 4), a, b);
}

/* Zeroes the object's 0x2000-byte buffer (the block at obj+4) with a fast fill: 0x800 words of 0. */
void obj_clear_buffer(u8 *obj)
{
    u32 zero;

    zero = 0;
    cpu_fast_set(&zero, *(void **)(obj + 4), 0x01000800);
}

/* Uploads the object's 0x2000-byte tile block from its source (obj+4) to its VRAM target (obj+0x10),
 * then writes the two scroll values (obj+0x24, obj+0x28) into the registers at obj+0x2C and obj+0x30. */
void obj_upload_tiles(u8 *obj)
{
    dma_copy_or_queue(*(void **)(obj + 4), *(void **)(obj + 0x10), 0x2000, 0x20, 0);
    *(u16 *)*(void **)(obj + 0x2C) = *(u32 *)(obj + 0x24);
    *(u16 *)*(void **)(obj + 0x30) = *(u32 *)(obj + 0x28);
}

/* Stores the object's scroll offset: X at obj+0x24, Y at obj+0x28 (read back by obj_upload_tiles). */
void obj_set_offset(u8 *obj, u32 scrollX, u32 scrollY)
{
    *(u32 *)(obj + 0x24) = scrollX;
    *(u32 *)(obj + 0x28) = scrollY;
}

/* Frees the heap buffers of a pair object: the one at +0x1C, the one at +8 if it was made, and the
   one at +0; flag bit 0 also frees the object itself. */
void obj_free_pair_bufs(u8 *obj, u32 flag)
{
    heap_free(*(void **)(obj + 0x1C));
    if (*(void **)(obj + 8) != NULL)
        heap_free(*(void **)(obj + 8));
    heap_free(*(void **)obj);
    if ((flag & 1) != 0)
        heap_free_b(obj);
}

/* Refreshes an object after its flags change: releases or updates its sprites (bit 0x2 of the halfword at
 * 0x6C picks release), updates its frame flags, then sets the sprite's four 2-bit priority fields to 3 when
 * value is more than 0x800 below the object's stored height at 0x3C, otherwise to 2. */
void obj_refresh_flags(u8 *obj, s32 value)
{
    struct PrioBits
    {
        u8 f0 : 2;
        u8 f1 : 2;
        u8 f2 : 2;
        u8 f3 : 2;
    } __attribute__((packed));
    u32 flags;
    u8 *sprite;

    flags = (u32)*(u16 *)(obj + 0x6C) << 16;
    if (flags != 0)
    {
        if (((flags >> 17) & 1) != 0)
            obj_release_sprites(obj);
        else
            obj_update_sprites(obj);
    }
    else
    {
        obj_update_sprites(obj);
    }
    obj_update_frame_flags(obj);
    if (value < *(s32 *)(obj + 0x3C) - 0x800)
    {
        struct PrioBits bits;

        sprite = *(u8 **)(obj + 0x10);
        bits = *(struct PrioBits *)(sprite + 0x1F);
        bits.f3 = 3;
        bits.f2 = 3;
        bits.f1 = 3;
        bits.f0 = 3;
        *(struct PrioBits *)(sprite + 0x1F) = bits;
    }
    else
    {
        struct PrioBits bits;

        sprite = *(u8 **)(obj + 0x10);
        bits = *(struct PrioBits *)(sprite + 0x1F);
        bits.f3 = 2;
        bits.f2 = 2;
        bits.f1 = 2;
        bits.f0 = 2;
        *(struct PrioBits *)(sprite + 0x1F) = bits;
    }
}

/*
 * Jump-rope figure: when its animation mode or facing has changed, loads the sprite record for
 * the pair (modes 0-3; mode 0 also sets bit 4 of the sprite's attr12). Draws the sprite behind the
 * rope (priority 3) while the figure is at y <= 0x87FF and in front of it (2) otherwise, then
 * updates its shadow for the jump height (obj_set_anim_from_offset).
 */
void obj_update_anim_state(struct GridObj *obj)
{
    s32 mode;
    const u8 *dirRecords;
    void *sprite;

    if (!(obj->mode56 == obj->mode58 && obj->dir52 == obj->unk54))
    {
        mode = obj->mode56;
        if (mode <= 3)
        {
            if (mode < 0)
                goto skip_record;
            sprite = obj->unk10;
            dirRecords = gFrameRecordOffsets + 4;
            obj_load_record(sprite, dirRecords[obj->dir52] + (gKeyRecOffsets + 1)[mode], 0, 0, 0);
            if (obj->mode56 == 0)
                *(u8 *)&((struct GridSprite *)obj->unk10)->attr12 |= 0x10;
        }
skip_record:
        ;
    }
    if ((s32)obj->unk20 <= 0x87FF)
    {
        *(u8 *)&((struct GridSprite *)obj->unk10)->prio1F |= 3;
    }
    else
    {
        s32 bits;
        s32 prio;

        bits = ((struct GridSprite *)obj->unk10)->prio1F;
        prio = -4;
        prio &= bits;
        prio |= 2;
        ((struct GridSprite *)obj->unk10)->prio1F = prio;
    }
    obj_set_anim_from_offset(obj);
}

/* Sets obj's class to gClassEb28 and gives it four 0x6C-byte children (kinds 3-6), each put in
 * list, with a sprite of art 0x5002 (A: anim 1, B: anim 2, both priority 3; C and D: anim 10,
 * priority 1) and its own object script. Returns obj. */
u32 obj_create_four_children(struct FourChildObj *obj, u8 *list)
{
    obj->cls = gClassEb28;
    obj->childA = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild0, 0), 3);
    list_insert(list, obj->childA);
    obj->childB = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild1, 0), 4);
    list_insert(list, obj->childB);
    obj->childC = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild2, 0), 5);
    list_insert(list, obj->childC);
    obj->childD = obj_init_big(heap_alloc2(0x6C, 0, gHeapTagFourChild3, 0), 6);
    list_insert(list, obj->childD);
    obj_create_sprite_10(obj->childA, 4, 0x5002, 0, 1, 3);
    obj_create_sprite_10(obj->childB, 4, 0x5002, 0, 2, 3);
    obj_create_sprite_10(obj->childC, 4, 0x5002, 0, 0xA, 1);
    obj_create_sprite_10(obj->childD, 4, 0x5002, 0, 0xA, 1);
    obj_set_table_and_init(obj->childA, gObjScript08216582);
    obj_set_table_and_init(obj->childB, gObjScript08216578);
    obj_set_table_and_init(obj->childC, gObjScript0821658c);
    obj_set_table_and_init(obj->childD, gObjScript0821659a);
    return (u32)obj;
}

void task_insert(void *node, u8 kind, const void *tag);
void timer_init_default(void *timer);
void timer_set(void *timer, u32 n);
void anim_task_start(void *task, u32 a, const u8 *b, u32 c, u32 d);
void game_var_write(s32 index, u8 value);
u16 read_var(u16 id);
u8 get_flag_bit(u32 id);
void clear_gate_flags(void);
void vram_load_packed(const void *src, void *dst);
void *obj_init_empty(void *obj);
void *window_obj_setup(void *obj, u32 layer, u32 charBlock, u32 screenBlock, u32 palette);
typedef union __attribute__((packed)) { u8 value; } ByteArg __attribute__((transparent_union));
void *tilemap_obj_init(void *obj, u16 layer, u16 charBlock, u16 screenBlock, u16 palette, s32 pool, ByteArg hasExtra);
void *create_obj_group_5005(void *obj);
void *create_obj_group_5001(void *obj);
void *obj_clear(void *obj, u16 flags);
void obj_set_pos(void *obj, u32 x, u32 y);
void obj_tween_step(void *tween);
u32 lookup_or_alloc_13b4(u32 bank, u32 id, s32 size, u32 reuse);
void lookup_or_alloc_14b8(u32 bank, u32 id, s32 size, u32 reuse);
u32 find_or_alloc_obj_slots(u32 a, u32 b, u32 c, u32 d, u32 e, void *f, s32 g);
void obj_create_sprite_14(void *obj, u32 a, u32 b, u32 c, u32 d, u32 e);
void obj_reset_flags(struct GridObj *obj);
void obj_set_frame_table(void *obj, const void *table);
void obj_set_child_tables(void *obj, const void *table_a, const void *table_b);
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
void cpu_set(const void *src, void *dst, u32 ctl);
void triple_set(void *dst, s32 a, s32 b, s32 c);
void obj_list_update_pos(void *list, u32 camX, u32 camY);
extern void path_step_main(void);
extern const u8 gClassEb10[];
extern const u8 gClassEb38[];
extern const u8 gClassEb48[];
extern const u8 gAnimData[];
extern const u8 gHeapTagRaw[];
extern u16 gUnk_0200000E[];
extern u16 gUnk_02000080[];

// One of the rope's 15 points (the path object's table).
struct RopePoint
{
    s32 x;
    s32 y;
    s32 z;
};

// init_vt_08cdeb38 (code_08167E7C.c), inlined: a rope turner.
static inline struct GridObj *rope_turner_init(struct GridObj *obj, const void *table)
{
    obj_init_big(obj, 1);
    obj->cls = (void *)gClassEb38;
    obj_create_sprite_10(obj, 4, 0x5001, 0, 0, 3);
    obj_create_sprite_14(obj, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init(obj, table);
    obj_update_anim_state(obj);
    return obj;
}

// init_vt_08cdeb48 (code_08167E7C.c), inlined: one of the brothers.
static inline struct GridObj *rope_brother_init(struct GridObj *obj, u32 sprite, const void *table)
{
    obj_init_big(obj, 0);
    obj->cls = (void *)gClassEb48;
    obj_reset_flags(obj);
    obj_create_sprite_10(obj, 0, sprite, 1, 0, 2);
    obj_create_sprite_14(obj, 0, 0x1000, 0, 0, 3);
    obj_set_table_and_init(obj, table);
    obj_set_frame_table(obj, gFrameRecordOffsets);
    obj_refresh_flags((u8 *)obj, 0);
    return obj;
}

// path_init (code_08167E7C.c), inlined: copies the path routines to RAM and clears the points.
static inline struct GridObj *rope_path_init(struct GridObj *obj, u32 a1, u32 a2, u32 a3)
{
    u32 size = (u32)fill_rect_4bpp_clip - (u32)path_step_main;
    void *p;
    u32 code;
    s32 i;

    p = heap_alloc_raw(0, size + 3, gHeapTagRaw);
    obj->path230 = p;
    code = ((u32)p + 3) & ~3;
    cpu_set(path_step_main, (void *)code, ((size / 4) & 0x1FFFFF) | 0x4000000);
    obj->path234 = (void *)code;
    for (i = 0; i < 15; i++)
    {
        triple_set((u8 *)obj + i * 12, 0, 0, 0);
        triple_set((u8 *)obj + 0xB4 + i * 12, 0, 0, 0);
        triple_set((u8 *)obj + 0x168 + i * 12, 0, 0, 0);
    }
    obj->unk21C = a1;
    obj->unk220 = a2;
    obj->unk224 = a3;
    return obj;
}

extern const u8 gBuildingArchitectureTiles[];
extern const u8 gUnknownNoiseTiles[];
extern const u8 gUnidentifiedDitherStrip082151f9[];
extern const u8 gUnidentifiedDitherStrip08215106[];
extern const u8 gHeapTagList[];
extern const u8 gHeapTagWindow[];
extern const u8 gHeapTagTilemap[];
extern const u8 gTaskData2[];
extern const u8 gHeapTagGroup5005[];
extern const u8 gHeapTagCam[];
extern const u8 gHeapTagFour[];
extern const u8 gHeapTagGroup5001[];
extern const u8 gHeapTagChildA[];
extern const u8 gHeapTagChildB[];
extern const u8 gHeapTagChildC[];
extern const u8 gHeapTagChildD[];
extern const u8 gHeapTagPath[];
extern const u8 gObjScript08215644[];
extern const u8 gObjScript08215652[];
extern const u8 gObjScript0821532a[];
extern const u8 gObjScript08215338[];
extern const u8 gObjScript0821535e[];
extern const u8 gObjScript0821536a[];
extern const u8 gObjScript08215660[];
extern const u8 gObjScript0821566e[];
extern const u8 gObjScript08215306[];
extern const u8 gObjScript08215318[];
extern const u8 gObjScript08215346[];
extern const u8 gObjScript08215352[];
struct Phase4Obj *scene_init_kind2(struct Phase4Obj *obj, u8 prio, const void *tag)
{
    s32 i;
    s32 bx;
    s32 bz;
    u32 slots;
    struct GridObj *task;
    u16 *reg;
    s32 ax;
    s32 az;
    s32 *p;
    s32 level;

    task_insert(obj, prio, tag);
    obj->cls = (const struct RopeJumpClass *)gClassEaf8;
    timer_init_default(&obj->wait);
    timer_set(&obj->wait, 0x20);
    anim_task_start(heap_alloc2(0x24, 0, gAnimData, 0), 8, gAnimData, 0, 0x20);
    obj->unk54 = 0;
    obj->state = 0;
    write_var(0x1CD8, 0);
    game_var_write(0x11, 0);
    obj->unk5C = read_var(0x1CDE);
    level = obj->unk5C;
    if (level > 1)
    {
        if (level > 5)
            level = 5;
    }
    else
    {
        level = 1;
    }
    obj->unk5C = level;
    obj->unk60 = level;
    obj->unk68 = 0;
    obj->flags = 0;
    if (!get_flag_bit(0x1F4))
        obj->flags |= 0x20;
    if (!get_flag_bit(0x1F5))
    {
        tween_groups_set_flag_bit(0x1F5, 1);
        obj->flags |= 0xC0;
    }
    obj->flags |= 0x11;
    clear_gate_flags();
    vram_load_packed(gBuildingArchitectureTiles, (void *)0x06000000);
    vram_load_packed(gUnknownNoiseTiles, (void *)0x06007000);
    if ((gSys[0x888] & 6) == 2)
        vram_load_packed(gUnidentifiedDitherStrip082151f9, gUnk_02000080);
    else
        vram_load_packed(gUnidentifiedDitherStrip08215106, gUnk_02000080);
    obj->unk1C = obj_init_empty(heap_alloc2(0x10, 0, gHeapTagList, 0));
    {
        void *window = window_obj_setup(heap_alloc2(0xA4, 0, gHeapTagWindow, 0), 1, 2, 0x17, 0xD);
        u16 winPrio;

        obj->win48 = window;
        winPrio = 0x6E;
        // the window's sound id is cleared, then set
        *(u16 *)((u8 *)window + 0xA2) = 0;
        *(u16 *)((u8 *)window + 0xA2) = winPrio;
    }
    obj->unk44 = tilemap_obj_init(heap_alloc2(0x38, 0, gHeapTagTilemap, 0), 2, 3, 0x1D, 0xE, 0, (u8)0);
    tilemap_write_entry(obj->unk44, 1, 4, 4, 4);
    tilemap_write_entry(obj->unk44, 2, 0x10, 6, 0);
    tilemap_write_entry(obj->unk44, 3, 0x1F, 0x1A, 0);
    tilemap_write_entry(obj->unk44, 4, 0, 0, 0x1F);
    task = heap_alloc2(0x24, 0, gTaskData2, 0);
    task_insert(task, 8, gTaskData2);
    task->unk18 = (void *)gClassEb10;
    task->unk20 = 0;
    task->unk1C = 0;
    obj->unk4C = task;
    task->unk14 = obj;
    obj->unk38 = create_obj_group_5005(heap_alloc2(0x10, 0, gHeapTagGroup5005, 0));
    obj->unk3C = obj_clear(heap_alloc2(0x30, 0, gHeapTagCam, 0), 8);
    obj_set_pos(obj->unk3C, 0x800, 0x2000);
    obj_tween_step(obj->unk3C);
    reg = gUnk_0200000E;
    *reg = 0xE03;
    reg -= 7;
    *reg = 0x1E40;
    lookup_or_alloc_13b4(0, 0x1001, -1, 1);
    lookup_or_alloc_14b8(0, 0x1001, -1, 1);
    find_or_alloc_obj_slots(0, 0x1001, 0, 0, 0, &slots, -1);
    lookup_or_alloc_13b4(0, 0x1002, -1, 1);
    lookup_or_alloc_14b8(0, 0x1002, -1, 1);
    find_or_alloc_obj_slots(0, 0x1002, 0, 0, 0, &slots, -1);
    lookup_or_alloc_13b4(0, 0x105F, -1, 1);
    lookup_or_alloc_14b8(0, 0x105F, -1, 1);
    lookup_or_alloc_13b4(0, 0x107D, -1, 1);
    lookup_or_alloc_14b8(0, 0x107D, -1, 1);
    lookup_or_alloc_13b4(0, 0x105D, -1, 1);
    lookup_or_alloc_14b8(0, 0x105D, -1, 1);
    lookup_or_alloc_13b4(0, 0x107B, -1, 1);
    lookup_or_alloc_14b8(0, 0x107B, -1, 1);
    lookup_or_alloc_13b4(0, 0x1000, -1, 1);
    lookup_or_alloc_14b8(0, 0x1000, -1, 1);
    find_or_alloc_obj_slots(0, 0x1000, 0, 0, 0, &slots, -1);
    lookup_or_alloc_13b4(4, 0x5002, -1, 1);
    lookup_or_alloc_14b8(4, 0x5002, -1, 1);
    find_or_alloc_obj_slots(4, 0x5002, 0, 0, 0, &slots, -1);
    lookup_or_alloc_13b4(4, 0x5001, -1, 1);
    lookup_or_alloc_14b8(4, 0x5001, -1, 1);
    find_or_alloc_obj_slots(4, 0x5001, 0, 0, 0, &slots, -1);
    obj->sub30 = (struct Phase4Sub *)obj_create_four_children(heap_alloc2(0x14, 0, gHeapTagFour, 0), obj->unk1C);
    obj->unk34 = create_obj_group_5001(heap_alloc2(0x1C, 0, gHeapTagGroup5001, 0));
    if (obj->flags & 0x20)
    {
        {
            void *list1 = obj->unk1C;
            list_insert(list1, obj->unk28 = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildA, 0), gObjScript08215644));
        }
        {
            void *list2 = obj->unk1C;
            list_insert(list2, obj->unk2C = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildB, 0), gObjScript08215652));
        }
        {
            void *list3 = obj->unk1C;
            list_insert(list3, obj->unk20 = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildC, 0), 0x1001, gObjScript0821532a));
        }
        {
            void *list4 = obj->unk1C;
            list_insert(list4, obj->unk24 = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildD, 0), 0x1002, gObjScript08215338));
        }
        obj_set_child_tables(obj, gObjScript0821535e, gObjScript0821536a);
    }
    else
    {
        {
            void *list1 = obj->unk1C;
            list_insert(list1, obj->unk28 = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildA, 0), gObjScript08215660));
        }
        {
            void *list2 = obj->unk1C;
            list_insert(list2, obj->unk2C = rope_turner_init(heap_alloc2(0x6C, 0, gHeapTagChildB, 0), gObjScript0821566e));
        }
        {
            void *list3 = obj->unk1C;
            list_insert(list3, obj->unk20 = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildC, 0), 0x1001, gObjScript08215306));
        }
        {
            void *list4 = obj->unk1C;
            list_insert(list4, obj->unk24 = rope_brother_init(heap_alloc2(0x70, 0, gHeapTagChildD, 0), 0x1002, gObjScript08215318));
        }
        obj_set_child_tables(obj, gObjScript08215346, gObjScript08215352);
    }
    p = (s32 *)rope_path_init(heap_alloc2(0x238, 0, gHeapTagPath, 0), 0x20, 0xE8, 0x600);
    obj->path40 = (struct GridObj *)p;
    ax = (s32)obj->unk28->unk18;
    az = (s32)obj->unk28->unk20;
    bx = (s32)obj->unk2C->unk18;
    bz = (s32)obj->unk2C->unk20;
    i = 0;
    {
        s32 *pts;
        void *list;
        void *cam;
        struct GridObj *a;

        cam = obj->unk3C;
        list = obj->unk1C;
        pts = p;
        a = obj->unk28;
        for (; i < 15; i++)
        {
            s32 *py;
            u32 y;
            s32 off;

            p[i * 3] = (bx - ax) * i / 14 + ax;
            y = a->unk1C + (u32)a->anchor3C;
            // the y word of point i: +4, then the point's byte offset
            py = pts + 1;
            off = i * 12;
            *(s32 *)((u8 *)py + off) = y - 0x800;
            p[i * 3 + 2] = (bz - az) * i / 14 + az;
        }
        obj_list_update_pos(list, 0, *(u32 *)((u8 *)cam + 0x1C));
    }
    gUnk_02000080[0] = 0;
    reg = (u16 *)gSys;
    ((struct { u16 unk0; u16 unk2; } *)reg)->unk2 = 0xFFFF;
    return obj;
}

/* Destructor of the jump-rope minigame: saves the levels cleared to var 0x1CDE (and sets tween
 * flag 0x1F4 after more than one), destroys and frees every child object, the windows and the
 * timer, then removes the task (flags bit 0: free it too). */
void obj_end_sequence(struct Phase4Obj *obj, u32 flags)
{
    struct GridObj *path;
    u8 *child;
    struct VtSlot *slot;

    obj->cls = (const struct RopeJumpClass *)gClassEaf8;
    write_var(0x1CDE, (u16)obj->unk5C);
    if (obj->unk5C > 1)
        tween_groups_set_flag_bit(0x1F4, 1);
    path = obj->path40;
    if (path != NULL)
    {
        heap_free(path->path230);
        heap_free_b(path);
    }
    if (obj->unk34 != NULL)
        obj_run_triples_free(obj->unk34, 3);
    child = (u8 *)obj->sub30;
    if (child != NULL)
    {
        /* the child's class at +0x10, its destructor slot at +8 */
        slot = (struct VtSlot *)(*(u8 **)(child + 0x10) + 8);
        slot->fn(child + slot->offset, 3);
    }
    if (obj->unk3C != NULL)
        free_if_bit0(obj->unk3C, 3);
    if (obj->unk38 != NULL)
        obj_run_children3_free(obj->unk38, 3);
    child = obj->unk4C;
    if (child != NULL)
    {
        slot = (struct VtSlot *)(*(u8 **)(child + 0x18) + 0x10);
        slot->fn(child + slot->offset, 3);
    }
    if (obj->unk44 != NULL)
        obj_free_pair_bufs(obj->unk44, 3);
    if (obj->win48 != NULL)
        window_destroy(obj->win48, 3);
    child = obj->unk1C;
    if (child != NULL)
    {
        slot = (struct VtSlot *)(*(u8 **)(child + 0xC) + 8);
        slot->fn(child + slot->offset, 3);
    }
    obj_run_callbacks();
    set_flags_2_3(obj->unk14);
    free_if_bit0_b(&obj->wait, 2);
    task_remove(obj, flags);
}

// The jump-rope minigame, one frame: runs the current phase (ROPE_JUMP_PHASE_*), then keeps
// turner B's sprite word 0x14 at twice turner A's and moves the scroll tween's shadow.
void obj_state_machine(struct Phase4Obj *obj)
{
    u32 phase;
    u32 palMaskOffset;
    struct GridSprite *spriteB;
    u16 *blend;

    palMaskOffset = 0x884; // gSys: mask of the palettes to reload
    phase = obj->unk54;
    switch (phase)
    {
    case ROPE_JUMP_PHASE_START:
        *(s32 *)((u8 *)gSys + palMaskOffset) = -1;
        set_slot_target(0, 4, -1); // song 4 on player slot 0
        obj->unk54 = ROPE_JUMP_PHASE_FADE_IN;
        break;
    case ROPE_JUMP_PHASE_FADE_IN:
        if (timer_tick(&obj->wait) != 0)
            obj->unk54 = ROPE_JUMP_PHASE_MENU;
        else
            obj_copy_end_points(obj);
        break;
    case ROPE_JUMP_PHASE_MENU:
        obj_panel_sequence((u8 *)obj);
        break;
    case ROPE_JUMP_PHASE_TUTORIAL:
        obj_key_state_update(obj);
        break;
    case ROPE_JUMP_PHASE_PLAY:
        obj_phase4_step(obj);
        break;
    case ROPE_JUMP_PHASE_PAUSED:
        obj_set_mode_if_flag8(obj);
        break;
    case ROPE_JUMP_PHASE_FADE_OUT:
        if (timer_tick(&obj->wait) != 0)
            obj->unk54 = ROPE_JUMP_PHASE_EXIT;
        break;
    case ROPE_JUMP_PHASE_EXIT:
        palette_fill(0);
        slot_reset(0);
        blend = gUnk_02000050;
        *blend = 0; // BLDCNT
        blend += 2;
        *blend = 0; // BLDY
        if (obj != NULL)
            obj->cls->destroy((u8 *)obj + obj->cls->thisOffset, 3);
        return;
    default:
        break;
    }
    spriteB = obj->unk2C->unk10;
    spriteB->unk14 = ((struct GridSprite *)obj->unk28->unk10)->unk14 << 1;
    obj_copy_pos_to_shadow(obj->unk3C);
}

extern void path_step_main(void);
extern void path_step_loop(void);
extern u16 gUnk_03000374[]; // [1]: the keys pressed this frame
extern const u8 gObjScript08215556[];

void obj_tween_step(void *tween);
void obj_copy_mode_fields(struct GridObj *obj);
void obj_set_dir_to_point(struct Phase4Obj *obj, struct GridObj *child, s32 x, s32 z);
void obj_script_step(struct GridObj *obj);
void set_slot_value(u32 id, s32 value);
void obj_set_child_class_3a04(void *marks, u32 group, u32 slot);
u8 obj_is_done(struct GridObj *obj);
void obj_set_table_fields(struct GridObj *obj, const void *table);
void obj_list_remove_call(void *list, struct GridObj *node);
void obj_refresh_triples(void *marks);
void obj_wait_children_done(void *banner);
void obj_list_update_pos(void *list, u32 camX, u32 camY);

// One text in each of the five languages.
struct LangText
{
    u32 text[5];
};

// The current language's text of the LangText at gText + off.
#define LANG_TEXT(off) (((const struct LangText *)(gText + (off)))->text[gSys[0x8C0]])

// GridSprite.attr12 bits 1-2: the sprite's drawing mode.
struct Attr12Bits
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

extern const u8 gClassEb58[];
void obj_init_class_38fa(void *obj, u32 n);
void obj_set_fields_18(void *obj, u32 a, s32 b, u32 c);

// Like init_vt_08cdeb58: a class-Eb58 sprite object at (x, y, z).
static inline struct GridObj *panel_sprite_init(struct GridObj *obj, u32 arg, u32 x, s32 y, u32 z)
{
    obj_init_big(obj, 2);
    obj->cls = (void *)gClassEb58;
    obj_create_sprite_10(obj, 2, 0x8004, 0, arg, 1);
    ((struct Attr12Bits *)&((struct GridSprite *)obj->unk10)->attr12)->mode = 1;
    obj_set_fields_18(obj, x, y, z);
    obj_init_class_38fa(obj, 0x1E);
    return obj;
}

static inline void phase4_set_tables_20_24(struct Phase4Obj *obj, const void *table_a, const void *table_b)
{
    obj_set_table_fields(obj->unk20, table_a);
    obj_set_table_fields(obj->unk24, table_b);
}

static inline void phase4_set_tables_28_2c(struct Phase4Obj *obj, const void *table_a, const void *table_b)
{
    obj_set_table_fields(obj->unk28, table_a);
    obj_set_table_fields(obj->unk2C, table_b);
}

// One of the rope's 15 points (as in code_08167E7C.c).
struct AvgSample { s32 v; s32 pad[2]; };

// The mean x (rope + 0) or z (rope + 8) of the rope's 15 points (avg_fields_sdiv15_b/_a).
static inline s32 rope_mean_x(void *rope)
{
    s32 sum = 0;
    struct AvgSample *e = (struct AvgSample *)rope;
    s32 i;

    for (i = 0; i < 15; i++)
        sum += e[i].v;
    return sum / 15;
}

static inline s32 rope_mean_z(void *rope)
{
    s32 sum = 0;
    struct AvgSample *e = (struct AvgSample *)((u8 *)rope + 8);
    s32 i;

    for (i = 0; i < 15; i++)
        sum += e[i].v;
    return sum / 15;
}

// path_step_loop_call on the minigame's rope: nonzero if it comes within `dist` of the point.
static inline u32 obj_rope_touches(struct Phase4Obj *obj, u32 x, u32 y, u32 z, u32 dist)
{
    struct GridObj *rope = obj->path40;
    u32 args[3];
    u32 r;

    args[0] = x;
    args[1] = y;
    args[2] = z;
    r = ((u32 (*)(void *, u32 *, u32))(*(u32 *)((u8 *)rope + 0x234) + ((u32)path_step_loop - (u32)path_step_main)))(rope, args, dist * dist);
    return (-r | r) >> 31;
}

// obj_step_remove_when_done
static inline void rope_child_step(struct GridObj *obj, void *list)
{
    obj_script_step(obj);
    if (((struct GridSprite *)obj->unk10)->attr12 & 0x10)
    {
        if (obj_is_done(obj))
            obj_list_remove_call(list, obj);
    }
}

// One frame of the jump-rope minigame: the rope's ends follow the two turners, the two brothers (Mario
// with A, Luigi with B) are checked against the rope, and the other child objects on the list step.
void obj_update_grid_children(struct Phase4Obj *obj)
{
    s32 mean_x;
    s32 mean_z;
    struct GridObj *child;
    struct GridObj **turners;
    struct GridObj **brothers;
    s32 brother;
    s32 turner;
    struct GridObj *next;

    mean_x = rope_mean_x(obj->path40);
    mean_z = rope_mean_z(obj->path40);
    obj_tween_step(obj->unk3C);

    turners = &obj->unk28;
    for (turner = 0; turner < 2; turner++)
    {
        child = *turners++;
        obj_copy_mode_fields(child);
        if (obj->flags & ROPE_JUMP_FACE_ROPE)
            obj_set_dir_to_point(obj, child, mean_x, mean_z);
        obj_script_step(child);
        obj_update_anim_state(child);
    }

    obj_copy_end_points(obj);

    brothers = &obj->unk20;
    for (brother = 0; brother < 2; brother++)
    {
        child = brothers[brother];
        obj_copy_mode_fields(child);
        if (obj->flags & ROPE_JUMP_FACE_ROPE)
            obj_set_dir_to_point(obj, child, mean_x, mean_z);
        if (!(obj->flags & ROPE_JUMP_NO_HITS)
            && obj_rope_touches(obj, (u32)child->unk18, child->unk1C + (u32)child->anchor3C, (u32)child->unk20, 0x800)
            && child->flags == 0)
        {
            set_slot_value(0x50, -1);
            child->flags = 90;
            child->counter++;
            if (!(obj->flags & ROPE_JUMP_NO_MISS_MARKS))
                obj_set_child_class_3a04(obj->unk34, brother, child->counter);
        }
        if (child->flags != 0)
            child->flags--;
        if (obj->flags & ROPE_JUMP_JUMP_INPUT)
        {
            if (((gUnk_03000374[1] & A_BUTTON) && brother == 0) || ((gUnk_03000374[1] & B_BUTTON) && brother == 1))
            {
                if (obj_is_done(child))
                    obj_set_table_fields(child, gObjScript08215556);
            }
        }
        obj_script_step(child);
        obj_refresh_flags((u8 *)child, ((struct AvgSample *)obj->path40)[7].pad[0]);
    }

    for (child = *(struct GridObj **)obj->unk1C; child != NULL; child = next)
    {
        next = child->unk8;
        switch (*(s32 *)child)
        {
        case 3:
        case 4:
        case 5:
        case 6:
            obj_script_step(child);
            break;
        case 2:
            rope_child_step(child, obj->unk1C);
            break;
        }
    }
    obj_refresh_triples(obj->unk34);
    obj_wait_children_done(obj->unk38);
    obj_list_update_pos(obj->unk1C, 0, *(u32 *)((u8 *)obj->unk3C + 0x1C));
}

extern const u8 gText[];
extern const u8 gHeapTagPanelSprite[];
extern const u8 gClassEb58[];
extern const u8 gAnimData[];
extern const u8 gObjScript0821567c[];
extern const u8 gObjScript08215562[];
extern const u8 gObjScript08215588[];
extern const u8 gObjScript082155ae[];
extern const u8 gObjScript082155d0[];
extern const u8 gObjScript082155f2[];
extern const u8 gObjScript08215618[];
extern const u8 gObjScript082153cc[];
extern const u8 gObjScript082153dc[];
extern const u8 gObjScript08215376[];
extern const u8 gObjScript082153bc[];
extern const u8 gObjScript08215682[];
extern const u8 gObjScript082156aa[];
extern const u8 gObjScript08215536[];
extern const u8 gObjScript08215546[];
extern const u8 gObjScript08215516[];
extern const u8 gObjScript08215526[];
void win_draw_text(void *win, u32 text, s32 x, s32 y, u32 flag);
void obj_init_class_38fa(void *obj, u32 n);
void obj_set_table_44(struct GridObj *obj, const void *table);
void obj_set_fields_18(void *obj, u32 a, s32 b, u32 c);
void obj_start_tween_len(void *obj, u32 a, u32 b);
void timer_set(void *timer, u32 n);
void anim_task_start(void *task, u32 a, const u8 *b, u32 c, u32 d);
void update_obj_list(void);
/* Panel text sequence: each state draws one line of the panel text at its position (A or B side),
   starts the tweens and sprite fades for that line, and waits for them before the next state.
   Case 0 spawns the two panel sprites when the flag asks for them. */
void obj_panel_sequence(u8 *p)
{
    struct Phase4Obj *obj = (struct Phase4Obj *)p;
    s32 textA[2];
    u32 flagA;
    s32 textB[2];
    u32 flagB;

    obj_update_grid_children(obj);
    if (obj->flags & 0x20)
    {
        textA[0] = ((s16 *)obj->unk28->unk10)[0] + 0x10;
        flagA = 0x10;
    }
    else
    {
        textA[0] = ((s16 *)obj->unk28->unk10)[0] - 0x10;
        flagA = 0x110;
    }
    textA[1] = ((s16 *)obj->unk28->unk10)[1] - 0x18;
    textB[0] = ((s16 *)obj->unk2C->unk10)[0];
    textB[1] = ((s16 *)obj->unk2C->unk10)[1] - 0x20;
    flagB = 0;

    switch (obj->state)
    {
    case 0:
    {
        s32 busy = obj_flush_anim(obj->win48);

        if (busy != 0)
            break;
        if (!obj_is_done(obj->unk20))
            break;
        obj->flags &= ~1;
        if (obj->flags & 0x40)
        {
            void *list;
            void *list2;

            list = obj->unk1C;
            list_insert(list, panel_sprite_init(heap_alloc2(0x6C, 1, gHeapTagPanelSprite, 0), busy,
                (u32)obj->unk20->unk18, obj->unk20->unk1C - 0x2000, (u32)obj->unk20->unk20));
            list2 = obj->unk1C;
            list_insert(list2, panel_sprite_init(heap_alloc2(0x6C, 1, gHeapTagPanelSprite, 0), busy,
                (u32)obj->unk24->unk18, obj->unk24->unk1C - 0x2000, (u32)obj->unk24->unk20));
            obj_init_class_38fa(obj->unk20, 0x3C);
            obj->state = 8;
            break;
        }
        switch (obj->unk5C)
        {
        case 1:
            win_draw_text(obj->win48, LANG_TEXT(0x11C8B0), textB[0], textB[1], flagB);
            if (obj->flags & 0x80)
            {
                obj->flags &= ~0x80;
                ((s32 *)obj->win48)[0x68 / 4] = ((s32 *)obj->win48)[0x6C / 4] = 2;
            }
            obj_set_table_fields(obj->unk2C, gObjScript0821567c);
            obj->state = 0xC;
            break;
        case 2:
            win_draw_text(obj->win48, LANG_TEXT(0x11C8C4), textB[0], textB[1], flagB);
            obj_set_table_fields(obj->unk2C, gObjScript0821567c);
            obj->state = 0xC;
            break;
        case 3:
            win_draw_text(obj->win48, LANG_TEXT(0x11C8D8), textB[0], textB[1], flagB);
            obj_set_table_fields(obj->unk2C, gObjScript0821567c);
            obj->state = 0xC;
            break;
        case 4:
            win_draw_text(obj->win48, LANG_TEXT(0x11C8EC), textB[0], textB[1], flagB);
            obj_set_table_fields(obj->unk2C, gObjScript0821567c);
            obj->state = 0xC;
            break;
        case 5:
            win_draw_text(obj->win48, LANG_TEXT(0x11C900), textB[0], textB[1], flagB);
            obj_set_table_fields(obj->unk2C, gObjScript0821567c);
            obj->state = 0xE;
            break;
        default:
            obj->state = 5;
            break;
        }
        break;
    }
    case 8:
        if (!obj_is_done(obj->unk20))
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C040), textB[0], textB[1], flagB);
        obj_set_table_fields(obj->unk2C, gObjScript0821567c);
        obj->state = 9;
        break;
    case 9:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C054), textA[0], textA[1], flagA);
        obj_set_table_fields(obj->unk28, gObjScript0821567c);
        obj->state = 10;
        break;
    case 10:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C07C), textB[0], textB[1], flagB);
        obj_set_table_fields(obj->unk2C, gObjScript0821567c);
        obj_init_class_38fa(obj->unk20, 0x3C);
        obj_init_class_38fa(obj->unk24, 0x3C);
        obj_set_table_44(obj->unk20, gObjScript08215562);
        obj_set_table_44(obj->unk24, gObjScript08215588);
        obj->state = 0xB;
        break;
    case 0xB:
    {
        s32 busy = obj_flush_anim(obj->win48);

        if (busy != 0)
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C090), textA[0], textA[1], flagA);
        obj_set_table_fields(obj->unk28, gObjScript0821567c);
        obj->flags &= ~0x40;
        obj->state = busy;
        break;
    }
    case 0xC:
    {
        s32 answer = obj_flush_anim(obj->win48);

        switch (answer)
        {
        case 1:
            obj_release_and_flush(obj->win48, 0);
            phase4_set_tables_20_24(obj, gObjScript08215562, gObjScript08215588);
            obj->state = answer;
            break;
        case 2:
        case 999:
            obj_release_and_flush(obj->win48, 0);
            phase4_set_tables_20_24(obj, gObjScript082155ae, gObjScript082155d0);
            obj->state = 5;
            break;
        case 3:
            obj_release_and_flush(obj->win48, 0);
            phase4_set_tables_20_24(obj, gObjScript082155f2, gObjScript08215618);
            obj->flags |= 2;
            obj->state = 2;
            break;
        }
        break;
    }
    case 2:
        if (!obj_is_done(obj->unk20))
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C0A4), textA[0], textA[1], flagA);
        obj_set_table_fields(obj->unk28, gObjScript0821567c);
        obj->state = 3;
        break;
    case 3:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C0B8), textB[0], textB[1], flagB);
        obj_set_table_fields(obj->unk2C, gObjScript0821567c);
        obj->state = 4;
        break;
    case 4:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C0CC), textA[0], textA[1], flagA);
        obj_set_table_fields(obj->unk28, gObjScript0821567c);
        obj->state = 1;
        break;
    case 1:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        if (!obj_is_done(obj->unk20))
            break;
        if (obj->flags & 0x20)
        {
            phase4_set_tables_20_24(obj, gObjScript082153cc, gObjScript082153dc);
            phase4_set_tables_28_2c(obj, gObjScript08215682, gObjScript082156aa);
        }
        else
        {
            phase4_set_tables_20_24(obj, gObjScript08215376, gObjScript082153bc);
            phase4_set_tables_28_2c(obj, gObjScript08215682, gObjScript082156aa);
        }
        obj_start_tween_len(obj->unk3C, 0x800, 0x3400);
        obj->flags |= 1;
        obj_release_and_flush(obj->win48, 0);
        if (obj->flags & 2)
            obj->unk54 = 3;
        else
            obj->unk54 = 4;
        obj->state = 0;
        break;
    case 5:
        if (!obj_is_done(obj->unk20))
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C1E4), textA[0], textA[1], flagA);
        obj_set_table_fields(obj->unk28, gObjScript0821567c);
        obj->state = 6;
        break;
    case 6:
        if (obj_flush_anim(obj->win48) != 0)
            break;
        obj_release_and_flush(obj->win48, 0);
        if (obj->flags & 0x20)
            phase4_set_tables_20_24(obj, gObjScript08215536, gObjScript08215546);
        else
            phase4_set_tables_20_24(obj, gObjScript08215516, gObjScript08215526);
        obj->state = 7;
        break;
    case 7:
        if (obj_is_done(obj->unk20))
        {
            timer_set(&obj->wait, 0x20);
            anim_task_start(heap_alloc2(0x24, 0, gAnimData, 0), 8, gAnimData, 1, 0x20);
            obj->unk54 = 6;
        }
        break;
    case 0xE:
        switch (obj->unk60 = obj_flush_anim(obj->win48))
        {
        case 1:
        case 2:
        case 3:
        case 4:
            obj_release_and_flush(obj->win48, 0);
            phase4_set_tables_20_24(obj, gObjScript08215562, gObjScript08215588);
            obj->state = 1;
            break;
        case 5:
        case 999:
            obj->unk60 = 5;
            obj_release_and_flush(obj->win48, 0);
            phase4_set_tables_20_24(obj, gObjScript082155ae, gObjScript082155d0);
            obj->state = 0xF;
            break;
        }
        break;
    case 0xF:
        if (!obj_is_done(obj->unk20))
            break;
        win_draw_text(obj->win48, LANG_TEXT(0x11C914), textB[0], textB[1], flagA);
        obj_set_table_fields(obj->unk2C, gObjScript0821567c);
        obj->state = 0xC;
        break;
    }
    update_obj_list();
}
