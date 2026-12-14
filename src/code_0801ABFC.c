#include "global.h"
#include "ram_routines.h"

struct SysBlock
{
    u8 filler0[0x28];
    u16 keys28;
    u16 keys2A;
    u8 filler2C[0x880 - 0x2C];
    void *oamCur880;
    u8 filler884[4];
    u8 flags888;
    u8 filler889;
    u8 flags88A;
};

struct Bits18
{
    u8 lo4 : 4;
    u8 field45 : 2;
    u8 hi2 : 2;
};

struct Bits28
{
    u8 lo2 : 2;
    u8 hi6 : 6;
};

struct Bits40
{
    u8 lo1 : 1;
    u8 hi7 : 7;
};

struct ModeBits
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 hi5 : 5;
};

struct AnimRec
{
    u32 unk0;
    u16 unk4;
    u8 filler6[2];
    s32 unk8;
    u32 unkC;
};

struct AnimTask
{
    u8 filler0[0x18];
    const u8 *unk18;
    void *unk1C;
    u16 unk20;
    u8 filler22[6];
    u8 unk28;
};

struct Bits18b
{
    u8 lo1 : 1;
    u8 mid3 : 3;
    u8 hi4 : 4;
};

struct Flag1
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
};

struct Flag0
{
    u8 b0 : 1;
    u8 rest : 7;
};

struct SchedBits
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 hi5 : 5;
};

struct GfxBits
{
    u8 lo2 : 2;
    u8 pal : 4;
    u8 hi2 : 2;
};

/* An on-screen timer (anim_task_create with gTimerDesc): mm:ss:hh drawn with 8 sprites. */
struct TimerObj
{
    u8 filler0[0x20];
    u16 gfx;        /* first tile of the digit font, 0xFFFF = none */
    s8 minutes;
    s8 seconds;
    s8 frames;
    u8 hundredths;
    u8 x;
    u8 y;
    u8 flags;       /* bit 0 shown, bit 1 stopped, bits 2-5 palette (GfxBits) */
    s8 dir;         /* > 0 counts up, < 0 counts down */
};

/* TimerObj's flags byte as bitfields. */
struct TimerFlags
{
    u8 filler0[0x28];
    u8 shown : 1;
    u8 stopped : 1;
    u8 pal : 4;
    u8 hi : 2;
};

struct AnimTick
{
    u8 filler0[0x18];
    const u8 *desc;
    u16 duration;
    u16 counter;
    u8 mode;
};

struct AnimFrameRec
{
    u8 filler0[0x18];
    const u8 *unk18;
    u8 unk1C;
    u8 unk1D;
    u16 unk1E;
    u8 unk20;
    u8 unk21;
};


extern u8 gSys[];
extern u16 gUnk_03000D3C;
extern u16 gUnk_02000050;
extern u16 gUnk_02000054;
extern u8 gUnk_03000D18[];
extern u8 gUnk_03000D28[];
extern u8 gUnk_03000D40;
extern u32 gUnk_03000FB8;
extern struct AnimTask *gCurObj;
extern const u8 gAnimDescA[];
extern const u8 gClassD758[];
extern const u8 gObjHandler[];
extern const u8 gTimerDesc[];
extern const u8 gHeapTagLinkWindow[];
extern const u8 gLowBitMasks8[];
extern const u8 gTagCgdw[];
void cpu_fast_set(const void *src, void *dst, u32 control);
extern const u8 gHeapTagTextboxScene[];
extern const u8 gHeapTagSceneCreate[];
void store_save_slot(void);
void task_remove(void *node, u32 kind);
void cpu_set(void *src, void *dst, u32 control);
void heap_free_a(void *p);
void set_slot_value(u32 id, s32 value);
void text_window_close(void);
void alloc_flag_block(void);
void alloc_var_block(void);
void free_flag_block(void);
void free_var_block(void);
void anim_global_create(u32 prio);
void serial_free_buffers(void);
void anim_global_free(void);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
// A byte argument passed in its own stack slot (a one-byte aggregate, stored with strb).
typedef union __attribute__((packed)) { u8 value; } ByteArgX __attribute__((transparent_union));
// A BLKmode one-byte aggregate (the zero-length array keeps it out of a register), so the
// byte is stored straight into its stack slot: slot address first, then the value.
struct SceneByte
{
    u8 value;
    u8 end[0];
} __attribute__((packed));
typedef union __attribute__((packed)) { struct SceneByte b; u8 value; } SceneByteArg __attribute__((transparent_union));
void init_scene_obj();
void textbox_open_scene(void *block, u32 n, const void *tag);
void scene_create(void *block, u32 n, const void *tag);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
u32 read_varlen_plus1(const void *p);
void set_blend_shadow(u32 unused, s32 mode, u32 a, u32 b);
extern const u8 gFontGlyphParts[];
void copy_shadow_to_io(void);
extern const u8 gHeapTagAnimTask[];
extern const u8 gTimerDesc[];
extern u32 gUnk_03000C84;
void *heap_alloc(u32 size, u32 a, const void *tag, u32 c);
void set_flag_2_2(void *p);
struct AnimTask *anim_task_create(void *obj, u32 prio, const void *data);
void task_insert(void *node, u8 kind, u32 data);

struct AnimGfx
{
    u8 *gfx;      /* 0xA000 bytes */
    u8 *gfxHalf;  /* gfx + 0x5000, copied to VRAM at vramOfs */
    void *buf8;   /* 0x280 bytes */
    u16 vramOfs;
    u16 unkE;
    u8 unk10;
    void *tableA; /* RAM copy of serial_routine_a .. gUnk_08000AF0 */
    void *tableB; /* RAM copy of serial_routine_b .. serial_routine_a */
};

extern const u8 gHeapTagAnimGfxBig[];
extern const u8 gHeapTagAnimGfxMid[];
extern const u8 gHeapTagAnimTableA[];
extern const u8 gHeapTagAnimTableB[];
extern u8 gUnk_08000AF0[];
extern u8 serial_routine_a[];
extern u8 serial_routine_b[];

/* Schedules the link timer in gUnk_03000D28 (see the tick below) while the link is in mode 2:
 * with a nonzero delay it starts the two-phase timer (delay, then `frames` frames ending in the
 * final state `finalState` & 1); with a zero delay it starts the last phase at once, and when
 * gSys[0x88B] bit 0 is set also moves the link state to 2. */
void serial_schedule(u16 delay, u16 frames, u32 finalState)
{
    u32 value = frames;

    if ((gSys[0x888] & 6) == 2)
    {
        if (delay != 0)
        {
            ((struct SchedBits *)gUnk_03000D28)->lo2 = 1;
            ((struct SchedBits *)gUnk_03000D28)->bit2 = finalState & 1;
            *(u16 *)(gUnk_03000D28 + 2) = value;
            *(u16 *)(gUnk_03000D28 + 4) = delay;
        }
        else
        {
            if ((gSys[0x88B] & 1) != 0)
            {
                ((struct Bits18 *)gUnk_03000D18)->field45 = 2;
            }
            ((struct Bits28 *)gUnk_03000D28)->lo2 = 2;
            *(u16 *)(gUnk_03000D28 + 4) = value;
        }
    }
}

/* Per-frame tick of the timer serial_schedule sets up, while in link mode (gSys[0x888] & 6 == 2).
   gUnk_03000D28 holds the phase in bits 0-1 of byte 0 and the final state in bit 2, the second
   phase's length at +2 and the frame count at +4. Phase 1 counts down the delay, then (if gSys[0x88B]
   bit 0 is set) puts gUnk_03000D18 bits 4-5 into state 2 and starts phase 2; phase 2 counts down
   its length and then sets that state to the final state (0 or 1) and ends. */
void serial_timer_tick(void)
{
    u8 *sys = gSys;

    if ((sys[0x888] & 6) == 2)
    {
        register u32 bits asm("r4");
        register u8 *timer asm("r3") = gUnk_03000D28;
        u32 phase, count;

        bits = timer[0];
        phase = (bits << 30) >> 30;
        switch (phase)
        {
        case 1:
            count = *(u16 *)(timer + 4) - 1;
            *(u16 *)(timer + 4) = count;
            if ((u16)count == 0)
            {
                phase &= sys[0x88B];
                if (phase)
                    ((struct Bits18 *)gUnk_03000D18)->field45 = 2;
                ((struct SchedBits *)timer)->lo2 = 2;
                *(u16 *)(timer + 4) = *(u16 *)(timer + 2);
            }
            break;
        case 2:
            count = *(u16 *)(timer + 4);
            if (count != 0)
            {
                count--;
                *(u16 *)(timer + 4) = count;
                if ((u16)count == 0)
                {
                    u32 cleared;

                    if ((4 & bits) == 0)
                        ((struct Bits18 *)gUnk_03000D18)->field45 = 0;
                    else
                        ((struct Bits18 *)gUnk_03000D18)->field45 = 1;
                    cleared = ~3;
                    cleared &= bits;
                    timer[0] = cleared;
                }
            }
            break;
        }
    }
}

/* Enters phase 1 of the link timer while in link mode 2 (gSys[0x888] bits 1-2): sets the link
 * state (gUnk_03000D18 bits 4-5) to 1 and clears the timer's phase (gUnk_03000D28 bits 0-1). */
void serial_enter_phase_1(void)
{
    if ((gSys[0x888] & 6) == 2)
    {
        ((struct Bits18 *)gUnk_03000D18)->field45 = 1;
        ((struct Bits28 *)gUnk_03000D28)->lo2 = 0;
    }
}

/* Back to phase 0 of the link timer while in link mode 2 (gSys[0x888] bits 1-2): clears the link state
 * (gUnk_03000D18 bits 4-5) and the timer's phase (gUnk_03000D28 bits 0-1). */
void serial_clear_phase(void)
{
    if ((gSys[0x888] & 6) == 2)
    {
        ((struct Bits18 *)gUnk_03000D18)->field45 = 0;
        ((struct Bits28 *)gUnk_03000D28)->lo2 = 0;
    }
}

/* Starts the last phase of the link timer in gUnk_03000D28 (the serial_schedule tick), and while in
   link mode 2 (gSys[0x888] bits 1-2) also moves the link state to 2 when gSys[0x88B] bit 0 is set. */
void serial_start_phase_2(void)
{
    if ((gSys[0x888] & 6) == 2)
    {
        if ((gSys[0x88B] & 1) != 0)
        {
            ((struct Bits18 *)gUnk_03000D18)->field45 = 2;
        }
        {
            u8 *timer = gUnk_03000D28;
            u16 zero = 0;

            *(u16 *)(timer + 4) = zero;
            ((struct Bits28 *)timer)->lo2 = 2;
        }
    }
}

/* Clears the link timer block gUnk_03000D28: two words filled with zero (cpu_set, 32-bit fill). */
void serial_clear_timer(void)
{
    u32 zero = 0;
    cpu_set(&zero, gUnk_03000D28, 0x05000002);
}

/* Serial timeout (timer 3 IRQ): with interrupts held off, turns off the timer 3 and serial interrupts and ends the
   transfer, then stops timer 3 and reloads it to 0x8000. The link phase (bits 1-3 of gUnk_03000D18) is set to 6. */
void serial_timeout(void)
{
    REG_IME = 0;
    REG_IE &= ~IRQ_TIMER3;
    REG_IME = 1;
    REG_IME = 0;
    REG_SIOCNT &= ~SIO_START;
    REG_IME = 1;
    REG_TM3CNT_H = 0;
    REG_TM3CNT_L = 0x8000;
    ((struct Bits18b *)gUnk_03000D18)->mid3 = 6;
}

/* Returns serial slot `slot` placed at its bit position for the link mode in bits 6-7 of gUnk_03000D18:
 * slot << (2 * mode). The slot words of the serial packets are built from this. */
u32 serial_slot_bits(u32 slot, u32 unused1, u32 result)
{
    switch (gUnk_03000D18[0] >> 6)
    {
    case 0:
        result = slot;
        break;
    case 1:
        result = slot << 2;
        break;
    case 2:
        result = slot << 4;
        break;
    case 3:
        result = slot << 6;
        break;
    }
    return result;
}

struct SerialRx
{
    u8 filler0[8];
    u32 word8;
};

// Checks the 32-bit link word in the receive buffer. Its low nibble is a checksum: the XOR of
// the payload's seven nibbles (the top four bits, then the six below) must equal it.
// Returns 1 if the checksum fails, 0 if the word is good.
u32 serial_rx_error(void)
{
    u32 word = ((struct SerialRx *)gUnk_03000D18)->word8;
    register u32 payload asm("r4") = word >> 4;
    u32 check = word & 15;
    register u32 sum asm("r3") = payload >> 24;
    register u32 n asm("r0") = 6;
    register u32 mask asm("r6") = 15;
    register u32 diff asm("r1");
    do {
        register u32 shift asm("r2") = --n * 4;
        register u32 nibble asm("r1") = payload;
        nibble >>= shift;
        nibble &= mask;
        sum ^= nibble;
    } while ((n = (u8)n));
    diff = sum;
    diff ^= check;
    return (-diff | diff) >> 31;
}

/* Resets the task's handler to gObjHandler, sets the busy flag in gSys + 0x88A (bit 3) and clears the
 * DISPCNT and BLDCNT shadow registers, then removes the task from list kind. */
void init_vt_08cdd748_reset(struct AnimTask *task, u32 kind)
{
    task->unk18 = gObjHandler;
    {
        u8 *sys = gSys;

        sys[0x88A] |= 8;
    }
    *(u16 *)0x02000000 = 0;
    *(u16 *)0x02000050 = 0;
    task_remove(task, kind);
}

/* Writes the current save slot out to the save area (store_save_slot does the copy). */
void save_slot_store(void)
{
    store_save_slot();
}

void init_scene_obj(void *obj, u32 n, const void *tag, s32 arg, SceneByteArg a5, SceneByteArg a6);
/* Opens the link window: allocates its scene object and starts it. mode 0 passes speed 0x73, other modes -1. */
void link_window_open(u32 mode)
{
    void *scene;
    s32 speed;

    scene = heap_alloc2(0x324, 0, gHeapTagLinkWindow, 0);
    speed = -1;
    if (mode == 0)
    {
        speed = 0x73;
    }
    init_scene_obj(scene, 8, gHeapTagLinkWindow, speed, (u8)1, (u8)0);
}

/* Frees the serial buffers set up by the save session: the var block, the flag block and the
 * anim object. Runs only while bit 0 of gUnk_03000D40 (save/session state) says they are
 * allocated, and clears that bit so a second call does nothing. */
void serial_free_buffers(void)
{
    u32 zero;

    if ((gUnk_03000D40 & 1) != 0)
    {
        free_var_block();
        free_flag_block();
        anim_global_free();
        zero = 0;
        cpu_set(&zero, &gUnk_03000D40, 0x05000001);
        ((struct Bits40 *)&gUnk_03000D40)->lo1 = 0;
    }
}

/* Sets up the anim global and the flag and variable blocks, once. Bit 0 of gUnk_03000D40 marks
 * them as allocated. */
void serial_alloc_buffers(u32 unused)
{
    if ((gUnk_03000D40 & 1) == 0)
    {
        anim_global_create(1);
        alloc_flag_block();
        alloc_var_block();
        gUnk_03000D40 |= 1;
    }
}

/* Reallocates the serial buffers: frees them, closes the text window first if one is open
 * (gUnk_03000FB8 set), then allocates them again. */
void serial_realloc_buffers(void)
{
    serial_free_buffers();
    if (gUnk_03000FB8 != 0)
    {
        text_window_close();
    }
    serial_alloc_buffers(0);
}

/* Starts the scene for the menu that calls it: the textbox scene when the keys are L+R+B+A+Select
 * (0x307) at that moment, otherwise the normal scene. Each allocates its 0x4C-byte scene object
 * from the heap under its own tag. */
void start_scene_or_textbox(void)
{
    if (((struct SysBlock *)gSys)->keys28 == 0x307)
    {
        void *scene = heap_alloc2(0x4C, 0, gHeapTagTextboxScene, 0);

        textbox_open_scene(scene, 8, gHeapTagTextboxScene);
    }
    else
    {
        void *scene = heap_alloc2(0x4C, 0, gHeapTagSceneCreate, 0);

        scene_create(scene, 8, gHeapTagSceneCreate);
    }
}

/* Link slot 0x50 is set to -1 while any key in gUnk_03000D3C (the link key mask, set by
 * set_link_slot_mask) is held. */
void update_link_slot(void)
{
    if ((((struct SysBlock *)gSys)->keys2A & gUnk_03000D3C) != 0)
    {
        set_slot_value(0x50, -1);
    }
}

/* Stores the link key mask (gUnk_03000D3C) that link slot 0x50 checks. */
void set_link_slot_mask(u16 mask)
{
    gUnk_03000D3C = mask;
}

/* Sets up a 8x8 tile object: adds the task, stores its fields, builds the tile's 32 bytes of 4bpp pixels
 * from the 1bpp mask table gLowBitMasks8 in colour pal & 0xF, and copies them to VRAM at index. */
struct AnimFrameRec *init_vt_08cdd758(struct AnimFrameRec *obj, u8 kind, u32 data, u16 arg4, u16 index, u8 pal, u8 arg7)
{
    u8 *tile;
    u8 *out;
    const u8 *bitRow;
    u32 color;
    u8 bit;
    u32 row;
    s32 pair;

    task_insert(obj, kind, data);
    obj->unk18 = gClassD758;
    obj->unk1D = arg4;
    obj->unk1E = index >> 5;
    obj->unk20 = pal >> 4;
    obj->unk21 = arg7;
    color = pal & 0xF;
    tile = heap_alloc(0x20, 0, gTagCgdw, 0);
    out = tile;
    bitRow = gLowBitMasks8;
    for (row = 0; row < 8; row++, bitRow++)
    {
        bit = 0x80;
        for (pair = 0; pair < 4; pair++, out++)
        {
            if (*bitRow & bit)
                *out = color;
            else
                *out = 0;
            bit >>= 1;
            if (*bitRow & bit)
                *out |= color << 4;
            bit >>= 1;
        }
    }
    cpu_fast_set(tile, (void *)(index + 0x06010000), 8);
    if (tile != 0)
    {
        heap_free_a(tile);
    }
    return obj;
}

struct SplinePoint
{
    s16 x;
    s16 y;
};

struct SplinePath
{
    struct SplinePoint *points;
    u16 count;
    u8 filler6[2];
    s32 speed;
    s32 pos;
};

/* Moves a spline path on by its speed and writes the current position to out_x and out_y. Each
   control point (clamped at the ends) is weighted by a cubic B-spline basis of its distance from pos
   (16.16 fixed point, one segment = 0x10000). Returns 1 while the path runs; at the end it writes the
   last point, clears points and returns 0. */
u32 poll_spline_path(struct SplinePath *obj, s32 *out_x, s32 *out_y)
{
    s32 sumX;
    s32 sumY;
    s32 i;
    s32 point;
    s32 dist;
    s32 weight;
    s32 near;
    s32 far;

    if (obj->points != 0)
    {
        sumX = 0;
        sumY = 0;
        for (i = -2; i <= obj->count + 1; i++)
        {
            point = i;
            if (i < 0)
            {
                point = 0;
            }
            if (i > obj->count - 1)
            {
                point = obj->count - 1;
            }
            dist = obj->pos - (i << 16);
            if (dist < 0)
            {
                dist = -dist;
            }
            if (dist <= 0xFFFF)
            {
                near = dist >> 8;
                weight = ((((3 * near) * near) * near >> 8) - (6 * near) * near + 0x40000) / 6;
            }
            else if (dist <= 0x1FFFF)
            {
                far = (dist - 0x20000) >> 8;
                weight = (((0 - far) * far) * far) / 6 >> 8;
            }
            else
            {
                weight = 0;
            }
            sumX += weight * obj->points[point].x;
            sumY += weight * obj->points[point].y;
        }
        *out_x = sumX / 0x100;
        *out_y = sumY / 0x100;
        obj->pos += obj->count * obj->speed;
        if (obj->pos >= (obj->count << 16))
        {
            obj->pos = obj->count << 16;
            *out_x = obj->points[obj->count - 1].x << 8;
            *out_y = ((s16 *)obj->points)[obj->count * 2 - 1] << 8;
            obj->points = 0;
            return 0;
        }
        return 1;
    }
    return 0;
}

/* Scales the 4-vector v to length 0x100 (1.0 in 8.8 fixed point). The length comes from the integer
 * square root in gMathRoutines; a zero vector is left as it is. */
void vec4_normalize(s32 *v)
{
    s32 len;

    len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]);
    if (len != 0)
    {
        v[0] = (v[0] << 16) / len / 0x100;
        v[1] = (v[1] << 16) / len / 0x100;
        v[2] = (v[2] << 16) / len / 0x100;
        v[3] = (v[3] << 16) / len / 0x100;
    }
}

/* Rotates the vector v[0..2] by angle around the axis v[3..5] (as q * v * q^-1 with the quaternion
   q built from the sine and cosine of half the angle), then scales each component by the halfwords
   at v + 24, 26, 28 / 0x10000. Not matching, two register-only differences: (1) v is in ip instead
   of r8 and t2 in r8 instead of ip; v's live length would have to be 128 or 129 insns instead of
   120 (redundant (s16) casts on both table values get there). (2) The v reload before the v[4] load
   uses r1 instead of r3 and the one before v[5] r3 instead of r1: in the original the sine value
   (r1) stays live, without any visible use, until after the ay statement. Both together (casts
   plus an empty asm reading val after ay) give a full match, so the remaining difference is only
   the source form that produces them. */
NONMATCH("asm/code_0801ABFC/rotate_vec.s", void rotate_vec(s32 *v, u32 angle, s32 *outX, s32 *outY, s32 *outZ))
{
    s32 val;
    s32 s;
    s32 c;
    s32 ax;
    s32 ay;
    s32 az;
    s32 x;
    s32 y;
    s32 z;
    s32 t0;
    s32 t1;
    s32 t2;

    val = gSineTable[(u8)angle >> 1];
    s = val / 0x40;
    ax = (v[3] * s) / 0x100;
    ay = (v[4] * s) / 0x100;
    az = (v[5] * s) / 0x100;
    val = gCosineTable[(u8)angle >> 1];
    c = val / 0x40;
    x = -ax;
    y = -ay;
    z = -az;
    t0 = c * v[0] + y * v[2] - z * v[1];
    t1 = c * v[1] - x * v[2] + z * v[0];
    t2 = c * v[2] + x * v[1] - y * v[0];
    s = -x * v[0] - y * v[1] - z * v[2];
    x = (s * ax + t0 * c + t1 * az - t2 * ay) / 0x100;
    y = (s * ay - t0 * az + t1 * c + t2 * ax) / 0x100;
    z = (s * az + t0 * ay - t1 * ax + t2 * c) / 0x100;
    *outX = (x * ((u16 *)v)[12]) / 0x10000;
    *outY = (y * ((u16 *)v)[13]) / 0x10000;
    *outZ = (z * ((u16 *)v)[14]) / 0x10000;
}
END_NONMATCH

// Scales a 3-vector to unit length in 8.8 fixed point: each component becomes
// component * 256 / length, with the length from the square root in gMathRoutines.
// A zero vector is left as it is.
void vec3_normalize_0801B540(s32 *vec)
{
    s32 len;

    len = ((s32 (*)(s32))gMathRoutines)(vec[0] * vec[0] + vec[1] * vec[1] + vec[2] * vec[2]);
    if (len != 0)
    {
        vec[0] = (vec[0] << 16) / len / 0x100;
        vec[1] = (vec[1] << 16) / len / 0x100;
        vec[2] = (vec[2] << 16) / len / 0x100;
    }
}

/* Fills the move record rec: the three offsets dx, dy, dz and the three skip values skipX, skipY, skipZ
 * as 32-bit words (rec[0..5]), then the three scales as 16-bit values (bytes 24..29). */
void store_record(u32 *rec, u32 dx, u32 dy, u32 dz, u32 skipX, u32 skipY, u32 skipZ, u16 scaleX, u16 scaleY, u16 scaleZ)
{
    rec[0] = dx;
    rec[1] = dy;
    rec[2] = dz;
    rec[3] = skipX;
    rec[4] = skipY;
    rec[5] = skipZ;
    ((u16 *)rec)[12] = scaleX;
    ((u16 *)rec)[13] = scaleY;
    ((u16 *)rec)[14] = scaleZ;
}

/* Multiplies the (x, y, z, w) quaternion q in place by the pure quaternion (0, vx, vy, vz), in 8.8 fixed
   point: the Hamilton product q * (0, v). */
void quat_mul_pure_fixed(s32 *q, s32 vx, s32 vy, s32 vz)
{
    s32 qx = q[0];
    s32 qy = q[1];
    s32 qz = q[2];
    s32 qw = q[3];

    q[0] = (qw * vx + qy * vz - qz * vy) / 0x100;
    q[1] = (qw * vy - qx * vz + qz * vx) / 0x100;
    q[2] = (qw * vz + qx * vy - qy * vx) / 0x100;
    q[3] = (-qx * vx - qy * vy - qz * vz) / 0x100;
}

/* quat_mul_fixed: q = q * p, the Hamilton product of two (x, y, z, w) quaternions in 8.8 fixed point. */
void sub_0801B684(s32 *q, s32 *p)
{
    s32 qx = q[0];
    s32 qy = q[1];
    s32 qz = q[2];
    s32 qw = q[3];
    s32 px = p[0];

    q[0] = (px * qw + p[3] * qx + p[2] * qy - p[1] * qz) / 0x100;
    q[1] = (qw * p[1] - qx * p[2] + qy * p[3] + qz * px) / 0x100;
    q[2] = (qw * p[2] + qx * p[1] - qy * px + qz * p[3]) / 0x100;
    q[3] = (qw * p[3] - qx * px - qy * p[1] - qz * p[2]) / 0x100;
}

/* Fills the four-word record rec with w0..w3 and returns it. */
u32 *sub_0801B73C(u32 *rec, u32 w0, u32 w1, u32 w2, u32 w3)
{
    rec[0] = w0;
    rec[1] = w1;
    rec[2] = w2;
    rec[3] = w3;
    return rec;
}

/* Zeroes the four words of a 16-byte record. */
void sub_0801B750(u32 *rec)
{
    rec[0] = 0;
    rec[1] = 0;
    rec[2] = 0;
    rec[3] = 0;
}

/* Starts an animation record: its point table, the number of points, the speed, and the position reset to 0xFFFF0000. */
void init_anim_record(struct AnimRec *rec, u32 points, u16 count, s16 speed)
{
    rec->unk0 = points;
    rec->unk4 = count;
    rec->unk8 = speed;
    rec->unkC = 0xFFFF0000;
}

/* Zeroes an animation record: its point table, point count, speed and position. */
void clear_anim_record(struct AnimRec *rec)
{
    rec->unk0 = 0;
    rec->unk4 = 0;
    rec->unk8 = 0;
    rec->unkC = 0;
}

/* Adds one frame to the OAM write list (gSys + 0x880): the frame index, the frame counter
   (advanced first) and the attribute halfword built from the record's palette, flags and
   tile. The list takes four halfwords per entry; the last one is left as it is. */
void anim_push_frame(struct AnimFrameRec *rec)
{
    u16 *cur;
    u32 attr;

    rec->unk1C++;
    cur = ((struct SysBlock *)gSys)->oamCur880;
    *cur = rec->unk1D;
    cur++;
    *cur = rec->unk1C;
    cur++;
    attr = (rec->unk20 << 12) | (rec->unk21 << 10) | rec->unk1E;
    *cur = attr;
    cur += 2;
    ((struct SysBlock *)gSys)->oamCur880 = cur;
}

/* Sets the blend shadows for a fade step at elapsed/total of the way through. Modes 2 and 3 use the
 * lighten-to-white BLDCNT value (0xBF), modes 0 and 1 the darken-to-black one (0xFF). Modes 0 and 2
 * count the BLDY shadow down from 16, modes 1 and 3 count it up, so the fade runs in the other
 * direction. */
void set_blend_shadow(u32 unused, s32 mode, u32 elapsed, u32 total)
{
    switch (mode)
    {
    case 0:
        gUnk_02000050 = 0xFF;
        gUnk_02000054 = 0x10 - (s32)(elapsed << 4) / (s32)total;
        break;
    case 1:
        gUnk_02000050 = 0xFF;
        gUnk_02000054 = (s32)(elapsed << 4) / (s32)total;
        break;
    case 2:
        gUnk_02000050 = 0xBF;
        gUnk_02000054 = 0x10 - (s32)(elapsed << 4) / (s32)total;
        break;
    case 3:
        gUnk_02000050 = 0xBF;
        gUnk_02000054 = (s32)(elapsed << 4) / (s32)total;
        break;
    }
}

/* Advances a fade animation by one frame: counts the frame, sets the blend shadow for it, and once
 * the counter reaches the duration, points the task at the idle description gAnimDescA and removes
 * it from its list (kind 3). */
void anim_tick(struct AnimTick *obj)
{
    obj->counter++;
    set_blend_shadow((u32)obj, obj->mode, obj->counter, obj->duration);
    if (obj->counter >= obj->duration)
    {
        if (obj != 0)
        {
            obj->desc = gAnimDescA;
            task_remove(obj, 3);
        }
    }
}

/* Stops animation task `obj`: points its description (unk18) back at the idle gAnimDescA and removes
 * it from list `prio`. */
void anim_task_stop(struct AnimTask *obj, u32 prio)
{
    obj->unk18 = gAnimDescA;
    task_remove(obj, prio);
}

/* Starts animation task `task` in list `prio`, playing `anim`. Zero duration: set the blend
   value at its end, copy it to the display and stop the task at once. Otherwise store the
   duration and mode and restart the frame counter. */
struct AnimTask *anim_task_start(struct AnimTask *task, u32 prio, const void *anim, u32 mode, u32 duration)
{
    u8 kind = prio;
    u16 dur = duration;

    task_insert(task, kind, (u32)anim);
    task->unk18 = gAnimDescA;
    if (dur == 0)
    {
        set_blend_shadow((u32)task, mode, 1, 1);
        copy_shadow_to_io();
        if (task != 0)
        {
            anim_task_stop(task, 3);
        }
    }
    else
    {
        ((struct AnimTick *)task)->duration = dur;
        ((struct AnimTick *)task)->mode = mode;
        ((struct AnimTick *)task)->counter = 0;
    }
    return task;
}

/* Switches the anim task to the class-D758 behaviour table, then removes it from the task list
 * (task_remove; kind bit 0 also frees its memory). */
void init_vt_08cdd758_remove(struct AnimTask *obj, u32 kind)
{
    obj->unk18 = gClassD758;
    task_remove(obj, kind);
}

/*
 * One frame of an on-screen timer (mm:ss:hh, struct TimerObj): counts it up or down while it runs
 * (dir != 0, not stopped), then draws its eight digit sprites when it is shown. Each digit is a
 * pair of tiles in the font, two tiles per step, and the colons (sprites 2 and 5) are raised by
 * one pixel.
 */
void timer_draw(struct TimerObj *timer)
{
    u8 digits[8];
    u8 n;
    u8 tileOfs;
    s16 *oam;
    u16 x;
    u16 y;
    u16 dy;
    s32 i;

    if (!(timer->flags & 2))
    {
        if (timer->dir > 0)
        {
            if (++timer->frames == 60)
            {
                timer->frames = 0;
                if (++timer->seconds == 60)
                {
                    timer->seconds = 0;
                    if (++timer->minutes == 100)
                    {
                        timer->minutes = 0;
                        timer->frames = 59;
                        timer->seconds = 59;
                        timer->minutes = 99;
                        timer->hundredths = 99;
                        timer->dir = 0;
                    }
                }
            }
        }
        else if (timer->dir < 0)
        {
            if (--timer->frames < 0)
            {
                timer->frames = 59;
                if (--timer->seconds < 0)
                {
                    timer->seconds = 59;
                    if (--timer->minutes < 0)
                    {
                        timer->dir = 0;
                        timer->hundredths = 0;
                        timer->minutes = 0;
                        timer->seconds = 0;
                        timer->frames = 0;
                    }
                }
            }
            if (timer->frames + timer->seconds + timer->minutes == 0)
            {
                timer->hundredths = 0;
                timer->dir = 0;
            }
        }
    }

    if (timer->gfx == 0xFFFF)
        return;
    if (!(timer->flags & 1))
        return;

    digits[2] = digits[5] = 0x20;
    tileOfs = 0;
    for (n = timer->minutes; n > 9; n -= 10)
        tileOfs += 2;
    digits[0] = tileOfs;
    tileOfs = 0;
    for (; n != 0; n--)
        tileOfs += 2;
    digits[1] = tileOfs;
    tileOfs = 0;
    for (n = timer->seconds; n > 9; n -= 10)
        tileOfs += 2;
    digits[3] = tileOfs;
    tileOfs = 0;
    for (; n != 0; n--)
        tileOfs += 2;
    digits[4] = tileOfs;
    n = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(timer->frames * 100, 60);
    timer->hundredths = n;
    tileOfs = 0;
    for (; n > 9; n -= 10)
        tileOfs += 2;
    digits[6] = tileOfs;
    tileOfs = 0;
    for (; n != 0; n--)
        tileOfs += 2;
    digits[7] = tileOfs;

    oam = ((struct SysBlock *)gSys)->oamCur880;
    x = timer->x;
    for (i = 0; i < 8; i++, x += 8)
    {
        dy = (i == 2 || i == 5) ? 0xFFFF : 0;
        y = timer->y;
        oam[0] = ((y + dy) & 0xFF) | 0x8000;
        oam[1] = x & 0x1FF;
        oam[2] = (((struct TimerFlags *)timer)->pal << 12) | ((timer->gfx >> 5) + digits[i]);
        oam += 4;
    }
    ((struct SysBlock *)gSys)->oamCur880 = oam;
}

/* Sets a timer's x and y (bytes 0x26 and 0x27) to the same value, and shows it (flags bit 0, 0x28). */
void obj_set_bytes_26_27(u8 *obj, u8 value)
{
    obj[0x26] = value;
    obj[0x27] = value;
    obj[0x28] |= 1;
}

/* Sets the clock's hours, minutes and seconds (bytes +0x22 to +0x24), its fraction at +0x25 (s * 100 / 60),
 * clears +0x29 and bit 1 of +0x28. */
void timer_set_time(u8 *timer, u8 h, u8 m, s8 s)
{
    u8 *field = timer + 0x22;
    u8 zero = 0;
    s32 fraction;

    *field = h;
    field++;
    *field = m;
    field++;
    *field = s;
    fraction = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(s * 100, 0x3C);
    timer[0x25] = fraction;
    timer[0x29] = zero;
    ((struct Flag1 *)&timer[0x28])->b1 = 0;
}

/* Sets an on-screen timer's first digit tile (unk20 / TimerObj.gfx, 0xFFFF for none) and its palette
 * row. A real tile copies the font glyph parts into OBJ VRAM at that tile. */
void anim_set_gfx(struct AnimTask *timer, u16 firstTile, u8 palette)
{
    u32 size;

    timer->unk20 = firstTile;
    if (firstTile != 0xFFFF)
    {
        size = read_varlen_plus1(gFontGlyphParts);
        dma_copy_or_queue(timer->unk1C, (void *)(firstTile + 0x06010000), size, 0x20, 0);
    }
    ((struct GfxBits *)&timer->unk28)->pal = palette;
}

/* Frees a timer task: resets its description, frees its glyph block (unk1C) and removes it from the task list. */
void anim_task_free(struct AnimTask *task, u32 prio)
{
    task->unk18 = gTimerDesc;
    if (task->unk1C != 0)
    {
        heap_free_a(task->unk1C);
    }
    task_remove(task, prio);
}

/* Adds an anim task to obj at priority prio, tagged with data. The task's unk18 is the timer
   description (gTimerDesc), its unk1C is a heap block holding the decompressed font glyph parts,
   and its counters and flags are cleared. */
struct AnimTask *anim_task_create(void *obj, u32 prio, const void *data)
{
    void *glyphs;
    struct AnimTask *task;

    task_insert(obj, (u8)prio, (u32)data);
    task = obj;
    task->unk18 = gTimerDesc;
    glyphs = heap_alloc(read_varlen_plus1(gFontGlyphParts), 1, gHeapTagAnimTask, 0);
    task->unk1C = glyphs;
    ((void (*)(const void *, void *))gUnk_03000C84)(gFontGlyphParts, glyphs);
    task->unk20 = 0;
    task->filler22[0] = 0;
    task->filler22[1] = 0;
    task->filler22[2] = 0;
    task->filler22[3] = 0;
    ((struct Flag0 *)&task->unk28)->b0 = 0;
    return task;
}

/* Frees the on-screen timer task gCurObj (created at priority 3 by the timer setup that follows
 * it) and clears the pointer. Does nothing when there is no timer. */
void anim_global_free(void)
{
    if (gCurObj != 0)
    {
        anim_task_free(gCurObj, 3);
        gCurObj = 0;
    }
}

// Creates the on-screen timer task gCurObj at priority prio if there is none yet, then sets its flag bits.
void anim_global_create(u32 prio)
{
    if (gCurObj == 0)
    {
        gCurObj = anim_task_create(heap_alloc2(0x2C, 0, gHeapTagAnimTask, 0), (u8)prio, gHeapTagAnimTask);
        set_flag_2_2(gCurObj);
    }
}

extern u8 sprite_hook_c[];
/* The end of serial_routine_b's block is the address of serial_routine_a (0x0800098C), but the
   original loads it from a literal pool entry of its own, so it was a symbol of its own; spelled
   here from the symbol before it (sprite_hook_c, 0x080008F0) until config/symbols.txt gets a
   `dup=serial_routine_b_end` on serial_routine_a, as decompress_routine_end has. */
#define SERIAL_ROUTINE_B_END (sprite_hook_c + 0x9C)
/* Sets up an animation's graphics: the 0xA000-byte bitmap buffer (its second half is copied to VRAM at
   vramOfs), a 0x280-byte buffer, and RAM copies of the two serial routines (tableA, tableB). Returns obj. */
struct AnimGfx *anim_load_gfx(struct AnimGfx *obj, u16 vramOfs, u16 b, u8 c)
{
    void *buf;

    obj->gfx = heap_alloc(0xA000, 1, gHeapTagAnimGfxBig, 1);
    obj->gfxHalf = obj->gfx + 0x5000;
    obj->buf8 = heap_alloc(0x280, 0, gHeapTagAnimGfxMid, 1);
    {
        u32 size = gUnk_08000AF0 - serial_routine_a;
        buf = heap_alloc(size, 0, gHeapTagAnimTableA, 0);
        obj->tableA = buf;
        size >>= 2;
        size &= 0x1FFFFF;
        size |= 0x04000000;
        cpu_set(serial_routine_a, buf, size);
    }
    {
        u32 size = SERIAL_ROUTINE_B_END - serial_routine_b;
        buf = heap_alloc(size, 0, gHeapTagAnimTableB, 0);
        obj->tableB = buf;
        size >>= 2;
        size &= 0x1FFFFF;
        size |= 0x04000000;
        cpu_set(serial_routine_b, buf, size);
    }
    obj->vramOfs = vramOfs;
    obj->unkE = b;
    obj->unk10 = c;
    dma_copy_or_queue(obj->gfxHalf, (void *)(vramOfs + 0x06000000), 0x5000, 0x20, 0);
    return obj;
}

/* Clips the line (x0, y0)-(x1, y1) to the 240x160 screen (Cohen-Sutherland): the endpoints outside
   the screen move to where the line crosses an edge. Returns 1 if the clipped line is visible, else 0. */
u8 clip_to_screen_rows(void *obj, s16 *x0, s16 *y0, s16 *x1, s16 *y1)
{
    u8 out0;
    u8 out1;

    out0 = 0;
    out1 = 0;
    if (*x0 < 0)
        out0 = 1;
    else if (*x0 > 0xEF)
        out0 = 2;
    if (*y0 < 0)
        out0 |= 4;
    else if (*y0 > 0x9F)
        out0 |= 8;
    if (*x1 < 0)
        out1 = 1;
    else if (*x1 > 0xEF)
        out1 = 2;
    if (*y1 < 0)
        out1 |= 4;
    else if (*y1 > 0x9F)
        out1 |= 8;

    if (out0 == 0 && out1 == 0)
        return 1;
    if (out0 & out1)
    {
    reject:
        return 0;
    }

    if (out0 != 0)
    {
        if (out0 & 1)
        {
            s32 y = (*y1 - *y0) * (0 - *x0) / (*x1 - *x0) + *y0;
            if (y >= 0 && y < 0xA0)
            {
                *x0 = 0;
                *y0 = y;
                goto clip_end;
            }
        }
        else if (out0 & 2)
        {
            s32 y = (*y1 - *y0) * (0xEF - *x0) / (*x1 - *x0) + *y0;
            if (y >= 0 && y < 0xA0)
            {
                *x0 = 0xEF;
                *y0 = y;
                goto clip_end;
            }
        }
        if (out0 & 4)
        {
            s32 x = (*x1 - *x0) * (0 - *y0) / (*y1 - *y0) + *x0;
            if (x < 0 || x >= 0xF0)
                goto reject;
            *x0 = x;
            *y0 = 0;
        }
        else if (out0 & 8)
        {
            s32 x = (*x1 - *x0) * (0x9F - *y0) / (*y1 - *y0) + *x0;
            if (x < 0 || x >= 0xF0)
                goto reject;
            *x0 = x;
            *y0 = 0x9F;
        }
        else
        {
            goto reject;
        }
    }

clip_end:
    if (out1 != 0)
    {
        if (out1 & 1)
        {
            s32 y = (*y1 - *y0) * (0 - *x0) / (*x1 - *x0) + *y0;
            if (y >= 0 && y < 0xA0)
            {
                *x1 = 0;
                *y1 = y;
                return 1;
            }
        }
        else if (out1 & 2)
        {
            s32 y = (*y1 - *y0) * (0xEF - *x0) / (*x1 - *x0) + *y0;
            if (y >= 0 && y < 0xA0)
            {
                *x1 = 0xEF;
                *y1 = y;
                return 1;
            }
        }
        if (out1 & 4)
        {
            s32 x = (*x1 - *x0) * (0 - *y0) / (*y1 - *y0) + *x0;
            if (x < 0 || x >= 0xF0)
                goto reject;
            *x1 = x;
            *y1 = 0;
        }
        else if (out1 & 8)
        {
            s32 x = (*x1 - *x0) * (0x9F - *y0) / (*y1 - *y0) + *x0;
            if (x < 0 || x >= 0xF0)
                goto reject;
            *x1 = x;
            *y1 = 0x9F;
        }
        else
        {
            goto reject;
        }
    }
    return 1;
}

// Sets one pixel of a 4bpp 256-pixel-wide bitmap (odd x is the high nibble).
static inline void plot_4bpp(u8 **bitmap, s16 x, s16 y, s16 color)
{
    u8 *p = *bitmap + (y * 256 + x) / 2;
    s16 odd = x & 1;

    if (odd)
    {
        *p = (*p & 0xF) | (color * 16);
    }
    else
    {
        *p &= 0xF0;
        *p |= color;
    }
}

/* Draws a line in the 4bpp 256-pixel-wide bitmap at *bitmap, clipped to the screen, with a
 * symmetric double-step algorithm: every step plots two pixels from each end, picking one of three
 * patterns by the error term, then the last (length + 1) % 4 - 1 pixels are plotted from the start.
 * The steep branch adds dy * 4 (not dx * 4) in its shallow loop and compares with (dy - dx) * 2 in
 * its steep loop, as the original does. */
void sub_0801C124(u8 **bitmap, s16 x0, s16 y0, s16 x1, s16 y1, u8 color)
{
    s16 dx;
    s16 dy;
    s16 sx;
    s16 sy;
    s16 err;
    s32 neg;

    if (!clip_to_screen_rows(bitmap, &x0, &y0, &x1, &y1))
        return;
    dx = x1 - x0;
    dy = y1 - y0;
    neg = dx < 0;
    sx = 1;
    if (neg)
    {
        sx = -1;
        dx = -dx;
    }
    neg = dy < 0;
    sy = 1;
    if (neg)
    {
        sy = -1;
        dy = -dy;
    }
    if (dx >= dy)
    {
        s32 i;

        err = -dx;
        if (dx >= dy * 2)
        {
            s32 j;

            for (j = 0; j < (dx + 1) / 4; j++)
            {
                err += dy * 4;
                if (err < 0)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0 + sx, y0, color);
                    plot_4bpp(bitmap, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                }
                else if (err < dy * 2)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0 + sx, y0, color);
                    plot_4bpp(bitmap, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy;
                    y1 -= sy;
                    err -= dx * 2;
                }
                else
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    y0 += sy;
                    y1 -= sy;
                    plot_4bpp(bitmap, x0 + sx, y0, color);
                    plot_4bpp(bitmap, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                    err -= dx * 2;
                }
            }
        }
        else
        {
            s32 j;

            for (j = 0; j < (dx + 1) / 4; j++)
            {
                err += dy * 4 - dx * 2;
                if (err >= 0)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0 + sx, y0 + sy, color);
                    plot_4bpp(bitmap, x1 - sx, y1 - sy, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    err -= dx * 2;
                }
                else if (err < (dy - dx) * 2)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0 + sx, y0, color);
                    plot_4bpp(bitmap, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy;
                    y1 -= sy;
                }
                else
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    y0 += sy;
                    y1 -= sy;
                    plot_4bpp(bitmap, x0 + sx, y0, color);
                    plot_4bpp(bitmap, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                }
            }
        }
        for (i = 1; i < (dx + 1) % 4; i++)
        {
            plot_4bpp(bitmap, x0, y0, color);
            x0 += sx;
            err += dy * 2;
            if (err >= 0)
            {
                y0 += sy;
                err -= dx * 2;
            }
        }
    }
    else
    {
        s32 i;

        err = -dy;
        if (dy >= dx * 2)
        {
            s32 j;

            for (j = 0; j < (dy + 1) / 4; j++)
            {
                err += dy * 4;
                if (err < 0)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0, y0 + sy, color);
                    plot_4bpp(bitmap, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                }
                else if (err < dx * 2)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0, y0 + sy, color);
                    plot_4bpp(bitmap, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    x0 += sx;
                    x1 -= sx;
                    err -= dy * 2;
                }
                else
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    x0 += sx;
                    x1 -= sx;
                    plot_4bpp(bitmap, x0, y0 + sy, color);
                    plot_4bpp(bitmap, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    err -= dy * 2;
                }
            }
        }
        else
        {
            s32 j;

            for (j = 0; j < (dy + 1) / 4; j++)
            {
                err += dx * 4 - dy * 2;
                if (err >= 0)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0 + sx, y0 + sy, color);
                    plot_4bpp(bitmap, x1 - sx, y1 - sy, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    err -= dy * 2;
                }
                else if (err < (dy - dx) * 2)
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    plot_4bpp(bitmap, x0, y0 + sy, color);
                    plot_4bpp(bitmap, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    x0 += sx;
                    x1 -= sx;
                }
                else
                {
                    plot_4bpp(bitmap, x0, y0, color);
                    plot_4bpp(bitmap, x1, y1, color);
                    x0 += sx;
                    x1 -= sx;
                    plot_4bpp(bitmap, x0, y0 + sy, color);
                    plot_4bpp(bitmap, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                }
            }
        }
        for (i = 1; i < (dy + 1) % 4; i++)
        {
            plot_4bpp(bitmap, x0, y0, color);
            y0 += sy;
            err += dx * 2;
            if (err >= 0)
            {
                x0 += sx;
                err -= dy * 2;
            }
        }
    }
}
