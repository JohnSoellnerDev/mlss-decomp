/* agbcc: --old -fexceptions */
#include "global.h"

/* Exception-handling support of the compiler runtime (setjmp/longjmp based): the terminate hook,
   the per-program context with its chain of handlers, and the throw/rethrow helpers.
   Like the exception part of the compiler runtime, this unit is built with -fexceptions. */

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

extern void (*__terminate_func)(void);
extern struct EhContext *(*get_eh_context)(void);
extern struct EhContext eh_static_context;
extern s32 eh_static_initialized;
extern void *eh_static_top_elt[2];

void abort(void);
void *malloc(u32 size);
void *memset(void *dst, s32 c, u32 n);
s32 strcmp(const char *a, const char *b);
void __terminate(void);
struct EhContext *eh_context_static(void);
void __sjthrow(void) __attribute__((noreturn));
void __sjpopnthrow(void) __attribute__((noreturn));

/* Default terminate handler: aborts. */
void __default_terminate(void)
{
    abort();
}

/* Calls the installed terminate handler. */
void __terminate(void)
{
    (*__terminate_func)();
}

/* Returns obj when both type names are equal, otherwise 0. */
void *__throw_type_match(void *catchType, void *throwType, void *obj)
{
    if (strcmp(catchType, throwType) == 0)
        return obj;
    return 0;
}

void __empty(void)
{
}

/* Allocates a cleared context with a two-word handler chain behind it. */
struct EhContext *new_eh_context(void)
{
    struct EhFullContext
    {
        struct EhContext c;
        void *topElt[2];
    } *ehfc = malloc(sizeof(*ehfc));

    if (!ehfc)
        __terminate();
    memset(ehfc, 0, sizeof(*ehfc));
    ehfc->c.dynamicHandlerChain = ehfc->topElt;
    if ((void *)&ehfc->c != (void *)ehfc)
        __terminate();
    return &ehfc->c;
}

/* Returns the current context. */
struct EhContext *__get_eh_context(void)
{
    return (*get_eh_context)();
}

/* Returns the address of the current context's exception info. */
void **__get_eh_info(void)
{
    struct EhContext *eh = (*get_eh_context)();
    return &eh->info;
}

/* Switches to the static context and returns it. */
struct EhContext *eh_context_initialize(void)
{
    get_eh_context = eh_context_static;
    return (*get_eh_context)();
}

/* The static context, cleared on first use. */
struct EhContext *eh_context_static(void)
{
    if (!eh_static_initialized)
    {
        eh_static_initialized = 1;
        memset(&eh_static_context, 0, sizeof(eh_static_context));
        eh_static_context.dynamicHandlerChain = eh_static_top_elt;
    }
    return &eh_static_context;
}

/* Returns the address of the current context's handler chain. */
void ***__get_dynamic_handler_chain(void)
{
    struct EhContext *eh = (*get_eh_context)();
    return &eh->dynamicHandlerChain;
}

/* Throws: runs the cleanups of the top handler, then jumps to that handler. */
void __sjthrow(void)
{
    struct EhContext *eh = (*get_eh_context)();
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
            __terminate();
        }
    }

    if (!eh->info || (*dhc)[0] == 0)
        __terminate();

    jmpbuf = &(*dhc)[2];
    *dhc = (void **)(*dhc)[0];
    __builtin_longjmp(jmpbuf, 1);
}

/* Pops the top handler (running its cleanups) and throws to the next one. */
void __sjpopnthrow(void)
{
    struct EhContext *eh = (*get_eh_context)();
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
            __terminate();
        }
    }

    *dhc = (void **)(*dhc)[0];
    __sjthrow();
}

/* Asks the current exception's matcher whether the runtime type matches. */
s32 __eh_rtime_match(void *rtime)
{
    void *info;
    void *(*matcher)(void *, void *, void *);
    void *ret;

    info = *__get_eh_info();
    matcher = ((struct EhInfo *)info)->match;
    if (!matcher)
        return 0;
    ret = (*matcher)(info, rtime, 0);
    return ret != 0;
}
