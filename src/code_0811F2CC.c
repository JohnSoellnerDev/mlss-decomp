#include "global.h"
#include "ram_routines.h"

/* A background layer of a menu screen (16 bytes). The first one of a screen is its slider,
 * which uses pos and state the same way. */
struct BgLayer
{
    s16 x;        /* horizontal scroll */
    s16 pos;      /* vertical scroll */
    u16 charBase; /* above 0x8000: second character bank; bits 11-15: screen block */
    s16 target;   /* where state 1 stops (0: no target) */
    s16 end;      /* position set by state 2, state 3 runs back from it */
    s8 step;
    s8 stepBack;
    u8 state;
    u8 on;        /* set once the layer was switched on in DISPCNT */
    u8 fillerE[2];
};

/* A menu screen, as far as its transitions use it. */
struct MenuScreen
{
    u8 filler0[0x88];
    struct BgLayer *layers; /* the slider, then the layers of BG2, BG1 and BG0 */
    u8 filler8C[0x14F - 0x8C];
    u8 transState;
    u8 filler150[0x152 - 0x150];
    u8 transPending;
    u8 filler153;
    u8 transActive;
    u8 transTicks;
    u8 filler156[0x164 - 0x156];
    s16 slideSpeed;
    u8 filler166;
    u8 slidePhase;
    u8 filler168[0x17E - 0x168];
    u16 dispcnt;
    u8 filler180[0x1C8 - 0x180];
    u16 bg3Base; /* bits 11-15: BG3 screen block */
    u16 bg2Base; /* bits 11-15: BG2 screen block */
};

/* Shadows of the display registers, copied to the hardware each frame. */
extern u16 gUnk_02000004; /* DISPSTAT */
extern u16 gUnk_02000008; /* BG0CNT, followed by BG1CNT-BG3CNT */
extern u16 gUnk_0200000C; /* BG2CNT */
extern u16 gUnk_0200000E; /* BG3CNT */
extern u16 gUnk_02000010; /* BG0HOFS, followed by the other scroll registers */
extern u16 gUnk_02000014; /* BG1HOFS */
extern u16 gUnk_02000040; /* WIN0H, followed by WIN1H, WIN0V, WIN1V, WININ, WINOUT */
extern u16 gUnk_02000044; /* WIN0V */

extern u8 *gUnk_03000FC0;
extern u8 window_irq_callback[];

u8 test_flag(u8 *table, u8 *tableB, u16 id);
void set_irq_callback(u32 kind, void *handler);

/* One step of the screen's slider. State 1 moves it down to 0 (then state 2, result 1),
 * state 3 moves it up to 0x60 (past 0x5F: state 0, result 2). The speed grows by one per
 * step while the phase is 0, shrinks while it is 6; reaching 8 advances the phase. */
u32 obj_slide_step(struct MenuScreen *obj)
{
    u32 result = 0;
    struct BgLayer *slide = obj->layers;

    if (slide->state == 0)
        return 0;

    switch (slide->state)
    {
    case 1:
        if (slide->pos > 0)
        {
            if (slide->pos - obj->slideSpeed < 0)
                slide->pos = 0;
            else
                slide->pos -= obj->slideSpeed;
            if (obj->slidePhase == 0)
                obj->slideSpeed++;
            else if (obj->slidePhase == 6)
                obj->slideSpeed--;
            if (obj->slideSpeed <= 0)
                obj->slideSpeed = 1;
            else if (obj->slideSpeed == 8 && ++obj->slidePhase == 6)
                obj->slideSpeed = 7;
        }
        else
        {
            obj->slideSpeed = 0x80;
            obj->layers->state = 2;
            result = 1;
        }
        break;
    case 3:
        if (slide->pos <= 0x5F)
        {
            slide->pos += obj->slideSpeed;
            if (obj->layers->pos > 0x60)
                obj->layers->pos = 0x60;
            if (obj->slidePhase == 0)
                obj->slideSpeed++;
            else if (obj->slidePhase == 6)
                obj->slideSpeed--;
            if (obj->slideSpeed <= 0)
                obj->slideSpeed = 1;
            else if (obj->slideSpeed == 8 && ++obj->slidePhase == 6)
                obj->slideSpeed = 7;
        }
        else
        {
            obj->slideSpeed = 0x80;
            obj->layers->state = 0;
            result = 2;
        }
        break;
    }
    return result;
}

/* Moves a background layer of a menu screen. State 1 runs the position towards target (or,
 * without a target, counts it up past step), state 2 switches the layer on (or off again once it
 * is back at 0) and writes its BGxCNT, state 3 runs the position back to 0 by stepBack. Returns 1
 * when the layer came to rest (state 0). */
NONMATCH("asm/code_0811F2CC/bg_layer_step.s", u32 bg_layer_step(struct MenuScreen *screen, struct BgLayer *layer, u8 bg))
{
    u32 result = 0;

    switch (layer->state)
    {
    case 1:
        if (layer->target == 0)
        {
            if (++layer->pos > layer->step)
                layer->state = 2;
        }
        else if ((layer->target < 0 && layer->pos > layer->target)
                 || (layer->target > 0 && layer->pos < layer->target))
        {
            layer->pos += layer->step;
            if ((layer->target < 0 && layer->pos < layer->target)
                || (layer->target > 0 && layer->pos > layer->target))
                layer->pos = layer->target;
        }
        else
        {
            layer->state = 2;
        }
        break;
    case 2:
    {
        u16 bank = layer->charBase > 0x8000 ? 0x8000 : 0;
        u16 *disp;

        layer->state = 3;
        layer->pos = layer->end;
        if (layer->on)
        {
            if (layer->pos == 0 && (*(disp = &screen->dispcnt) & (0x100 << bg)))
            {
                *disp -= 0x100 << bg;
                layer->state = 0;
                result = 1;
                break;
            }
        }
        else
        {
            disp = &screen->dispcnt;
            *disp |= 0x100 << bg;
            layer->on = 1;
        }
        (&gUnk_02000008)[bg] = ((layer->charBase >> 11) << 8) | 2 | ((bank >> 14) << 2);
        break;
    }
    case 3:
        if ((layer->end > 0 && layer->pos > 0) || (layer->end < 0 && layer->pos < 0))
        {
            layer->pos += layer->stepBack;
            if ((layer->end > 0 && layer->pos <= 0) || (layer->end < 0 && layer->pos >= 0))
                layer->pos = 0;
        }
        else
        {
            layer->state = 0;
            result = 1;
        }
        break;
    }
    return result;
}
END_NONMATCH

/* WIN0V follows the BG2 layer: it opens from the top while the layer is above its rest
 * position and from the bottom while it is below. */
static inline void win0v_follow_layer(struct MenuScreen *obj)
{
    s32 pos = obj->layers[1].pos;
    u16 h = pos < 0 ? -pos : pos;

    if (pos <= 0)
        gUnk_02000044 = h;
    else
        gUnk_02000044 = ((0xA0 - h) << 8) | 0xA0;
}

/* The transition state machine of a menu screen (state transState): slides the slider and the
 * BG1/BG2 layers in or out, opens the windows and sets up the background registers, then copies
 * the layers' scroll values and the screen's DISPCNT into the shadows.
 * Not matching yet: in states 1 and 2/3, cnt and the zero for transActive swap r3 and r4. */
NONMATCH("asm/code_0811F2CC/menu_transition_step.s", void menu_transition_step(struct MenuScreen *obj))
{
    u32 slide;
    vu16 *cnt;
    vu16 *win;
    vu16 *ofs;

    switch (obj->transState)
    {
    case 0:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0x60;
    {
        vu16 *cnt = (vu16 *)&gUnk_0200000E;

        *cnt = ((obj->bg3Base >> 11) << 8) | 3;
        cnt--;
        *cnt = ((obj->bg2Base >> 11) << 8) | 2;
    }
        gUnk_02000008 = 0x1A08;
        obj->dispcnt = 0x1D40;
        obj->transActive = 0;
        break;
    case 6:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 1;
            obj->dispcnt = 0x1F40;
            break;
        case 2:
            obj->transState = 0;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 1:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        cnt = (vu16 *)&gUnk_0200000E;
        *cnt = ((obj->bg3Base >> 11) << 8) | 3;
        cnt--;
        *cnt = ((obj->layers[1].charBase >> 11) << 8) | 2;
        cnt--;
        *cnt = ((obj->layers[2].charBase >> 11) << 8) | 2;
        obj->dispcnt = 0x1F40;
        obj->transActive = 0;
        break;
    case 8:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 2;
            win = (vu16 *)&gUnk_02000040;
            *win = 0x849;
            win += 2;
            *win = 0x1051;
            win--;
            *win = 0x50;
            win += 2;
            *win = 0x59;
            win++;
            *win = 0xF19;
            win++;
            *win = 0x1F1F;
            obj->dispcnt = 0x7F40;
            set_irq_callback(2, window_irq_callback);
            REG_IME = 0;
            gUnk_02000004 |= 8;
            REG_IE |= 1;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            obj->transState = 0;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 10:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 3;
            win = (vu16 *)&gUnk_02000040;
            *win = 0x849;
            win += 2;
            *win = 0x1051;
            win--;
            *win = 0x50;
            win += 2;
            *win = 0x59;
            win++;
            *win = 0xF19;
            win++;
            *win = 0x1F1F;
            obj->dispcnt = 0x7F40;
            set_irq_callback(2, window_irq_callback);
            REG_IME = 0;
            gUnk_02000004 |= 8;
            REG_IE |= 1;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            obj->transState = 0;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 2:
    case 3:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        cnt = (vu16 *)&gUnk_0200000E;
        *cnt = ((obj->bg3Base >> 11) << 8) | 3;
        cnt--;
        *cnt = ((obj->layers[1].charBase >> 11) << 8) | 2;
        cnt--;
        *cnt = ((obj->layers[2].charBase >> 11) << 8) | 2;
        obj->dispcnt = 0x7F40;
        obj->transActive = 0;
        break;
    case 12:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
            bg_layer_step(obj, &obj->layers[3], 0);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 4;
            if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
                obj->dispcnt = 0x1F40;
            else
                obj->dispcnt = 0x1E40;
            break;
        case 2:
            obj->transState = 0;
            MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x06008000, 0x7800);
            obj->transPending = 1;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 4:
    {
        vu16 *cnt;

        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        *(vu16 *)&gUnk_0200000E = ((obj->bg3Base >> 11) << 8) | 3;
        cnt = (vu16 *)&gUnk_0200000C;
        *cnt = ((obj->layers[1].charBase >> 11) << 8) | 0xA;
        cnt--;
        *cnt = (((obj->layers[2].charBase >> 11) & 0x1F) << 8) | 0xA;
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
        {
            gUnk_02000008 = (((obj->layers[3].charBase >> 11) & 0x1F) << 8) | 0xA;
            obj->dispcnt = 0x1F40;
        }
        else
        {
            obj->dispcnt = 0x1E40;
        }
        obj->transActive = 0;
        break;
    }
    }

    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
    {
        ofs = (vu16 *)&gUnk_02000010;
        *ofs = obj->layers[3].x & 0xFF;
        ofs++;
        *ofs = obj->layers[3].pos & 0xFF;
    }
    ofs = (vu16 *)&gUnk_02000014;
    *ofs = obj->layers[2].x & 0xFF;
    ofs++;
    *ofs = obj->layers[2].pos & 0xFF;
    ofs++;
    *ofs = (u8)obj->layers[1].x;
    ofs++;
    *ofs = (u8)obj->layers[1].pos;
    ofs++;
    *ofs = (u8)obj->layers[0].x;
    ofs++;
    *ofs = (u8)obj->layers[0].pos;
    ofs -= 15;
    *ofs = obj->dispcnt;
}
END_NONMATCH

ASM_FUNC("asm/code_0811F2CC/screen_pending_redraw.s", void screen_pending_redraw(void))
