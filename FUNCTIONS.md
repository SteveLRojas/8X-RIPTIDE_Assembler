# RIPTIDE Assembler – Function Reference

Brief description of every function in `RIPTIDE_Assembler/`.

## RIPTIDE_Assembler.c

### Program flow

| Function | Description |
|----------|-------------|
| `main` | Runs the whole assembler. It calls `parse_args` for the command-line options, loads the source file and merges in `INCLUDE` files. Then it applies `EQU` substitutions, collects the macros, expands macro instances in one pass over the code, and finds each line's mnemonic. It splits the code into `ORG` segments, builds the label table and encodes each instruction. Finally it checks for overlapping segments and writes the BIN/MIF/COE outputs. |
| `load_file` | Reads one source file into the linked line list. It records the file name in `name_table` and converts each line to upper case. It splits each line into an optional label and the code, and strips comments and blank lines. Lines starting with `` ` `` are macro directives (`` `MACRO ``/`` `ENDMACRO ``). The directive name, including the backtick, is stored as the label, and the code field is NULL when the directive has no operands. Unknown directives are an error. A label on a line by itself is attached to the next line that has code. |
| `include_merge` | Replaces an `INCLUDE` line in the main list with the lines just loaded from the included file. |

### Macros

Macro definitions are collected before expansion, so a macro can be used before its definition and
macros can use macros defined later in the file.

| Function | Description |
|----------|-------------|
| `split_list` | Removes spaces from a comma-separated list, splits it in place and returns the number of items and an array of pointers to them. Empty items are an error. Used for formal and actual macro parameters. |
| `find_local_labels` | Collects the labels defined in a macro body that are not formal parameters. These labels are renamed on every expansion. |
| `word_hash` | djb2 hash of the first `length` characters of a string. |
| `build_macro_map` | Puts every macro into a hash table by name. Defining a name twice is an error. |
| `find_macro` | Returns the macro whose name is the first word of a code line, or NULL. |
| `expand_macro_instance` | Appends the expansion of one macro instance to the line list. It checks that the number of parameters matches the definition. It renames local labels to ``LABEL`n`` (n counts expansions) and replaces formal parameters and local labels in one pass per line. Instances in the body are expanded recursively, at most 64 levels deep. The instance label moves to the first expanded line. |
| `substitute_words` | Replaces each whole word that appears in a replacement table in one pass, so replaced text is never replaced again. Called once to get the length and once to write the result. |
| `substitute_words_copy` | Returns a newly allocated copy of a string with `substitute_words` applied. |
| `lookup_word` | Returns the replacement for a word from a replacement table, or NULL if the word is not in it. |

### Instruction encoders

Each encoder fills `instruction_high`/`instruction_low` of one instruction and, with `-DEBUG`, prints the address, the encoding and the operands.

| Function | Description |
|----------|-------------|
| `m_alu` | Encodes MOVE, ADD, AND and XOR, which differ only in the opcode passed in. It accepts `src,dst` (with an optional `(rot)` on the source) or `src,len/rot,dst`. |
| `m_nop` | Encodes NOP as `0000`. |
| `m_xec` | Encodes XEC `target(reg[,len])[size]`. It warns if the target, or the table of `size` entries, crosses a 32-word page (IV source) or a 256-word page (register source). |
| `m_nzt` | Encodes NZT `reg,target` or `reg,len,target`. It warns if the target is outside the current 256-word page (register form) or 32-word page (IV form). |
| `m_xmit` | Encodes XMIT `imm,reg` or `imm,reg,len`. The immediate is 8 bits for a register target, or 5 bits plus the length field for an IV target. |
| `m_jmp` | Encodes JMP with a 13-bit address. It warns if the target is outside the current 8192-word page. |
| `m_call` | Encodes CALL as `A7xx` (low 8 bits of the target). |
| `m_ret` | Encodes RET as `AF00`. |

### Operand parsing

| Function | Description |
|----------|-------------|
| `regliv_machine_val` | Converts `Rn` (n = 0–17, octal), `LIVn` or `RIVn` (n = 0–7) to the 5-bit S/D field. An optional `(rot)` suffix is allowed. It exits with an error if the register number can't be encoded. |
| `label_or_immediate_value` | Returns the value of an operand. This can be a label, an octal (`@`), hex (`$`), binary (`%`), character (`'c`, `'\S`, `'\T`, `'\N`, `'\\`, `'\0`) or decimal immediate. `` `HIGH ``/`` `LOW `` prefixes select the upper or lower 8 bits of the value. |
| `split_operands` | Splits a comma-separated operand string into up to three fields and returns how many were found (4 means more than three). |
| `remove_spaces` | Removes spaces and tabs from a string in place and cuts it off at a `;`. |

### String helpers

| Function | Description |
|----------|-------------|
| `str_comp_word` | Returns 1 if `str1` begins with the word `str2`, followed by a space, a tab or the end of the string. Used for `EQU` matching. |
| `is_word_delimiter` | Returns 1 for the characters that separate words in `EQU` and macro replacement: space, tab, `,`, `(` and `)`. |
| `find_and_replace` | Replaces every whole-word occurrence of a name with new text, in the labels and code of all following lines. Used for `EQU` substitution. |
| `str_find_word` | Finds the first whole-word occurrence of `what` in `where`. Words are delimited as in `is_word_delimiter`. It returns the word's start and end positions. |
| `str_replace` | Replaces the text between two positions of a heap string with new text, and allocates a new string for the result. |
| `str_size` | Returns the length of a string including its terminating NUL. |
| `str_or_empty` | Returns the string, or `""` if it is NULL. Used for debug printing. |
| `replace_file_extension` | Returns a newly allocated copy of a file name with its extension replaced or appended. Only a dot in the file name itself counts as an extension, so dots in directory names and a leading dot are ignored. |

### Output generation

| Function | Description |
|----------|-------------|
| `get_binary_segment_end` | Returns the byte address of the last instruction in a binary segment. |
| `get_binary_size` | Returns the output image size in bytes. The image runs from address 0 to the end of the highest segment. |
| `fill_buf` | Copies every encoded instruction into the output buffer at its byte address, low byte first. |
| `word_at` | Returns the 16-bit word at a word address in the output buffer. |
| `write_mif` | Writes the image as an Intel/Altera `.mif` file (16-bit words, hex). |
| `write_coe` | Writes the image as a Xilinx `.coe` file (hex). |

### Memory cleanup

| Function | Description |
|----------|-------------|
| `free_node` | Frees a list of source lines, including their label and code strings. |
| `free_macro` | Frees the macro list, including each macro's body lines, its name/parameter buffer and its parameter and local label arrays. |
| `free_source_segment` | Frees the list of source segments and their source nodes. |
| `free_source` | Frees a list of source nodes, including their label and operand strings. |
| `free_binary_segment` | Frees the list of binary segments and their instructions. |
| `free_instruction` | Frees a list of encoded instructions. |

## argparse.c

| Function | Description |
|----------|-------------|
| `parse_args` | Parses the command-line options `-ASM`, `-BIN`, `-MIF`, `-COE` and `-DEBUG` (case-insensitive, abbreviations such as `-AS` are allowed). A bare argument is the source file. It sets `asm_index`, `bin_index`, `mif_index`, `coe_index` and `debug_enable`, and exits if no source or output file is given. |
| `str_comp_partial` | Returns 1 if one string is a prefix of the other. Used to match abbreviated options. |
| `str_equal_nocase` | Case-insensitive comparison of two whole strings. |
| `to_caps` | Converts a string to upper case in place. Text in quotes and after `;` is left unchanged. |

## label_hash.c

| Function | Description |
|----------|-------------|
| `hash` (static) | djb2 string hash. |
| `insert_label` (static) | Adds a label and its address to the hash table, chaining entries that land in the same slot. It reports labels that are declared twice. |
| `build_label_map` | Creates a table with 1.5 × the number of labels and adds every label from the source segments. Each label's address is its segment's `ORG` offset plus its position in the segment. |
| `get_label_value` | Returns a label's address. It exits with an error if the label is not defined. |
| `free_label_map` | Frees the overflow entries and the table. |

## range_sort.c

| Function | Description |
|----------|-------------|
| `range_compare` (static) | `qsort` comparison function that orders segments by start address. |
| `build_range_table` | Copies the start and end address of each binary segment into an array and sorts it by start address. |
| `print_range_table` | Prints each segment's start and end word address. |
| `check_range_table` | Prints a warning for each segment that overlaps the previous one. |
| `free_range_table` | Frees the range array. |
