/* agbcc: -fno-builtin */
#include "global.h"
#include "ram_routines.h"
#include "ram_routines.h"

struct WindowObj;

struct WindowChild
{
    u8 filler0[0x14];
    struct WindowObj *unk14;
    const void *cls18;
};

struct SpriteRec
{
    u16 x;
    s16 y;
    u8 filler4[0x12 - 0x4];
    u8 b12;
};

/* One scrolling layer of a WindowSlide (0x10 bytes) */
struct SlideLayer
{
    u16 tile;
    u16 x;
    u16 y;
    u8 dx;
    u8 dy;
    u8 on;
    u8 unkD;
    u8 fillerA[0x10 - 0xA];
};

struct WindowSlide
{
    u8 filler0[0xC];
    u8 state;
    u8 fillerD[0x14 - 0xD];
    struct SlideLayer layers[3];
};

struct WindowGfx
{
    u8 filler0[0x1C];
    s16 busy1C;
    u8 filler1E[0x68 - 0x1E];
    void *p68;
    u8 filler6C[0x70 - 0x6C];
    void *p70;
    u8 filler74[0x78 - 0x74];
    void *p78;
};

/* gUnk_03000388 seen as key state */
struct MenuKeys
{
    u16 held;
    u16 pressed;
    u16 filler4;
    u16 repeat;
};

struct WindowObj
{
    u8 state;
    u8 filler1[0x14 - 0x1];
    struct WindowObj *unk14;
    const void *cls18;
    struct WindowChild *child1C;
    void *menu20;
    void *owner24;
    struct WindowGfx *sub28;
    void *buf2C;
    struct SpriteRec *sprite30;
    struct SpriteRec *sprite34;
    struct SpriteRec *sprite38;
    u8 filler3C[0x40 - 0x3C];
    void *ptr40;
    u8 filler44[0x4C - 0x44];
    u32 words4C[2];
    u32 unk54;
    u32 words58[4];
    u32 words68[7];
    void *ptr84;
    struct WindowSlide *p88;
    u8 list8C[0xA6 - 0x8C];   /* build_menu_list buffers */
    u8 listA6[0xDA - 0xA6];
    u8 listDA[0xDE - 0xDA];
    u8 textDE[0x10C - 0xDE];   /* char_menu_cell rows, picked by b19E bits 0-6 */
    u8 text10C[0x138 - 0x10C];
    u8 text138[0x144 - 0x138];
    void *p144;
    u8 filler148[0x14A - 0x148];
    u8 slideMax14A;
    u8 slideStep14B;
    u8 slideMin14C;
    u8 b14D;
    u8 b14E;
    u8 state14F;
    u8 unk150;
    u8 flags151;
    u8 byte152;
    u8 byte153;
    u8 byte154;
    u8 b155;
    u8 sub156;
    u8 filler157[0x158 - 0x157];
    void *p158;
    void *p15C;
    u8 filler160[0x164 - 0x160];
    u16 unk164;
    u8 filler166;
    u8 unk167;
    u8 b168;
    u8 filler169[0x16C - 0x169];
    s32 size16C;   /* size of the unpacked graphics in p174 */
    void *p170;    /* packed ROM data being loaded */
    void *p174;    /* work buffer */
    s32 size178;
    u16 vram17C;
    u16 blend17E;
    u8 *settings180; /* gUnk_03000388: [8] key repeat delay, [9] repeat rate, +0x3C enabled keys (10 bits) */
    u16 shadow184;   /* enabled keys before the window opened */
    u8 unk186;       /* key repeat delay before the window opened */
    u8 unk187;       /* key repeat rate before the window opened */
    u8 b188;
    u8 cursor189;
    u8 count18A;
    u8 a18B[3];
    u8 a18E[3];
    u8 menuCounts[3];  /* build_menu_list results; read as one word with b190 */
    u8 b194;
    u8 filler195[0x197 - 0x195];
    u8 b197;
    u8 b198;
    u8 b199;
    u8 b19A;
    u8 b19B;
    u8 filler19C[0x19E - 0x19C];
    u8 b19E;
    u8 b19F;
    u8 b1A0;
    u8 b1A1;
    u8 b1A2;
    u8 b1A3;
    u8 b1A4;
    u8 b1A5;
    u8 b1A6;
    u8 filler1A7[0x1A8 - 0x1A7];
    s32 path1A8; /* poll_spline_path outputs */
    s32 path1AC;
    u8 filler1B0[0x1BC - 0x1B0];
    u8 b1BC;
    u8 b1BD;
    u8 b1BE;
    u8 area1BF[2];   /* area ids of the two map labels */
    u8 labelWidth[2]; /* pixel width of each label, rounded up */
    u8 labelX1C3[2];
    u8 labelY1C5[2];
    u8 filler1C7;
    u16 h1C8[12];
    void *p1E0[11];
    u8 filler20C[0x220 - 0x20C];
    void *p220;
    u8 filler224[0x258 - 0x224];
    void *labelGfx[2]; /* rendered label tiles, 0x20-aligned inside */
};

struct MenuHead
{
    u8 filler0[0x34];
    u16 unk34;
    u8 filler36[0x4A - 0x36];
    u16 unk4A;
};

struct SpriteRecFlags
{
    u8 filler0[0x12];
    u8 low : 4;
    u8 bit4 : 1;
    u8 high : 3;
};

struct SpriteRecBits
{
    u8 filler0[0x12];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 rest : 4;
};

/* The window's parent (WindowObj.unk14) as window_obj_step reads it */
struct WindowParent
{
    u8 filler0[0x124];
    u16 area124;
    u8 filler126[0x208 - 0x126];
    u8 flags208_0 : 2;
    u32 side : 1;      /* which of the two map labels is the current area */
    u8 flags208_3 : 1;
    u8 sameArea : 1;   /* both labels show area124 */
    u8 flags208_5 : 3;
    u8 filler209[0x2D8 - 0x209];
    u8 kind2D8 : 5;    /* 0x1F: no second area */
    u8 rest2D8 : 3;
    u8 filler2D9;
    u16 area2DA;
};

/* gSelTableA: 0x10 bytes each */
struct SelEntry
{
    void *script0;
    void *script4;
    u8 filler8[0xC - 0x8];
    u8 page;
    u8 fillerD[0x10 - 0xD];
};

/* gAreaEntryTable: 0x18 bytes each */
struct AreaEntry
{
    u8 unk0;
    u8 layout;
    u8 filler2[0x18 - 0x2];
};

/* gLayoutTable: label position and text id of a map layout */
struct LayoutPos
{
    u8 x;
    u8 y;
    u8 text;
    u8 filler3;
};

/* gSys as window_obj_step uses it */
struct WindowSys
{
    u8 filler0[0x2];
    u16 dirty2;
    u8 filler4[0x78 - 0x4];
    u16 keys78 : 10;
    u16 filler78 : 6;
    u16 keys7A;
    u8 filler7C[0x884 - 0x7C];
    u32 unk884;
    u8 options888;
    u8 filler889[0x8C0 - 0x889];
    u8 language;
};

extern u8 gUnk_03000388[]; /* key input settings: [8] repeat delay, [9] repeat rate, +0x3C enabled keys */

/* Stores through a pointer to the field, so its address is taken before the value is computed */
#define SET_FIELD(field, value) do { void **slot_ = (void **)&(field); *slot_ = (value); } while (0)

#define KEY_INPUT_ENABLED_KEYS 0x3C /* u16 offset in gUnk_03000388 */
#define KEYS_ALL 0x3FF              /* all 10 GBA buttons */
extern u8 *gUnk_03000FC0;
extern const u8 gWindowObjClass[];
extern const u8 gWindowChildClass[];
extern const u8 gMenuChildTag[];
extern const u8 gMenuObjTag[];
extern const u8 gMenuBufTag[];

void task_insert(void *node, u8 kind, u32 data);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);
void *menu_obj_init(void *obj, u32 kind, const void *tag, u32 flag);
void *clear_anim_record(void *block);
void sub_08117380(void *menu);
void sub_0811733C(void *menu, u32 a);
u32 sub_obj_running(void *menu);
u32 state_mode(void *owner);
void clear_slot_marks(void *owner);
u8 menu_cursor_state0(struct WindowObj *obj);
void menu_reel_state1(struct WindowObj *obj);
u32 poll_spline_path(void *buf, void *x, void *h);
void obj_load_record(void *rec, u32 a, s32 b, u32 c, u32 d);
void sprite_update_cd0(void *sprite);
void char_menu_cell(u32 idx, u32 ch, u32 attr, u32 zero);
void set_slot_value(u32 id, s32 value);
void char_menu_cursor_step(struct WindowObj *obj);
void obj_sprite_state_step(struct WindowObj *obj);
void obj_sprite_refresh(struct WindowObj *obj);
void heap_free_a(void *p);
void heap_free_b(void *p);
void owner_destroy(void *owner, u32 mode);
void menu_obj_free(void *sub, u32 mode);
void obj_free_buffers_and_remove(void *sub, u32 mode);
void run_pending_obj_callbacks(void);
void task_remove(void *node, u32 kind);
u8 test_flag(u8 *table, u8 *tableB, u16 id);
void sub_08115F54(void *sub, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void cpu_fast_set(const void *src, void *dst, u32 control);
extern u16 gUnk_02000048; /* WININ shadow, then WINOUT */
extern u16 gUnk_02000008;   /* BG0CNT shadow */
extern u16 gUnk_0200000E;   /* BG3CNT shadow (BG2CNT just below it) */
extern u16 gUnk_02000012;   /* BG0VOFS shadow */
extern u16 gUnk_02000014[]; /* BG1HOFS.. scroll shadows */
extern u16 gUnk_02000040;   /* WIN0H shadow */
extern u16 gUnk_02000052;   /* BLDALPHA shadow */

static inline u8 menu_cancel(u32 se)
{
    set_slot_value(se, -1);
    return 2;
}

/* Constructor of the window task: inserts it, saves the key input settings (enabled keys, repeat delay
 * and rate) and switches to all keys with repeat 10/8, blanks the display, and creates its child task,
 * menu object and animation record. screen_obj_destroy is its destructor. */
struct WindowObj *window_obj_init(struct WindowObj *obj, u8 prio, u32 arg, u32 flags)
{
    struct WindowChild *child;
    u16 enabledKeys;

    task_insert(obj, prio, arg);
    obj->cls18 = gWindowObjClass;
    obj->flags151 = flags;
    obj->settings180 = gUnk_03000388;
    enabledKeys = *(u16 *)(gUnk_03000388 + KEY_INPUT_ENABLED_KEYS);
    obj->shadow184 = ((u32)enabledKeys << 22) >> 22;
    *(u16 *)(gUnk_03000388 + KEY_INPUT_ENABLED_KEYS) = enabledKeys | KEYS_ALL;
    obj->unk186 = obj->settings180[8];
    obj->unk187 = obj->settings180[9];
    obj->settings180[8] = 10;
    obj->settings180[9] = 8;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    child = (struct WindowChild *)heap_alloc2(0x1C, 0, gMenuChildTag, 1);
    task_insert(child, 8, (u32)gMenuChildTag);
    child->cls18 = gWindowChildClass;
    obj->child1C = child;
    obj->menu20 = menu_obj_init(heap_alloc2(0x5C, 0, gMenuObjTag, 1), 8, gMenuObjTag, 8);
    obj->buf2C = clear_anim_record(heap_alloc2(0x10, 0, gMenuBufTag, 1));
    obj->child1C->unk14 = obj;
    return obj;
}

// Destructor of the window object built by window_obj_init: blanks the display (DISPCNT,
// windows and blending off), frees the object's buffers, its owner, menu and child task,
// then removes the object itself from the task list.
void screen_obj_destroy(struct WindowObj *obj, u32 flags)
{
    void **buf88;
    s32 i;

    obj->cls18 = gWindowObjClass;
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;
    for (i = 10; i >= 0; i--)
    {
        if (obj->p1E0[i] != NULL)
            heap_free_a(obj->p1E0[i]);
    }
    if (test_flag((u8 *)gUnk_03000FC0 + 0x38C, 0, 0x225) << 24 != 0)
    {
        if (obj->flags151 == 0xFF && obj->sub28 != NULL)
            obj_free_buffers_and_remove(obj->sub28, 3);
    }
    if (obj->owner24 != NULL)
        owner_destroy(obj->owner24, 3);
    run_pending_obj_callbacks();
    buf88 = (void **)&obj->p88;
            if (obj->labelGfx[1] != NULL)
            heap_free_a(obj->labelGfx[1]);
        if (obj->labelGfx[0] != NULL)
            heap_free_a(obj->labelGfx[0]);
    if (obj->p158 != NULL)
        heap_free_a(obj->p158);
    if (*buf88 != NULL)
        heap_free_a(*buf88);
    if (obj->p144 != NULL)
        heap_free_a(obj->p144);
    if (obj->p220 != NULL)
        heap_free_a(obj->p220);
    heap_free_b(obj->buf2C);
    if (obj->menu20 != NULL)
        menu_obj_free(obj->menu20, 3);
    if (obj->child1C != NULL)
        task_remove(obj->child1C, 3);
    task_remove(obj, flags);
}

void *heap_alloc(u32 size, u32 a, const void *tag, u32 b);
u8 build_menu_list(void *buf, u32 a, u32 b);
u8 char_menu_list(u32 kind, void *buf, u32 b);
void **table_085213b8(u32 id);
u16 read_var(u16 id);
u8 *area_ptr_lookup(u8 id);
u8 *area_table_lookup_081240AC(u16 id);
void draw_text_line(void *dst, u32 width, u32 a, u32 b, u8 *text, u32 c);
void *rom_table_entry(u32 id, s32 *size);
s32 read_varlen_plus1(void);
void *heap_alloc_raw(u32 a, s32 size, const void *tag);
s32 unpack_to_block(void *src, void *dst, u32 a);
void cpu_set(const void *src, void *dst, u32 ctl);
void heap_free(void *p);
void init_obj_09a8(u16 a, u32 b, u32 c, u32 d);
void window_obj_create_sprites(struct WindowObj *obj);
struct WindowChild *owner_create(void *obj, u32 a, const void *tag);
void *owner_init_entry(void *owner, u32 a, u32 b, void *vram, u32 c, void *buf, u32 d, u32 e, u32 f, u32 g);
void screen_pending_redraw(struct WindowObj *obj);
struct WindowGfx *obj_init_task_and_buffers(void *obj, u32 a, const void *tag, u32 b, u32 c);
void *memcpy(void *dst, const void *src, unsigned long n);
void begin_state_mode(void *owner, void *script);
void start_sub_obj_display(struct WindowObj *obj);
void obj_release_slots(void *sprite);
void menu_transition_step(struct WindowObj *obj);
u8 sub_08122768(struct WindowObj *obj);
void start_sub_obj(struct WindowObj *obj);
void set_irq_callback(u32 a, void *b);
void set_flags_2_3(void *obj);
void sub_0800063C(void);
u8 screen_helpers_obj_state_step(struct WindowObj *obj);
extern u16 *gUnk_03000FE4;
extern u16 *gUnk_03000FE8;
extern const u8 gTagMmsb[];
extern const u8 gTagMrst[];
extern const u8 gTagMbgw[];
extern const u8 gTagMevd[];
extern const u8 gTagMmpp[];
extern const u8 gTagWork[];
extern const u8 gTagTmev[];
extern const u8 gTagTmap[];
extern const u8 gTagMscr[];
extern const struct SelEntry gSelTableA[];
extern const struct AreaEntry gAreaEntryTable[];
extern const struct LayoutPos gLayoutTable[];
extern struct WindowSys gSys;
extern void (*gUnk_03000C78)(void);
extern void (*gUnk_03000C84)(void *src, void *dst);
extern u8 gUnk_03000C80;
extern const u8 gWindowRowIds[];
extern u8 gUnk_02000080[];
extern u8 gUnk_02000160[];
/* Name text of a map layout (gLayoutTable) */
static inline u8 *layout_text(u16 layout)
{
    return area_ptr_lookup(gLayoutTable[layout].text);
}

/* Not matching yet:
 * - case 0, flags151 != 0xFF: the original reloads 0x14F for the page store into r6, this build
 *   into r4 (two reload registers fewer used since the 0xFF branch), so the reload registers
 *   rotate differently up to the b194 loop. The original also loads 0x154 into r5 afresh where
 *   the post-reload constant pass would turn it into a subtract from 0x18A, so r5 is written (or
 *   a label sits) somewhere between the count18A and byte154 stores there. An if/else or a
 *   store-3-then-4 form for count18A, a chained 0xFF branch, an entry pointer, an if chain or an
 *   assignment inside the switch for the page do not help.
 * - label loop (u32 `side` bitfield, second layout text read through layout_text with a u16
 *   layout): the loop itself matches (n in r9, the 0x1BC8 constant and n + 1 in r8). What is
 *   left is the stack slots of the eight obj + constant pointers hoisted at the top
 *   (sp+0x38..0x54): without the extensions of a u8 `side` the gcse expression table has 867
 *   buckets instead of 877 and the slots come out rotated (877..887 or 825..835 buckets keep
 *   the original order). With a u8 `side` (206 diff lines) n is allocated before the constant
 *   and they swap r8/r9; a u32 `side` alone hoists obj + 0x1C1 in the second loop pass (207
 *   insns instead of 209), which takes r10 from parent. Tried on top of this: layout_text for
 *   the first text read too (236), other parameter types (u8 194, s16 192, u32/s32 190), u32
 *   for the other 0x208 or 0x2D8 bitfields (sameArea 3322, kind2D8 196 with a rotation one slot
 *   short and a shift pair instead of the and), `!side` (3258) or `side ^ 1` (220) for the other
 *   label, and grouping the three break conditions into one `if` (3540), the first two (3144)
 *   or the last two (409). Helpers for the other table reads move their loads ahead of the
 *   store address.
 * - case 9: the slot pointer gets obj + 0x1E0 before i * 4; the original computes i * 4 first,
 *   as an array store would, but a plain array store expands the call first (calls in the
 *   right-hand side are expanded before a non-variable target); only hiding the call from
 *   that, e.g. in a statement expression, keeps the address first
 *   (`obj->p1E0[i] = ({ heap_alloc(...); });` matches this part). A static inline helper
 *   returning the block, or a u16 * screen-block field type, gives the plain array store and
 *   moves code all over the function (then 206 -> 368 diff lines); a helper taking the slot
 *   (`alloc(&obj->p1E0[i])`) computes i * 4 first but adds obj before 0x1E0 (208).
 * The 0x02000080 / 0x02000014 pool words are plain numbers in the original
 *   (config/pool_numbers.txt): with gUnk_02000080 the palette address is loaded before the cpu_set arguments (+29 diff
 *   lines), and gUnk_02000014 is addressed with offsets instead of the adds #2 walk the
 *   constant gets (1062 lines; walking a pointer over it: 290..350). */
NONMATCH("asm/code_08118A0C/window_obj_step.s", void window_obj_step(struct WindowObj *obj))
{
    struct WindowParent *parent = (struct WindowParent *)obj->unk14;
    s32 size;
    u8 ids[16];
    vu16 *io; /* walks the window shadow registers */

    switch (obj->state)
    {
    case 0:
        MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x06000000, 0x10000);
        SET_FIELD(obj->p220, heap_alloc(0x800, 1, gTagMmsb, 1));
        SET_FIELD(obj->p144, heap_alloc(0x140, 1, gTagMrst, 1));
        gUnk_03000FE8 = gUnk_03000FE4 = obj->p144;
        {
        s32 i;
        for (i = 0; i < 160; i++)
        {
            u16 dy = i;
            s32 halfWidth;
            u16 win;

            if (dy <= 46)
                dy = 46 - dy;
            else
                dy = dy - 46;
            halfWidth = 0;
            if (dy < 30)
                halfWidth = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(841 - dy * dy);
            win = 0;
            if (halfWidth < 40)
                win = ((40 - halfWidth) << 8) | (40 + halfWidth);
            gUnk_03000FE4[i] = win;
        }
        }
        gUnk_03000FE4 = gUnk_03000FE8;
        SET_FIELD(obj->p88, heap_alloc(0x40, 1, gTagMbgw, 1));
        SET_FIELD(obj->p158, heap_alloc(0x300, 1, gTagMevd, 1));
        if (obj->flags151 == 0xFF)
        {
            obj->state14F = 0;
            obj->cursor189 = 0;
        }
        else
        {
            obj->state14F = gSelTableA[obj->flags151].page;
            switch (obj->state14F)
            {
            case 0:
                obj->cursor189 = 0;
                break;
            case 1:
                obj->cursor189 = 0;
                break;
            }
        }
        obj->count18A = test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) ? 4 : 3;
        obj->unk164 = 1;
        obj->unk167 = 0;
        obj->byte152 = 0;
        obj->byte153 = 0;
        obj->byte154 = 0;
        obj->b155 = 0;
        obj->menuCounts[0] = build_menu_list(obj->list8C, 3, 0);
        obj->menuCounts[1] = build_menu_list(obj->listA6, 1, 1);
        obj->menuCounts[2] = build_menu_list(obj->listDA, 1, 2);
        obj->b194 = 0;
        {
        s32 i;
        for (i = 0; i < 3; i++)
        {
            obj->a18B[i] = 0;
            obj->a18E[i] = 0;
        }
        }
        {
        s32 i;
        for (i = 0; i < 3; i++)
        {
            if (obj->menuCounts[i] != 0)
            {
                obj->b194 = i;
                break;
            }
        }
        }
        obj->b197 = 0;
        obj->b198 = 0;
        obj->b199 = 0;
        obj->b19A = 0;
        obj->b19B = 0;
        obj->b19E = 0;
        obj->b19F = 0;
        obj->b1A0 = 0;
        obj->b1A6 = 0;
        obj->b1A4 = 0x2D;
        obj->b1A5 = 0;
        obj->b1A1 = char_menu_list(0, obj->textDE, 0);
        obj->b1A2 = char_menu_list(1, obj->text10C, 0);
        obj->b1A3 = char_menu_list(2, obj->text138, 0);
        obj->b1BC = 0;
        obj->b1BD = 0;
        obj->sub156 = 0;
        obj->b1BE = 0;
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) && obj->flags151 == 0xFF)
        {
            void **fonts = table_085213b8(1);
            u8 *text;
            s32 n;
            s32 c;
            s32 font;

            obj->area1BF[parent->side] = gAreaEntryTable[parent->area124].layout;
            if (parent->sameArea || parent->kind2D8 == 0x1F)
                obj->area1BF[1 - parent->side] = gAreaEntryTable[parent->area124].layout;
            else
                obj->area1BF[1 - parent->side] = gAreaEntryTable[parent->area2DA].layout;
            if (obj->area1BF[parent->side] == 0)
            {
                obj->b1BE = 0xFF;
            }
            else
            {
                for (n = 0; n < 2; n++)
                {
                    obj->labelWidth[n] = 0;
                    if (n != 0)
                    {
                        if (read_var(0x1BC8) == 0 || obj->area1BF[parent->side] == read_var(0x1BC8))
                        {
                            obj->labelGfx[n] = NULL;
                            break;
                        }
                        if (obj->area1BF[parent->side] == 0x35 && read_var(0x1BC8) == 0x10)
                        {
                            obj->labelGfx[n] = NULL;
                            break;
                        }
                        if (obj->area1BF[parent->side] == 2 && read_var(0x1BC8) == 3)
                        {
                            obj->labelGfx[n] = NULL;
                            break;
                        }
                        text = area_ptr_lookup(gLayoutTable[read_var(0x1BC8)].text);
                    }
                    else
                    {
                        text = area_table_lookup_081240AC(parent->area124);
                    }
                    while (*text != 0)
                    {
                        do
                            c = *text++;
                        while (c == 0xFF);
                        font = 0xFF - c;
                        if (font == 0xFF)
                            break;
                        if (font > 1)
                        {
                            font = 0;
                        }
                        else
                        {
                            if (fonts[font] == NULL)
                                continue;
                            c = *text++;
                        }
                        obj->labelWidth[n] += ((((u32 *)fonts[font])[(c / 8) + 1] >> ((c & 7) * 4)) & 0xF) + 1;
                    }
                    if (obj->labelWidth[n] == 0)
                    {
                        obj->labelGfx[n] = NULL;
                    }
                    else
                    {
                        u32 dst;

                        obj->labelWidth[n] = ((obj->labelWidth[n] + 7) & ~7) + 8;
                        {
                            /* the slot address is taken before the allocation, the tiles start
                               at the next 0x20 boundary of the block */
                            void **slot = obj->labelGfx;

                            slot += n;
                            *slot = heap_alloc(obj->labelWidth[n] * 8 + 0x20, 1, gTagMmpp, 1);
                            dst = ((u32)*slot + 0x1F) & ~0x1F;
                        }
                        if (n != 0)
                            text = layout_text(read_var(0x1BC8));
                        else
                            text = area_table_lookup_081240AC(parent->area124);
                        draw_text_line((void *)dst, obj->labelWidth[n] >> 3, 0, 0, text, 2);
                    }
                }
                if (obj->labelGfx[0] != NULL)
                {
                    obj->labelX1C3[0] = gLayoutTable[obj->area1BF[parent->side]].x;
                    if (obj->labelX1C3[0] + obj->labelWidth[0] > 0xEF)
                        obj->labelX1C3[0] = 0xEF - obj->labelWidth[0];
                    obj->labelY1C5[0] = gLayoutTable[obj->area1BF[parent->side]].y + 4;
                    if (obj->labelY1C5[0] + 0x10 > 0x9F)
                        obj->labelY1C5[0] = gLayoutTable[obj->area1BF[parent->side]].y - 4;
                }
                if (obj->labelGfx[1] != NULL)
                {
                    obj->labelX1C3[1] = gLayoutTable[read_var(0x1BC8)].x;
                    if (obj->labelX1C3[1] + obj->labelWidth[1] > 0xEF)
                        obj->labelX1C3[1] = 0xEF - obj->labelWidth[1];
                    obj->labelY1C5[1] = gLayoutTable[read_var(0x1BC8)].y + 4;
                    if (obj->labelY1C5[1] + 0xC > 0x9F)
                        obj->labelY1C5[1] = gLayoutTable[read_var(0x1BC8)].y - 4;
                    if (obj->labelY1C5[1] - obj->labelY1C5[0] > -12 && obj->labelY1C5[1] - obj->labelY1C5[0] < 12)
                    {
                        if (obj->labelY1C5[0] < 0x50)
                        {
                            if (obj->labelY1C5[1] < obj->labelY1C5[0])
                                obj->labelY1C5[0] += 12;
                            else
                                obj->labelY1C5[1] += 12;
                        }
                        else
                        {
                            if (obj->labelY1C5[1] < obj->labelY1C5[0])
                                obj->labelY1C5[1] -= 12;
                            else
                                obj->labelY1C5[0] -= 12;
                        }
                    }
                }
            }
        }
        else
        {
            obj->labelGfx[0] = NULL;
            obj->labelGfx[1] = NULL;
        }
        {
        s32 i, j, k;
        for (i = 0; i < 2; i++)
            obj->words4C[i] = 0;
        obj->unk54 = 0;
        for (j = 0; j < 4; j++)
            obj->words58[j] = 0;
        for (k = 0; k < 7; k++)
            obj->words68[k] = 0;
        }
        obj->b14D = 0;
        obj->b14E = 4;
        obj->b188 = 0;
        obj->b168 = 0;
        obj->slideMax14A = 0;
        obj->state = 1;
        break;
    case 1:
        gUnk_03000C78 = NULL;
        gSys.unk884 = 0;
        obj->p170 = rom_table_entry(0, NULL);
        obj->size16C = read_varlen_plus1();
        obj->p174 = heap_alloc_raw(1, obj->size16C, gTagWork);
        gUnk_03000C84(obj->p170, obj->p174);
        obj->p170 = rom_table_entry(gSys.language + 1, NULL);
        unpack_to_block(obj->p170, (u8 *)obj->p174 + 0x1400, 0);
        obj->state = 2;
        break;
    case 2:
        cpu_set(obj->p174, (void *)0x06010400, ((obj->size16C / 4) & 0x1FFFFF) | 0x04000000);
        heap_free(obj->p174);
        obj->state = 3;
        break;
    case 3:
        init_obj_09a8(obj->size16C + 0x400, 0, 0, 0);
        obj->state = 4;
        break;
    case 4:
        window_obj_create_sprites(obj);
        obj->state = 5;
        break;
    case 5:
    {
        struct WindowChild *owner = owner_create(heap_alloc2(0x2C, 0, gTagTmev, 0), 7, gTagTmev);

        obj->owner24 = owner;
        owner->unk14 = obj;
        MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x06008000, 0x4000);
        obj->p15C = owner_init_entry(obj->owner24, 0, 0xF, (void *)0x06008000, 0x4B00, obj->p220, 0, 0x7000, 0xF, 0);
        obj->byte152 = 3;
        screen_pending_redraw(obj);
        if (!test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) || obj->flags151 != 0xFF)
            obj->state = 7;
        else
            obj->state = 6;
        break;
    }
    case 6:
        obj->sub28 = obj_init_task_and_buffers(heap_alloc2(0x80, 0, gTagTmap, 1), 8, gTagTmap, 0x200, 7);
        obj->state = 7;
        break;
    case 7:
        obj->vram17C = 0;
        obj->p170 = rom_table_entry(0xD, NULL);
        obj->size178 = read_varlen_plus1();
        obj->p174 = heap_alloc_raw(1, obj->size178, gTagWork);
        gUnk_03000C84(obj->p170, obj->p174);
        obj->p170 = rom_table_entry(gSys.language + 0xE, NULL);
        unpack_to_block(obj->p170, (u8 *)obj->p174 + 0x3800, 0);
        obj->state = 8;
        break;
    case 8:
        cpu_set(obj->p174, (void *)(obj->vram17C + 0x06000000), ((obj->size178 / 4) & 0x1FFFFF) | 0x04000000);
        heap_free(obj->p174);
        obj->vram17C += obj->size178;
        if (MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(obj->vram17C, 0x800) != 0)
            obj->vram17C = (MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(obj->vram17C, 0x800) << 11) + 0x800;
        obj->state = 9;
        break;
    case 9:
    {
        s32 i;
        s32 k;

        memcpy(ids, gWindowRowIds, 0x10);
        k = 0;
        for (i = 0; i <= 2; i++)
        {
            obj->p170 = rom_table_entry(ids[i], NULL);
            obj->h1C8[i] = obj->vram17C;
            MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)(obj->vram17C + 0x06000000), 0x800);
            obj->size178 = unpack_to_block(obj->p170, (void *)(obj->vram17C + 0x06000000), 0);
            obj->vram17C += obj->size178;
            if (MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(obj->vram17C, 0x800) != 0)
                obj->vram17C = (MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(obj->vram17C, 0x800) << 11) + 0x800;
        }
        for (i = 0; i <= 10; i++, k++)
        {
            void **slot = obj->p1E0;

            slot += i;
            *slot = heap_alloc(0x800, 1, gTagMscr, 1);
            if (i == 10)
            {
                if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220))
                    i = 11;
                if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222))
                    i++;
            }
            obj->p170 = rom_table_entry(ids[i + 3], NULL);
            obj->size178 = unpack_to_block(obj->p170, obj->p1E0[k], 0);
        }
        obj->state = 10;
        break;
    }
    case 10:
    {

        if (!(gSys.options888 & 6))
            obj->p170 = rom_table_entry(0x13, &size);
        else
            obj->p170 = rom_table_entry(0x14, &size);
        cpu_set(obj->p170, (void *)0x02000080, ((size / 4) & 0x1FFFFF) | 0x04000000);
        gSys.dirty2 = 0xFFFF;
        gUnk_02000012 = 0xE0;
        ((vu16 *)0x02000014)[0] = ((u16 *)obj->p88)[0x10] = 0;
        ((vu16 *)0x02000014)[1] = ((u16 *)obj->p88)[0x11] = 0;
        ((vu16 *)0x02000014)[2] = ((u16 *)obj->p88)[0x8] = 0;
        ((vu16 *)0x02000014)[3] = ((u16 *)obj->p88)[0x9] = 0;
        ((vu16 *)0x02000014)[4] = ((u16 *)obj->p88)[0x0] = 0;
        ((vu16 *)0x02000014)[5] = ((u16 *)obj->p88)[0x1] = 0x60;
        gUnk_02000008 = (obj->h1C8[2] >> 11) << 8;
        gUnk_0200000E = ((obj->h1C8[0] >> 11) << 8) | 3;
        (&gUnk_0200000E)[-1] = ((obj->h1C8[1] >> 11) << 8) | 2;
        obj->blend17E = 0x3D40;
        io = &gUnk_02000040;
        *io = 0xF0;
        io += 2;
        *io = 0x90A0;
        io += 2;
        *io = 0x3F;
        io++;
        *io = 0x1F00;
        io += 3;
        *io = 0x1E41;
        gUnk_02000052 = (obj->b14E << 8) | obj->b14D;
        obj->state = 11;
        break;
    }
    case 11:
        if (gUnk_03000C80 != 0)
            break;
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) && obj->flags151 == 0xFF)
        {
            if (obj->sub28->busy1C != 0)
                break;
            cpu_set(obj->sub28->p78, gUnk_02000160, 0x04000028);
            gSys.dirty2 = 0xFFFF;
        }
        gUnk_03000C78 = sub_0800063C;
        obj->state = 14;
        obj->byte152 = 1;
        if (obj->flags151 != 0xFF)
        {
            begin_state_mode(obj->owner24, gSelTableA[obj->flags151].script0);
            obj->state = 19;
        }
        break;
    case 14:
        if (obj->sprite38->b12 & 0x10)
        {
            set_slot_value(0x64, -1);
            start_sub_obj_display(obj);
            *(s8 *)&obj->sprite38->b12 &= ~0x10;
            obj->b188 = 1;
        }
        obj->state = 15;
        break;
    case 15:
        if (obj->sprite38->b12 & 8)
        {
            obj_release_slots(obj->sprite38);
            obj->b188 = 0;
            io = &gUnk_02000048;
            *io = 0x1B;
            io++;
            *io = 0x1F;
            menu_transition_step(obj);
            obj->state = 16;
        }
        break;
    case 12:
        if (obj->sub156 != 1)
            start_sub_obj_display(obj);
        obj->state = 13;
        break;
    case 13:
        if (sub_08122768(obj) == 0)
            obj->state = 16;
        break;
    case 16:
        switch (screen_helpers_obj_state_step(obj))
        {
        case 1:
            break;
        case 2:
            obj->state = 20;
            break;
        }
        break;
    case 19:
        if ((u8)state_mode(obj->owner24) == 1)
        {
            obj->state = 14;
            begin_state_mode(obj->owner24, gSelTableA[obj->flags151].script4);
        }
        break;
    case 20:
        start_sub_obj(obj);
        obj->state = 21;
        break;
    case 21:
        if (sub_08122768(obj) == 0)
        {
            if (obj->state14F == 2)
            {
                vu16 *dmaRegs;

                set_irq_callback(2, NULL);
                dmaRegs = (vu16 *)0x040000B0;
                dmaRegs[5] &= ~(0x3000 | 0x0800 | 0x0200);
                dmaRegs[5] &= ~0x8000;
                dmaRegs[5];
            }
            *(u16 *)gUnk_02000080 = 0;
            gSys.dirty2 = 1;
            gSys.keys78 = obj->shadow184;
            obj->settings180[8] = obj->unk186;
            obj->settings180[9] = obj->unk187;
            if (obj != NULL)
                screen_obj_destroy(obj, 3);
            set_flags_2_3(parent);
        }
        break;
    }
}
END_NONMATCH

/*
 * Runs one frame of the screen-helper window. While a menu is opening or closing (sub156) it waits for the
 * menu to finish. Otherwise it runs the window's state: 0 is the cursor menu (returns 2 when the menu is
 * closed), 1 is the reel, 2 scrolls the text along its spline path and then loads the record and the first
 * text row, 3 and 4 hand off to the sprite helpers. Returns 2 when the window is done.
 */
u8 screen_helpers_obj_state_step(struct WindowObj *obj)
{
    struct MenuHead *menu;

    if (obj->sub156 != 0)
    {
        menu = obj->menu20;
        if (menu->unk34 - menu->unk4A == 5)
        {
            sub_08117380(menu);
            obj->sub156 = 2;
        }
        if (obj->sub156 == 2)
        {
            if (obj->state14F <= 4)
            {
                sub_0811733C(obj->menu20, 1);
                obj->sub156 = 3;
            }
        }
        else if (obj->sub156 == 3)
        {
            if ((u8)sub_obj_running(obj->menu20) == 0)
            {
                obj->sub156 = 0;
                if (obj->state14F == 1 && obj->b194 == 1)
                    sprite_update_cd0(obj->ptr40);
            }
        }
        return 0;
    }
    if (obj->flags151 != 0xFF && (u8)state_mode(obj->owner24) == 0)
    {
        clear_slot_marks(obj->owner24);
        return 2;
    }
    switch (obj->state14F)
    {
    case 0:
        if (menu_cursor_state0(obj) == 2)
            return 2;
        break;
    case 1:
        menu_reel_state1(obj);
        break;
    case 2:
        if (obj->b1A6 == 1)
        {
            if ((u8)poll_spline_path(obj->buf2C, &obj->path1A8, &obj->path1AC) == 0)
            {
                u8 *rows[3];
                u32 row;

                rows[0] = obj->textDE;
                rows[1] = obj->text10C;
                rows[2] = obj->text138;
                obj_load_record(obj->ptr84, 6, -1, 0, 0);
                sprite_update_cd0(obj->ptr84);
                ((struct SpriteRecBits *)obj->ptr84)->mode = 2;
                row = obj->b19E & 0x7F;
                char_menu_cell(row, rows[row][obj->b1A4], obj->b19F, 0);
                obj->b1A6 = 2;
                obj->byte152 = 1;
                obj->byte153 = 1;
                set_slot_value(0x67, -1);
            }
        }
        else if (obj->b1A6 == 2)
        {
            if (((struct SpriteRec *)obj->ptr84)->b12 & 8)
                obj->b1A6 = 0;
        }
        else
        {
            char_menu_cursor_step(obj);
        }
        break;
    case 3:
        obj_sprite_state_step(obj);
        break;
    case 4:
        obj_sprite_refresh(obj);
        break;
    }
    return 0;
}

extern u16 gUnk_02000048;
void sub_08115F54(void *sub, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void cpu_fast_set(const void *src, void *dst, u32 control);
/* Menu cursor, state 0: the up and down keys move the cursor over the list and slide its marker
   sprites to the new row; A opens the chosen entry (its screen's tiles are loaded and its state is
   set), B returns 2, and the last check returns menu_cancel's result. */
u8 menu_cursor_state0(struct WindowObj *obj)
{
    struct MenuKeys *menuKeys = (struct MenuKeys *)obj->settings180;

    if (menuKeys->repeat & 0x40)
    {
        if (obj->cursor189 == 0)
            obj->cursor189 = obj->count18A - 1;
        else
            obj->cursor189--;
        set_slot_value(0x5F, -1);
        obj->byte152 = 1;
        obj->sprite30->y = obj->cursor189 * 24 - (obj->count18A * 8 - 0x46);
        obj->sprite34->y = obj->cursor189 * 24 - (obj->count18A * 8 - 0x46);
        if (!test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) && obj->cursor189 == obj->count18A)
            obj_load_record(obj->sprite34, obj->cursor189 + 2, 0, 0, 0);
        else
            obj_load_record(obj->sprite34, obj->cursor189 + 1, 0, 0, 0);
    }
    else if (menuKeys->repeat & 0x80)
    {
        if (obj->cursor189 == obj->count18A - 1)
            obj->cursor189 = 0;
        else
            obj->cursor189++;
        set_slot_value(0x5F, -1);
        obj->byte152 = 1;
        obj->sprite30->y = obj->cursor189 * 24 - (obj->count18A * 8 - 0x46);
        obj->sprite34->y = obj->cursor189 * 24 - (obj->count18A * 8 - 0x46);
        if (!test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) && obj->cursor189 == obj->count18A)
            obj_load_record(obj->sprite34, obj->cursor189 + 2, 0, 0, 0);
        else
            obj_load_record(obj->sprite34, obj->cursor189 + 1, 0, 0, 0);
    }
    else if (menuKeys->pressed & 1)
    {
        if (obj->cursor189 == 0 && (*(u32 *)&obj->a18E[2] & 0xFFFFFF00)) /* any menu list non-empty */
        {
            sub_08115F54(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
            obj->sub156 = 1;
            obj->state14F = 6;
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->p1E0[0], (void *)(obj->vram17C + 0x06000000), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->p1E0[1], (void *)(obj->vram17C + 0x06000800), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->p1E0[2], (void *)(obj->vram17C + 0x06001000), 0x800);
            obj->blend17E = 0x3C40;
            gUnk_02000048 = 0x1B;
            obj->byte154 = 1;
            obj->p88->state = 1;
            obj->p88->layers[0].tile = obj->vram17C;
            obj->p88->layers[0].on = 1;
            obj->p88->layers[0].x = 0xFF78;
            obj->p88->layers[0].dx = 0xF0;
            obj->p88->layers[0].y = 0xFFB0;
            obj->p88->layers[0].dy = 9;
            obj->p88->layers[0].unkD = 1;
            obj->p88->layers[1].tile = obj->vram17C + 0x1000;
            obj->p88->layers[1].on = 1;
            obj->p88->layers[1].x = 0;
            obj->p88->layers[1].dx = 2;
            obj->p88->layers[1].y = 0x50;
            obj->p88->layers[1].dy = 0xFA;
            obj->p88->layers[1].unkD = 0;
            obj->byte152 = 3;
            obj->unk164 = 1;
            obj->unk167 = 0;
            obj_load_record(obj->sprite34, obj->cursor189 + 1, 0, 0, 0);
            ((struct SpriteRecFlags *)obj->sprite34)->bit4 = 1;
            set_slot_value(0x60, -1);
            obj->slideMax14A = obj->sprite34->y;
            obj->slideStep14B = (obj->sprite34->y + 16) / 16;
            obj->slideMin14C = 0xF0;
        }
        else if (obj->cursor189 == 1)
        {
            sub_08115F54(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
            obj->sub156 = 1;
            obj->state14F = 8;
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->p1E0[7], (void *)(obj->vram17C + 0x06000000), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->p1E0[8], (void *)(obj->vram17C + 0x06000800), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->p1E0[9], (void *)(obj->vram17C + 0x06001000), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->p1E0[10], (void *)(obj->vram17C + 0x06001800), 0x800);
            obj->h1C8[3] = obj->vram17C;
            obj->h1C8[4] = obj->vram17C + 0x800;
            obj->h1C8[5] = obj->vram17C + 0x1000;
            obj->h1C8[6] = obj->vram17C + 0x1800;
            obj->blend17E = 0x3C40;
            gUnk_02000048 = 0x1B;
            obj->byte154 = 1;
            obj->p88->state = 1;
            obj->p88->layers[0].tile = obj->h1C8[obj->b19F + 3];
            obj->p88->layers[0].on = 1;
            obj->p88->layers[0].x = 0xFF78;
            obj->p88->layers[0].dx = 0xF0;
            obj->p88->layers[0].y = 0xFF60;
            obj->p88->layers[0].dy = 0x14;
            obj->p88->layers[0].unkD = 1;
            obj->p88->layers[1].tile = obj->h1C8[6];
            obj->p88->layers[1].on = 1;
            obj->p88->layers[1].x = 0;
            obj->p88->layers[1].dx = 2;
            obj->p88->layers[1].y = 0x50;
            obj->p88->layers[1].dy = 0xF8;
            obj->p88->layers[1].unkD = 0;
            obj->byte152 = 3;
            obj->unk164 = 1;
            obj->unk167 = 0;
            obj_load_record(obj->sprite34, obj->cursor189 + 1, 0, 0, 0);
            ((struct SpriteRecFlags *)obj->sprite34)->bit4 = 1;
            set_slot_value(0x60, -1);
            obj->slideMax14A = obj->sprite34->y;
            obj->slideStep14B = (obj->sprite34->y + 16) / 16;
            obj->slideMin14C = 0xF0;
        }
        else if (obj->cursor189 == 2)
        {
            sub_08115F54(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
            obj->sub156 = 1;
            obj->state14F = 10;
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->p1E0[3], (void *)(obj->vram17C + 0x06000000), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->p1E0[4], (void *)(obj->vram17C + 0x06000800), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->p1E0[5], (void *)(obj->vram17C + 0x06001000), 0x800);
            MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(obj->p1E0[6], (void *)(obj->vram17C + 0x06001800), 0x800);
            obj->h1C8[3] = obj->vram17C;
            obj->h1C8[4] = obj->vram17C + 0x800;
            obj->h1C8[5] = obj->vram17C + 0x1000;
            obj->h1C8[6] = obj->vram17C + 0x1800;
            obj->blend17E = 0x3C40;
            gUnk_02000048 = 0x19;
            obj->byte154 = 1;
            obj->p88->state = 1;
            obj->p88->layers[0].tile = obj->h1C8[obj->b1BC * 2 + 4];
            obj->p88->layers[0].on = 1;
            obj->p88->layers[0].x = 0xFF88;
            obj->p88->layers[0].dx = 0xF1;
            obj->p88->layers[0].y = 0xFF60;
            obj->p88->layers[0].dy = 0x14;
            obj->p88->layers[0].unkD = 1;
            obj->p88->layers[1].tile = obj->h1C8[obj->b1BC * 2 + 3];
            obj->p88->layers[1].on = 1;
            obj->p88->layers[1].x = 0;
            obj->p88->layers[1].dx = 8;
            obj->p88->layers[1].y = 0xFF60;
            obj->p88->layers[1].dy = 0x14;
            obj->p88->layers[1].unkD = 0;
            obj->byte152 = 3;
            obj->unk164 = 1;
            obj->unk167 = 0;
            obj_load_record(obj->sprite34, obj->cursor189 + 1, 0, 0, 0);
            ((struct SpriteRecFlags *)obj->sprite34)->bit4 = 1;
            set_slot_value(0x60, -1);
            obj->slideMax14A = obj->sprite34->y;
            obj->slideStep14B = (obj->sprite34->y + 16) / 16;
            obj->slideMin14C = 0xF0;
        }
        else if (obj->cursor189 == obj->count18A - 1 && test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225))
        {
            sub_08115F54(obj->menu20, 4, 0, 8, 0xFFFF, 0xFFFF, 0, 0);
            obj->sub156 = 1;
            obj->state14F = 12;
            dma_copy_or_queue(obj->sub28->p70, (void *)0x06008000, 0x6000, 0x20, 0);
            dma_copy_or_queue(obj->sub28->p68, (void *)0x0600E000, 0x1800, 0x20, 0);
                if (obj->labelGfx[0] != NULL)
        cpu_fast_set((void *)(((u32)obj->labelGfx[0] + 0x1F) & ~0x1F), (void *)(0x06018000 - obj->labelWidth[0] * 8), obj->labelWidth[0] * 2);
    if (obj->labelGfx[1] != NULL)
        cpu_fast_set((void *)(((u32)obj->labelGfx[1] + 0x1F) & ~0x1F), (void *)(0x06018000 - obj->labelWidth[0] * 8 - obj->labelWidth[1] * 8), obj->labelWidth[1] * 2);
            obj->blend17E = 0x3C40;
            obj->byte154 = 1;
            obj->p88->state = 1;
            obj->p88->layers[0].tile = 0xF600;
            obj->p88->layers[0].on = 1;
            obj->p88->layers[0].x = 0xFF88;
            obj->p88->layers[0].dx = 0xF1;
            obj->p88->layers[0].y = 0xA0;
            obj->p88->layers[0].dy = 0xEC;
            obj->p88->layers[0].unkD = 1;
            obj->p88->layers[1].tile = 0xE800;
            obj->p88->layers[1].on = 1;
            obj->p88->layers[1].x = 0;
            obj->p88->layers[1].dx = 8;
            obj->p88->layers[1].y = 0xA0;
            obj->p88->layers[1].dy = 0xEC;
            obj->p88->layers[1].unkD = 0;
            if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
            {
                obj->p88->layers[2].tile = 0xE000;
                obj->p88->layers[2].on = 1;
                obj->p88->layers[2].x = 0;
                obj->p88->layers[2].dx = 8;
                obj->p88->layers[2].y = 0xA0;
                obj->p88->layers[2].dy = 0xEC;
                obj->p88->layers[2].unkD = 0;
            }
            gUnk_02000048 = 0x18;
            obj->unk164 = 1;
            obj->unk167 = 0;
            obj_load_record(obj->sprite34, obj->cursor189 + 1, 0, 0, 0);
            ((struct SpriteRecFlags *)obj->sprite34)->bit4 = 1;
            set_slot_value(0x60, -1);
            obj->slideMax14A = obj->sprite34->y;
            obj->slideStep14B = (obj->sprite34->y + 16) / 16;
            obj->slideMin14C = 0xF0;
        }
        else
        {
            set_slot_value(0x50, -1);
        }
    }
    else if (menuKeys->pressed & 2)
    {
        set_slot_value(0x61, -1);
        return 2;
    }
    else if (*(u32 *)menuKeys == 0x40004)
    {
        return menu_cancel(0x61);
    }
    return 0;
}
