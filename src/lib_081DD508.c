/* agbcc: --old */
#include "global.h"

/* Exception-handling support of the compiler runtime (setjmp/longjmp based): the terminate hook,
   the per-program context with its chain of handlers, and the throw/rethrow helpers. */

struct EhContext
{
    void *handlerLabel;
    void **dynamicHandlerChain; // +0x04
    void *info;                 // +0x08
    void *tableIndex;
};

// Exception description; the first word is the type matcher.
struct EhInfo
{
    void *(*match)(void *info, void *rtime, void *obj);
};

extern void (*gLazyStubSlot)(void);
extern struct EhContext *(*gIwram1a48GetterSlot)(void);
extern struct EhContext gUnk_03001A48;
extern s32 gUnk_03001A58;
extern void *gUnk_03001A60[2];

void abort(void);
void *malloc(u32 size);
void *memset(void *dst, s32 c, u32 n);
s32 strcmp(const char *a, const char *b);
void call_global_handler(void) __attribute__((noreturn));
struct EhContext *sub_081DD59C(void);
void callback_queue_drain(void) __attribute__((noreturn));

/* Default terminate handler: aborts. */
void sub_081DD508(void)
{
    abort();
}

/* Calls the installed terminate handler. */
void call_global_handler(void)
{
    (*gLazyStubSlot)();
}

/* Returns obj when both type names are equal, otherwise 0. */
void *strcmp_words_select(void *catchType, void *throwType, void *obj)
{
    if (strcmp(catchType, throwType) == 0)
        return obj;
    return 0;
}

void stub_nop_081DD534(void)
{
}

/* Allocates a cleared context with a two-word handler chain behind it. */
struct EhContext *alloc_node18(void)
{
    struct EhFullContext
    {
        struct EhContext c;
        void *topElt[2];
    } *ehfc = malloc(sizeof(*ehfc));

    if (!ehfc)
        call_global_handler();
    memset(ehfc, 0, sizeof(*ehfc));
    ehfc->c.dynamicHandlerChain = ehfc->topElt;
    if ((void *)&ehfc->c != (void *)ehfc)
        call_global_handler();
    return &ehfc->c;
}

/* Returns the current context. */
struct EhContext *iwram_1a48_addr(void)
{
    return (*gIwram1a48GetterSlot)();
}

/* Returns the address of the current context's exception info. */
void **iwram_1a48_addr_plus8(void)
{
    struct EhContext *eh = (*gIwram1a48GetterSlot)();
    return &eh->info;
}

/* Switches to the static context and returns it. */
struct EhContext *sub_081DD584(void)
{
    gIwram1a48GetterSlot = sub_081DD59C;
    return (*gIwram1a48GetterSlot)();
}

/* The static context, cleared on first use. */
struct EhContext *sub_081DD59C(void)
{
    if (!gUnk_03001A58)
    {
        gUnk_03001A58 = 1;
        memset(&gUnk_03001A48, 0, sizeof(gUnk_03001A48));
        gUnk_03001A48.dynamicHandlerChain = gUnk_03001A60;
    }
    return &gUnk_03001A48;
}

/* Returns the address of the current context's handler chain. */
void ***iwram_1a48_addr_plus4(void)
{
    struct EhContext *eh = (*gIwram1a48GetterSlot)();
    return &eh->dynamicHandlerChain;
}

/* Throws: runs the cleanups of the top handler, then jumps to that handler.
 * NONMATCH: the compiler moves the else branch (the terminate call) up to the setjmp receiver;
 * the original keeps it after the try block and the receiver branches to it (8 bytes longer). */
NONMATCH("asm/lib_081DD508/callback_queue_drain.s", void callback_queue_drain(void))
{
    struct EhContext *eh = (*gIwram1a48GetterSlot)();
    void ***dhc = &eh->dynamicHandlerChain;
    void *jmpbuf;
    void (*func)(void *, s32);
    void *arg;
    void ***cleanup = (void ***)&(*dhc)[1];

    if (cleanup[0])
    {
        double store[200];
        void **buf = (void **)store;
        buf[1] = 0;
        buf[0] = (*dhc);

        if (!__builtin_setjmp(&buf[2]))
        {
            *dhc = buf;
            while (cleanup[0])
            {
                func = (void (*)(void *, s32))cleanup[0][1];
                arg = (void *)cleanup[0][2];
                cleanup[0] = (void **)cleanup[0][0];
                (*func)(arg, 2);
            }
            *dhc = buf[0];
        }
        else
        {
            call_global_handler();
        }
    }

    if (!eh->info || (*dhc)[0] == 0)
        call_global_handler();

    jmpbuf = &(*dhc)[2];
    *dhc = (void **)(*dhc)[0];
    __builtin_longjmp(jmpbuf, 1);
}
END_NONMATCH

/* Pops the top handler (running its cleanups) and throws to the next one.
 * NONMATCH: same block placement difference at the setjmp receiver as callback_queue_drain. */
NONMATCH("asm/lib_081DD508/sub_081DD6F0.s", void sub_081DD6F0(void))
{
    struct EhContext *eh = (*gIwram1a48GetterSlot)();
    void ***dhc = &eh->dynamicHandlerChain;
    void (*func)(void *, s32);
    void *arg;
    void ***cleanup = (void ***)&(*dhc)[1];

    if (cleanup[0])
    {
        double store[200];
        void **buf = (void **)store;
        buf[1] = 0;
        buf[0] = (*dhc);

        if (!__builtin_setjmp(&buf[2]))
        {
            *dhc = buf;
            while (cleanup[0])
            {
                func = (void (*)(void *, s32))cleanup[0][1];
                arg = (void *)cleanup[0][2];
                cleanup[0] = (void **)cleanup[0][0];
                (*func)(arg, 2);
            }
            *dhc = buf[0];
        }
        else
        {
            call_global_handler();
        }
    }

    *dhc = (void **)(*dhc)[0];
    callback_queue_drain();
}
END_NONMATCH

/* Asks the current exception's matcher whether the runtime type matches. */
s32 eh_rtime_match(void *rtime)
{
    void *info;
    void *(*matcher)(void *, void *, void *);
    void *ret;

    info = *iwram_1a48_addr_plus8();
    matcher = ((struct EhInfo *)info)->match;
    if (!matcher)
        return 0;
    ret = (*matcher)(info, rtime, 0);
    return ret != 0;
}
