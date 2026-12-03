# 8086 Array Addressing Modes — A Detailed Note

*Companion to the arrays/strings note. "Addressing mode" just means **how you tell an instruction where its operand is.** For arrays this is the whole game: an array is contiguous memory, and the addressing mode is how you point at element *i*. The 8086 has strict, slightly quirky rules about which registers you may use — this note lays out every mode, the register constraints, and the array patterns built on them.*

---

## 1. The idea, and why arrays need the memory modes

An operand can live in three places: **inside the instruction** (a constant), **in a register**, or **in memory**. Arrays live in memory, so array code is all about the **memory** addressing modes — the ways to compute an **effective address** (EA), i.e. the offset of the byte/word you want within the data segment.

The two non-memory modes, for contrast:

```asm
    MOV AX, 5          ; IMMEDIATE  - operand is the constant 5
    MOV AX, BX         ; REGISTER   - operand is in a register
```

Everything below computes an address in memory instead.

---

## 2. The 8086's addressing constraint (read this first — it explains everything)

On the 8086 you **cannot** use just any register to hold a memory address. Only **four** registers may appear inside the `[ ]` of a memory operand:

- **Base registers:** `BX` and `BP`
- **Index registers:** `SI` and `DI`

That's it. `AX`, `CX`, `DX`, and `SP` **cannot** be used to address memory. `MOV AL, [AX]` and `MOV AL, [CX]` are **illegal**.

The general effective-address formula is:

```
   EA  =  [ BX or BP ]  +  [ SI or DI ]  +  displacement
            (one base)      (one index)      (a constant)
```

You may combine **at most one base and at most one index**, plus an optional constant displacement. Consequences:

- Valid single registers: `[BX]`, `[BP]`, `[SI]`, `[DI]`.
- Valid pairs (one base + one index): `[BX+SI]`, `[BX+DI]`, `[BP+SI]`, `[BP+DI]`.
- **Invalid:** `[BX+BP]` (two bases), `[SI+DI]` (two indexes). The assembler rejects these.

## 2.1 Segment defaults (a subtle gotcha)

The base register you pick also decides the default **segment**:
- `BX`, `SI`, `DI` → default to **DS** (the data segment) — what you want for normal arrays.
- `BP` → defaults to **SS** (the stack segment), because BP is meant for stack frames.

So if you use `BP` to walk an array in your data segment, it will look in the **stack** by default and read the wrong bytes — you'd need a segment override (`MOV AL, DS:[BP]`). For data arrays, prefer `BX`/`SI`/`DI`.

---

## 3. Direct addressing — a fixed, known location

The address is a constant the assembler computes: a variable name, a name plus a constant index, or a literal offset.

```asm
.DATA
    arr DB 10, 20, 30, 40, 50    ; bytes at offsets 0,1,2,3,4
.CODE
    MOV AL, arr                  ; AL = arr[0] = 10
    MOV AL, arr[2]               ; AL = arr[2] = 30   (name + constant)
    MOV AL, arr+2                ; same thing, different syntax
    MOV AL, [0002h]              ; the byte at offset 2 in DS
```

**Array use:** reaching a *specific, compile-time-known* element. No register needed, but the index must be a constant — you can't loop with this alone.

---

## 4. Register indirect — a pointer in a register

The address sits **in** a base/index register. `[SI]` means "the memory at the offset currently in SI."

```asm
    LEA SI, arr           ; SI = offset of arr  (LEA loads the address)
    MOV AL, [SI]          ; AL = arr[0] = 10
    INC SI                ; advance the pointer by one byte
    MOV AL, [SI]          ; AL = arr[1] = 20
```

**Array use:** walking through an array by stepping the pointer (`INC SI` for bytes, `ADD SI, 2` for words). This is the fundamental traversal mode.

---

## 5. Based addressing — base register + displacement

A base register (`BX`/`BP`) plus a constant offset: `[BX + disp]`.

```asm
    LEA BX, arr
    MOV AL, [BX+2]        ; AL = arr[2] = 30
    MOV AL, [BX]          ; AL = arr[0] (displacement 0)
```

**Array use:** when `BX` holds the **start** of the array and you want a fixed offset into it (e.g. a known field, or a header byte). The displacement is a compile-time constant; the base is a runtime value.

---

## 6. Indexed addressing — index register + displacement (the array workhorse)

An index register (`SI`/`DI`) plus a displacement. When the displacement is the **array's name**, this becomes the natural "array[index]" form:

```asm
    MOV SI, 2
    MOV AL, arr[SI]       ; EA = (offset of arr) + SI = arr + 2  ->  AL = 30
```

Here **`arr` is the displacement** (the array's base offset, known at assembly time) and **`SI` is the running index** (varies at runtime). This is the idiomatic way to traverse an array in a loop:

```asm
    XOR SI, SI            ; index = 0
loop_top:
    MOV AL, arr[SI]       ; current element
    ; ... use AL ...
    INC SI                ; next element (bytes)
    CMP SI, 5
    JB  loop_top
```

**Array use:** the standard indexed traversal — the array's address is baked in as the displacement, and one register carries the index.

---

## 7. Based-indexed — base + index (two registers)

A base register **plus** an index register: `[BX + SI]`. No fixed name needed — both parts are runtime values.

```asm
    LEA BX, arr           ; BX = array base (runtime)
    MOV SI, 2             ; SI = index
    MOV AL, [BX+SI]       ; AL = arr[2] = 30
```

**Array use:** when the array's base address is **computed at runtime** (e.g. passed to a procedure, or one of several arrays chosen dynamically), or for 2D arrays where one register holds the row start and the other the column. This is the most flexible mode.

---

## 8. Based-indexed with displacement — base + index + constant

All three components: `arr[BX+SI]` or `[BX+SI+disp]`.

```asm
    LEA BX, ...           ; some computed base within the array
    MOV SI, ...           ; some index
    MOV AL, arr[BX+SI]    ; EA = arr + BX + SI
```

**Array use:** two-dimensional arrays — the array's own offset is the displacement (`arr`), `BX` carries the row offset, and `SI` the column offset (see §11).

---

## 9. The syntaxes are interchangeable

The assembler accepts several spellings for the same effective address. These all mean **offset-of-arr + SI**:

```asm
    MOV AL, arr[SI]
    MOV AL, [arr+SI]
    MOV AL, [SI+arr]
    MOV AL, arr[SI]      ; the '[]' just groups the register part
```

And `[BX+SI]` may also be written `[BX][SI]`. Pick one style and stay consistent; `arr[SI]` and `[BX+SI]` are the most common.

---

## 10. Byte vs word arrays — you must scale the index yourself

The 8086 has **no scaled-index addressing** (that `[BX+SI*2]` form is a 386+ feature). So for a **word** array, where each element is 2 bytes, you must multiply the index by 2 yourself — usually with `SHL reg, 1`:

```asm
.DATA
    warr DW 100, 200, 300, 400   ; words at offsets 0, 2, 4, 6
.CODE
    MOV SI, 3             ; want element index 3
    SHL SI, 1             ; SI = 6  (3 * 2)  <-- scale by element size
    MOV AX, warr[SI]      ; AX = warr[3] = 400
```

If you forget the `SHL`, `warr[3]` would read the *byte* at offset 3 — landing **between** two words and returning garbage. This is the single most common array-addressing bug. Rule of thumb: **the offset always steps by the element size** — 1 for byte arrays, 2 for word arrays, 4 for doubleword arrays.

Equivalently, you can step an offset register directly by the element size in a loop:

```asm
    XOR SI, SI
w_loop:
    MOV AX, warr[SI]
    ; ...
    ADD SI, 2            ; advance by one WORD
    CMP SI, 8            ; 4 elements * 2 bytes
    JB  w_loop
```

---

## 11. Two-dimensional arrays (matrices)

A 2D array is stored **row-major**: row 0's elements, then row 1's, and so on, all contiguous. For an array with `COLS` columns and element size `SZ`, element `[i][j]` sits at:

```
   offset = (i * COLS + j) * SZ     (relative to the array's start)
```

The based-indexed-with-displacement mode maps onto this cleanly: put the **row offset** (`i*COLS*SZ`) in `BX`, the **column offset** (`j*SZ`) in `SI`, and use the array name as the displacement.

```asm
.DATA
    ; a 2x3 byte matrix, row-major:  row0 = 1,2,3   row1 = 4,5,6
    mat DB 1, 2, 3,  4, 5, 6
    ; element [i][j] is at offset i*3 + j
.CODE
    ; read mat[1][2]  (should be 6)
    MOV AL, 1            ; i = 1
    MOV BL, 3            ; COLS = 3
    MUL BL              ; AX = i*COLS = 3   (row base, since SZ = 1 byte)
    MOV BX, AX          ; BX = row offset = 3
    MOV SI, 2           ; j = 2  (column offset, SZ = 1)
    MOV AL, mat[BX+SI]  ; EA = mat + 3 + 2 = mat[5]  ->  AL = 6
```

For a **word** matrix, everything scales by 2: multiply both the row offset and the column offset by the element size (e.g. `SHL SI, 1` for the column, and include the ×2 when computing the row base).

---

## 12. Summary table

| Mode | Example | Effective address | Best for |
|---|---|---|---|
| Immediate | `MOV AX, 5` | — (constant) | counts, literals |
| Register | `MOV AX, BX` | — (register) | working values |
| Direct | `MOV AL, arr[3]` | offset(arr) + 3 | a fixed, known element |
| Register indirect | `MOV AL, [SI]` | contents of SI | pointer-style walk |
| Based | `MOV AL, [BX+2]` | BX + 2 | fixed offset from a runtime base |
| Indexed | `MOV AL, arr[SI]` | offset(arr) + SI | standard indexed traversal |
| Based-indexed | `MOV AL, [BX+SI]` | BX + SI | runtime base; 2D arrays |
| Based-indexed + disp | `MOV AL, arr[BX+SI]` | offset(arr) + BX + SI | matrix element access |

Remember the legal building blocks: base ∈ {BX, BP}, index ∈ {SI, DI}, at most one of each, plus an optional constant.

---

## 13. Caveats checklist

- **Only `BX`, `BP`, `SI`, `DI`** may address memory. `[AX]`, `[CX]`, `[DX]`, `[SP]` are **illegal**.
- **At most one base and one index:** `[BX+SI]` is fine; `[BX+BP]` and `[SI+DI]` are not.
- **`BP` defaults to the stack segment (SS).** For data arrays use `BX`/`SI`/`DI`, or add a segment override (`DS:[BP]`).
- **Scale the index by the element size.** Word arrays need `SHL idx, 1` (or step the offset by 2); forgetting this reads between elements — the #1 array bug. The 8086 has **no** built-in `*2`/`*4` scaling.
- **Little-endian words:** `warr DW 1234h` stores `34h` then `12h`; `MOV AX, warr` reassembles `1234h` correctly, but byte-by-byte reads see them reversed.
- **Size ambiguity needs `PTR`.** When neither operand fixes the size, tell the assembler: `MOV BYTE PTR [BX], 5` or `MOV WORD PTR [BX], 5`. Otherwise `MOV [BX], 5` is ambiguous and errors.
- **`LEA reg, arr`** loads the *address* of `arr` into a register (same as `MOV reg, OFFSET arr`); `MOV reg, arr` would load its *contents*. Use `LEA`/`OFFSET` to set up base/index registers.
- **2D arrays are row-major:** `[i][j]` → `(i*COLS + j) * elementSize`. Build the row offset in a base register and the column offset in an index register.

---

### The through-line
An addressing mode is just a recipe for an effective address, and on the 8086 that recipe is fixed: **one of {BX, BP} + one of {SI, DI} + a constant**, with at most one base and one index, and only those four registers allowed. Arrays map straight onto it — `arr[SI]` puts the array's offset in the displacement and the running index in `SI`; `[BX+SI]` splits base and index across two registers for runtime bases and matrices. The one rule you must never forget is that the index steps by the **element size** (scale by 2 for word arrays), because the 8086 won't scale it for you.
