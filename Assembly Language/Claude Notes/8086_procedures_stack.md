# 8086 Procedures & the Stack — A Holistic Note

*Companion to the earlier notes. Procedures and the stack are one topic: a procedure is essentially a disciplined set of stack operations. So this note builds the stack first, then shows how `CALL`/`RET`, parameter passing, local variables, and recursion are all just structured use of it.*

---

# PART A — THE STACK

## 1. What the stack is

The stack is a region of memory used as a **LIFO** (last-in, first-out) scratchpad: the last thing you put on is the first thing you take off — like a stack of plates. The CPU uses it automatically for return addresses; you use it manually to save/restore registers and pass data.

It lives in its **own segment**, pointed to by **SS** (Stack Segment), and the current "top" is tracked by **SP** (Stack Pointer). Together **SS:SP** always addresses the top item. You reserve it with the `.STACK` directive:

```asm
.STACK 100h          ; reserve 256 bytes for the stack
```

## 2. The stack grows *downward* (the key mental flip)

This is the single most counterintuitive fact. As you **add** items, **SP decreases**; as you **remove** items, **SP increases**. The stack starts at a high offset and grows toward lower addresses.

```
   higher addresses
   ┌──────────────────┐
   │  ... bottom ...   │   <- SP started here (e.g. 0100h) when empty
   ├──────────────────┤
   │  word pushed 1st  │   <- after 1 push, SP = 00FEh
   ├──────────────────┤
   │  word pushed 2nd  │   <- after 2 pushes, SP = 00FCh  <-- SP (top)
   └──────────────────┘
   lower addresses
```

So "top of stack" is at the **lowest** used address, and SP points right at it. Pushing moves SP down into unused space; popping moves it back up.

## 3. `PUSH` and `POP` — the mechanics

On the 8086, stack operations are **always word-sized (2 bytes)**. You cannot push a single byte.

**`PUSH source`** (source = a 16-bit register, a word in memory, or a segment register):
1. `SP <- SP - 2`
2. store the word at `SS:SP` (low byte at SP, high byte at SP+1 — little-endian)

**`POP destination`:**
1. read the word from `SS:SP` into the destination
2. `SP <- SP + 2`

```asm
    PUSH AX           ; SP -= 2, [SS:SP] = AX
    PUSH BX           ; SP -= 2, [SS:SP] = BX
    POP  BX           ; BX = [SS:SP], SP += 2   (gets BX back)
    POP  AX           ; AX = [SS:SP], SP += 2   (gets AX back)
```

Notice the **reverse order**: because it's LIFO, you pop in the opposite order you pushed. Pop in the wrong order and you swap the values.

**Flags variants:** `PUSHF` pushes the FLAGS register; `POPF` pops into it — used to preserve flags across a call or inside interrupt handlers.

**8086 caveats on PUSH/POP:**
- **No byte push.** `PUSH AL` is illegal — push `AX`.
- **No `PUSH immediate` on the 8086.** `PUSH 5` was added on the 80186/286. On a pure 8086 you must load the value into a register first (`MOV AX, 5` / `PUSH AX`).
- **No `PUSHA`/`POPA`** (push/pop all registers) on the 8086 either — those are 80186+. Push the registers you need individually.

## 4. What the stack is for

- **The CPU uses it automatically** to store return addresses for `CALL`/`RET` and `INT`/`IRET`.
- **You use it manually** to: save registers you're about to clobber, pass parameters to procedures, hold local variables, and temporarily stash values when you've run out of registers.

## 5. Stack caveats (the universal rules)

- **Keep it balanced.** Every `PUSH` needs a matching `POP`; every `CALL` a matching `RET`. If a procedure leaves extra items on the stack, `RET` pops the wrong value and jumps into garbage.
- **Pop in reverse order of pushing** (LIFO).
- **Stay word-aligned.** Push/pop whole words; mixing sizes corrupts the layout.
- **Don't overflow it.** Too many pushes (or deep recursion) grows SP down past the reserved area and into other data — silent corruption. Don't underflow it either (popping more than you pushed).
- **Don't pop into a register you still need** — the pop overwrites it.

---

# PART B — PROCEDURES

## 6. Declaring and calling a procedure

A procedure is a reusable block delimited by `PROC`/`ENDP`. `CALL` jumps to it and **remembers where to return**; `RET` goes back.

```asm
.CODE
MAIN PROC
    MOV AX, @DATA
    MOV DS, AX
    CALL greet         ; run the procedure
    CALL greet         ; run it again
    MOV AH, 4Ch
    INT 21h
MAIN ENDP

greet PROC
    MOV AH, 2
    MOV DL, '!'
    INT 21h
    RET                ; return to the instruction after CALL
greet ENDP
END MAIN
```

## 7. How `CALL`/`RET` use the stack

This is the heart of it. `CALL` and `RET` are just `PUSH`/`POP` of the **return address**, combined with a jump.

**Near `CALL`** (same code segment — the default in `SMALL` model):
1. push **IP** (the offset of the instruction *after* the `CALL` — the return address)
2. set IP to the procedure's offset

**Near `RET`:**
1. pop IP (back to the saved return address)

**Far `CALL`** (different code segment) pushes **both CS and IP** (4 bytes); **far `RET`** pops IP then CS. You match these via `PROC NEAR` / `PROC FAR` (in `SMALL` model, procedures are `NEAR` unless you say otherwise).

```
After a near CALL, the stack looks like:

   ┌──────────────────┐
   │  return IP        │  <- SP   (RET will pop this)
   └──────────────────┘
```

**Crucial consequence:** while inside the procedure, the return address sits on top of the stack. If your procedure pushes things and forgets to pop them before `RET`, then `RET` pops *your leftover data* as if it were the return address and jumps somewhere random. **Balance is not optional.**

**`RET n` (e.g. `RET 4`):** pops the return address, then adds `n` to SP — used to discard parameters the caller left on the stack (see §10).

## 8. Preserving registers (the contract between caller and callee)

A procedure usually needs some registers for its own work, trampling whatever the caller had there. The convention: **a procedure saves any register it modifies and restores it before returning**, so from the caller's point of view nothing changed except the intended result.

```asm
print_star PROC
    PUSH AX            ; save the registers we're about to clobber
    PUSH DX
    MOV  AH, 2
    MOV  DL, '*'
    INT  21h
    POP  DX            ; restore in REVERSE order
    POP  AX
    RET
print_star ENDP
```

The return value is the exception — it's *meant* to change. Convention: **return values come back in `AX`** (or `DX:AX` for 32-bit results).

## 9. Passing parameters — three ways

### 9.1 Via registers (simplest, common in 8086 coursework)

Put arguments in registers before the call; read them inside.

```asm
; add_two: AX + BX -> AX
add_two PROC
    ADD AX, BX
    RET
add_two ENDP

; caller:
    MOV AX, 5
    MOV BX, 7
    CALL add_two       ; AX = 12
```
Fast and easy, but you run out of registers quickly and it doesn't nest cleanly for recursion.

### 9.2 Via the stack (the general method)

Push arguments before the `CALL`; the procedure reads them off the stack. This is the basis of how C and most languages pass arguments, and it scales to any number of parameters and to recursion. It needs a **stack frame**, covered next.

### 9.3 Via global variables

Store arguments in named `.DATA` variables. Simple, but not reentrant (a recursive or interrupted call would overwrite them), so avoid it for anything reusable.

## 10. Stack frames with `BP` — the real machinery

When parameters and locals live on the stack, you need a stable way to address them. Two problems and their solution:

- **Problem 1: SP keeps moving.** Every push/pop inside the procedure changes SP, so "the parameter is at SP+4" stops being true the moment you push something.
- **Problem 2: you need an anchor.** 

**Solution:** copy SP into **BP** once at entry and address everything relative to BP, which stays put. (BP is special: register-indirect addressing through BP defaults to the **SS** segment — exactly where the stack is — which is why BP, not BX/SI/DI, is the parameter-access register.)

### 10.1 The standard prologue and epilogue

```asm
my_proc PROC
    PUSH BP            ; save the caller's BP
    MOV  BP, SP        ; anchor: BP now marks this frame
    ; ... body, addressing params/locals via BP ...
    POP  BP            ; restore caller's BP
    RET
my_proc ENDP
```

### 10.2 The frame layout (for a NEAR call)

Suppose the caller pushes two arguments then calls:

```asm
    MOV AX, 7
    PUSH AX            ; push param2 first
    MOV AX, 5
    PUSH AX            ; then param1   (right-to-left, C convention)
    CALL my_proc
```

After `CALL` runs and the prologue (`PUSH BP` / `MOV BP, SP`) executes, the stack frame is:

```
   higher addresses
   ┌──────────────────┐
   │  param2  (7)      │   [BP+6]
   ├──────────────────┤
   │  param1  (5)      │   [BP+4]      <- first parameter
   ├──────────────────┤
   │  return IP        │   [BP+2]
   ├──────────────────┤
   │  saved old BP     │   [BP]        <- BP points here
   └──────────────────┘
   lower addresses                      <- SP (== BP right now)
```

So inside the procedure:
```asm
    MOV AX, [BP+4]     ; first parameter  (5)
    ADD AX, [BP+6]     ; + second parameter (7)  -> AX = 12
```

(For a **FAR** call the return address is 4 bytes, so the saved CS sits at `[BP+4]` and the first parameter shifts to `[BP+6]`.)

### 10.3 Local variables

Allocate locals by **subtracting from SP** after setting up BP; address them at **negative** offsets from BP:

```asm
my_proc PROC
    PUSH BP
    MOV  BP, SP
    SUB  SP, 4         ; reserve 4 bytes -> two local words
    ; [BP-2] = local #1
    ; [BP-4] = local #2
    MOV  WORD PTR [BP-2], 0
    ; ... use locals ...
    MOV  SP, BP        ; free the locals (restore SP to the frame anchor)
    POP  BP
    RET
my_proc ENDP
```

Full frame with locals:
```
   ┌──────────────────┐
   │  param1           │   [BP+4]
   │  return IP        │   [BP+2]
   │  saved old BP     │   [BP]      <- BP
   │  local #1         │   [BP-2]
   │  local #2         │   [BP-4]    <- SP after SUB SP,4
   └──────────────────┘
```

### 10.4 Who cleans up the pushed parameters?

Two conventions — pick one and be consistent:
- **Callee cleanup (`RET n`):** the procedure discards them. With two word params, end with `RET 4`. (Pascal/stdcall style.)
- **Caller cleanup:** the procedure does a plain `RET`, and the caller does `ADD SP, 4` after the `CALL`. (C/cdecl style — needed when the parameter count can vary.)

### 10.5 Putting it together — a stack-parameter procedure

```asm
; sum(a, b) -> a + b in AX
sum PROC
    PUSH BP
    MOV  BP, SP
    MOV  AX, [BP+4]    ; a
    ADD  AX, [BP+6]    ; b
    POP  BP
    RET  4             ; callee cleanup: drop the two word params
sum ENDP

; caller (8086-safe: no PUSH immediate):
    MOV  AX, 7
    PUSH AX            ; b
    MOV  AX, 5
    PUSH AX            ; a
    CALL sum           ; AX = 12; the stack is already cleaned by RET 4
```

## 11. Nested calls and recursion

Because each `CALL` saves its own return address on the stack, procedures can call other procedures — even themselves — and unwind correctly, as long as each keeps the stack balanced. **Recursion is the payoff of stack-based parameters:** each invocation gets its own frame, so values don't collide.

```asm
; factorial(n): n in AX, result in AX   (small n only — see caveat)
factorial PROC
    PUSH BP
    MOV  BP, SP
    CMP  AX, 1
    JLE  base_case     ; n <= 1 -> return 1
    PUSH AX            ; save this level's n on the stack
    DEC  AX
    CALL factorial     ; AX = factorial(n-1)
    POP  BX            ; recover this level's n
    MUL  BX            ; AX = factorial(n-1) * n
    JMP  fact_done
base_case:
    MOV  AX, 1
fact_done:
    POP  BP
    RET
factorial ENDP
```

Each recursive call pushes its own `n` and its own return address/BP, so the stack holds one frame per level and pops them off in reverse as the recursion unwinds. Caveat: `MUL` produces `DX:AX`; this only stays correct while the result fits in `AX` (small `n`), and deep recursion can overflow the stack.

## 12. Caveats checklist

**Stack**
- 8086 push/pop are **word-sized**; no byte push, no `PUSH` immediate, no `PUSHA`/`POPA` (those are 186+).
- Pop in **reverse** order of pushing (LIFO).
- The stack **grows down** (SP decreases on push). Don't overflow into data or underflow below the start.

**Procedures**
- **Balance the stack:** anything you `PUSH` in a procedure must be `POP`ped before `RET`, or `RET` jumps into garbage (the return address sits right under your pushes).
- **Match call/return types:** a `FAR` procedure needs a far `RET`; mixing near/far pops the wrong number of bytes. In `SMALL` model everything is `NEAR` by default.
- **Preserve registers** the caller relies on (push at entry, pop at exit in reverse); return results in `AX` by convention.
- **Set up the BP frame** (`PUSH BP` / `MOV BP, SP`) before touching stack parameters; access params at **positive** offsets (`[BP+4]`, `[BP+6]`, …) and locals at **negative** offsets (`[BP-2]`, …). Restore with `MOV SP, BP` / `POP BP`.
- Remember the **near vs far offset shift**: first parameter is at `[BP+4]` for near calls, `[BP+6]` for far calls (extra word for the saved CS).
- **Agree on cleanup:** either `RET n` (callee) or `ADD SP, n` after the call (caller) — but not both, and not neither (that leaks the stack).
- `BP`-relative memory access uses **SS** by default, which is what you want for the stack — but means BP isn't a free general-purpose register while it's anchoring a frame.

---

### The through-line
The stack is a downward-growing LIFO addressed by `SS:SP`, manipulated with word-sized `PUSH`/`POP`. A procedure is built entirely on it: `CALL` pushes the return address and jumps; `RET` pops it back. On top of that primitive you layer conventions — push parameters before the call, anchor a frame with `PUSH BP` / `MOV BP, SP`, read parameters at `[BP+4]`/`[BP+6]` and locals at `[BP-2]`/`[BP-4]`, preserve the registers you borrow, return the result in `AX`, and tear the frame down with `MOV SP, BP` / `POP BP` / `RET`. Keep every push balanced by a pop and every call by a return, and arbitrarily nested calls — and recursion — fall out naturally, because each level simply gets its own slice of the same stack.
