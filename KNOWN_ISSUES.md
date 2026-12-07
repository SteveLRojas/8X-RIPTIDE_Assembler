# 8xasm Known Issues

Status as of changelog Revision 6. Each issue lists a minimal reproducer and a suggested fix.
"Confirmed" means the reproducer was run against Revision 6. "Code reading" means the issue was
found by inspection only.

All reproducers assume the RIPTIDE-III register defines (`AUX EQU R0`, `IVL EQU R7`, ...).

## Fixed in Revision 6

- INCLUDE crashed unless it was the first line of code, or when several files were included.
- Empty segments (two consecutive `ORG`s, or `ORG` at the end of the file) hung the assembler.
- Output buffer overflow when the lowest `ORG` was not 0. The output image now always starts at
  address 0, so MIF/COE addresses and `.bin` offsets equal the CPU address. A program at
  `ORG $1000` therefore produces a file with $1000 words of `FF` padding in front of it.
- MIF/COE file name buffer overflow (names longer than about 27 characters) and wrong extension
  handling for paths containing `..`.
- Keywords, mnemonics, `` `HIGH ``/`` `LOW `` and command-line options were matched by prefix.
  Labels such as `INC`, `M`, `END` or `MACRO_LOOP` are now usable; `NOPE` is now an error instead
  of `NOP`; `-a`/`-binary` are now errors instead of `-ASM`/`-BIN`.
- Register operands are checked to be encodable: `R0`-`R17` (octal), `LIV0`-`LIV7`, `RIV0`-`RIV7`.
  `R8`, `R20`, `LIV8`, `R1X`, `R` are now errors. Whether the target CPU implements the register
  is not checked.
- Code quality: merged ALU encoders, debug-only macro messages, no NULL `%s` in debug output, code
  moved out of headers, warning-free build with `-Wall -Wextra -Wconversion`, no `-march=native`.
- Issue 1 (bare `ENDMACRO` deleted the next line of code). Macro directives are now written
  `` `MACRO `` / `` `ENDMACRO `` and are recognized in `load_file` before label handling, so a
  bare `` `ENDMACRO `` no longer takes the following line. `MACRO` and `ENDMACRO` are no longer
  reserved and can be used as labels. The old syntax without the backtick is no longer accepted
  (it ends in an "Invalid mnemonic" error). New errors: unknown directive (for example
  `` `FOO ``), `` `MACRO `` without a name, `` `ENDMACRO `` without `` `MACRO ``, and `` `MACRO ``
  inside a macro definition.
  
## Fixed in Revision 7

- Issue 1 (bare `ENDMACRO` deleted the next line of code). Macro directives are now written
  `` `MACRO `` / `` `ENDMACRO `` and are recognized in `load_file` before label handling, so a
  bare `` `ENDMACRO `` no longer takes the following line. `MACRO` and `ENDMACRO` are no longer
  reserved and can be used as labels. The old syntax without the backtick is no longer accepted
  (it ends in an "Invalid mnemonic" error). New errors: unknown directive (for example
  `` `FOO ``), `` `MACRO `` without a name, `` `ENDMACRO `` without `` `MACRO ``, and `` `MACRO ``
  inside a macro definition.
- Issue 22 (`examples/8X-RIPTIDE_test.asm` does not assemble). 8X-RIPTIDE_test.asm updated with new `` `HIGH `` and `` `LOW keywords ``.
- Issue 23 (The manual shows the old macro syntax). Updated documentation with new macro syntax.

## Open issues

Issue numbers are kept stable; fixed issues are removed from this list and noted above.

### Macros

2. **Parameters are substituted one after another** (confirmed in review). With
   `` `MACRO SWAP X,Y `` / `MOVE X,AUX` / `MOVE Y,X`, the instance `SWAP Y,R3` first rewrites `X` to `Y`
   and then rewrites every `Y` (including the new one) to `R3`. Fix: substitute all formal
   parameters in a single pass per line, or rename formals to unique placeholders first.

3. **A tab after the macro name in an instance drops all parameters** (confirmed in review). Only
   `' '` is accepted as the separator. Fix: also accept `'\t'`.

4. **Wrong parameter count is only a warning** (confirmed). `TWO R1` for `` `MACRO TWO A,B `` prints a
   warning and leaves `B` in the code, which later fails with an unrelated error. Fix: make it an
   error.

5. **Labels inside a macro body are duplicated on every expansion** (confirmed). Two expansions
   of a macro containing `LOOP NZT R1, LOOP` produce two `LOOP` labels; both branches go to the
   first one and assembly succeeds (see issue 13). Fix: support local labels, for example by
   appending an expansion counter to labels defined in the macro body.

6. **Macros using other macros only work if the inner macro is defined after the outer one**
   (confirmed). Expansion runs once per macro in definition order. Fix: expand repeatedly until
   no instance is found (with a depth limit), or expand macro bodies recursively.

7. **A macro with an empty body hangs the assembler** (confirmed, also in Revision 5). Fix:
   handle an empty copy list in the expansion loop (`current_macro_copy_line` stays at the dummy
   head).

8. **A label on a macro instance is lost if the first line of the macro body also has a label**
   (code reading). Fix: emit a separate label-only node, or allow several labels per address.

### Operands and values

9. **Length (L) and rotate fields are only parsed as decimal** (confirmed in review). `atoi`/
   `strtol(..., 10)` are used, so `$3`, `@3`, `%11` or an EQU defined as `$3` silently become 0.
   `MOVE LIV1,$3,R1` is encoded with L=0. Affects MOVE/ADD/AND/XOR (rotate and L), XMIT, NZT,
   XEC (L) and the XEC `[n]` range. Fix: parse with `label_or_immediate_value`.

10. **Immediate values and addresses are not range checked** (confirmed in review). `XMIT $1FF, R1`
    is silently truncated to `$FF`. Two-operand `XMIT imm, LIVn` with imm > 31 writes into the L
    bits: `XMIT $25, LIV1` gives `D125` (L=1, value 5). L > 7 and rotate > 7 are masked silently.
    Fix: check the value against the field width (8, 5, 3 or 13 bits) and report an error or
    warning.

11. **XEC measures the operand string before removing spaces** (code reading). The scan for `(`
    and `)` can run past the new end of the string into stale characters (still inside the
    allocation). `[0]` as a range becomes a very large number. Fix: call `strlen` after
    `remove_spaces`, and reject a range of 0.

12. **Character literals are mangled** (confirmed in review). Every line is uppercased and spaces
    are removed before parsing: `'a'` becomes `'A'`, `' '` becomes `$27` (the quote character),
    and `','` / `';'` cannot work because they are treated as operand separator and comment.
    Fix: preserve quoted text in `load_file`, `remove_spaces` and `split_operands`.

13. **Duplicate labels are only reported** (confirmed). The message is printed but assembly
    continues with exit code 0, using the first definition. Fix: exit with an error.

14. **A program without labels crashes when an undefined label is used** (confirmed, SIGFPE). The
    label map size is 0 and `get_label_value` divides by it. Example: `START ORG 0` /
    `JMP START` (see issue 17). Fix: make the label map size at least 1.

15. **Redefining an EQU breaks it** (confirmed in review). EQU is applied as text replacement to
    all following lines, so in `A EQU 5` / `A EQU 6` the second line becomes `5 EQU 6`. Fix: store
    numeric EQUs in the symbol table (also required for constant expressions).

16. **ORG has its own number parser** (code reading). It skips to the first digit or `$ @ %`,
    so `ORG FOO2` with an undefined `FOO2` silently becomes `ORG 2`. EQU names do work because
    they are substituted first. Fix: use `label_or_immediate_value` (constants only).

### Source parsing

17. **Labels can be lost silently** (confirmed):
    - A label-only line followed by another label line loses the first label
      (`FIRST` / `SECOND NOP` / `JMP FIRST` fails with "Unable to find label").
    - A label on an `ORG` line is lost.
    Fix: keep a list of pending labels, or allow several labels per address.

18. **Lines longer than 255 characters are split** (confirmed). `fgets` reads in 256-byte pieces;
    the remainder of a long comment becomes a label (for example `XXXX...`) on the next line. Fix:
    detect a missing newline and either error out or read the rest of the line.

19. **Include file names are uppercased and opened relative to the current directory** (code
    reading). This breaks on case-sensitive file systems for lowercase names and when the
    assembler is run from another directory. Fix: keep the original case of the quoted name and
    resolve it relative to the including file.

20. **Mnemonic followed directly by a comma is accepted** (confirmed). `XOR, R11, AUX` assembles
    like `XOR R11, AUX`. This form exists in `RIPTIDE-III/Software/riptide3_snake.asm` line 1231,
    so it was kept for compatibility.

### Output

21. **The `-BIN` output file is not checked** (code reading). `fopen` is not checked for NULL, and
    if `fwrite` writes nothing the loop never ends. Fix: check `fopen` and exit when `fwrite`
    returns 0.
