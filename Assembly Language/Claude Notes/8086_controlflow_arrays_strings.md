# 8086 Control Flow + Arrays & Strings — A Detailed Note (Revised)

*Extension to the earlier notes (basics, flags, MUL/DIV). This note covers **branching** control flow and **arrays/strings**. Loops of every kind (for / while / do-while, the `LOOP` instruction, nested loops) now live in their own dedicated note — this one references it where iteration is needed but does not re-teach it.*

---

# PART A — CONTROL FLOW (BRANCHING)

## 1. How execution actually flows

The CPU keeps the offset of the **next** instruction in **IP**. Normally, after running an instruction, IP advances to the one physically below it. **Jumps (and calls) are the only way to change IP** — i.e. to go somewhere other than straight down. Everything in this part is a flavor of "change IP, maybe conditionally."

A **label** is simply a name for a position in your code. `target:` doesn't generate any bytes; it marks an address that jumps can aim at.

```asm
    MOV AX, 1
here:                ; a label = a named offset
    INC AX
    JMP here         ; sets IP back to 'here'
```

---

## 2. The unconditional jump: `JMP`

`JMP target` sets IP to `target`, unconditionally. There are three reaches, which matter mostly for caveats:

- **Short jump:** target within -128...+127 bytes. 2-byte instruction.
- **Near jump:** target anywhere in the same segment (±32 KB). The normal case.
- **Far jump:** target in a *different* code segment (changes CS too). Rare in `SMALL`-model programs.

For everyday code `JMP` "just works" — the assembler picks the right size. You only think about reach when something is far away (see §5's caveat, which bites *conditional* jumps much harder).

---

## 3. Conditional jumps and the `CMP`-then-jump pattern

A conditional jump tests the **flags** and jumps only if the condition holds. You almost always set those flags first with `CMP` (compare) — which computes `a - b`, discards the result, and sets flags — and then jump on the relationship you care about:

```asm
    CMP AX, BX       ; sets flags from AX - BX
    JG  bigger       ; jump if AX > BX (signed)
    ; ... falls through here if AX <= BX
bigger:
```

### 3.1 The two families (signed vs unsigned) — the recurring trap

Because the same bits mean different things signed vs unsigned (see the flags note), there are **two parallel sets** of comparison jumps. Pick the family that matches your data:

| Test | Unsigned (Above/Below) | Signed (Greater/Less) |
|---|---|---|
| `a > b` | `JA` / `JNBE` | `JG` / `JNLE` |
| `a >= b` | `JAE` / `JNB` | `JGE` / `JNL` |
| `a < b` | `JB` / `JNAE` | `JL` / `JNGE` |
| `a <= b` | `JBE` / `JNA` | `JLE` / `JNG` |
| `a == b` | `JE` / `JZ` | `JE` / `JZ` (same) |
| `a != b` | `JNE` / `JNZ` | `JNE` / `JNZ` (same) |

**Confusing case — why family choice changes the answer.** Compare bytes `AL = 200` and `BL = 100`:

```asm
    MOV AL, 200      ; unsigned 200, but signed -56 (C8h)
    MOV BL, 100      ; unsigned 100, signed +100
    CMP AL, BL
    JA  unsigned_path  ; TAKEN: 200 > 100 unsigned  (correct)
    JG  signed_path    ; NOT taken: -56 > 100 is false
```
If you'd casually written `JG` while thinking "200 is obviously bigger," you'd get the wrong branch, silently. Use Above/Below for counts, sizes, addresses, ASCII codes; Greater/Less for values that can be negative.

### 3.2 Flag-direct jumps (no `CMP` needed)

These test a single flag and are handy after arithmetic/logic:

| Jump | Jumps if | Typical use |
|---|---|---|
| `JZ` / `JNZ` | ZF = 1 / 0 | result zero / non-zero |
| `JC` / `JNC` | CF = 1 / 0 | unsigned overflow / borrow happened |
| `JS` / `JNS` | SF = 1 / 0 | result negative / non-negative |
| `JO` / `JNO` | OF = 1 / 0 | signed overflow |
| `JP` / `JNP` | PF = 1 / 0 | parity even / odd |
| `JCXZ` | CX = 0 | guard a loop before it runs |

`TEST reg, reg` then `JZ`/`JNZ` is the idiom for "is this register zero?" without disturbing it.

---

## 4. Structured branching: `IF` and `IF / ELSE`

Assembly has no `if` keyword. You build it from `CMP` + jumps. The trick is to **test the opposite condition and jump *over* the block you'd skip.**

**IF (cond) { body }:**
```asm
    CMP AX, 10
    JL  endif         ; if NOT (AX >= 10), skip the body
    ; body runs only when AX >= 10
endif:
```

**IF / ELSE:**
```asm
    CMP AX, BX
    JLE else_part     ; condition that sends us to ELSE
    ; --- then block (AX > BX) ---
    JMP endif
else_part:
    ; --- else block ---
endif:
```

**Chained IF / ELSE-IF (like a switch):** stack the comparisons, each falling through to the next test.
```asm
    CMP AL, 'A'
    JE  case_A
    CMP AL, 'B'
    JE  case_B
    JMP default_case  ; none matched
case_A:
    ; ...
    JMP done
case_B:
    ; ...
    JMP done
default_case:
    ; ...
done:
```

*(Loop constructs — `WHILE`, `DO-WHILE`, `FOR` — are intentionally not here; see the dedicated Loops note.)*

---

## 5. Caveat that bites everyone: conditional jumps are short-range

On the 8086, **all conditional jumps (`Jcc`) and `JCXZ` can only reach -128...+127 bytes.** If the target is farther, the assembler errors with something like *"relative jump out of range."*

The fix is to **invert the condition and jump over a near `JMP`**:

```asm
; WANTED (but target 'far_label' is too far for JE):
;     CMP AX, BX
;     JE  far_label

; REWRITE:
    CMP AX, BX
    JNE skip          ; short jump, opposite condition
    JMP far_label     ; near JMP has the range
skip:
```
This pattern — *invert the test, short-jump past an unconditional jump* — is the standard workaround. (On 386+ CPUs `Jcc` gained long range, but for pure 8086 this matters.)

---

# PART B — ARRAYS & STRINGS

> Iterating over the data below requires a loop. To keep this note focused on branching and data layout, the examples use the **raw conditional-jump loop** (`DEC CX` / `JNZ`, or `CMP` / `Jcc`) — which is itself just the branching from Part A. The structured loop forms and the `LOOP` instruction are covered fully in the Loops note.

## 6. What an array is in memory

An array is just **consecutive bytes (or words)** in the data segment. There is no "array type" — only a starting label and a layout you keep in your head.

```asm
.DATA
    barr  DB 10, 20, 30, 40, 50      ; 5 bytes  at offsets 0,1,2,3,4
    warr  DW 100, 200, 300           ; 3 words  at offsets 0,2,4
    buf   DB 80 DUP(0)               ; 80 bytes, all zero
```

**Element size dictates the step:**
- **Byte array:** element *i* is at address `base + i`. Step by 1.
- **Word array:** element *i* is at address `base + i*2`. Step by 2. You **must scale the index by 2.**

**Little-endian caveat.** `warr DW 1234h` stores the **low** byte first: `34h` at offset 0, `12h` at offset 1. Reading the whole word with `MOV AX, warr` gives `1234h` correctly (the CPU reassembles it). But if you read individual bytes, remember they're in reverse order.

---

## 7. Reaching array elements (addressing modes)

```asm
; Direct with constant index (assembler computes the offset):
    MOV AL, barr[2]        ; AL = barr[2] = 30
    MOV AL, barr+2         ; same thing

; Register-indirect / indexed -- the workhorse for traversal:
    MOV SI, 2
    MOV AL, barr[SI]       ; AL = barr[2]
    LEA BX, barr
    MOV AL, [BX+SI]        ; AL = barr[2] as well

; WORD array -- scale the index by 2:
    MOV SI, 3              ; want element index 3
    SHL SI, 1              ; SI = 6  (3 * 2)
    MOV AX, warr[SI]       ; AX = warr[3]
```

`SHL SI, 1` (shift left by 1 = multiply by 2) is the idiomatic way to scale a word index. Forgetting to scale is the #1 word-array bug — you'd read the wrong element and land between values.

---

## 8. Traversing arrays — common operations

### 8.1 Sum a byte array (watch for overflow)

A single byte can't hold a sum bigger than 255, so accumulate into a **16-bit** register:

```asm
    LEA SI, barr
    MOV CX, 5             ; element count
    XOR BX, BX            ; BX = running sum (16-bit)
sum_loop:
    MOV AL, [SI]
    XOR AH, AH            ; zero-extend the byte into AX
    ADD BX, AX            ; add into the wide sum
    INC SI
    DEC CX
    JNZ sum_loop          ; raw conditional-jump loop
    ; BX now holds the total
```
Caveat: if you'd summed into `AL` and the total exceeded 255, it would silently wrap. Zero-extending each byte into a word avoids that.

### 8.2 Find the maximum (unsigned) in a byte array

```asm
    LEA SI, barr
    MOV CX, 5
    MOV AL, [SI]          ; assume first element is the max
    INC SI
    DEC CX                ; one fewer to check
max_loop:
    MOV BL, [SI]
    CMP BL, AL
    JBE not_bigger        ; unsigned compare; use JLE for signed data
    MOV AL, BL            ; new max
not_bigger:
    INC SI
    DEC CX
    JNZ max_loop
    ; AL = maximum
```
Note the family choice: `JBE` (unsigned) vs `JLE` (signed) — pick by your data, exactly as in Part A §3.1.

### 8.3 Walk a word array

```asm
    LEA BX, warr
    MOV CX, 3
    XOR SI, SI            ; byte offset, starts at 0
w_loop:
    MOV AX, [BX+SI]       ; current word element
    ; ... use AX ...
    ADD SI, 2             ; advance by 2 (word size!)
    DEC CX
    JNZ w_loop
```
Here we step the **offset** by 2 each time rather than scaling an element index — either approach works; just be consistent.

---

## 9. Strings = byte arrays (with a convention for "where they end")

A string is a byte array of character codes. The only extra question is how you know where it stops. Three common conventions:

- **`$`-terminated** — DOS print function (INT 21h / AH=9) stops at a `$` byte. `msg DB 'Hi$'`.
- **Null-terminated** — ends with a `0` byte (the C convention). `msg DB 'Hi', 0`.
- **Length-prefixed / known length** — you store or know the count separately.

Pick one and be consistent; mixing them causes runaway loops (a print that never finds its terminator) or off-by-one errors.

### 9.1 String length (scan to a terminator)

```asm
    LEA SI, msg
    XOR CX, CX            ; length counter
len_loop:
    MOV AL, [SI]
    CMP AL, '$'           ; or 0 for null-terminated
    JE  len_done
    INC CX
    INC SI
    JMP len_loop
len_done:
    ; CX = length (excluding terminator)
```

### 9.2 Convert a string to uppercase, in place

```asm
    LEA SI, msg
up_loop:
    MOV AL, [SI]
    CMP AL, '$'           ; terminator?
    JE  up_done
    CMP AL, 'a'
    JB  next_ch           ; below 'a' -> not lowercase
    CMP AL, 'z'
    JA  next_ch           ; above 'z' -> not lowercase
    SUB AL, 20h           ; 'a'-'A' = 20h; or AND AL, 0DFh
    MOV [SI], AL
next_ch:
    INC SI
    JMP up_loop
up_done:
```
Caveat: the two `CMP`s with `JB`/`JA` are an **unsigned range check** ("is it within 'a'..'z'?"). Using signed jumps here would be wrong because ASCII codes are unsigned.

### 9.3 Reverse a string in place (two-pointer swap)

```asm
    LEA SI, str           ; left pointer (start)
    LEA DI, str
    ADD DI, len_minus_1   ; right pointer (last char). len_minus_1 = length-1
    MOV CX, length
    SHR CX, 1             ; swaps needed = length / 2
    JCXZ rev_done         ; length 0 or 1 -> nothing to do
rev_loop:
    MOV AL, [SI]
    MOV BL, [DI]
    MOV [SI], BL          ; swap the two ends
    MOV [DI], AL
    INC SI
    DEC DI
    DEC CX
    JNZ rev_loop
rev_done:
```
This is a good example of why you'd *not* use string instructions: the two pointers move toward each other in **opposite** directions, which the auto-stepping string ops can't do.

---

## 10. The dedicated string instructions

The 8086 has special instructions that process strings/arrays element-by-element and **auto-advance the pointers** for you. They're fast and compact once set up, but have a strict, fixed register protocol — get the setup wrong and they quietly do the wrong thing.

### 10.1 The mandatory setup (memorize this)

| Role | Register | Note |
|---|---|---|
| **Source** pointer | `DS:SI` | the segment is DS |
| **Destination** pointer | `ES:DI` | the segment is **ES**, not DS |
| **Direction** | `DF` flag | `CLD` = forward (SI/DI **increase**); `STD` = backward |
| **Count** (with `REP`) | `CX` | element count, *not* byte count |
| **Data** (for LODS/STOS/SCAS) | `AL` (byte) / `AX` (word) | |

Two setup mistakes dominate:

1. **Forgetting `CLD`.** The direction flag could be left set from anywhere. Always issue `CLD` (forward) or `STD` (backward) before string ops so you know which way SI/DI move.
2. **Forgetting to set `ES`.** The destination uses `ES:DI`. In a `SMALL`-model program you usually want ES = DS, so add it to your prologue:
   ```asm
       MOV AX, @DATA
       MOV DS, AX
       MOV ES, AX        ; <-- so ES:DI points at your data too
   ```
   Skip this and your "copy" writes into some other segment.

### 10.2 The instructions

Each comes in a byte form (`B`, steps by 1) and a word form (`W`, steps by 2). Stepping direction is set by DF.

- **`MOVSB` / `MOVSW`** — copy `[DS:SI] -> [ES:DI]`, then advance both SI and DI.
- **`LODSB` / `LODSW`** — load `[DS:SI] -> AL/AX`, then advance SI.
- **`STOSB` / `STOSW`** — store `AL/AX -> [ES:DI]`, then advance DI.
- **`CMPSB` / `CMPSW`** — compare `[DS:SI]` with `[ES:DI]` (computes the subtraction, sets flags), advance both.
- **`SCASB` / `SCASW`** — compare `AL/AX` with `[ES:DI]` (sets flags), advance DI.

### 10.3 The repeat prefixes

- **`REP`** — repeat while `CX != 0`: do the op, `CX--`, until CX hits 0. Used with `MOVS`/`STOS`.
- **`REPE` / `REPZ`** — repeat while `CX != 0` **and** `ZF = 1` (while elements are *equal*). Used with `CMPS`/`SCAS`.
- **`REPNE` / `REPNZ`** — repeat while `CX != 0` **and** `ZF = 0` (while *not equal*). Used with `CMPS`/`SCAS`.

Note: **`CX` is an element count.** `REP MOVSW` with `CX = 5` copies **5 words = 10 bytes**. And if `CX = 0` when a `REP` starts, the op runs **zero** times (`REP` tests *before* acting).

### 10.4 String ops in action

**Copy `count` bytes (block copy):**
```asm
    CLD
    LEA SI, source
    LEA DI, dest
    MOV CX, count
    REP MOVSB             ; copies CX bytes, advancing SI & DI
```

**Fill a buffer with a value (e.g. clear to spaces):**
```asm
    CLD
    LEA DI, buf
    MOV CX, 80
    MOV AL, ' '
    REP STOSB             ; writes AL to 80 bytes
```

**Compare two equal-length strings:**
```asm
    CLD
    LEA SI, str1
    LEA DI, str2
    MOV CX, length
    REPE CMPSB            ; keep going while bytes match and CX != 0
    JE  strings_equal     ; ZF=1 means it ran out matching -> equal
    ; otherwise they differ; SI/DI point just past the mismatch
```

**Find a character with `SCASB`:**
```asm
    CLD
    LEA DI, str
    MOV CX, length
    MOV AL, 'x'           ; the byte to find
    REPNE SCASB           ; stop when a match is found or CX runs out
    JE  found             ; ZF=1 -> found
    ; not found
found:
    DEC DI                ; DI advanced PAST the match -- back up to point at it
```
Caveat: after `SCASB`/`CMPSB` stop, the pointer has **already advanced past** the element that triggered the stop. If you need its address, `DEC DI` (byte) or `SUB DI, 2` (word).

**Copy a string while transforming it (LODS + STOS combo):**
```asm
    CLD
    LEA SI, src
    LEA DI, dst
    MOV CX, length
xform:
    LODSB                 ; AL = [SI], SI++
    OR AL, 20h            ; e.g. force lowercase (transform AL however you like)
    STOSB                 ; [DI] = AL, DI++
    DEC CX
    JNZ xform
```
This `LODS`/(transform)/`STOS` pattern is the standard way to map over a string when you need to touch each element, and it's clearer than trying to force `MOVS` to transform.

---

## 11. Caveats checklist

**Branching control flow**
- Conditional jumps and `JCXZ` are **short-range (±127 bytes)**. Too far -> invert the condition and jump over a near `JMP` (§5).
- Keep `CMP` adjacent to its conditional jump — any arithmetic/logic in between rewrites the flags.
- Build `IF` by testing the **opposite** condition and jumping over the block (§4).
- Match the **signed vs unsigned** jump family to your data (§3.1).

**Arrays & strings**
- **Word arrays:** scale the index by 2 (`SHL idx, 1`) or step the offset by 2 (§7, §8.3).
- Sums of bytes can overflow a byte — accumulate in a 16-bit register (§8.1).
- Strings are byte arrays; pick **one** terminator convention and stick to it (§9).
- For string instructions: **`CLD`/`STD`** to set direction, and set **`ES`** for the destination (§10.1). These two omissions cause most string bugs.
- `REP` `CX` is an **element count**, not bytes; `REP MOVSW`, CX=5 -> 10 bytes (§10.3).
- After `SCAS`/`CMPS`, the pointer is **one element past** the stop point — back it up if you need the address (§10.4).
- Range-checking characters (`'a'..'z'`) uses **unsigned** jumps (`JB`/`JA`) because ASCII codes are unsigned (§9.2).

---

### The through-line
Branching control flow is just *conditional changes to IP*: compare, then jump on the right flag, with the right signedness; build `IF`/`ELSE` by jumping over blocks. Arrays and strings are contiguous bytes/words you walk with a pointer (`SI`/`DI`/`BX`), stepping by the element size — and when the access pattern is a straight forward/backward sweep, the dedicated string instructions (`MOVS`/`LODS`/`STOS`/`CMPS`/`SCAS` with `REP`) do the walking for you, *provided* you set direction (`CLD`) and segment (`ES`) first. For how the iteration itself is structured — counters, pre-test vs post-test, nesting — see the Loops note.
