# How agbcc turns C into code

The game was compiled with agbcc, GCC 2.95 for Thumb (`-O2 -mthumb-interwork -funroll-loops`). The C here
has to come out of it as exactly the original instructions, so some lines are written the way they are for
the compiler's sake. This page lists what we learned about its habits: read it when a change you made should
do the same thing but `tools/asmdiff.py` shows a difference.

As a rule the most natural form is the right one. Where strange C was needed at first, a better type, an inline
function or a macro has nearly always replaced it.

The original was probably C++, written like C: objects begin with the table of their class, a few classes have a
virtual base (`FieldScript`), fields are read through small inline getters, unsigned bit fields are compared
the way only the C++ front end does it, truth values are one byte (`bool`), and objects are made with `new` (see
below for all of them). For the code it hardly matters, so this is C.

## Types and fields

- A `u8`/`u16`/`s8`/`s16` parameter is narrowed at the start of the function (`lsls #24; lsrs #24` unsigned,
  `asrs` signed), a narrow return value before the return. An `s32` never is.
- `ldrsh`/`ldrsb` means the field is signed, `ldrh`/`ldrb` unsigned.
- A halfword that is tested sign-extended and later read again for an update: `s32 t = obj->timer; if (t != 0)
  obj->timer--;`. With an `s16` local or a direct `if (obj->timer)` the narrow value is used again.
- Indexing an array of structs (`&entries[i]`) and `base + i * size` give different code. The same for
  `((u16 *)p)[i]` and `*(u16 *)(p + (i << 1))`: the operands of the addition swap.
- Every struct is aligned to 4 bytes on ARM. A struct smaller than a word, or one that sits at an odd offset,
  needs `__attribute__((packed))`, or its `sizeof` is rounded up (`struct CellAffine`); a struct of bit fields read through a pointer loads a word without it.
- What is read from a `union` may have been changed by any store, so it is read again after every one. A field that the
  original keeps reading although nothing touches it is part of a union (`union ScrollPos` in the mine cart games).
- A store to a `u16` field of a struct makes a zero of its own, which a later `x = 0` then shares; a store through a
  `u16 *` does not.
- A global that is addressed by its number (`OBJ_LISTS`, `((struct ObjListHead *)0x0203FFB8)`) may be changed by a store
  through any pointer, one that is addressed by its symbol may not when the pointer is the first parameter. The number
  needs a line in `config/pool_numbers.txt`.
- agbcc is a C89 compiler with few extensions: no anonymous unions or structs, declarations at the start of
  a block.

- A narrow parameter that is read as a whole word in some places and as a halfword in others is mostly just a
  `u16`/`s16` parameter. A second variable (`s32 xArg; s16 x = xArg;`) is hardly ever needed.

## Truth values

`bool` (`include/global.h`) is the type of C++: one byte, and `true` and `false` have this type as well.

- A function that returns a `bool` does not narrow its result; every caller does (`lsls r0, #24; cmp r0, #0`).
- `bool` made from a value that is only known as a number: `if (x) x = 1; return x;`
  (`cmp; beq; movs #1`), which is what `return x != 0;` of C++ became.
- A getter `static inline bool f(x) { return x->flag != 0; }` gives `(byte >> n) & 1`, one with `!x->flag`
  `((byte >> n) ^ 1) & 1`. The 1 is a byte and is not shared with another 1 of the function: when the original
  loads a 1 although one is at hand, the flag comes from such a getter (`room_is_underwater`,
  `is_even` and `BIT_IS_CLEAR` in `include/global.h`).
- A `bool` parameter is passed as a byte, on the stack with `strb`. C widens it, so those parameters have the types
  `BoolArg` and `BoolSlotArg` of `include/struct/stack_arg.h`. They differ in what is worked out first, the value or
  its place on the stack.
- An `enum` with few values is one byte as well (a packed one here), and behaves like a `bool` as the result
  of a function: `PaletteFadeState`, `ObjSides`. When all callers write `(u8)f()`, the function returns such an enum or a
  `bool`. The enum needs a member with the value 0, or the compiler takes a test for 0 as never true.
- `(bool)(v & 1) ? A : 0` is `v & 1 ? A : 0` with two instructions more until the loops have been handled: enough to
  keep a constant in the loop, or to change how often the loop is unrolled (`MT_TWIST` in `src/math/mt19937.c`).

## Bit fields

- Bit fields are laid out from bit 0 upwards. The base type decides about the code: `u32 x : 3` is read
  with two shifts, `u8 x : 3` with a mask.
- A mask that is loaded once more (`movs r0, #7`) although a register still holds it: the bit field has the
  other base type. `u16 x : 3` between `u8` fields is still read as a byte, but `x == 3` then masks in 16 bits
  and does not share the constant with the assignments to its neighbours. Try `u8`, `u16` and `u32` per field.
- `flags &= ~8` on a `u8` narrows the constant (0xF7), an assignment to a bit field keeps it as an int
  (`movs r0, #9; rsbs r0, r0, #0`, that is -9).
- Two masks in a row on one byte are two assignments to bit fields.
- `((x & 6) == 2)` on a loaded byte and `bits->mode == 1` differ in the register that gets the result: the
  original nearly always compares the bit field.
- A bit field that is only compared is tested in place (`movs r0, #0x60; ands r0, r1; cmp r0, #0x20`) instead of
  shifted out, when both sides of the comparison have the type of the field. In a small packed struct
  of `u8` fields a plain `field == CONSTANT` does it. In a struct of words the field has to be declared with plain
  `unsigned` and compared with an unsigned constant (`turns.weight != 0u`), or with plain `int` and an int;
  the names `u32` and `s32` are other types to the compiler and give the shifts.
- A field that holds a number is often `u32 x : n` in the original. `p->field = v` and `p->field + 1` then need no
  casts and no helpers that pack nibbles (`struct TextPrinter`). Compared with a constant it wants an unsigned one:
  `p->colour > 14u`.
- A mask with the upper half set although the value is a halfword (`ldr r0, =0xFFFFF000; ands; strh`) is an assignment
  to a bit field of a `u16` (`swingTurnDue` in `struct Actor`).
- A bit field of a `u8` is read with two shifts like the others, `(byte >> 2) & 7` with a shift and a mask. Records in the
  ROM that are read the second way are structs of whole bytes, and `DEF_BITS` takes the bits out of one
  (`include/field/obj_defs.h`).
- `(x >> 1) & 1` and `(x & 2) >> 1` differ, `x & 0xFF` as the index into a table and `(u8)x` often do.
- Conditions on neighbouring fields are merged into one test of the byte or word: `!a.hold && !a.hidden`,
  `stop == 0 && swings == 0`, `animDone && !hidden`, and also `a->x != b->x || a->y != b->y` on two `s16`. A mask over
  several fields in the original is such a condition.
- `field = !field` and a getter with a setter (`set_flip(s, get_flip(s) ^ 1)`) differ: the second one leaves
  `eors; ands`.
- A byte of flags that stays in a register over a whole function is a copy of the small struct with the fields.
- No unions of a byte and its fields: what is read through a member of a union may alias everything, so the compiler
  loads more often and chooses other registers. Many functions matched only after such a union was gone.
- A bit set from a comparison is assigned directly: `sprite->mirror = span[0] >= span[1];`.
- A bit copied from object to object: both sides as bit fields of the whole struct, not of a struct cast onto
  the byte.
- What is stored into a bit field depends on the operator: `kinds % 2` of a `u8` is not `kinds & 1`
  (`bro_clear_contacts`), and `dir -= turn / -32` not `dir += turn / 32` (`bros_step_surf`). Try both before a
  helper variable or a struct for one byte.

## Constants

- A constant that is loaded into its own register although it could be folded sits in a local
  (`s32 zOffset = 0x500;`) or is the argument of an inline function.
- A literal is always the second operand of `&` and `|`. When the mask's register gets the result, the mask is
  a variable.
- Tables in ROM that are read again after a call are declared without `const`: agbcc keeps the first value of
  a `const` object across the call.
- `extern u8 gSys[]` with an offset folds the offset into the address (`.4byte gSys+0x2A`), a member of a
  struct keeps it in the load (`ldrh r1, [r0, #0x2A]`).
- `x / 0x100` and `(x < 0 ? x + 0xFF : x) >> 8` do the same with other temporaries. Division is what the
  original uses for its 24.8 fixed-point numbers.
- `(a->boxWidth + b->boxWidth) / 2` ends up as the same single shift as `>> 1` when the compiler sees that the
  sum cannot be negative, but it lives a few instructions longer before that and can turn the registers
  around. Halves are `/ 2` in the original.
- `A - (B + 0x500)` is folded into `(A - 0x500) - B`. `x <= -y` gives `cmn`, `x + y <= 0` an addition.
- The terms of a sum keep their order, a constant in the middle as well: `z + PIXELS(15) + PIXELS(offset)`
  (`room_show_popup_above`).
- `angle > 0 && angle < 0x5800` on a `u16` is the original of `(u16)(angle - 1) <= 0x57FE`.
- Constants are folded wherever they stand: `(x | A) | B` is `x | (A | B)`, `FIXED(0.96)` a number (cut off, not
  rounded: `FIXED(0.82031)` is 209), `x < 256` the same as `x <= 255`, `x <<= 6` the same as `x *= 64`. Names, enums and
  macros of constants therefore never change the code. `x <= -1` stays different from `x < 0`.
- `x * 4` and `x << 2` differ only inside a longer product: `((a * b) << 2) * c` keeps its order, `a * b * 4 * c` is put
  together anew. The same in an index: `table[a + (x << 1)]` and `table[a + x * 2]`.
- `hi - lo + 1` and `hi + 1 - lo` differ, and so do `table[i * 6 + 5]` and the field of a struct of six bytes.
- `y = a + b; obj->field = y - C;` works out the address of the field after the sum; in one statement it comes first.
- 0xFF stored into an `s8` is -1. In an `s16` or `s32` that is compared later it is not.

- `cond ? A : B` with two constants loads the one for "false", tests, and adds the difference. If the constants
  come out the other way around, the condition was negated.
- A constant that is loaded again in front of every use, into whatever register is free, was set in an earlier
  block and found no register of its own.
- A small struct that lies on the stack although it fits into a register: its address was taken, usually by
  inline getters and setters.

## Loops

- `-funroll-loops` is on: a loop with a constant count shows up as copies of its body, one with a variable
  count as four copies with a jump into the middle. Write the plain loop
  (`rope_middle_z` in `src/minigame/border_jump.c`, `tile_window_clear_rect` in `src/battle/tile_window.c`);
  never unroll by hand. Entry-by-entry code is usually a `for` over an array.
- A loop whose counter agbcc cannot analyse is not unrolled: `u8 i` stays one body, `s32 i` becomes copies.
- A `for` that counts in its body only as long as something holds (`if (same) count++; else break;`) is not
  unrolled either; the same loop with `count++` in its head is.
- A counter that runs down to 0 and is not used in the body is a loop that counts up, reversed by the
  compiler.
- A field that the condition of a `while` has read is not loaded again in the body. When the original does load it
  again, the condition reads it through an inline getter (`span_start` in `src/battle/tile_window.c`).
- A `do { ... continue; ... } while (a && b)` moves its test to the top of the loop as soon as one part of the
  condition leaves it. When the original keeps it at the end, `while (a ? b : false)` does
  (`bro_resolve_contacts`).
- Counters declared in the block of each loop get other registers than one counter for the whole function.
- A declaration in the body of a loop, even of a variable that nothing uses, changes the test at its end: the body is
  then a block with notes of its own (`BOX_PRINT_ROW` in `src/menu/save_menu.c`).
- A search loop that ends in the middle is often an inline function that leaves with `return`; `break` gives other
  code (`dma_queue_fill_gap` in `src/system/dma_queue.c`).
- A constant that is used once per pass is moved in front of a short loop and stays in a loop of about 27 or more
  instructions (in `loop.c`: only if `26 * uses * lifetime` is not less than the number of instructions). How many
  copies a loop is unrolled to depends on that number as well (at most 100 instructions altogether). Masks that an inline function applies to its own parameter (`u &= MASK; return u;`) add
  instructions to that count which are gone in the end.
- Variables used in a loop count more in the choice of registers, the deeper the loop. A function that matches with
  `goto` and differs with loops only in its registers was probably written with `goto` (`track_step` in
  `src/sound/sound_driver.c`, `text_layer_update` in `src/text/text_layer.c`). The same when an address is worked out
  again in every pass although it never changes (`tile_draw_rle_rows` in `src/battle/battle_screen.c`).
- A pointer to an array of a struct in a local (`slots = gWorld->slots;`) puts its address in front of the constants of the
  loop; the array written out in the loop comes after them (`count_targets_on_side`).
- Pointers and values that the original holds in registers over a loop are mostly found by the compiler: declare them in
  the body of the loop, where they are used, before you move them in front of it.

## Branches

- `switch` with neighbouring cases compares with the outer bounds, an `if` chain does not; with enough
  cases it becomes a jump table. Nested `if`s that will not match are often a `switch`.
- The same last statement in both branches is written out twice; the compiler merges it.
- Equal ends of branches are merged, but not a whole block with branches of its own that is written twice: the
  compiler stops at the labels it made while merging. A jump to the start of such a block is a `goto` in the
  original (`cmd_change_goods`).
- Two `return false;` are merged as well. One that stays on its own in the original returns a variable that is
  false since the start (`s8 changed = false;` in `battle_change_goods`).
- `a ? x & A : x & B` for a button that depends on something matches where `x & (a ? A : B)` does not.
- `default: return x;` in a `switch` and leaving it for a `return x;` behind it are merged differently with the other
  cases.

## Functions, inlines, macros

- Arguments are evaluated in order, except that an expensive constant such as -1 comes first. When it does
  not, the call sits in an inline function.
- The same field read twice in a row through an inline getter keeps its offset out of the registers;
  read directly, the offset gets one of its own.
- `object->child = make(...)` with a plain call works out the address of `child` after the call. With `new` of C++ the
  address comes first and is kept over the call. That is what the macro `NEW` (`include/system/heap.h`) is for: a
  statement expression, `({ make(...); })`, is not a plain call for the compiler either. When a new object is stored
  after the call nevertheless, it was the argument of an inline setter (`set_step(game, ...)`, `set_entry`).
- A `static inline` and a macro with the same text do not give the same code: parameters of an inline are
  variables of their own, and their address and lifetime matter. If one form differs only in registers, try the
  other, for macros also with and without `do { } while (0)`.
- An inline function that gets the object and reads the field itself, and one that gets the value, differ in what is worked
  out first (`bp_right_edge` in `src/battle/battle_hud.c`). Try both before a variable of the caller.
- `a->x = (p = b->part)->homeX` works out the address of `a->x` before `p`. In an inline function two locals in that order
  do the same: `s32 *x = &a->x; struct ActorPart *p = b->part;` (`ring_goal_set` in `src/battle/enemies/magikoopa.c`).
- An offset of 0 that is passed to an inline function (`obj->targetY += dy`) leaves no instruction, but the
  address counts as used and moves the other registers (`aim_off_bros` in `src/battle/enemies/popple.c`).
- `object->flags |= c ? A : B` and a setter that gets `object->flags | (c ? A : B)` differ in the registers of
  the address and the value (`thread_set_flags` in `src/script/battle_event_cmds.c`).
- Inside an inline function, memory read through a pointer parameter is read again after a division (a call of
  `__divsi3`). When the original keeps the value, it was read into a variable first (`from` in `clip_line_end` in
  `src/gfx/canvas.c`).
- Jumps to a common "done" or "failed" label are usually early `return`s of an inline function, called once per case.
- A function that returns nothing but ends in `pop {r1}; bx r1` was declared with a result (`pause_map_input`).
- A constructor around the allocation, `cart_game_init(heap_new(sizeof(struct CartGame), ...), ...)`, needs no variable
  for the new object.
- An argument that seems to be passed although the function does not take it is what happens to be in the register.
- A small argument that is passed on the stack as a byte or halfword has a union type
  (`include/struct/stack_arg.h`).
- Routines that are copied to IWRAM are called as `base + (routine - start of the block)`:
  `MATH_ROUTINE` and `MEM_ROUTINE` in `include/system/ram_routines.h`.
- `bl memcpy` with a constant size is a `memcpy` in a file compiled with `-fno-builtin`: the first line of such a
  file is `/* agbcc: -fno-builtin */` (`tools/agbcc.py`). An assignment of the struct becomes `ldmia`/`stmia`.
- A function declared `inline` without `static` is compiled at the end of its file, whatever its place in the
  source, and in the reverse order. Short getters at the end of a stretch of code are such functions.
- `bl _call_via_rN` is a call through a function pointer, `__divsi3`, `__modsi3` and the like are `/` and `%`,
  `__muldf3` and friends `double` arithmetic, `__muldi3` and `__lshrdi3` `long long`.

## Locals and registers

- The order of the declarations decides which of two equally important variables gets a register first.
- Variables declared in the block of each branch get registers of their own, those shared by all branches do not.
- One variable used for two values, or two variables: the result of the second value lands in the register of
  the first or it does not.
- How registers are given out: first the variables that live in one block only, then all others in the
  order of `log2(uses) * uses / length of life` (`length` in instructions, before they are combined). Two variables
  with nearly the same value change places with one instruction more or less, even at a far end of
  the function.
- A `do { } while (0)` counts as a loop: what is used in it gets a higher priority, and values read before it are read
  again after it. If a statement matches only in such a wrapper, it came from a macro. Those places have a comment.
- Before such a wrapper stays, write the rest of the function as plainly as possible and try again without it: in
  `dma_copy_or_queue` it only made up for a control word that went through variables of its own.
- Values read from a `const` table are kept over a call. Two loops over the same table then look like one copy with
  numbered temporaries (`init_heaps`).
- A list of addresses typed `u32` is read again after a store to an `s32`, because the two may be the same memory; a
  list of pointers is kept (the vertices in `t3d_load_nodes`).
- Constructors, destructors and `operator=` of the C++ parts are inline functions. That is where locals that hold an
  address, a 0 or a 1 come from. The address of a class table gives different code as a parameter of the inline
  function and written out in the store (`vector_set_class` in `src/gfx/t3d_model.c`).
- A value that is worked out in one block and goes straight into an argument register gets that register from
  the start. If a variable that is set more than once takes the sum, this hint is gone and the terms land in
  other registers: `place = tileY * 32 + tileX; …; place = vram + place` in `text_layer_copy_maps`.
- A small inline function (`glyph_width`, `glyph_advance` in `src/text/text_printer.c`) adds instructions that are
  gone in the end, but make the variables of the caller live longer and so change the order in which they get
  their registers. Nearly every `register` variable that was here once became unnecessary this way.
- A pointer to a field in a variable of its own is loaded once; the field written out at every use lets the
  compiler share the address.
- An address that is copied as soon as it is made (`adds r4, r0, #0`) has two pointers, mostly of different types:
  `s16 *edge = record + 1; u8 *flags = (u8 *)record;` (`enemy_load_area`).
- Long comparisons of the same fields need no copies of them in locals: the compiler loads them once, ahead of the
  branches (`obj_settle_on_tiles`).
- After `if (x == 0)` the register of `x` serves for every 0 of that branch, and a 0 that was just stored is passed on
  as an argument. Both are a plain `0` in the source, not the variable (`pause_items_input`, `menu_open`).
- A local array that nothing uses still gets space on the stack (`s32 unused[4]` in `virus_wander` in
  `src/field/enemies/laser_snifit_virus.c`).
- A `u16` variable between a sum and the halfword it goes into keeps the masks of both apart, where one expression would
  put them together (`SHADOW_PIECE_PUT` in `src/battle/battle_sprites.c`).
- A register that is read on a path that never set it is an uninitialised variable in the original.
- Nothing uses r0 after a call until the end of the function, not even for short-lived values: the function is
  declared with a result but has no `return`, so r0 counts as in use (`pause_title_wave_step`).
- A value sits in r2 although r0 is free: it is still used further down by code that left no instruction. A store
  that writes back what is already in memory is dropped only after the registers are given out: in
  `if (thread->returnPc == 0) { …; thread->returnPc = 0; }` nothing is left of the assignment but the register.
- What stays is in the code with a short comment: a few `goto`s and `do { } while (0)` for which nobody has
  found the natural form yet. Corrections are welcome.
