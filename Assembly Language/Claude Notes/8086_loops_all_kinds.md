# 8086 Loops — Every Kind, and How Each Is Handled

*Companion to the control-flow note. A high-level language gives you `for`, `while`, `do-while`, `break`, `continue`, nested loops. Assembly gives you none of these — only **compare and jump**. This note shows how every loop shape is built from those primitives, plus the dedicated `LOOP` instruction family and the traps that come with it.*

---

## 1. What a loop *is*, at the machine level

A loop is nothing more than a **backward jump**: run some instructions, then jump back up to run them again. The only thing that makes it terminate instead of running forever is a **conditional** jump somewhere that eventually *doesn't* jump back.

```asm
top:
    ; body
    JMP top          ; unconditional back-jump = infinite loop
```

Make it finite by adding a test and a conditional jump:

```asm
    MOV CX, 5
top:
    ; body
    DEC CX           ; change the loop variable
    JNZ top          ; jump back only while CX != 0
```

So every loop, no matter how it looks in C, is assembled from four pieces. Naming them makes all the templates below easy to read:

| Piece | What it does |
|---|---|
| **Init** | set up the loop variable / counter before entering |
| **Test** | a `CMP`/`DEC` + conditional jump that decides whether to continue |
| **Body** | the work done each pass |
| **Update** | change the variable so the loop eventually ends (e.g. `INC`, `DEC`, `ADD`) |
| **Back-edge** | the jump that returns to the top |

The *only* real design decision is **where the test goes**: before the body (pre-test) or after it (post-test). That single choice is the difference between `while` and `do-while`.

---

## 2. Pre-test vs post-test — the fundamental split

- **Pre-test loop (`while`, `for`):** test *before* the body. If the condition is false on entry, the body runs **zero** times. This is the safe default.
- **Post-test loop (`do-while`, `repeat-until`):** test *after* the body. The body always runs **at least once**, then the test decides whether to repeat.

```
   PRE-TEST (while)              POST-TEST (do-while)
   ┌──────────────┐             ┌──────────────┐
   │ test ───false─┼──► exit    │   body       │
   │  │true        │            │   update     │
   │  body         │            │   test ─true──┘ (loop back)
   │  update       │            │     │false
   │  └──── back ──┘            └─────┴──► exit
```

Choosing wrong is a real bug: a post-test loop that should have been pre-test will process one item that doesn't exist (e.g. an empty array).

---

## 3. The count-controlled loop (`FOR`)

A `for` loop that runs a fixed number of times. Two idiomatic ways.

### 3.1 Count-down with `DEC` + `JNZ` (most common)

Counting **down to zero** is cheapest, because `DEC` sets ZF for free — no separate `CMP` needed:

```asm
; for (i = 5; i > 0; i--) { body }
    MOV CX, 5
for_top:
    ; body
    DEC CX
    JNZ for_top          ; loop while CX != 0
```

### 3.2 Count-up with an explicit compare

When the body needs the index counting **up** (e.g. as an array subscript), keep a separate index and compare against the limit:

```asm
; for (i = 0; i < n; i++) { body using i }
    XOR SI, SI           ; i = 0
for_top:
    CMP SI, n
    JGE for_end          ; exit when i >= n  (signed; use JAE if n is unsigned)
    ; body uses SI as the index
    INC SI               ; i++
    JMP for_top
for_end:
```
Note this is a **pre-test** for-loop: if `n` is 0, the body never runs — correct.

---

## 4. The `WHILE` loop (pre-test, condition-controlled)

Used when you don't know the count in advance — you loop while some condition holds.

```asm
; while (AX < limit) { body }
while_top:
    CMP AX, limit
    JGE while_end        ; condition false -> leave
    ; body (must eventually change AX, or it never ends)
    INC AX
    JMP while_top
while_end:
```

A very common form is **"loop until a sentinel,"** e.g. reading characters until Enter (0Dh):

```asm
read_loop:
    MOV AH, 1            ; read one char into AL
    INT 21h
    CMP AL, 0Dh          ; Enter?
    JE  read_done        ; yes -> stop
    ; process AL ...
    JMP read_loop
read_done:
```

---

## 5. The `DO-WHILE` / `REPEAT-UNTIL` loop (post-test)

The body runs once before any test. Cheaper (one jump per pass instead of two) and correct when at least one pass is always wanted.

```asm
; do { body } while (AX != 0);
do_top:
    ; body
    DEC AX
    JNZ do_top           ; repeat while AX != 0
```

`repeat ... until (cond)` is the same shape with the sense flipped — loop **until** the condition becomes true, i.e. jump back **while it's false**:

```asm
; repeat { body } until (AL == '$');
rep_top:
    ; body sets AL somehow
    CMP AL, '$'
    JNE rep_top          ; until AL == '$'
```

---

## 6. The `LOOP` instruction family (CX is the built-in counter)

The 8086 has a dedicated count-down loop instruction so you don't have to write `DEC CX` / `JNZ` yourself. `LOOP target` does **both in one step**: `CX <- CX - 1`, then **jump to `target` if CX != 0**.

```asm
    MOV CX, 5            ; iteration count
body:
    ; ... work ...
    LOOP body            ; CX--, jump back while CX != 0
```

This is exactly equivalent to §3.1's `DEC CX` / `JNZ`, just shorter — **except** `LOOP` does **not** affect the flags (the internal decrement doesn't set ZF for your code to read).

### 6.1 The conditional `LOOP` variants

Two versions also watch **ZF**, for "loop while still searching" patterns:

| Instruction | Continues looping while… |
|---|---|
| `LOOPE` / `LOOPZ` | `CX != 0` **and** `ZF = 1` (while equal) |
| `LOOPNE` / `LOOPNZ` | `CX != 0` **and** `ZF = 0` (while not equal) |

The ZF must be set by an instruction **inside the body** (e.g. a `CMP`) before the `LOOPE`/`LOOPNE` runs. Example — search an array for a value, stopping early on a match *or* when the count runs out:

```asm
    LEA SI, arr
    MOV CX, n
    MOV AL, target
scan:
    CMP AL, [SI]         ; sets ZF
    INC SI
    LOOPNE scan          ; keep looping while not equal and CX != 0
    JE found             ; fell out with ZF=1 -> matched
    ; not found (CX hit 0 without a match)
found:
```

---

## 7. The two `LOOP` traps you must respect

### 7.1 The `CX = 0` trap (the big one)

`LOOP` decrements **first**, then tests. If `CX` is already **0** when `LOOP` runs, it decrements to `FFFFh` (65535), which is `!= 0`, so the loop runs **65536 times** — not zero. Guard with `JCXZ` (jump if CX is zero) *before* the loop:

```asm
    MOV CX, count        ; what if count == 0?
    JCXZ skip            ; if CX == 0, skip the whole loop
body:
    ; ...
    LOOP body
skip:
```

This is why a `LOOP`-based loop is fundamentally **post-test** (the body runs before the implicit test), and you bolt on a `JCXZ` to make it behave like a pre-test loop when the count might be zero. (A hand-written **pre-test** `for` with `CMP`/`JGE`, as in §3.2, doesn't have this trap at all — it tests before the body.)

### 7.2 `LOOP` is short-range only

Like conditional jumps, `LOOP`, `LOOPE`, `LOOPNE`, and `JCXZ` can only reach **-128...+127 bytes**. A large loop body can push the back-target out of range, giving *"relative jump out of range."* If that happens, replace `LOOP body` with the explicit, long-range equivalent:

```asm
    DEC CX
    JNZ body             ; JNZ is also short-range...
```
…but if even that is too far, invert and use a near `JMP` (the §5 pattern from the control-flow note):
```asm
    DEC CX
    JZ  after            ; short
    JMP body             ; near JMP -> long range
after:
```

---

## 8. Early exit (`break`) and skip-iteration (`continue`)

These aren't instructions — they're just extra jumps to well-placed labels.

**`break` — leave the loop immediately:** jump to the label *after* the loop.
```asm
    MOV CX, n
top:
    MOV AL, [SI]
    CMP AL, 0
    JE  done             ; "break" -- bail out of the loop entirely
    ; ... body ...
    INC SI
    LOOP top
done:                    ; break lands here
```

**`continue` — skip to the next iteration:** jump to a label at the *update/test* part, not out of the loop. With `LOOP`, the label must sit **on the `LOOP` instruction itself** so the counter still decrements:

```asm
    MOV CX, n
top:
    MOV AL, [SI]
    CMP AL, ' '
    JE  next             ; "continue" -- skip processing this element
    ; ... process AL ...
next:
    INC SI
    LOOP top             ; counter still decremented -> no infinite loop
```
Caveat: if you "continue" by jumping *above* the `LOOP`/`DEC`, you skip the counter update and risk an infinite loop. Always continue to the update step, not past it.

---

## 9. Nested loops (and the CX problem)

Both an outer and inner `LOOP` want `CX`. The inner loop overwrites the outer count, so **save it on the stack** around the inner loop:

```asm
    MOV CX, 3            ; outer: 3 rows
outer:
    PUSH CX              ; save outer counter
    MOV CX, 4            ; inner: 4 columns
inner:
    ; ... inner body ...
    LOOP inner           ; consumes inner CX
    POP CX               ; restore outer counter
    LOOP outer           ; now decrements the OUTER count
```

This `PUSH CX` … `POP CX` bracket around the inner loop is mandatory; omitting it is the classic nested-loop bug (the outer loop either never advances or runs the wrong number of times). The same applies if the inner *body* uses CX for anything else — save and restore it.

If you have many nested levels or the body is register-hungry, an alternative is to **not** use `CX`/`LOOP` for the outer loops and instead drive them with their own index registers and `CMP`/`Jcc` (§3.2), reserving `CX`/`LOOP` for the innermost loop only.

---

## 10. `REP` as a loop (string/block operations)

For straight forward/backward sweeps over memory, the `REP` prefix *is* a loop built into one instruction — it repeats a string operation `CX` times. It belongs in the loops family but has its own rules:

```asm
    CLD
    LEA SI, src
    LEA DI, dst
    MOV CX, count
    REP MOVSB            ; loops 'count' times: copy byte, advance SI/DI, CX--
```

How `REP` differs from `LOOP`:
- `REP` **tests CX before** each action, so `CX = 0` means **zero** iterations — **no** CX=0 trap (unlike `LOOP`).
- `CX` counts **elements**, not bytes: `REP MOVSW` with CX=5 moves 5 words = 10 bytes.
- `REPE`/`REPZ` and `REPNE`/`REPNZ` also watch ZF (for `CMPS`/`SCAS`), stopping early on match/mismatch — the search-loop analog of `LOOPE`/`LOOPNE`.

(Full string-instruction setup — `DS:SI`, `ES:DI`, `CLD`/`STD` — is in the control-flow/arrays note.)

---

## 11. Picking the right construct — decision table

| You want… | Use | Why |
|---|---|---|
| Run exactly N times, body ignores the index | `MOV CX,N` … `LOOP` | shortest count-down loop |
| Run N times, body needs an index counting up | `XOR SI,SI` … `CMP SI,N` / `JGE` / `INC SI` | gives you the index, pre-tests for N=0 |
| Loop while a condition holds, maybe zero times | pre-test `while` (`CMP`/`Jcc` at top) | body can run zero times safely |
| Body must run at least once | post-test `do-while` (`CMP`/`Jcc` at bottom) | cheaper, one jump per pass |
| Loop count might be zero, but you want `LOOP` | `JCXZ skip` then `LOOP` | dodges the CX=0 -> 65536 trap |
| Search until found or count exhausted | `LOOPNE`/`LOOPE`, or `REPNE`/`REPE` for strings | combines counter + ZF test |
| Copy/fill/compare a contiguous block | `REP`/`REPE`/`REPNE` + string op | hardware-accelerated sweep |
| Leave a loop early | conditional jump to a label after the loop (`break`) | |
| Skip to next iteration | conditional jump to the update/`LOOP` line (`continue`) | keep the counter update in the path |

---

## 12. Caveats checklist

- **`LOOP` with CX=0 runs 65536 times.** Guard with `JCXZ` when the count can be zero (§7.1).
- **`LOOP`, `LOOPE/Z`, `LOOPNE/NZ`, `JCXZ` are short-range** (±127 bytes). Big body -> use `DEC`/`JNZ`, or invert + near `JMP` (§7.2).
- **`LOOP` doesn't touch the flags.** If you need ZF after the loop, set it explicitly; `LOOPE`/`LOOPNE` read a ZF that the *body* must have set.
- **Nested loops:** `PUSH CX` / `POP CX` around the inner loop, or anywhere the body reuses CX (§9).
- **Pre-test vs post-test:** use pre-test (`while`/for-with-top-test) when the body might need to run **zero** times; post-test (`do-while`) only when at least one pass is always correct (§2).
- **`continue` must hit the update step**, not jump above it, or the counter never advances -> infinite loop (§8).
- **Counting down is cheaper than counting up** (`DEC` sets ZF for free; counting up usually needs a separate `CMP`).
- **`REP` `CX` is an element count, not bytes**, and `REP` has **no** CX=0 trap because it tests before acting (§10).
- Match the **signed vs unsigned** conditional jump to your loop variable's type when using `CMP`-based loops (see the flags note).

---

### The through-line
There is only one loop primitive: a conditional backward jump. Everything else is bookkeeping about **where the test sits** (top = `while`/`for`, bottom = `do-while`), **what the counter is** (`CX` with `LOOP`, or your own index with `CMP`/`Jcc`), and **which extra jumps you add** (`break` out, `continue` to the update). The `LOOP` instruction is a convenience for the count-down case — powerful, but remember it tests *after* decrementing (hence the CX=0 trap) and is short-range. When in doubt, hand-write the four pieces — init, test, body, update — and you can build any loop a high-level language can express.
