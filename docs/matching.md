# How agbcc turns C into code

The game was compiled with agbcc, GCC 2.95 for Thumb (`-O2 -mthumb-interwork -funroll-loops`). The C here
has to come out of it as exactly the original instructions, so some lines are written the way they are for
the compiler's sake. This page lists what we learned about its habits: read it when a change you made should
do the same thing but `tools/asmdiff.py` shows a difference.

As a rule the most natural form is the right one. The original was ordinary C (with a C++ flavour: class
tables, small inline getters), and where strange C was needed at first, a better type, an inline function or
a macro has nearly always replaced it.

## Types and fields

- A `u8`/`u16`/`s8`/`s16` parameter is narrowed at the start of the function (`lsls #24; lsrs #24` unsigned,
  `asrs` signed), a narrow return value before the return. An `s32` never is.
- `ldrsh`/`ldrsb` means the field is signed, `ldrh`/`ldrb` unsigned.
- A halfword that is tested sign-extended and later read again for an update: `s32 t = obj->timer; if (t != 0)
  obj->timer--;`. With an `s16` local or a direct `if (obj->timer)` the narrow value is used again.
- Indexing an array of structs (`&entries[i]`) and `base + i * size` give different code. The same for
  `((u16 *)p)[i]` and `*(u16 *)(p + (i << 1))`: the operands of the addition swap.
- Every struct is aligned to 4 bytes on ARM. A struct smaller than a word, or one that sits at an odd offset,
  needs `__attribute__((packed))`; a struct of bit fields read through a pointer loads a word without it.
- agbcc is a C89 compiler with few extensions: no anonymous unions or structs, declarations at the start of
  a block.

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
- A bit set from a comparison is assigned directly: `sprite->mirror = span[0] >= span[1];`.
- A bit copied from object to object: both sides as bit fields of the whole struct, not of a struct cast onto
  the byte.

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
  condition leaves it. When the original keeps it at the end, `while (a ? b : FALSE)` does
  (`bro_resolve_contacts`).
- Counters declared in the block of each loop get other registers than one counter for the whole function.
- A search loop that ends in the middle is often an inline function that leaves with `return`; `break` gives other
  code (`dma_queue_fill_gap` in `src/system/dma_queue.c`).
- A constant that is used once per pass is moved in front of a short loop and stays in a loop of about 27 or more
  instructions. Masks that an inline function applies to its own parameter (`u &= MASK; return u;`) add
  instructions to that count which are gone in the end.
- Variables used in a loop count more in the choice of registers, the deeper the loop. A function that matches with
  `goto` and differs with loops only in its registers was probably written with `goto` (`track_step` in
  `src/sound/sound_driver.c`).

## Branches

- `switch` with neighbouring cases compares with the outer bounds, an `if` chain does not; with enough
  cases it becomes a jump table. Nested `if`s that will not match are often a `switch`.
- The same last statement in both branches is written out twice; the compiler merges it.
- Equal ends of branches are merged, but not a whole block with branches of its own that is written twice: the
  compiler stops at the labels it made while merging. A jump to the start of such a block is a `goto` in the
  original (`cmd_change_goods`).
- Two `return FALSE;` are merged as well. One that stays on its own in the original returns a variable that is
  FALSE since the start (`s8 changed = FALSE;` in `battle_change_goods`).
- `a ? x & A : x & B` for a button that depends on something matches where `x & (a ? A : B)` does not.

## Functions, inlines, macros

- Arguments are evaluated in order, except that an expensive constant such as -1 comes first. When it does
  not, the call sits in an inline function.
- The same field read twice in a row through an inline getter keeps its offset out of the registers;
  read directly, the offset gets one of its own.
- A `static inline` and a macro with the same text do not give the same code: parameters of an inline are
  variables of their own, and their address and lifetime matter. If one form differs only in registers, try the
  other, for macros also with and without `do { } while (0)`.
- An offset of 0 that is passed to an inline function (`obj->targetY += dy`) leaves no instruction, but the
  address counts as used and moves the other registers (`aim_off_bros` in `src/battle/enemies/popple.c`).
- `object->flags |= c ? A : B` and a setter that gets `object->flags | (c ? A : B)` differ in the registers of
  the address and the value (`thread_set_flags` in `src/script/battle_event_cmds.c`).
- Inside an inline function, memory read through a pointer parameter is read again after a division (a call of
  `__divsi3`). When the original keeps the value, it was read into a variable first (`from` in `clip_line_end` in
  `src/gfx/canvas.c`).
- Jumps to a common "done" or "failed" label are usually early `return`s of an inline function, called once per case.
- A small argument that is passed on the stack as a byte or halfword has a union type
  (`include/struct/stack_arg.h`).
- Routines that are copied to IWRAM are called as `base + (routine - start of the block)`:
  `MATH_ROUTINE` and `MEM_ROUTINE` in `include/system/ram_routines.h`.
- `bl memcpy` with a constant size is a `memcpy` in a file compiled with `-fno-builtin`: the first line of such a
  file is `/* agbcc: -fno-builtin */` (`tools/agbcc.py`). An assignment of the struct becomes `ldmia`/`stmia`.
- `bl _call_via_rN` is a call through a function pointer, `__divsi3`, `__modsi3` and the like are `/` and `%`,
  `__muldf3` and friends `double` arithmetic, `__muldi3` and `__lshrdi3` `long long`.

## Locals and registers

- The order of the declarations decides which of two equally important variables gets a register first.
- Variables declared in the block of each branch get registers of their own, those shared by all branches do not.
- One variable used for two values, or two variables: the result of the second value lands in the register of
  the first or it does not.
- A pointer to a field in a variable of its own is loaded once; the field written out at every use lets the
  compiler share the address.
- A local array that nothing uses still gets space on the stack (`s32 unused[4]` in `virus_wander` in
  `src/field/enemies/laser_snifit_virus.c`).
- A register that is read on a path that never set it is an uninitialised variable in the original.
- Nothing uses r0 after a call until the end of the function, not even for short-lived values: the function is
  declared with a result but has no `return`, so r0 counts as in use (`pause_title_wave_step`).
- A value sits in r2 although r0 is free: it is still used further down by code that left no instruction. A store
  that writes back what is already in memory is dropped only after the registers are given out: in
  `if (thread->returnPc == 0) { …; thread->returnPc = 0; }` nothing is left of the assignment but the register.
- What stays is in the code with a short comment: a few `goto`s, `register` variables and `do { } while (0)`
  for which nobody has found the natural form yet. Corrections are welcome.
