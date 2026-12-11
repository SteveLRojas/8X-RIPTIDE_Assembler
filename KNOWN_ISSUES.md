# 8xasm Known Issues

Status as of changelog Revision 8. Each issue lists a minimal reproducer and a suggested fix.
"Confirmed" means the reproducer was run against the revision it was reported for. "Code reading"
means the issue was found by inspection only.

Fixed issues have regression tests in `RIPTIDE_Assembler/test` (see the README there).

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

## Fixed in Revision 7

- Issue 1 (bare `ENDMACRO` deleted the next line of code). Macro directives are now written
  `` `MACRO `` / `` `ENDMACRO `` and are recognized in `load_file` before label handling, so a
  bare `` `ENDMACRO `` no longer takes the following line. `MACRO` and `ENDMACRO` are no longer
  reserved and can be used as labels. The old syntax without the backtick is no longer accepted
  (it ends in an "Invalid mnemonic" error). New errors: unknown directive (for example
  `` `FOO ``), `` `MACRO `` without a name, `` `ENDMACRO `` without `` `MACRO ``, and `` `MACRO ``
  inside a macro definition.
- Issue 22 (`examples/8X-RIPTIDE_test.asm` did not assemble) and issue 23 (the manual showed the
  old macro syntax).

## Fixed in Revision 8

Macro expansion was rewritten. All macros are collected first and looked up by name in a hash
table. Expansion is a single pass over the code, and instances inside a macro body are expanded
recursively, so the time is proportional to the size of the expanded code.

- Issue 2 (parameters substituted one after another). Formal parameters are replaced in a single
  pass per line, so replaced text is never replaced again. `SWAP Y,R3` now gives `MOVE Y,AUX` /
  `MOVE R3,Y`. An actual parameter equal to its formal (`SAME R5` for `` `MACRO SAME R5 ``) no longer
  hangs the assembler.
- Issue 3 (tab after the macro name). Spaces and tabs are accepted between the macro name and the
  parameters, in definitions and instances.
- Issue 4 (wrong parameter count was a warning). A wrong number of parameters is now an error, also
  for parameters given to a macro without parameters. Empty parameters (`TWO R1,,R2`) and duplicate
  formal parameter names are errors.
- Issue 5 (labels in a macro body duplicated). Labels defined in a macro body are local: each
  expansion renames them to `` LABEL`n ``, where n counts expansions, together with the references
  to them in the body. A label that is a formal parameter is not renamed, so a macro can still define
  a label chosen by the caller (`` `MACRO ENTRY NAME `` / `NAME NOP`).
- Issue 6 (macros using other macros). Macros can use macros defined before or after them. Nesting
  is limited to 64 levels, so a recursive macro is an error instead of a hang.
- Issue 7 (empty macro body hung the assembler). An empty macro produces no code. A label on an
  instance of an empty macro is an error, because there is no line to attach it to.
- Defining two macros with the same name is an error. Before, the first definition was used.

## Open issues

Issue numbers are kept stable; fixed issues are removed from this list and noted above.

### Macros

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

24. **`[` and `]` are not word delimiters** (code reading). EQU and macro parameter replacement
    only split words at space, tab, `,`, `(` and `)`, so `N` in `XEC TABLE(R1)[N]` is not
    replaced when `N` is an EQU or a macro parameter. Fix: add `[` and `]` to
    `is_word_delimiter`.

### Source parsing

17. **Labels can be lost silently** (confirmed):
    - A label-only line followed by another label line loses the first label
      (`FIRST` / `SECOND NOP` / `JMP FIRST` fails with "Unable to find label").
    - A label on an `ORG` line is lost.
    - A label-only line directly before a `` `MACRO `` or `` `ENDMACRO `` line is lost. A label at
      the end of a macro body (`NZT R1,DONE` / ... / `DONE` / `` `ENDMACRO ``) therefore fails with
      "Unable to find label", or with the SIGFPE of issue 14 if the program has no other labels.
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
