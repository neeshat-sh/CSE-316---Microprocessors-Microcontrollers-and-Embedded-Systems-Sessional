# CSE 316 — 8086 Assembly Practice Problems (30 Problems)

Style notes matching your exam set:
- No procedures/macros — everything inline in `main`.
- Mix of hard-coded data and user input (`ah=1` for char input, `ah=2` for char output, `ah=4Ch` to exit).
- Values are kept small (single or double digit) so digit-splitting via `div 10` stays simple.
- Categories: **Patterns**, **Arrays**, **Strings**, **Arithmetic/Logic**, **Stack**.

---

## Section 1 — Pattern Printing (Loops & Branching)

**1. Right Triangle of Stars**
Take input `n` (0<n<10). Print a right triangle of `*`.
For n=4:
```
*
**
***
****
```

**2. Inverted Number Triangle**
Take input `n`. Print numbers 1..row on each row, decreasing rows.
For n=4:
```
1234
123
12
1
```

**3. Diamond of `#`**
Take input `n` (odd, 0<n<10). Print a diamond pattern of width n using `#` and spaces.

**4. Number Pyramid with Repeats**
For n=4:
```
1
1 2
1 2 3
1 2 3 4
```

**5. Alternating 0/1 Checkerboard Row**
Take input `n`. Print a row of alternating `0` and `1`, n characters long, starting with `1`.

**6. Hollow Square**
Take input `n`. Print an n×n square of `*` that is hollow inside (border only).

**7. Floyd's Triangle Mod Pattern**
For n=5, print row `i` containing `i` copies of the digit `(i mod 10)`.

---

## Section 2 — Arrays

**8. Find Maximum and Minimum**
Hard-code an array of 10 elements (0–99). Find and print both the maximum and minimum values.

**9. Sum and Average**
Take array size and elements as input (single digit values). Print the sum and the average (integer division) of the elements.

**10. Count Even and Odd Numbers**
Hard-code an array of 10 elements. Print how many are even and how many are odd.

**11. Linear Search**
Take an array and a search key as input. Print the **index** (1-based) of the first occurrence, or `-1` if not found.

**12. Bubble Sort (Ascending)**
Hard-code an array of 8 elements (0–99, may include double digits). Sort it in ascending order using bubble sort and print the sorted array.

**13. Bubble Sort (Descending)**
Same as above, but sort descending.

**14. Remove Duplicates (In-Place)**
Hard-code an array of 10 elements (values 0–9, duplicates allowed). Print only the distinct values, in the order they first appear.

**15. Left Rotate Array by 1**
Hard-code an array of 8 elements. Rotate it left by one position **in place** (no extra array) and print the result.
Example: `1 2 3 4 5` → `2 3 4 5 1`

**16. Right Rotate Array by K**
Hard-code an array of 8 elements and a value `k` (0<k<8). Rotate the array right by `k` positions and print the result.

**17. Merge Two Sorted Arrays**
Hard-code two sorted arrays of size 5 each. Merge them into a single sorted sequence of 10 elements and print it (you may use one extra output array here, since this is a merge, not a reversal).

**18. Second Highest Element (Variant: Second Lowest)**
Hard-code an array of 10 distinct elements (0<e<16). Find and print the **second lowest** element.

**19. Frequency Count of All Elements**
Take an array of single-digit values as input. For each distinct value present, print the value and how many times it occurs.

**20. Check if Array is Sorted**
Hard-code an array. Print `"YES"` if it is sorted in non-decreasing order, otherwise print `"NO"`.

**21. Insert an Element at Given Position**
Hard-code an array of size 9 with one empty slot at the end. Take a position and a value as input; shift elements right and insert the value at that position. Print the resulting array.

---

## Section 3 — Strings

**22. String Length**
Hard-code a null-terminated string (or use `$`-terminated, your choice — state your terminator). Compute and print its length.

**23. Reverse a String In-Place**
Hard-code a string of up to 10 characters. Reverse it without using an extra buffer, then print it.

**24. Check Palindrome**
Take a string as input. Print `"PALINDROME"` if it reads the same forwards and backwards, else `"NOT PALINDROME"`.

**25. Convert Lowercase to Uppercase**
Take a string as input (letters only). Convert every lowercase letter to uppercase in place and print the result.

**26. Count Vowels and Consonants**
Take a string as input. Count and print the number of vowels and the number of consonants.

**27. Count Occurrences of a Character**
Take a string and a character as input. Print how many times that character appears in the string.

---

## Section 4 — Arithmetic & Logic

**28. Factorial of a Single-Digit Number**
Take a single-digit `n` as input (0≤n≤7, so the result fits in one byte/word). Compute and print `n!`.

**29. GCD of Two Numbers**
Take two single-digit numbers as input. Compute their GCD using the subtraction/division method and print it.

**30. Bit Counting (Set Bits)**
Take a single-digit number as input. Count and print how many bits are set to `1` in its binary representation (use `AND`/shift logic).

---

## Bonus — Stack-Based Problem (since Stack is in syllabus)

**31. Balanced Parentheses Check**
Take a string of `(` and `)` characters as input (length ≤ 10). Using the 8086 hardware stack (`push`/`pop`), determine whether the parentheses are balanced. Print `"BALANCED"` or `"NOT BALANCED"`.

**32. Reverse a String Using the Stack**
Hard-code a string of up to 10 characters. Push every character onto the stack, then pop them back into the same buffer to reverse it, and print the result.

---

### Tips for practicing under exam conditions
- Time yourself: ~40 minutes per problem, matching your exam format.
- Since procedures aren't allowed, keep everything in one flat flow with labels — watch your register reuse carefully (this is exactly where the `DX` and `AH/AL` bugs from your reversal program came from).
- For digit-splitting/printing (values 0–99), always remember: after `div bx` with `bx=10`, **AX = quotient, DX = remainder** — and clear `DX` before *every* division since `int 21h` calls clobber it.
- For string I/O, decide up front whether you're using `$`-terminated buffered input (`ah=0Ah`) or single-char input (`ah=1`) in a loop — mixing them up is a common source of bugs.
