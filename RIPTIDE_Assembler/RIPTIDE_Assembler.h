#ifndef RIPTIDE_ASSEMBLER_H
#define RIPTIDE_ASSEMBLER_H

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

//Represents a line of the source code after initial parsing.
typedef struct LINKED_LINE
{
	char* s_label;			//label portion of source line (if any)
	char* s_line;			//mnemonic or key word portion of source line (always present)
	unsigned long n_line;		//source line number for printing and error mesage use only
	uint8_t name_index;		//identifies the file that contains this line of source code
	unsigned int mnemonic_index;	//number that uniquely identifies a mnemonic or key word
	unsigned int mnemonic_end;	//marks end of mnemonic and start of operands
	struct LINKED_LINE* next;
} linked_line;

typedef struct LINKED_MACRO
{
	linked_line* line_head;
	char* macro_name;
	char* formal_parameters;
	unsigned long n_line;
	uint8_t name_index;
	struct LINKED_MACRO* next;
} linked_macro;

typedef struct LINKED_SOURCE
{
	char* s_label;
	char* s_operands;
	unsigned long n_line;
	uint8_t name_index;
	unsigned int mnemonic_index;
	struct LINKED_SOURCE* next;
} linked_source;

typedef struct LINKED_SOURCE_SEGMENT
{
	unsigned long offset;
	linked_source* source_head;
	struct LINKED_SOURCE_SEGMENT* next;
} linked_source_segment;

typedef struct LINKED_INSTRUCTION
{
	unsigned long address;
	uint8_t instruction_high;
	uint8_t instruction_low;
	struct LINKED_INSTRUCTION* next;
} linked_instruction;

typedef struct LINKED_BINARY_SEGMENT
{
	unsigned long start_address;
	unsigned long end_address;
	linked_instruction* instruction_head;
	struct LINKED_BINARY_SEGMENT* next;
} linked_binary_segment;

#define N_NAMES 256

extern char* name_table[N_NAMES];
extern uint8_t debug_enable;

#endif

