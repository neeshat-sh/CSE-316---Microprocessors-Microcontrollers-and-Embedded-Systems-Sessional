# 8086 Multiplication & Division — MUL, IMUL, DIV, IDIV Explained Properly

*A focused deep-dive, because these four instructions don't behave like `ADD`/`SUB` at all. Read this once slowly and they'll click.*

The reason MUL and DIV feel confusing is that, unlike every other arithmetic instruction, **they use hidden (implicit) registers.** When you write `ADD AX, BX`, both operands are right there in the instruction. But when you write `MUL BL`, you only name *one* operand — the other operand, and the destination, are fixed by the CPU and invisible in the line you wrote. Once you internalize *which* registers are hidden and *why*, everything else follows.

---

## 1. The one big idea: the accumulator is always involved

The 8086 hardwires the **accumulator** (`AL` or `AX`) into multiply and divide. You never name it; the CPU always uses it.

- **MUL/IMUL:** one factor is *always* the accumulator. You supply the other factor. The product lands back in the accumulator (extended).
- **DIV/IDIV:** the dividend is *always* in the accumulator (extended). You supply the divisor. The quotient lands in the accumulator; the remainder goes to a fixed partner register.

So `MUL BL` does **not** mean "multiply BL by something" — it means "multiply **AL** by BL." The AL is implied. This single fact resolves most of the confusion.

A second rule that follows from how multiplication and division actually work:

> **Multiplication grows the result to double width. Division consumes a double-width dividend.**

That's the whole shape of these instructions. Let's see why.

---

## 2. Why results are "double width" (the intuition)

Multiply two 8-bit numbers at their maximum: `255 × 255 = 65,025`. That doesn't fit in 8 bits (max 255) — it needs **16 bits**. In general, the product of two *n*-bit numbers can need up to **2*n* bits.** So:

- 8-bit × 8-bit → up to a **16-bit** product
- 16-bit × 16-bit → up to a **32-bit** product

The CPU therefore always reserves a double-width destination for the product, so it can never overflow.

Division is the mirror image. Division is the *inverse* of multiplication, so a dividend can be as large as any product — i.e. double width. The CPU therefore always *reads* a double-width dividend:

- a **16-bit** dividend ÷ 8-bit divisor → 8-bit quotient + 8-bit remainder
- a **32-bit** dividend ÷ 16-bit divisor → 16-bit quotient + 16-bit remainder

This asymmetry — that DIV's dividend is **twice the width** of the divisor — is the thing people miss, and it's why you sometimes have to set up a second register before dividing (section 6).

---

## 3. MUL — unsigned multiplication

`MUL source` — `source` is a register or memory location (**never an immediate**; `MUL 5` is illegal). The *size* of `source` selects one of two forms.

### 3.1 The 8-bit form: `MUL r/m8`

When `source` is 8-bit (like `BL`, or a `DB` variable):

```
AL × source  →  AX        (the full 16-bit product)
```

- One factor: **AL** (implied).
- Other factor: your 8-bit `source`.
- Product: **AX** (AH = high byte, AL = low byte).

**Example — small result:**
```asm
MOV AL, 5
MOV BL, 4
MUL BL        ; AL × BL = 5 × 4 = 20
              ; AX = 0014h  (AH = 00, AL = 14h = 20)
```

**Example — result needs the high byte:**
```asm
MOV AL, 100   ; 64h
MOV BL, 100   ; 64h
MUL BL        ; 100 × 100 = 10000 = 2710h
              ; AX = 2710h  (AH = 27h, AL = 10h)
```
Here AH is non-zero — the answer didn't fit in AL alone. That's what CF/OF will tell you (section 3.4).

### 3.2 The 16-bit form: `MUL r/m16`

When `source` is 16-bit (like `BX`, or a `DW` variable):

```
AX × source  →  DX:AX      (the full 32-bit product)
```

- One factor: **AX** (implied).
- Other factor: your 16-bit `source`.
- Product: **DX:AX** — DX holds the **high** 16 bits, AX the **low** 16 bits, together one 32-bit number.

**Example:**
```asm
MOV AX, 1000
MOV BX, 1000
MUL BX        ; 1000 × 1000 = 1,000,000 = 000F4240h
              ; DX = 000Fh (high word), AX = 4240h (low word)
```
To read the answer you combine them: `DX:AX = (DX × 65536) + AX = (15 × 65536) + 16960 = 1,000,000`. ✓

### 3.3 How the operand size picks the form

You don't choose the form with a keyword — the operand's size decides:

| You write | Form | Implied factor | Result goes to |
|---|---|---|---|
| `MUL BL` | 8-bit | AL | AX |
| `MUL BX` | 16-bit | AX | DX:AX |
| `MUL byteVar` (DB) | 8-bit | AL | AX |
| `MUL wordVar` (DW) | 16-bit | AX | DX:AX |

Mismatching this is a common bug: if you meant an 8-bit multiply but the operand is 16-bit, the CPU uses AX (not AL) as the factor and writes DX too — silently different behavior.

### 3.4 MUL and the flags — CF and OF as a "did it fit?" signal

After `MUL`, only **CF and OF** are meaningful (SF, ZF, PF, AF are **undefined** — don't test them).

The rule: **CF = OF = 1 if the high half of the product is non-zero**, otherwise **CF = OF = 0.**

- 8-bit MUL: CF=OF=0 when **AH = 0** (product fit in AL); CF=OF=1 when **AH ≠ 0**.
- 16-bit MUL: CF=OF=0 when **DX = 0** (product fit in AX); CF=OF=1 when **DX ≠ 0**.

So CF/OF answer: *"Is the upper register significant, or can I ignore it?"* This is genuinely useful — e.g. after an 8-bit multiply you can do `JC big_result` to branch only when the answer overflowed a byte.

```asm
MOV AL, 10
MOV BL, 3
MUL BL        ; AX = 30, AH = 0  →  CF = 0, OF = 0  (fits in a byte)

MOV AL, 200
MOV BL, 2
MUL BL        ; AX = 400, AH ≠ 0 →  CF = 1, OF = 1  (needed the high byte)
```

---

## 4. IMUL — signed multiplication

`IMUL` works **exactly like MUL for register usage** — same implied AL/AX, same AX or DX:AX destination — but it treats the operands as **signed** two's-complement numbers. Use `IMUL` when your data can be negative, `MUL` when it's always non-negative. Using the wrong one gives wrong answers for negative inputs.

**Example:**
```asm
MOV AL, -5    ; FBh as a signed byte
MOV BL, 4
IMUL BL       ; -5 × 4 = -20
              ; AX = FFECh  (the 16-bit signed representation of -20)
```
If you had used `MUL` here, it would treat `FBh` as 251 and compute `251 × 4 = 1004` — a completely different result.

**IMUL flags:** CF=OF=1 if the upper half is **not** just a sign-extension of the lower half (i.e. the result genuinely needs the upper register). CF=OF=0 if the upper half is only the sign bits repeated. Same "is the high half significant?" idea, adjusted for sign. SF/ZF/PF/AF undefined.

*(The original 8086 only has this single-operand IMUL. The two- and three-operand forms you may see, like `IMUL BX, CX, 4`, were added on the 80186/286 and later. For pure 8086 work, stick to the one-operand form.)*

---

## 5. DIV — unsigned division (the harder one)

`DIV source` — again `source` is a register or memory location, never an immediate. Its size selects the form. The twist: **the dividend is always double the width of the divisor, and it lives in a fixed register (pair) that you must set up correctly first.**

### 5.1 The 8-bit form: `DIV r/m8`

When `source` is 8-bit:

```
AX  ÷  source   →   AL = quotient ,  AH = remainder
```

- Dividend: **AX** (the *whole* 16-bit register — not just AL).
- Divisor: your 8-bit `source`.
- Quotient → **AL**.
- Remainder → **AH**.

**Example:**
```asm
MOV AX, 17    ; dividend = 17 (AX = 0011h, so AH = 0, AL = 11h)
MOV BL, 5
DIV BL        ; 17 ÷ 5 = 3 remainder 2
              ; AL = 3 (quotient), AH = 2 (remainder)
```

⚠️ **The dividend is the full AX.** If you only set AL and leave junk in AH, the dividend is wrong. For a genuinely 8-bit dividend, make sure AH is what you intend — usually zero it (`MOV AH, 0` or `XOR AH, AH`) or load the value straight into AX.

### 5.2 The 16-bit form: `DIV r/m16`

When `source` is 16-bit:

```
DX:AX  ÷  source   →   AX = quotient ,  DX = remainder
```

- Dividend: **DX:AX** (32-bit — DX is the high word, AX the low word).
- Divisor: your 16-bit `source`.
- Quotient → **AX**.
- Remainder → **DX**.

⚠️ **You must set up DX before dividing.** If your dividend is only 16 bits (it fits in AX), DX must be **zeroed first**, or leftover bits in DX make the dividend enormous (and usually cause a divide error).

**Example — the right way:**
```asm
MOV DX, 0     ; CRITICAL: clear the high word of the dividend
MOV AX, 1000
MOV BX, 7
DIV BX        ; 1000 ÷ 7 = 142 remainder 6
              ; AX = 142 (quotient), DX = 6 (remainder)
```

**The classic bug — forgetting to clear DX:**
```asm
; (DX happens to hold FFFFh from earlier)
MOV AX, 1000
MOV BX, 7
DIV BX        ; dividend is actually FFFF03E8h ≈ 4.29 billion
              ; quotient won't fit in AX  →  DIVIDE ERROR (crash)
```

### 5.3 Which register holds what — the easy way to remember

For both forms, the layout is symmetric if you think of it as "the accumulator pair, low word = AX":

| Form | Dividend (set this up) | Quotient | Remainder |
|---|---|---|---|
| 8-bit (`DIV r/m8`) | AX | **AL** | **AH** |
| 16-bit (`DIV r/m16`) | DX:AX | **AX** | **DX** |

Pattern: **quotient takes the accumulator's place; remainder takes the high partner's place.** (8-bit: high partner is AH. 16-bit: high partner is DX.)

---

## 6. Divide Error — the trap you must respect (INT 0)

Division has a hardware safety net. The CPU raises a **divide-error exception (type-0 interrupt, "INT 0")** — which in EMU8086 shows up as a *divide overflow* message and aborts — in two cases:

1. **Division by zero.** `DIV` with a zero divisor always traps.
2. **Quotient too big to fit the destination.** Because the dividend is double-width but the quotient is single-width, the quotient can be larger than the destination register can hold:
   - 8-bit DIV: trap if quotient > 255 (won't fit in AL).
   - 16-bit DIV: trap if quotient > 65535 (won't fit in AX).

**A subtle, common trigger:**
```asm
MOV AX, 1000
MOV BL, 2
DIV BL        ; 1000 ÷ 2 = 500, but AL can only hold 0–255
              ; quotient 500 doesn't fit  →  DIVIDE ERROR
```
The math is valid; the *result register is too small*. The fix is to use the **16-bit** form so the quotient has room:
```asm
MOV DX, 0
MOV AX, 1000
MOV BX, 2
DIV BX        ; AX = 500, DX = 0  ✓
```

This is unlike `MUL`, which can never overflow (its destination is always big enough). Division can, so you choose the form by how big the quotient might get, and you defensively check for a zero divisor before dividing if it could ever be zero.

---

## 7. IDIV — signed division, and sign-extension

`IDIV` uses the **same registers** as `DIV` (dividend in AX or DX:AX, quotient in AL/AX, remainder in AH/DX) but interprets everything as **signed**.

Two conventions to know:
- The **quotient is truncated toward zero** (e.g. −7 ÷ 2 = −3, not −4).
- The **remainder takes the sign of the dividend**.

### The critical difference from DIV: extend, don't zero

For unsigned `DIV` you **zero** the high part of the dividend. For signed `IDIV` you must **sign-extend** it — fill the high part with copies of the dividend's sign bit. Zeroing a negative dividend would turn it into a huge positive number and give a wrong (or trapping) result.

Two helper instructions do the sign extension for you:

- **`CBW`** (Convert Byte to Word): sign-extends **AL into AH**, so AX becomes the signed 16-bit version of AL. (If AL is negative, AH ← FFh; if non-negative, AH ← 00h.)
- **`CWD`** (Convert Word to Doubleword): sign-extends **AX into DX**, so DX:AX becomes the signed 32-bit version of AX. (If AX is negative, DX ← FFFFh; else DX ← 0000h.)

Neither affects the flags.

**8-bit signed division:**
```asm
MOV AL, -7    ; F9h
CBW           ; sign-extend AL into AX  →  AX = FFF9h  (still -7, now 16-bit)
MOV BL, 2
IDIV BL       ; -7 ÷ 2 = -3 remainder -1
              ; AL = -3 (FDh), AH = -1 (FFh)
```
(−7 ÷ 2 = −3.5, truncated toward zero = −3; remainder = −7 − (2 × −3) = −1, sign matches the dividend.)

**16-bit signed division:**
```asm
MOV AX, -1000
CWD           ; sign-extend AX into DX:AX  →  DX = FFFFh
MOV BX, 7
IDIV BX       ; -1000 ÷ 7 = -142 remainder -6
              ; AX = -142, DX = -6
```

### The setup rule in one line

> **Unsigned divide → ZERO the high register. Signed divide → SIGN-EXTEND it (CBW for 8-bit, CWD for 16-bit).**

Getting this backwards is one of the most common division bugs.

---

## 8. Flags after division

After `DIV` or `IDIV`, **all status flags (CF, OF, ZF, SF, PF, AF) are undefined.** Do not branch on them. The *only* signal division gives you is the divide-error interrupt (section 6) when something goes wrong. If you need to test the quotient or remainder, do it explicitly afterward (e.g. `CMP AX, 0` / `TEST AX, AX`), which sets fresh flags from the value.

---

## 9. Side-by-side summary

```
                 supply        implied      result
                 operand       operand      lands in
  ----------------------------------------------------------------
  MUL  r/m8      8-bit src     AL           AX            (CF/OF: AH≠0?)
  MUL  r/m16     16-bit src    AX           DX:AX         (CF/OF: DX≠0?)
  IMUL r/m8      8-bit src     AL           AX            signed
  IMUL r/m16     16-bit src    AX           DX:AX         signed

                 dividend      divisor      quotient   remainder
  ----------------------------------------------------------------
  DIV  r/m8      AX            8-bit src    AL         AH     (zero AH first)
  DIV  r/m16     DX:AX         16-bit src   AX         DX     (zero DX first)
  IDIV r/m8      AX (CBW)      8-bit src    AL         AH     (CBW first)
  IDIV r/m16     DX:AX (CWD)   16-bit src   AX         DX     (CWD first)
```

Key contrasts to keep straight:
- **MUL grows** the result to double width (can't overflow). **DIV shrinks** a double-width dividend (can overflow → divide error).
- **Operand size picks the form** for all four; it decides whether AL/AX is the implied register and whether DX is involved.
- **Unsigned vs signed** = MUL/DIV vs IMUL/IDIV. Match it to your data, or negatives come out wrong.
- **Before a divide:** unsigned → **zero** the high register; signed → **CBW/CWD** to sign-extend it.
- **Flags:** trustworthy only for MUL/IMUL (CF/OF = "high half significant?"). After DIV/IDIV, flags are garbage.

---

## 10. Common mistakes checklist

- **Forgetting the implied register.** `MUL BL` multiplies *AL* by BL; `DIV BL` divides *AX* by BL. The accumulator is always in play.
- **Using an immediate.** `MUL 10` / `DIV 3` won't assemble. Load the constant into a register or memory first.
- **Wrong operand size by accident.** `MUL BX` (16-bit) writes DX; `MUL BL` (8-bit) doesn't. Make sure the operand width matches the multiply/divide width you intend.
- **Not setting up the high register before DIV.** 16-bit unsigned: `MOV DX, 0` first. 8-bit unsigned: make sure AH is clean. Signed: use `CBW`/`CWD` instead of zeroing.
- **Mixing signed and unsigned.** `MUL`/`DIV` for non-negative data; `IMUL`/`IDIV` for possibly-negative data. Don't sign-extend before an unsigned `DIV`, and don't zero before a signed `IDIV`.
- **Quotient overflow.** Picking the 8-bit form when the quotient won't fit in AL → divide error. Use the wider form.
- **Dividing by a value that might be zero** without checking → guaranteed crash.
- **Reading flags after a divide.** They're undefined; test the result register explicitly instead.
- **Swapping quotient and remainder.** Quotient takes the accumulator slot (AL/AX); remainder takes the high slot (AH/DX).

---

### The mental model to walk away with
`ADD`/`SUB` are symmetric and obvious. MUL and DIV are not — they're built around a hidden accumulator and a double-width result/dividend. **MUL takes AL/AX × your operand and produces a double-width product (AX or DX:AX) that can't overflow.** **DIV takes a double-width dividend (AX or DX:AX) ÷ your operand and produces a single-width quotient (AL/AX) that *can* overflow into a divide error, plus a remainder (AH/DX).** Pick MUL/DIV vs IMUL/IDIV by sign, set up the high register correctly before dividing, and remember that division tells you nothing through the flags — only through the divide-error trap.
