# 8086 Input/Output & Interrupts — A Holistic Note

*Companion to the earlier notes. On the 8086 almost all I/O is done **through interrupts**, so this note explains the interrupt mechanism first (how it works, and the many types), then builds practical input/output on top of it — reading keys, printing strings, reading and displaying whole numbers — and finally the low-level port I/O underneath.*

---

# PART A — INTERRUPTS: THE MECHANISM

## 1. What an interrupt is

An interrupt is a controlled way to **stop whatever the CPU is doing, run a special routine (a "handler" or "interrupt service routine"), then resume exactly where it left off.** Think of it as a hardware-assisted procedure call that can be triggered by software (`INT n`), by an external device (a keypress), or by the CPU itself (a divide error).

Every interrupt has a **type number** from 0 to 255. That number is an index into a table that tells the CPU which handler to run.

## 2. The Interrupt Vector Table (IVT)

At the very bottom of memory — physical address 0, i.e. `0000:0000` — sits the **Interrupt Vector Table**: 256 entries, one per interrupt type. Each entry is **4 bytes**: a 2-byte offset (IP) followed by a 2-byte segment (CS), pointing at that type's handler. So the whole table is 256 × 4 = **1024 bytes** (`0000:0000` to `0000:03FF`).

To find the handler for type *n*, the CPU looks at address **n × 4**:
- word at `[n×4]` → the handler's **IP** (offset)
- word at `[n×4 + 2]` → the handler's **CS** (segment)

Example: `INT 21h` → 21h × 4 = 84h, so the CPU reads the DOS handler's IP from `0000:0084` and CS from `0000:0086`.

## 3. What happens, step by step, when an interrupt fires

Whether triggered by software, hardware, or an exception, the CPU does the same automatic sequence (this is essentially a "far call plus flags save"):

1. **Push FLAGS** onto the stack.
2. **Clear IF and TF** (disable further maskable interrupts and single-stepping while the handler runs).
3. **Push CS**, then **push IP** (the return address — where to resume).
4. **Load CS:IP** from the vector table entry for that type, transferring control to the handler.

The handler runs, then ends with **`IRET`** (interrupt return), which reverses the save:

1. **Pop IP**
2. **Pop CS**
3. **Pop FLAGS** (restoring IF, TF, and everything else)

```
   stack right after an interrupt fires:
   ┌──────────────┐
   │  FLAGS        │   (pushed 1st)
   │  CS           │
   │  IP           │  <- SP   (IRET pops IP, CS, FLAGS in this order)
   └──────────────┘
```

**Key difference from a normal procedure:** a handler returns with `IRET`, not `RET`, because it must also restore FLAGS. Using the wrong one leaves the stack misaligned and the flags wrong.

## 4. The three kinds of interrupt

**a) Software interrupts — you invoke them with `INT n`.** These are deliberate calls to system services. You set up registers, execute `INT n`, and the handler does the work. This is how you reach DOS and BIOS: `INT 21h` (DOS services), `INT 10h` (BIOS video), `INT 16h` (BIOS keyboard). This is the category you'll use constantly for I/O.

**b) Hardware interrupts — raised by external devices.** A device signals the CPU that it needs attention. Two sub-kinds:
- **Maskable** — arrive on the INTR line via the 8259 **PIC** (Programmable Interrupt Controller). They can be **disabled** by clearing the interrupt flag (`CLI`) and re-enabled with `STI`. Examples on the PC: the system timer (`INT 08h`) and the keyboard (`INT 09h`). The PIC maps hardware request lines IRQ0–IRQ7 to interrupt types `08h`–`0Fh`.
- **Non-maskable (NMI)** — arrive on the NMI line and are **type 2**. They **cannot** be masked by IF; they're reserved for critical conditions (e.g. a memory parity error).

**c) Internal interrupts / exceptions — the CPU raises these itself** when an instruction hits a special condition:
- `INT 0` — **Divide error** (a `DIV`/`IDIV` overflow or divide by zero — see the MUL/DIV note).
- `INT 1` — **Single step** (fires after every instruction while TF = 1; used by debuggers).
- `INT 2` — **NMI**.
- `INT 3` — **Breakpoint** (a special one-byte `INT`, opcode CCh, used by debuggers).
- `INT 4` — **Overflow** (raised by the `INTO` instruction when OF = 1).

## 5. Predefined and reserved types

Types **0–4** are predefined by the CPU (the exceptions above). The rest are assigned by the BIOS, DOS, and applications. A rough map of the standard PC layout:

| Type range | Used for |
|---|---|
| `00h`–`04h` | CPU-defined exceptions (divide error, single step, NMI, breakpoint, overflow) |
| `05h` | BIOS print-screen |
| `08h`–`0Fh` | Hardware IRQ0–IRQ7 (via the master PIC): timer, keyboard, etc. |
| `10h`–`1Fh` | BIOS service routines (video `10h`, disk `13h`, keyboard `16h`, printer `17h`, clock `1Ah`, …) |
| `20h`–`2Fh` | DOS service routines (`21h` is the main DOS function dispatcher) |
| `60h`–`67h`, others | Free for user/application use |

## 6. Masking and priority

- **IF (Interrupt Flag):** `STI` sets IF = 1 (CPU listens to maskable hardware interrupts); `CLI` clears IF = 0 (ignores them). Use `CLI`/`STI` around a short critical section that must not be interrupted. NMI and software `INT` are **not** affected by IF.
- **TF (Trap Flag):** when 1, `INT 1` fires after each instruction (single-step debugging).
- **Priority:** NMI outranks maskable INTR; among the IRQs, lower numbers have higher priority (IRQ0 highest). The PIC arbitrates.

---

# PART B — INPUT/OUTPUT HANDLING

## 7. Two roads to I/O

1. **Through software interrupts (the normal way).** You ask DOS or the BIOS to do the work via `INT 21h`, `INT 10h`, `INT 16h`, etc. High-level, convenient, and what EMU8086 emulates. **Use this for essentially all beginner I/O.**
2. **Directly through I/O ports (`IN`/`OUT`).** The raw hardware level beneath the interrupts — you talk to device registers yourself. Rarely needed by hand; covered briefly in §14.

## 8. DOS services via `INT 21h`

The pattern is always the same: **put the function number in `AH`**, set any other required registers, then `INT 21h`. The essential functions:

| AH | Function | Input | Output / effect |
|----|----------|-------|-----------------|
| `01h` | Read char **with echo** | — | AL = ASCII (waits for a key) |
| `02h` | Display char | DL = char | prints DL |
| `06h` | Direct console I/O | DL = char to write, or `FFh` to read | write, or AL = char / ZF=1 if none |
| `07h` | Read char, **no echo**, no Ctrl-C check | — | AL = ASCII |
| `08h` | Read char, **no echo**, with Ctrl-C check | — | AL = ASCII |
| `09h` | Display `$`-terminated string | DX = offset of string | prints until `$` |
| `0Ah` | Buffered string input | DX = offset of input buffer | fills the buffer (§11) |
| `0Bh` | Check keyboard status | — | AL = FFh if a key is waiting, else 0 |
| `4Ch` | Terminate program | AL = exit code | returns to DOS |

## 9. Character input and output

**Read one character (echoed):**
```asm
    MOV AH, 1
    INT 21h            ; AL now holds the typed character's ASCII code
```

**Read one character silently (no echo):**
```asm
    MOV AH, 8
    INT 21h            ; AL = character, nothing shown on screen
```

**Display one character:**
```asm
    MOV DL, 'A'
    MOV AH, 2
    INT 21h            ; prints A
```

⚠️ **Caveat:** after `AH=1`/`AH=8` reads a character, `AL` holds it but `AH` is left as 1/8. If you want to treat the character as a number in `AX`, clear `AH` first (`XOR AH, AH`).

## 10. Displaying a string

Function 9 prints bytes until it hits a `$`:
```asm
.DATA
    msg DB 'Hello, world!$'
.CODE
    LEA DX, msg
    MOV AH, 9
    INT 21h
```
⚠️ Forgetting the `$` makes it print your string **and keep going** through memory until it randomly finds a `$` byte — a classic garbage-output bug.

**Newlines.** The Enter key and a screen newline aren't the same. A proper newline is **two** control codes: **CR (`0Dh`)** to return to column 0 and **LF (`0Ah`)** to move down a line. Reading Enter via `AH=1` gives you only CR. To print a newline:
```asm
    MOV AH, 2
    MOV DL, 0Dh        ; carriage return
    INT 21h
    MOV DL, 0Ah        ; line feed
    INT 21h
```
Or bundle it into a string: `newline DB 0Dh, 0Ah, '$'` and print with function 9.

## 11. Buffered string input (`AH = 0Ah`) and its buffer layout

Function `0Ah` reads a whole line into a buffer you supply. The buffer has a **strict three-part layout** you must set up exactly:

```asm
.DATA
    inbuf:
        maxlen  DB 20            ; byte 0: YOU set the max chars to accept
        actlen  DB 0             ; byte 1: DOS writes the actual count here
        chars   DB 20 DUP(0)     ; byte 2+: DOS stores the typed chars here
.CODE
    LEA DX, inbuf                ; point DX at byte 0 (maxlen)
    MOV AH, 0Ah
    INT 21h
    ; after this: actlen = number of chars typed (excludes Enter),
    ; chars = the text, with a CR (0Dh) placed just past the last char
```
- **Byte 0** (max length) is an input *you* provide — the largest number of characters DOS will accept (make `chars` at least this big).
- **Byte 1** (actual length) is an output DOS fills in — how many were typed.
- **Byte 2 onward** holds the characters; DOS appends a CR (`0Dh`) after them.

⚠️ Getting the sizes inconsistent (e.g. `maxlen` bigger than the `chars` area) lets DOS write past your buffer and corrupt memory.

## 12. Reading a whole number (ASCII digits → binary value)

The keyboard gives you **characters**, so `"123"` arrives as three bytes `'1' '2' '3'`. To get the value 123 you process digits left to right: `result = result*10 + (char − '0')`.

```asm
; read an unsigned decimal number into BX (stops at Enter)
    XOR BX, BX               ; running result = 0
next_digit:
    MOV AH, 1
    INT 21h                  ; AL = digit char, AH = 1
    CMP AL, 0Dh              ; Enter?
    JE  num_done
    SUB AL, '0'              ; ASCII -> digit value (0..9)
    MOV CL, AL               ; stash the digit
    MOV AX, BX               ; AX = old result
    MOV DX, 10
    MUL DX                   ; DX:AX = result * 10  (assume it fits in AX)
    MOV BX, AX
    MOV AL, CL               ; recover the digit
    XOR AH, AH               ; AX = digit (zero-extended)
    ADD BX, AX               ; result = result*10 + digit
    JMP next_digit
num_done:
    ; BX = the number
```
Caveat: this assumes the value fits in 16 bits; large inputs overflow `AX` in the `MUL`. Also remember to clear the high half before/around `MUL`/`DIV` as in the MUL/DIV note.

## 13. Displaying a whole number (binary value → ASCII digits)

This is the mirror problem, and it's a nice showcase that ties together `DIV`, the stack, `LOOP`, and character output. Repeatedly divide by 10: each **remainder** is the next digit — but they come out **least-significant first**, so you push them on the stack and pop them back to print in the right order.

```asm
; print the unsigned number in AX as decimal
print_num PROC
    MOV CX, 0                ; count of digits pushed
    MOV BX, 10
extract:
    XOR DX, DX               ; clear high word before DIV
    DIV BX                   ; AX = AX/10, DX = remainder (a digit 0..9)
    PUSH DX                  ; save the digit
    INC CX
    CMP AX, 0
    JNE extract              ; keep going until the quotient is 0
emit:
    POP DX                   ; digits come back most-significant first
    ADD DL, '0'              ; digit value -> ASCII character
    MOV AH, 2
    INT 21h
    LOOP emit
    RET
print_num ENDP
```
This correctly prints `0` too (one pass produces a single `0` digit). It combines: unsigned `DIV` (dividend in `DX:AX`, so `DX` must be cleared each time), stack-based reversal, `LOOP` with `CX` as the digit count, and `INT 21h` output.

## 14. BIOS services (a level below DOS)

DOS I/O ultimately leans on the BIOS. You can call the BIOS directly for finer control, especially over the screen and keyboard. Same idea: function number in `AH`, then `INT`.

**`INT 10h` — video services:**
- `AH=00h` set video mode (`AL` = mode).
- `AH=02h` set cursor position (`BH`=page, `DH`=row, `DL`=column).
- `AH=06h`/`07h` scroll a window up/down.
- `AH=09h` write a character with a color attribute at the cursor (`AL`=char, `BL`=attribute, `CX`=repeat count).
- `AH=0Eh` **teletype output** — write the char in `AL` and advance the cursor, handling CR/LF/backspace. Handy for simple printing without DOS:
  ```asm
      MOV AL, '*'
      MOV AH, 0Eh
      INT 10h            ; prints * via BIOS
  ```

**`INT 16h` — keyboard services:**
- `AH=00h` read a key, **waiting** — returns `AL` = ASCII, `AH` = scan code.
- `AH=01h` check for a keystroke **without waiting** — `ZF=1` if none; if a key is ready, `ZF=0` and `AX` holds it (without removing it from the buffer).
- `AH=02h` get the shift-key status.

The BIOS also provides `INT 17h` (printer), `INT 1Ah` (time of day), `INT 13h` (disk), `INT 11h` (equipment list), `INT 12h` (memory size).

## 15. Direct port I/O with `IN` and `OUT`

Beneath the interrupts, devices are reached through a **separate 64K I/O address space** (ports), accessed only with `IN` and `OUT` — **not** `MOV`.

- **Read a port:** `IN AL, port` (8-bit port number as an immediate) or `IN AL, DX` (put the port number in `DX`, required for port numbers above 255). `IN AX, DX` reads a word.
- **Write a port:** `OUT port, AL` / `OUT DX, AL` (and `OUT DX, AX` for a word).

```asm
    MOV DX, 3F8h           ; COM1 data port
    IN  AL, DX             ; read a byte from the port

    MOV DX, 378h           ; LPT1 data port
    MOV AL, 41h
    OUT DX, AL             ; write a byte to the port
```
Typical PC ports: `20h/21h` (PIC), `40h`–`43h` (timer), `60h` (keyboard data), `3F8h` (COM1), `378h` (LPT1). You rarely touch these by hand — DOS and BIOS wrap them — but this is the actual hardware layer the interrupt handlers use.

## 16. Writing your own interrupt handler (the idea)

You can install a custom handler by writing the routine's `CS:IP` into its IVT slot (`n×4`). Two rules that differ from ordinary procedures:
- **End with `IRET`, not `RET`** (must restore FLAGS).
- **Preserve every register** you touch (push at entry, pop at exit) — the interrupted program expects them unchanged.
- For a **hardware** interrupt handler, you must also signal end-of-interrupt (EOI) to the PIC (`MOV AL, 20h` / `OUT 20h, AL`) so it will deliver the next one. (This is advanced; EMU8086 lets you experiment with it.)

---

## 17. Caveats checklist

- **Function number goes in `AH`** for every DOS/BIOS `INT` call; set the other required registers before the `INT`.
- After `AH=1`/`AH=8`, the character is in `AL` but `AH` is not zero — **clear `AH`** before using `AX` as a value.
- **`$`-terminate** strings for `AH=9`, or it prints past the end.
- A **newline is CR + LF** (`0Dh`, `0Ah`); Enter read via `AH=1` is only CR.
- **Buffered input (`AH=0Ah`)** needs the exact 3-part buffer (max, actual, chars) and enough room, or DOS overruns it.
- Converting characters and values: **subtract `'0'`** to read a digit, **add `'0'`** to print one.
- **Number input/output** relies on `MUL`/`DIV`: clear `DX` before an unsigned `DIV`, and watch for 16-bit overflow.
- **`INT` is a software interrupt call; `IRET` (not `RET`) returns from a handler** — they save/restore FLAGS too.
- **Port I/O uses `IN`/`OUT`, never `MOV`**; port numbers above 255 must go through `DX`.
- Use **`CLI`/`STI`** only briefly — leaving interrupts disabled hangs the keyboard/timer.
- EMU8086 emulates DOS (`INT 21h`) and BIOS (`INT 10h`,`16h`, …), so these all work inside the emulator as they would under DOS.

---

### The through-line
An interrupt is a CPU-managed detour: a type number (0–255) indexes the vector table at address 0, and the CPU saves FLAGS/CS/IP, runs the handler, and resumes on `IRET`. The types fall into three families — software (`INT n`, your gateway to system services), hardware (device-driven, maskable via IF or non-maskable), and CPU exceptions (divide error, overflow, etc.). Practical I/O is just software interrupts with a function number in `AH`: `INT 21h` for DOS keyboard/screen work, `INT 10h`/`INT 16h` for BIOS video/keyboard, all resting on the raw `IN`/`OUT` port layer beneath. Master the `AH`-plus-`INT` pattern and the ASCII↔value conversions, and you can read keys, lines, and numbers, and print characters, strings, and numbers — everything a basic program needs.
