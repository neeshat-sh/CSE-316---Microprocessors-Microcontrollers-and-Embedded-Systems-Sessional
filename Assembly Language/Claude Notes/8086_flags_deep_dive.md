# The 8086 FLAGS Register — A Deep Dive

*Companion note to the 8086 assembly basics. This one is about the single most misunderstood part of the chip: the flags. Master this and signed/unsigned, overflow, and conditional jumps stop being mysterious.*

The central idea you should carry through this whole note:

> **The ALU does not know or care whether your numbers are signed or unsigned.** It performs one operation on the bits. Then it sets *every* status flag — both the unsigned-overflow indicator (CF) and the signed-overflow indicator (OF) — and leaves it to **you** to read the one that matches how you're interpreting your data. The flags are the CPU telling you, after the fact, everything that happened, so you can decide what it meant.

---

## 1. What the FLAGS register is

`FLAGS` is a 16-bit register, but unlike `AX` it isn't one number — each **bit** is an independent yes/no signal. After most instructions, the CPU updates these bits to describe the result. You rarely read FLAGS as a whole; instead, conditional jumps and a few special instructions read individual bits.

There are two families:

- **Status flags** — set *automatically* by the CPU based on the result of an operation. You read them (usually via a conditional jump). These are: **CF, PF, AF, ZF, SF, OF**.
- **Control flags** — set *by you* to change how the CPU behaves going forward. These are: **TF, IF, DF**.

Bit positions (the ones that matter are named; the rest are reserved):

```
 bit:  15 …12  11   10   9    8    7    6    5    4    3    2    1    0
       reserved OF   DF   IF   TF   SF   ZF   -    AF   -    PF   -    CF
                ↑    ↑    ↑    ↑    ↑    ↑         ↑         ↑         ↑
              status ctrl ctrl ctrl status status   status   status   status
```

---

## 2. The status flags, one at a time

For each: what it physically measures, when it's 1, when it's 0, and what scenario that represents.

### 2.1 CF — Carry Flag (the **unsigned** overflow/borrow detector)

**What it measures:** whether an operation produced a carry out of, or a borrow into, the most significant bit (MSB) — i.e. whether the true result fits in the *unsigned* range of the destination.

- **After addition:** `CF = 1` means there was a carry out of the top bit — the unsigned sum was too big to fit (e.g. for 8-bit, the true sum exceeded 255). `CF = 0` means it fit.
- **After subtraction (or CMP):** `CF = 1` means a borrow was needed — i.e. treating both operands as unsigned, the destination was **smaller** than the source. `CF = 0` means destination ≥ source.
- **In shifts/rotates:** CF catches the bit that fell off the end.

**Scenario meaning:** CF is the flag you watch when your numbers are **unsigned**. CF=1 after `ADD` = "unsigned result overflowed." CF=1 after `CMP a,b` = "a is below b (unsigned)."

You can also control it directly: `STC` (set CF=1), `CLC` (clear CF=0), `CMC` (complement CF). `ADC` and `SBB` *use* CF as a carry-in for multi-word arithmetic.

### 2.2 OF — Overflow Flag (the **signed** overflow detector)

**What it measures:** whether a *signed* operation produced a result that doesn't fit in the signed range of the destination — detectable because the **sign of the result is mathematically wrong**.

Signed ranges (two's complement):
- 8-bit: −128 … +127
- 16-bit: −32768 … +32767

**When OF = 1:**
- Adding two numbers of the **same sign** yields a result of the **opposite sign**. (positive + positive = negative → overflow; negative + negative = positive → overflow.)
- Subtracting numbers of **opposite signs** yields a wrong-signed result.

**When OF = 0:** the signed result was representable, or the operands had signs that make overflow impossible (e.g. adding a positive and a negative can never overflow).

**The clean computational definition:** for the most significant bit,
```
OF = (carry INTO the MSB) XOR (carry OUT OF the MSB)
```
If exactly one of those carries happens, the sign bit got corrupted, and OF fires.

**Scenario meaning:** OF is the flag you watch when your numbers are **signed**. `INTO` will trigger interrupt 4 if OF is set, letting you trap signed overflow.

### 2.3 ZF — Zero Flag

**What it measures:** whether the result was exactly zero (all bits 0).

- `ZF = 1`: result is zero.
- `ZF = 0`: result is non-zero.

**Scenario meaning:**
- After `SUB`/`DEC`/arithmetic: the result came out to 0.
- After `CMP a, b`: ZF=1 means **a == b** (because a−b was 0). This is *the* equality test, and it's the same for signed and unsigned.
- After `AND`/`OR`/`TEST`: the result was 0 (e.g. `TEST AL, AL` then `JZ` checks "is AL zero?").
- After `LOOP`-style counting with `DEC CX`: ZF tells you the counter hit 0.

### 2.4 SF — Sign Flag

**What it measures:** it is simply a **copy of the most significant bit** of the result.

- `SF = 1`: top bit of result is 1.
- `SF = 0`: top bit of result is 0.

**Scenario meaning:** if you're treating the result as **signed**, SF=1 means it's negative, SF=0 means it's zero-or-positive. (For *unsigned* data, SF is just "the high bit is set" and means nothing about magnitude on its own.) SF is most useful combined with OF for signed comparisons (section 5).

### 2.5 PF — Parity Flag

**What it measures:** whether the **low 8 bits** of the result contain an **even** number of 1-bits. (Only the low byte, even on 16-bit operations.)

- `PF = 1`: even number of 1s (even parity).
- `PF = 0`: odd number of 1s.

**Scenario meaning:** historically used for serial-communication error checking. In normal arithmetic code you almost never read it. Know it exists; don't lose sleep over it.

### 2.6 AF — Auxiliary Carry Flag

**What it measures:** a carry out of (or borrow into) **bit 3** — i.e. a carry between the low nibble (bits 0–3) and high nibble (bits 4–7).

- `AF = 1`: carry/borrow crossed the nibble boundary.
- `AF = 0`: it didn't.

**Scenario meaning:** AF exists solely to support **BCD (binary-coded decimal) arithmetic**. The instructions `DAA`, `DAS`, `AAA`, `AAS` read AF to fix up decimal-digit math. There is **no conditional jump that reads AF** — you can't branch on it directly. Unless you're doing packed-decimal arithmetic, ignore it.

---

## 3. The control flags (you set these; they aren't about results)

### 3.1 DF — Direction Flag

Controls which way the string instructions (`MOVS`, `LODS`, `STOS`, `CMPS`, `SCAS`) step through memory.

- `DF = 0`: auto-**increment** SI/DI — process forward (low → high addresses). Set with `CLD`.
- `DF = 1`: auto-**decrement** SI/DI — process backward (high → low). Set with `STD`.

You set DF *before* a string operation to choose direction. It is not affected by arithmetic.

### 3.2 IF — Interrupt Flag

Controls whether the CPU listens to maskable hardware interrupts.

- `IF = 1`: hardware interrupts are serviced. Set with `STI`.
- `IF = 0`: maskable interrupts are ignored (masked). Set with `CLI`.

Used in critical sections where an interrupt would corrupt things.

### 3.3 TF — Trap Flag

- `TF = 1`: the CPU single-steps — it generates a debug interrupt (int 1) after **every** instruction. This is how debuggers step through code.
- `TF = 0`: normal execution.

There's no direct `STF`/`CLF`; you change TF by manipulating the flag image on the stack (e.g. via `PUSHF`/`POPF`).

---

## 4. How each instruction modifies the flags

This is where bugs hide. Not every instruction touches every flag, and some clear flags to zero regardless of the data. Legend: **M** = modified to reflect the result, **0** = forced to 0, **?** = left undefined (do not rely on it), **—** = not affected (keeps its old value).

| Instruction(s) | CF | OF | SF | ZF | PF | AF | Notes |
|---|---|---|---|---|---|---|---|
| `ADD` `SUB` `ADC` `SBB` `CMP` | M | M | M | M | M | M | the full set — your main signal source |
| `NEG` | M | M | M | M | M | M | CF=0 only if operand was 0; OF=1 if operand was the min value (80h / 8000h) |
| `INC` `DEC` | **—** | M | M | M | M | M | **CF is deliberately left alone** (see below) |
| `AND` `OR` `XOR` `TEST` | **0** | **0** | M | M | M | ? | logic ops force CF=OF=0 |
| `NOT` | — | — | — | — | — | — | affects no flags |
| `MUL` `IMUL` | M | M | ? | ? | ? | ? | CF=OF=1 if the upper half of the product is significant; SF/ZF/PF unreliable |
| `DIV` `IDIV` | ? | ? | ? | ? | ? | ? | all status flags undefined |
| `SHL/SAL` `SHR` `SAR` | M | M\* | M | M | M | ? | CF = last bit shifted out; OF only meaningful for a 1-bit shift |
| `ROL` `ROR` `RCL` `RCR` | M | M\* | — | — | — | — | rotates touch only CF (and OF for 1-bit counts) |
| `MOV` `XCHG` `LEA` `PUSH` `POP` | — | — | — | — | — | — | data movement **never** changes flags |
| `STC`/`CLC`/`CMC` | M | — | — | — | — | — | direct CF control |
| `CLD`/`STD` | — | — | — | — | — | — | set/clear DF only |
| `CLI`/`STI` | — | — | — | — | — | — | set/clear IF only |

\* OF is only well-defined when the shift/rotate count is exactly 1.

### Two consequences that catch everyone

**1. `INC`/`DEC` do not change CF — and that's a feature.** It lets you advance a loop counter or pointer with `INC` while preserving a carry you're accumulating across a multi-word addition. But it also means you **cannot** use `INC`/`DEC` to detect unsigned overflow — only `ADD`/`SUB` do that. If you need the carry, use `ADD reg, 1` instead of `INC reg`.

**2. `MOV` never touches flags.** A frequent bug: you do `CMP AX, BX`, then `MOV` something, then a conditional jump — and assume the MOV preserved the comparison. It does (MOV doesn't change flags), *but* any `ADD`/`SUB`/`AND`/etc. in between **will** clobber the flags. The rule: a conditional jump reads the flags as left by the **most recent flag-affecting instruction**, which is not always the one you think. Keep `CMP` and its `Jxx` adjacent, or be very deliberate about what runs between them.

---

## 5. Signed vs unsigned: one operation, two readings

Here is the heart of it. Consider 8-bit `ADD AL, BL` with `AL = FFh`, `BL = 01h`. The ALU adds the bits: `FFh + 01h = 00h` with a carry out. The CPU then sets:

- `CF = 1` (carry out of the top bit)
- `OF = 0` (no signed overflow)
- `ZF = 1` (result is 0)
- `SF = 0` (top bit of result is 0)

Now *you* interpret:

- **If these were unsigned:** 255 + 1 = 256, which doesn't fit in a byte. The CF=1 is your alarm: "unsigned overflow!" The stored result 0 is wrong (it wrapped).
- **If these were signed:** FFh = −1, 01h = +1, and −1 + 1 = 0, which is perfectly correct. OF=0 confirms "no signed overflow," and the stored 0 is right.

**Same bits, same operation, opposite verdicts** — and the CPU gave you both flags so you could pick. This is the enlightenment: *signedness is not a property of the data or the ALU; it's a property of how your code chooses to read the flags.*

This is also why there are **two parallel sets of conditional jumps**:

| Comparison | Unsigned jumps (read CF, ZF) | Signed jumps (read SF, OF, ZF) |
|---|---|---|
| a > b | `JA` / `JNBE` | `JG` / `JNLE` |
| a ≥ b | `JAE` / `JNB` | `JGE` / `JNL` |
| a < b | `JB` / `JNAE` | `JL` / `JNGE` |
| a ≤ b | `JBE` / `JNA` | `JLE` / `JNG` |
| a = b | `JE` / `JZ` | `JE` / `JZ` (same) |

"Above/Below" = unsigned vocabulary. "Greater/Less" = signed vocabulary. Choosing the wrong family is a classic, silent bug: comparing two bytes where one is ≥ 128, using `JA` when you meant `JG` (or vice-versa), gives the wrong branch even though the data looks fine.

### Why the signed jumps use SF and OF together

After `CMP a, b` (which computes a − b):

- **a ≥ b (signed)** is true exactly when **SF == OF**.
  - If no overflow (OF=0): SF directly gives the sign of (a−b). SF=0 → a−b ≥ 0 → a ≥ b. ✓ (SF==OF, both 0)
  - If overflow (OF=1): the sign bit is *corrupted/flipped*, so the apparent sign SF is the opposite of the true sign. SF=1 then actually means a−b was truly positive → a ≥ b. ✓ (SF==OF, both 1)
- **a < b (signed)** is true exactly when **SF ≠ OF**.

So `JL` is literally "jump if SF ≠ OF," and `JGE` is "jump if SF == OF." The OF term is what *repairs* the sign bit when overflow scrambled it — which is the whole reason signed comparison needs OF and unsigned comparison doesn't.

---

## 6. What "overflow" means computationally

Numbers in an n-bit register live on a **circle** (modular arithmetic, mod 2ⁿ). Adding walks you clockwise; if you pass the "seam," you wrap. **Overflow is crossing a seam that matters for your interpretation.** There are two different seams:

- **Unsigned seam** sits between `FFh` and `00h` (255 → 0). Crossing it = **carry**, flagged by **CF**.
- **Signed seam** sits between `7Fh` and `80h` (+127 → −128). Crossing it = **signed overflow**, flagged by **OF**.

```
 8-bit number circle (hex):

              00
        FF          01
     F0                10
   80 ── signed seam (7F|80)
   |                      |
   ... unsigned seam at FF|00 (top) ...
```

A single addition can cross neither, one, or even the situation where one applies and the other doesn't — which is exactly why CF and OF are separate flags. Detection rules restated:

- **CF (unsigned overflow):** the true unsigned result is outside `0 … 2ⁿ−1`. On add: a carry out. On subtract: a borrow (the result would be negative as unsigned).
- **OF (signed overflow):** the true signed result is outside `−2ⁿ⁻¹ … 2ⁿ⁻¹−1`. Detectable as a wrong result sign: same-sign addends producing an opposite-sign sum.

---

## 7. Worked scenarios — read the flags like the CPU intends

All 8-bit. For each: the operation, the flags the CPU sets, and what it means under each interpretation.

### Scenario A — `7Fh + 01h` (127 + 1)
- Result bits: `80h`. Flags: **CF=0, OF=1, SF=1, ZF=0.**
- **Unsigned:** 127 + 1 = 128, fits in 0–255. CF=0 → fine. Stored 128 is correct.
- **Signed:** 127 + 1 should be 128, but max is +127. Result `80h` = −128. Positive+positive gave negative → **OF=1**, signed overflow. Result is wrong for signed.
- *Lesson:* CF says "ok," OF says "broke." Only signed code should panic.

### Scenario B — `FFh + 01h` (the −1 + 1 case)
- Result bits: `00h`. Flags: **CF=1, OF=0, SF=0, ZF=1.**
- **Unsigned:** 255 + 1 = 256, doesn't fit. **CF=1**, wrapped to 0 — wrong for unsigned.
- **Signed:** −1 + 1 = 0, correct. OF=0, ZF=1 confirms the right answer.
- *Lesson:* the mirror image of A. CF panics, OF is calm.

### Scenario C — `50h + 50h` (80 + 80)
- Result bits: `A0h`. Flags: **CF=0, OF=1, SF=1, ZF=0.**
- **Unsigned:** 80 + 80 = 160, fits in a byte. CF=0, stored 160 correct.
- **Signed:** 80 + 80 = 160 but max is +127. `A0h` = −96. pos+pos=neg → **OF=1**. Wrong for signed.

### Scenario D — `03h − 05h` (3 − 5)
- Result bits: `FEh`. Flags: **CF=1, OF=0, SF=1, ZF=0.**
- **Unsigned:** 3 − 5 needs a borrow → **CF=1**; result 254 is the "wrapped" value. After `CMP 3, 5`, CF=1 → `JB` taken → "3 is below 5." ✓
- **Signed:** 3 − 5 = −2 = `FEh`, correct. OF=0, SF=1 → negative. After `CMP`, SF≠OF (1≠0) → `JL` taken → "3 is less than 5." ✓
- *Lesson:* both interpretations agree here (3 really is less than 5 either way), but they reach it through **different flags** — CF for the unsigned jump, SF/OF for the signed jump.

### Scenario E — `90h + 90h` (two "large" bytes)
- Result bits: `20h`. Flags: **CF=1, OF=1, SF=0, ZF=0.** (Both overflow flags fire.)
- **Unsigned:** 144 + 144 = 288 > 255 → **CF=1**, wrapped to 32. Wrong unsigned.
- **Signed:** −112 + −112 = −224, below −128 → **OF=1**. neg+neg=positive (`20h`=+32) → wrong signed.
- *Lesson:* a single op can trip *both* seams at once. CF and OF are genuinely independent.

### Summary table

| Operation | Result | CF | OF | SF | ZF | Unsigned verdict | Signed verdict |
|---|---|---|---|---|---|---|---|
| 7F + 01 | 80 | 0 | 1 | 1 | 0 | OK (128) | overflow (−128) |
| FF + 01 | 00 | 1 | 0 | 0 | 1 | overflow (wrap 0) | OK (0) |
| 50 + 50 | A0 | 0 | 1 | 1 | 0 | OK (160) | overflow (−96) |
| 03 − 05 | FE | 1 | 0 | 1 | 0 | borrow (3<5) | OK (−2) |
| 90 + 90 | 20 | 1 | 1 | 0 | 0 | overflow (wrap 32) | overflow (+32) |

---

## 8. Flag combinations and the insight each delivers

A quick reference for "I see these flags — so what?" (assume the flags are fresh from a relevant `ADD`/`SUB`/`CMP`):

- **ZF = 1** → result is zero / the two compared operands are **equal** (same for signed & unsigned). The universal equality signal.
- **CF = 1 after ADD** → unsigned result overflowed (too big). Carry out.
- **CF = 1 after SUB/CMP** → unsigned borrow; the destination/first operand is **below** the second (unsigned). This is what `JB`/`JBE` read.
- **CF = 0 and ZF = 0 after CMP a,b** → unsigned **a > b**. (Exactly the condition `JA` tests.)
- **OF = 1** → signed overflow; the result's sign is mathematically wrong. Trust the result only if you're working unsigned.
- **SF = 1** → result's top bit is set → **negative**, *if* you're interpreting as signed.
- **SF == OF after CMP a,b** → signed **a ≥ b**. **SF ≠ OF** → signed **a < b**.
- **SF = 1 and OF = 1 together** → you had signed overflow *and* the (corrupted) result looks negative — meaning the true signed result was actually positive but didn't fit.
- **CF = 1 and OF = 0** (add) → overflowed as unsigned but fine as signed (e.g. −1 + −1). Safe only for signed code.
- **CF = 0 and OF = 1** (add) → fine as unsigned but overflowed as signed (e.g. 127 + 1). Safe only for unsigned code.
- **CF = 1 and OF = 1** (add) → broke under *both* interpretations; the stored result is wrong no matter how you read it.

The meta-lesson: **CF is your unsigned conscience; OF is your signed conscience.** Decide which interpretation your data has, watch the matching flag, and ignore the other. ZF and SF then refine the picture (equal? negative?). The CPU never decides for you — it just lays out the full forensic report and trusts you to read the right line.

---

## 9. Practical habits that prevent flag bugs

- **Keep `CMP`/`TEST` adjacent to their conditional jump.** Anything arithmetic or logical in between rewrites the flags.
- **Match the jump family to the data.** Unsigned data → `JA/JAE/JB/JBE`. Signed data → `JG/JGE/JL/JLE`. Equality (`JE/JNE`) is shared.
- **Use `TEST reg, reg` or `OR reg, reg` then `JZ`** as the idiomatic "is this register zero?" / "is it negative?" check — both set ZF and SF from the value (and force CF=OF=0), without altering the register.
- **Remember `INC`/`DEC` don't set CF.** For multi-word arithmetic or any carry-sensitive loop, add/subtract 1 explicitly.
- **Don't trust flags after `MUL`/`DIV`** for anything except the documented CF/OF on `MUL`. SF/ZF/PF are undefined there.
- **`CMP`/`TEST` are non-destructive** — they set flags without changing operands, which is exactly why they're the standard lead-in to a branch.

---

### Recap in one breath
The ALU computes blindly. The status flags are its incident report: **CF** = unsigned overflow/borrow, **OF** = signed overflow, **ZF** = result was zero / operands equal, **SF** = result's sign bit, **PF**/**AF** = niche (parity, BCD). Signedness lives entirely in *which flag you read*, which is why there are two jump families and why `CMP` faithfully sets both CF and OF every time. Read the right flag, and the machine's intent becomes transparent.
