# 8xasm regression tests

Run from `RIPTIDE_Assembler`:

```
make test                       # build and run all tests
test/run_tests.sh               # run all tests with the current build
VALGRIND=1 test/run_tests.sh    # also fail on memory errors (and leaks for passing runs)
test/run_tests.sh -update       # rewrite the expected .mif files from the current output
```

The script exits with 0 when every test passes. Only use `-update` after checking that an output
change is intended; review the changes with `git diff` before committing.

## Programs

Complete programs, assembled with `-MIF` and compared to `golden/<name>.mif`:

- `examples/*.asm` and `examples/RIPTIDE-II_VALIDATION.ASM` (run from `8X-RIPTIDE_Assembler`, where
  the `.INC` files are)
- `macro_test.asm` and `riptide_rom_programmer.asm` in this folder
- `../RIPTIDE-III/Software/riptide3_snake.asm` and
  `../RIPTIDE-III/RIPTIDE-III_SDRAM/riptide3_snake_test.asm` (skipped if not present)

INCLUDE files are opened relative to the current directory, so each program is assembled from its
own folder. The golden files were created with the assembler before the Revision 8 macro rewrite.

## Cases

Small sources in `cases/`, assembled from that folder. Each `<name>.asm` has one of:

- `<name>.mif`: the assembly must succeed and produce exactly this output. The comments in the
  source give the expected word at each address.
- `<name>.err`: the assembly must fail with exit code 1 and print the text in the `.err` file.

To add a case, write `cases/<name>.asm`, then either write `cases/<name>.err` or run
`test/run_tests.sh -update` and check the new `cases/<name>.mif` by hand.

| Case | Checks |
|------|--------|
| `macro_bare_endmacro` | Issue 1: a bare `` `ENDMACRO `` keeps the next line; `` `ENDMACRO <name> `` also works. |
| `macro_old_syntax` | `MACRO` without the backtick is not a directive. |
| `directive_unknown` | Unknown directive error. |
| `endmacro_without_macro` | `` `ENDMACRO `` without `` `MACRO `` error. |
| `macro_without_name` | `` `MACRO `` without a name error. |
| `macro_in_macro` | `` `MACRO `` inside a macro definition error. |
| `macro_no_endmacro` | Missing `` `ENDMACRO `` error. |
| `macro_param_single_pass` | Issue 2: parameters are replaced in one pass; an actual equal to its formal works. |
| `macro_tab_separator` | Issue 3: tabs between the macro name and the parameters. |
| `macro_param_too_few`, `macro_param_too_many`, `macro_param_unexpected` | Issue 4: wrong parameter count errors. |
| `macro_param_empty` | Empty parameter error. |
| `macro_param_duplicate` | Duplicate formal parameter error. |
| `macro_local_labels` | Issue 5: body labels are local to each expansion; a label that is a parameter is global. |
| `macro_nested` | Issue 6: macros using macros defined later, with parameters passed through and local labels. |
| `macro_recursive` | Issue 6: recursion stops at the nesting limit. |
| `macro_redefined` | Redefined macro error. |
| `macro_empty_body` | Issue 7: an empty macro produces no code. |
| `macro_empty_body_label` | Label on an instance of an empty macro error. |
