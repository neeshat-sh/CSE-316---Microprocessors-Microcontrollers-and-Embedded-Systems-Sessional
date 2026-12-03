# 8086 Assembly Language — From Zero to Writing Code in EMU8086

*A self-contained study note based on the approach of Ytha Yu & Charles Marut, "Assembly Language Programming and Organization of the IBM PC."*

 By the end you should understand the 8086's brain (its registers and memory), and be able to read and write basic programs in EMU8086.

---

## 1. What assembly language actually is

A CPU only understands **machine code** — raw numbers. Assembly language is a human-readable layer where each instruction maps (almost) one-to-one to a machine instruction. You write `MOV AX, 5`; the **assembler** translates it into the bytes the CPU executes.

Three layers, from human to hardware:

```
High-level (C, Python)   -->  many machine instructions per line
Assembly (MOV, ADD)      -->  ~1 machine instruction per line
Machine code (bytes)     -->  what the CPU runs
```

Why learn it: you see exactly what the hardware does — registers, memory, flags. There's no hidden magic. The trade-off is that *you* manage everything manually.

A key idea throughout: **the CPU has no concept of variables, loops, or types.** It only moves numbers between registers and memory, does arithmetic, and jumps to addresses. Everything else is something *you* build out of those primitives.

---

## 2. Number systems you must be comfortable with

Assembly lives in **binary** and **hexadecimal**. You don't need to be fast, but you must read them.

- **Binary (base 2):** digits 0–1. A *bit* is one binary digit. 8 bits = 1 **byte**.
- **Hexadecimal (base 16):** digits 0–9 then A–F (A=10 … F=15). One hex digit = exactly 4 bits, so two hex digits = one byte. This is why hex is everywhere.

| Decimal | Binary   | Hex |
|--------:|----------|----:|
| 0       | 0000     | 0   |
| 9       | 1001     | 9   |
| 10      | 1010     | A   |
| 15      | 1111     | F   |
| 255     | 11111111 | FF  |

**How to write numbers in assembly source:**
- `25` or `25d` → decimal
- `19h` → hexadecimal (must start with a digit; write `0FFh` not `FFh`)
- `11001b` → binary
- `'A'` → the ASCII code of the character A (which is 41h / 65)

A 16-bit register holds values from `0000h` to `FFFFh` (0 to 65535 unsigned).

---

## 3. The 8086 architecture (the part you said you don't know)

### 3.1 Word size and memory reach

The 8086 is a **16-bit** processor: its registers are 16 bits wide, so it naturally works with 16-bit numbers (a "**word**" = 16 bits = 2 bytes). A single byte is 8 bits.

But its **address bus is 20 bits**, so it can address 2²⁰ = **1 MB** of memory (addresses `00000h`–`FFFFFh`). Here's the tension that creates *segmentation* (section 3.4): a 16-bit register can only count up to 65535 (64 KB), yet memory is 1 MB. The 8086 bridges that gap with two registers working together.

### 3.2 The registers — the CPU's internal scratchpad

Registers are tiny, ultra-fast storage *inside* the CPU. The 8086 has a small fixed set. You'll use them constantly.

**General-purpose registers (16-bit), each splittable into two 8-bit halves:**

| 16-bit | High byte | Low byte | Common role |
|--------|-----------|----------|-------------|
| AX     | AH        | AL       | **A**ccumulator — arithmetic, I/O |
| BX     | BH        | BL       | **B**ase — can hold a memory address |
| CX     | CH        | CL       | **C**ounter — used automatically by `LOOP` and shifts |
| DX     | DH        | DL       | **D**ata — I/O ports, and high half of MUL/DIV |

The split is real and useful: `AX` is one 16-bit value, but `AH` is its top 8 bits and `AL` its bottom 8 bits. Writing `AL` changes the low byte of `AX`. So if `AX = 1234h`, then `AH = 12h` and `AL = 34h`.

Only **AX, BX, CX, DX** can be split this way. The rest below cannot.

**Pointer and index registers (16-bit, not splittable):**

| Register | Name | Purpose |
|----------|------|---------|
| SP | Stack Pointer | points to the top of the stack (don't touch directly, usually) |
| BP | Base Pointer | used to reach data on the stack |
| SI | Source Index | pointer, esp. for string/array source data |
| DI | Destination Index | pointer, esp. for string/array destination data |

**Segment registers (16-bit) — these define *where in the 1 MB* you're working:**

| Register | Name | Points to the segment holding… |
|----------|------|-------------------------------|
| CS | Code Segment | your program's instructions |
| DS | Data Segment | your variables/data |
| SS | Stack Segment | the stack |
| ES | Extra Segment | a spare data segment (string ops) |

**Special-purpose:**
- **IP (Instruction Pointer):** offset of the *next* instruction to execute. You never write to it directly; jumps and calls change it.
- **FLAGS:** a register of individual status bits (see section 9).

### 3.3 A picture of it

```
        16-bit general registers           Segment registers
   ┌───────────┬───────────┐              ┌──────┐
AX │    AH     │    AL     │           CS │      │  code
   ├───────────┼───────────┤              ├──────┤
BX │    BH     │    BL     │           DS │      │  data
   ├───────────┼───────────┤              ├──────┤
CX │    CH     │    CL     │           SS │      │  stack
   ├───────────┼───────────┤              ├──────┤
DX │    DH     │    DL     │           ES │      │  extra
   └───────────┴───────────┘              └──────┘

   SP  BP  SI  DI   (16-bit pointers/indexes)
   IP               (next instruction)
   FLAGS            (status bits: ZF SF CF OF ...)
```

### 3.4 Memory and segmentation — the one concept that confuses everyone

Memory is just a long row of bytes, each with an address from 0 up to 1,048,575.

The problem: a 16-bit register can hold an address only up to 65535. So the 8086 forms a full 20-bit address from **two** 16-bit values:

```
Physical address = (Segment register × 16) + Offset
```

Multiplying by 16 in hex is just shifting one hex digit left (appending a 0). So:

```
Segment:Offset   2000h:0005h
  2000h × 16   = 20000h
  + 0005h      =     5h
  -----------------------
Physical addr  = 20005h
```

You'll see addresses written as `segment:offset`, e.g. `DS:0002`. Think of it as: the **segment register picks a 64 KB neighborhood**, the **offset picks the exact byte inside it**.

The good news for a beginner: **EMU8086 and the standard program template set the segment registers up for you.** You mostly work with offsets (variable names) and let the assembler handle segments. But you need to understand *why* the line `MOV AX, @DATA` / `MOV DS, AX` appears in every program — it's loading the data segment so `DS` points at *your* variables.

---

## 4. The structure of an EMU8086 program

Open EMU8086, choose a "new" file, and you can start from this skeleton. Memorize it — every program looks like this.

```asm
.MODEL SMALL          ; memory model: code <= 64KB, data <= 64KB
.STACK 100h           ; reserve 256 bytes for the stack

.DATA                 ; ---- data segment: declare variables here ----
    msg  DB 'Hello, world!$'

.CODE                 ; ---- code segment: your instructions ----
MAIN PROC
    MOV AX, @DATA     ; load address of data segment into AX
    MOV DS, AX        ; DS now points to your data (can't load DS directly)

    ; ---- your program goes here ----
    LEA DX, msg       ; DX = offset of msg
    MOV AH, 9         ; DOS function 9 = print string
    INT 21h           ; call DOS

    MOV AH, 4Ch       ; DOS function 4Ch = terminate program
    INT 21h           ; (or MOV AX, 4C00h / INT 21h)
MAIN ENDP
END MAIN              ; tells the assembler where execution starts
```

Line by line, the parts that matter:

- **`.MODEL SMALL`** — chooses a memory layout. `SMALL` (one code + one data segment) is fine for everything you'll write.
- **`.STACK 100h`** — sets aside stack space. `100h` = 256 bytes, plenty.
- **`.DATA`** — start of the section where you declare variables.
- **`.CODE`** — start of the section where you write instructions.
- **`MAIN PROC` / `MAIN ENDP`** — a *procedure* (like a function) named MAIN. Code lives inside it.
- **`MOV AX,@DATA` / `MOV DS,AX`** — the two-step setup that points DS at your data. You can't write `MOV DS, @DATA` directly because DS can't take an immediate value, so you bounce through AX.
- **`INT 21h`** — calls a DOS service. Which service depends on the number in AH (section 8).
- **`MOV AH,4Ch` + `INT 21h`** — exit cleanly back to DOS. Forgetting this makes the program run off into garbage.
- **`END MAIN`** — marks the program's entry point and the end of the source.

**Anatomy of one instruction line:**

```
    MOV    AX, 5        ; copy 5 into AX
    ↑      ↑   ↑        ↑
  label?  op  operands  comment (anything after ;)
 (optional)
```

Format is: `[label:]  mnemonic  destination, source  ; comment`. In `MOV dest, src` the data flows **right-to-left** (source into destination) — this trips up beginners constantly.

---

## 5. Declaring data (variables)

Variables go under `.DATA`. You pick a **size directive**:

| Directive | Size | Holds |
|-----------|------|-------|
| `DB` | 1 byte | a byte, a character, or a string |
| `DW` | 2 bytes (word) | a 16-bit number |
| `DD` | 4 bytes (doubleword) | a 32-bit number |

Examples:

```asm
.DATA
    count   DB 0                ; a byte, initial value 0
    total   DW 1000             ; a word, value 1000
    letter  DB 'A'              ; a byte = ASCII of A (41h)
    msg     DB 'Hello$'         ; a string; '$' marks the end for DOS fn 9
    list    DB 10, 20, 30, 40   ; four bytes in a row (an array)
    buffer  DB 50 DUP(0)        ; 50 bytes, all initialized to 0
    nums    DW 5 DUP(?)         ; 5 words, uninitialized (? = don't care)
```

- **`DUP(value)`** repeats a value — `50 DUP(0)` means "50 copies of 0." Great for arrays/buffers.
- **`?`** means "reserve space, don't initialize."
- A **string** is just consecutive bytes. `'Hello$'` stores H, e, l, l, o, $ — six bytes. The `$` is a sentinel that DOS print-string looks for.
- The **name** (`count`, `msg`, …) is really just a label for the *offset* of that data within the data segment. When you use the name in code, the assembler substitutes the offset.

---

## 6. Core instructions — your working vocabulary

### 6.1 Data transfer: `MOV`, `XCHG`, `LEA`

```asm
MOV AX, 5        ; AX <- 5          (immediate into register)
MOV BX, AX       ; BX <- AX         (register to register)
MOV CX, total    ; CX <- value stored in 'total'
MOV total, CX    ; store CX into 'total'
XCHG AX, BX      ; swap AX and BX
LEA DX, msg      ; DX <- the OFFSET (address) of msg, not its contents
```

**The two big MOV rules** (and the usual beginner errors):
1. **Sizes must match.** `MOV AL, BX` is illegal (8-bit vs 16-bit). `MOV AL, BL` is fine.
2. **You cannot move memory→memory directly.** `MOV total, count` (both variables) is illegal — go through a register: `MOV AX, count` then `MOV total, AX`.
3. You also can't `MOV` an immediate straight into a segment register — bounce through a general register.

**`LEA` (Load Effective Address)** loads the *address* of something, not its value. `LEA DX, msg` puts the offset of `msg` into DX. (`MOV DX, OFFSET msg` does the same thing.)

### 6.2 Arithmetic: `ADD SUB INC DEC NEG MUL DIV`

```asm
ADD AX, BX       ; AX <- AX + BX
SUB AX, 10       ; AX <- AX - 10
INC CX           ; CX <- CX + 1
DEC CX           ; CX <- CX - 1
NEG AX           ; AX <- -AX  (two's complement negate)
```

**Multiply (`MUL`) and divide (`DIV`) are special** — they use fixed registers implicitly, which surprises people:

```asm
; 8-bit multiply: AL × operand -> result in AX
MOV AL, 5
MOV BL, 4
MUL BL           ; AX = AL * BL = 20

; 16-bit multiply: AX × operand -> result in DX:AX (32-bit)
MOV AX, 300
MOV BX, 200
MUL BX           ; DX:AX = 60000

; 8-bit divide: AX ÷ operand -> AL = quotient, AH = remainder
MOV AX, 17
MOV BL, 5
DIV BL           ; AL = 3 (quotient), AH = 2 (remainder)

; 16-bit divide: DX:AX ÷ operand -> AX = quotient, DX = remainder
```

Rules to remember for `DIV`:
- 8-bit divide: dividend is in **AX**, quotient → **AL**, remainder → **AH**.
- 16-bit divide: dividend is in **DX:AX** (you must set DX, often to 0 first with `MOV DX, 0` / `XOR DX, DX`), quotient → **AX**, remainder → **DX**.

### 6.3 Logic: `AND OR XOR NOT`

These work bit-by-bit. Common uses: clearing/setting/testing specific bits.

```asm
AND AL, 0Fh      ; keep only the low 4 bits (mask)
OR  AL, 80h      ; force the top bit on
XOR AX, AX       ; fast way to set AX = 0
NOT AL           ; flip every bit
```

### 6.4 Compare: `CMP`

`CMP a, b` computes `a - b` but **throws away the result** — it only updates the flags. You use it right before a conditional jump to decide what to do.

```asm
CMP AX, BX       ; sets flags based on AX - BX
                 ; then a conditional jump reads those flags
```

---

## 7. Making decisions and loops (control flow)

The CPU runs instructions top to bottom unless a **jump** changes the IP.

### 7.1 Unconditional jump

```asm
    JMP skip
    ; (these instructions are skipped)
skip:
    ; execution continues here
```

A `label:` is just a named position in the code.

### 7.2 Conditional jumps (used after `CMP`)

After a `CMP a, b`, pick the jump that matches the relationship you want:

| Jump | Jumps when… | Notes |
|------|-------------|-------|
| `JE` / `JZ`  | a = b (zero flag set) | "jump if equal/zero" |
| `JNE`/ `JNZ` | a ≠ b | |
| `JG` / `JNLE`| a > b | **signed** numbers |
| `JGE`/ `JNL` | a ≥ b | signed |
| `JL` / `JNGE`| a < b | signed |
| `JLE`/ `JNG` | a ≤ b | signed |
| `JA` | a > b | **unsigned** ("above") |
| `JAE`| a ≥ b | unsigned |
| `JB` | a < b | unsigned ("below") |
| `JBE`| a ≤ b | unsigned |

Use the **signed** set (`JG`,`JL`,…) for numbers that can be negative; use the **unsigned** set (`JA`,`JB`,…) for things like memory sizes or ASCII codes.

**An if/else in assembly:**

```asm
    CMP AX, BX
    JLE else_part      ; if AX <= BX, go to else
    ; --- "then" block (AX > BX) ---
    MOV CX, 1
    JMP done
else_part:
    ; --- "else" block ---
    MOV CX, 2
done:
    ; continues here
```

### 7.3 Loops

**`LOOP` uses CX automatically:** it decrements CX, and jumps back while CX ≠ 0. So set CX to your iteration count first.

```asm
    MOV CX, 5          ; loop 5 times
again:
    ; --- loop body ---
    INC AX             ; (whatever work)
    LOOP again         ; CX = CX - 1; if CX != 0, jump to 'again'
```

You can also build loops by hand with `CMP` + a conditional jump, which is more flexible:

```asm
    MOV CX, 0
top:
    CMP CX, 10
    JGE bottom         ; exit when CX >= 10
    ; --- body ---
    INC CX
    JMP top
bottom:
```

---

## 8. Input and output with `INT 21h` (the practical part for EMU8086)

The 8086 itself has no "print" instruction. You ask **DOS** to do I/O by putting a function number in **AH** and calling **`INT 21h`**. These are the ones you'll use most:

| AH | Function | Inputs | Output |
|----|----------|--------|--------|
| `01h` | Read one character (with echo) | — | character's ASCII in **AL** |
| `02h` | Display one character | character in **DL** | prints DL |
| `09h` | Display a `$`-terminated string | **DX** = offset of string | prints it |
| `0Ah` | Read a buffered string | **DX** = offset of input buffer | fills buffer |
| `4Ch` | Terminate the program | (AL = exit code) | returns to DOS |

**Print a character:**
```asm
    MOV AH, 2
    MOV DL, 'A'
    INT 21h          ; prints A
```

**Print a string:**
```asm
.DATA
    msg DB 'Hi there$'
.CODE
    LEA DX, msg      ; DX = offset of msg
    MOV AH, 9
    INT 21h
```

**Read a character into AL:**
```asm
    MOV AH, 1
    INT 21h          ; waits for a key; AL now holds its ASCII code
```

### 8.1 The ASCII trick you'll need constantly

The keyboard gives you **ASCII codes**, not numbers. Pressing `7` puts `37h` (decimal 55) in AL, not 7. The digits 0–9 are ASCII 30h–39h. So:

- **Character → number:** subtract `'0'` (i.e. 30h). `SUB AL, '0'`
- **Number → character:** add `'0'`. `ADD AL, '0'`

This is essential for reading or printing actual numeric values.

---

## 9. The FLAGS register (why jumps work)

After most arithmetic/compare instructions, the CPU sets individual status bits. Conditional jumps read these. The ones that matter early:

| Flag | Name | Set when… |
|------|------|-----------|
| **ZF** | Zero | the result was 0 (e.g. the two compared values were equal) |
| **SF** | Sign | the result's top bit is 1 (negative, for signed) |
| **CF** | Carry | unsigned overflow / a borrow happened |
| **OF** | Overflow | signed overflow happened |
| **PF** | Parity | low byte has an even number of 1-bits |
| **AF** | Auxiliary carry | carry out of bit 3 (used in BCD math) |

You rarely set flags directly — you read the relationship through a conditional jump. Mental model: **`CMP` sets the flags, the next `Jxx` acts on them.**

---

## 10. Addressing modes (the ways to name an operand)

How you tell an instruction *where* its data is:

| Mode | Example | Meaning |
|------|---------|---------|
| Immediate | `MOV AX, 5` | the value is right there in the instruction |
| Register | `MOV AX, BX` | data is in a register |
| Direct | `MOV AX, total` | data is at a named memory location |
| Register indirect | `MOV AX, [BX]` | data is at the address held in BX |
| Based | `MOV AX, [BX+2]` | address = BX + a constant |
| Indexed | `MOV AX, [SI]` | address held in an index register |
| Based-indexed | `MOV AX, [BX+SI]` | address = BX + SI |

The `[ ]` mean "the contents of memory at this address." Without brackets you mean the address/value itself. Indirect modes are how you walk through arrays:

```asm
    LEA SI, list       ; SI points at the first element
    MOV AL, [SI]       ; AL = list[0]
    INC SI             ; move to next byte
    MOV AL, [SI]       ; AL = list[1]
```

---

## 11. Two complete worked programs

### 11.1 Print a message

```asm
.MODEL SMALL
.STACK 100h
.DATA
    msg DB 'Hello from 8086!$'
.CODE
MAIN PROC
    MOV AX, @DATA
    MOV DS, AX

    LEA DX, msg          ; point DX at the string
    MOV AH, 9            ; "print string" function
    INT 21h

    MOV AH, 4Ch          ; exit to DOS
    INT 21h
MAIN ENDP
END MAIN
```

### 11.2 Add two single-digit numbers typed by the user and print the digit result

This shows the ASCII trick and basic I/O. (It only works correctly when the sum is a single digit 0–9, to keep it simple.)

```asm
.MODEL SMALL
.STACK 100h
.DATA
    prompt1 DB 'Enter first digit: $'
    prompt2 DB 0Dh,0Ah,'Enter second digit: $'   ; 0Dh,0Ah = newline
    result  DB 0Dh,0Ah,'Sum = $'
.CODE
MAIN PROC
    MOV AX, @DATA
    MOV DS, AX

    ; --- first digit ---
    LEA DX, prompt1
    MOV AH, 9
    INT 21h
    MOV AH, 1            ; read a character into AL
    INT 21h
    SUB AL, '0'         ; ASCII char -> numeric value
    MOV BL, AL          ; stash it in BL

    ; --- second digit ---
    LEA DX, prompt2
    MOV AH, 9
    INT 21h
    MOV AH, 1
    INT 21h
    SUB AL, '0'         ; numeric value of second digit

    ; --- add ---
    ADD AL, BL          ; AL = first + second
    ADD AL, '0'         ; numeric value -> ASCII char to print

    MOV BL, AL          ; save the result character

    ; --- print "Sum = " then the digit ---
    LEA DX, result
    MOV AH, 9
    INT 21h
    MOV DL, BL          ; the result character
    MOV AH, 2           ; print one character
    INT 21h

    MOV AH, 4Ch
    INT 21h
MAIN ENDP
END MAIN
```

**Walk-through of the logic:** print a prompt → read a key (its ASCII lands in AL) → `SUB AL,'0'` turns `'7'` into `7` → do the math while values are numeric → `ADD AL,'0'` turns the answer back into a printable character → print it.

---

## 12. Using EMU8086 specifically

1. **Write your code**, then click **Compile**. Save the `.asm` file.
2. If it compiles, click **Run** (or **Emulate** to step through).
3. The emulator window shows **every register and flag live** — invaluable. Use **Single Step** to watch values change one instruction at a time; this is the fastest way to understand what your code really does.
4. Output from `INT 21h` appears in the emulator's screen/console window.
5. EMU8086 sets up segments for the standard template, so the `MOV AX,@DATA` / `MOV DS,AX` pair is all the segment housekeeping you normally need.
6. The built-in **examples** and the registers/flags panel are the best learning tools — run a tiny program and watch AX, the flags, and IP after each step.

---

## 13. Common beginner mistakes (check these first when stuck)

- **Forgetting the exit code** (`MOV AH,4Ch` / `INT 21h`). The program runs into garbage and crashes.
- **Skipping the DS setup.** Without `MOV AX,@DATA` / `MOV DS,AX`, your variables read as garbage.
- **Wrong MOV direction.** It's `MOV dest, src` (right → left). `MOV 5, AX` is meaningless.
- **Mismatched sizes.** `MOV AX, BL` (16-bit ← 8-bit) won't assemble. Match register sizes.
- **Memory-to-memory MOV.** Illegal; route through a register.
- **Confusing ASCII with value.** Reading `'5'` gives 35h, not 5. Use the `±'0'` trick.
- **No `$` on a string** used with function 9 — it prints forever until it randomly finds a `$` byte in memory.
- **Forgetting MUL/DIV use fixed registers.** Results land in AX (and DX); for `DIV` you must prepare AX/DX:AX (and often zero DX) first.
- **Loop counter not in CX.** `LOOP` only ever decrements CX.

---

## 14. One-page cheat sheet

```
TEMPLATE                         DATA SIZES           PRINT/READ (INT 21h)
.MODEL SMALL                     DB  1 byte           AH=2  print char in DL
.STACK 100h                      DW  2 bytes (word)   AH=9  print string (DX=ofs, '$' end)
.DATA                            DD  4 bytes          AH=1  read char -> AL
   var DB 0                      DUP repeats          AH=4Ch exit
.CODE                            ?   uninitialized
MAIN PROC
   MOV AX,@DATA                  REGISTERS            ASCII DIGIT TRICK
   MOV DS,AX                     AX BX CX DX (split   char->num: SUB AL,'0'
   ...                              into AH/AL etc.)  num->char: ADD AL,'0'
   MOV AH,4Ch                    SP BP SI DI
   INT 21h                       CS DS SS ES (segs)   FLAGS: ZF SF CF OF
MAIN ENDP                        IP  FLAGS
END MAIN

MOVE/ARITH        LOGIC        CONTROL                         MUL/DIV (implicit regs)
MOV d,s           AND          CMP a,b   (sets flags)          MUL r8 : AX = AL*r8
XCHG a,b          OR           JMP lbl                         MUL r16: DX:AX = AX*r16
LEA d,addr        XOR          JE/JNE JG/JL JA/JB (after CMP)   DIV r8 : AL=AX/r8, AH=rem
ADD/SUB d,s       NOT          LOOP lbl  (uses CX)             DIV r16: AX=DX:AX/r16, DX=rem
INC/DEC d                      label:
NEG d
```

---

### Where to go next
Once these click, the natural next steps in Yu & Marut are: the stack (`PUSH`/`POP` and `CALL`/`RET` for procedures), shift/rotate instructions (`SHL`, `SHR`, `ROL`, `ROR`), string instructions (`MOVSB`, `LODSB`, `STOSB` with `SI`/`DI`/`DF`), and multi-digit number input/output. But everything above is enough to write and understand real, working EMU8086 programs.
