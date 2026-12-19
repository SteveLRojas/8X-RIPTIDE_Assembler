/*
//                     /\         /\__
//                   // \       (  0 )_____/\            __
//                  // \ \     (vv          o|          /^v\
//                //    \ \   (vvvv  ___-----^        /^^/\vv\
//              //  /     \ \ |vvvvv/               /^^/    \v\
//             //  /       (\\/vvvv/              /^^/       \v\
//            //  /  /  \ (  /vvvv/              /^^/---(     \v\
//           //  /  /    \( /vvvv/----(O        /^^/           \v\
//          //  /  /  \  (/vvvv/               /^^/             \v|
//        //  /  /    \( vvvv/                /^^/               ||
//       //  /  /    (  vvvv/                 |^^|              //
//      //  / /    (  |vvvv|                  /^^/            //
//     //  / /   (    \vvvvv\          )-----/^^/           //
//    // / / (          \vvvvv\            /^^^/          //
//   /// /(               \vvvvv\        /^^^^/          //
//  ///(              )-----\vvvvv\    /^^^^/-----(      \\
// //(                        \vvvvv\/^^^^/               \\
///(                            \vvvv^^^/                 //
//                                \vv^/         /        //
//                                             /<______//
//                                            <<<------/
//                                             \<
//                                              \
*/
//**************************************************
//* RIPTIDE_Assembler.c             SOURCE FILE    *
//* Copyright (C) 2019 Esteban Looser-Rojas.       *
//* Contains assembler program for 8X300, 8X305,   *
//* 8X-RIPTIDE, RIPTIDE-II, and RIPTIDE-III CPUs.  *
//**************************************************

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "RIPTIDE_Assembler.h"
#include "range_sort.h"
#include "label_hash.h"
#include "argparse.h"

enum
{
	MN_MOVE, MN_ADD, MN_AND, MN_XOR, MN_XEC, MN_NZT, MN_XMIT, MN_JMP, MN_CALL, MN_RET, MN_NOP, MN_ORG, N_MNEMONICS
};
static const char* const mnemonics[N_MNEMONICS] = {"MOVE", "ADD", "AND", "XOR", "XEC", "NZT", "XMIT", "JMP", "CALL", "RET", "NOP", "ORG"};
static const char include_string[] = "INCLUDE";
static const char macro_string[] = "`MACRO";
static const char endmacro_string[] = "`ENDMACRO";
static const char equ_string[] = "EQU";
static const char high_string[] = "`HIGH";
static const char low_string[] = "`LOW";

char* name_table[N_NAMES];

#define MAX_MACRO_DEPTH 64

static linked_macro** macro_map = NULL;
static unsigned int macro_map_size = 0;
static unsigned long macro_expansion_count = 0;

static char* resolve_include_path(const char* including_file, const char* include_file);
static void load_file(const char* file_name, linked_line* head);
static void include_merge(linked_line* prev_node, linked_line* include_node, linked_line* new_head);
static void m_alu(linked_source* current_source, linked_instruction* current_instruction, uint8_t opcode);
static void m_nop(linked_instruction* current_instruction);
static void m_xec(linked_source* current_source, linked_instruction* current_instruction);
static void m_nzt(linked_source* current_source, linked_instruction* current_instruction);
static void m_xmit(linked_source* current_source, linked_instruction* current_instruction);
static void m_jmp(linked_source* current_source, linked_instruction* current_instruction);
static void m_call(linked_source* current_source, linked_instruction* current_instruction);
static void m_ret(linked_instruction* current_instruction);
static uint8_t regliv_machine_val(const char* operand, unsigned long line_num, uint8_t name_index);
static void remove_spaces(char* s);
static int split_operands(char* operands, char** first, char** second, char** third);
static unsigned long label_or_immediate_value(const char* candidate, unsigned long line_num, uint8_t name_index);
static unsigned int split_list(char* list, char*** items, unsigned long line_num, uint8_t name_index);
static void find_local_labels(linked_macro* macro);
static void build_macro_map(linked_macro* macro_head, unsigned int num_macros);
static linked_macro* find_macro(const char* s_line);
static linked_line* expand_macro_instance(const linked_macro* macro, linked_line* instance_node, linked_line* tail, unsigned int depth);
static size_t substitute_words(const char* s, char* const* from, char* const* to, unsigned int n_words, char* out);
static char* substitute_words_copy(const char* s, char* const* from, char* const* to, unsigned int n_words);
static const char* lookup_word(const char* word, size_t length, char* const* from, char* const* to, unsigned int n_words);
static int is_word_delimiter(char c);
static void free_node(linked_line* current_node);
static void free_macro(linked_macro* current_macro);
static void free_source_segment(linked_source_segment* current_source_segment);
static void free_source(linked_source* current_source);
static void free_binary_segment(linked_binary_segment* current_binary_segment);
static void free_instruction(linked_instruction* current_instruction);
static unsigned long get_binary_segment_end(linked_binary_segment* current_binary_segment);
static unsigned long get_binary_size(linked_binary_segment* binary_segment_head);
static void fill_buf(linked_binary_segment* binary_segment_head, uint8_t* buffer);
static int str_comp_word(const char* str1, const char* str2);
static const char* str_or_empty(const char* s);
static void find_and_replace(linked_line* current_node, const char* s_replace, char* s_new);
static int str_find_word(const char* where, const char* what, unsigned int* start, unsigned int* end);
static void str_replace(char** where, const char* s_new, unsigned int word_start, unsigned int word_end);
static unsigned int str_size(const char* s_input);
static char* replace_file_extension(const char* new_ext, const char* out_name);
static void write_mif(const char* out_name, const uint8_t* out_data, unsigned long prg_size);
static void write_coe(const char* out_name, const uint8_t* out_data, unsigned long prg_size);

int main(int argc, char** argv)
{
	linked_line* head = (linked_line*)malloc(sizeof(linked_line));
	linked_line* current_node = head;
    linked_macro* macro_head = (linked_macro*)malloc(sizeof(linked_macro));
	linked_macro* current_macro = macro_head;
	linked_binary_segment* binary_segment_head = (linked_binary_segment*)malloc(sizeof(linked_binary_segment));
	linked_binary_segment* current_binary_segment = binary_segment_head;
	linked_source_segment* source_segment_head = (linked_source_segment*)malloc(sizeof(linked_source_segment));
	linked_source_segment* current_source_segment = source_segment_head;
	linked_source* current_source = NULL;
	linked_instruction* current_instruction = NULL;

	for(unsigned int d = 0; d < N_NAMES; ++d)
	{
		name_table[d] = NULL;
	}

	//initialize linked lists
	head->n_line = 0xffffffff;
	head->s_label = NULL;
	head->s_line = NULL;
	head->next = NULL;

	macro_head->line_head = NULL;
	macro_head->macro_name = NULL;
	macro_head->formal_parameters = NULL;
	macro_head->local_labels = NULL;
	macro_head->next = NULL;

	binary_segment_head->start_address = 0xffffffff;
	binary_segment_head->end_address = 0xffffffff;
	binary_segment_head->instruction_head = NULL;
	binary_segment_head->next = NULL;

	source_segment_head->offset = 0xffffffff;
	source_segment_head->source_head = NULL;
	source_segment_head->next = NULL;

	parse_args(argc, argv);

	//Load source file
	load_file(argv[asm_index], head);

	//Replace includes with source
	linked_line* new_head = (linked_line*)malloc(sizeof(linked_line));
	linked_line* prev_node = NULL;
	new_head->n_line = 0xffffffff;
	new_head->s_label = NULL;
	new_head->s_line = NULL;
	new_head->next = NULL;
	while(1)
	{
		prev_node = current_node;
		current_node = current_node->next;
		if(current_node == NULL)
			break;
		if(current_node->s_label == NULL)
			continue;
		if(!strcmp(current_node->s_label, include_string))
		{
			char* start = strchr(current_node->s_line, '"');
			char* end = start ? strchr(start + 1, '"') : NULL;
			if((end == NULL) || (end == start + 1))
			{
				fprintf(stderr, "Syntax error in Include statement in file %s at line: %lu\n", name_table[current_node->name_index], current_node->n_line);
				exit(1);
			}
			*end = 0x00;

			char* include_path = resolve_include_path(name_table[current_node->name_index], start + 1);

			if(include_path == NULL)
			{
				fprintf(stderr, "Memory allocation error resolving include path\n");
				exit(1);
			}

			load_file(include_path, new_head);
			free(include_path);
			include_merge(prev_node, current_node, new_head);
			free(current_node->s_label);
			free(current_node->s_line);
			free(current_node);
			current_node = prev_node;
		}
	}
	free(new_head);

	//find and replace defines
	current_node = head;
	while(1)
	{
		prev_node = current_node;
		current_node = current_node->next;
		if(current_node == NULL)
			break;
		if(current_node->s_line && str_comp_word(current_node->s_line, equ_string))
		{
			if(current_node->s_label == NULL)
			{
				printf("EQU without a name in line %lu in file %s\n", current_node->n_line, name_table[current_node->name_index]);
				exit(1);
			}
			find_and_replace(current_node->next, current_node->s_label, current_node->s_line + 3);	//s_new may have trailing and leading spaces
			prev_node->next = current_node->next;
			free(current_node->s_label);
			free(current_node->s_line);
			free(current_node);
			current_node = prev_node;
		}
	}

    //build list of macros
	linked_line* prev_macro_line = NULL;
	linked_line* current_macro_line = NULL;
	unsigned int num_macros = 0;
	current_node = head;
	while(1)
	{
		prev_node = current_node;
		current_node = current_node->next;
		if(current_node == NULL)
			break;
		if(current_node->s_label && !strcmp(current_node->s_label, endmacro_string))
		{
			printf("`ENDMACRO without `MACRO in line %lu in file %s\n", current_node->n_line, name_table[current_node->name_index]);
			exit(1);
		}
		if(current_node->s_label && !strcmp(current_node->s_label, macro_string))	//found start of a macro
		{
			if(current_node->s_line == NULL)
			{
				printf("`MACRO without a name in line %lu in file %s\n", current_node->n_line, name_table[current_node->name_index]);
				exit(1);
			}
			//create new macro node
			current_macro->next = (linked_macro*)malloc(sizeof(linked_macro));
			current_macro = current_macro->next;
			current_macro->next = NULL;
			//fill line number and file fields
			current_macro->n_line = current_node->n_line;
			current_macro->name_index = current_node->name_index;
			//fill macro name and formal parameters fields
			current_macro->macro_name = current_node->s_line;
			current_macro->formal_parameters = NULL;
			current_macro->n_parameters = 0;
			current_macro->local_labels = NULL;
			current_macro->n_local_labels = 0;
			current_macro->hash_next = NULL;
			char* formal_parameters = current_macro->macro_name + strcspn(current_macro->macro_name, " \t");
			if(*formal_parameters)
			{
				*formal_parameters = 0x00;	//terminate macro name
				++formal_parameters;
				formal_parameters += strspn(formal_parameters, " \t");
			}
			if(*formal_parameters)
			{
				current_macro->n_parameters = split_list(formal_parameters, &current_macro->formal_parameters, current_node->n_line, current_node->name_index);
				for(unsigned int d = 1; d < current_macro->n_parameters; ++d)
				{
					for(unsigned int e = 0; e < d; ++e)
					{
						if(!strcmp(current_macro->formal_parameters[d], current_macro->formal_parameters[e]))
						{
							printf("Duplicate parameter %s in macro %s in line %lu in file %s\n", current_macro->formal_parameters[d], current_macro->macro_name, current_node->n_line, name_table[current_node->name_index]);
							exit(1);
						}
					}
				}
			}
			++num_macros;
			//create dummy line head
			current_macro->line_head = (linked_line*)malloc(sizeof(linked_line));
			current_macro_line = current_macro->line_head;
			current_macro_line->name_index = 0;
			current_macro_line->s_label = NULL;
			current_macro_line->s_line = NULL;
			//attach lines to macro
			current_macro_line->next = current_node->next;
			//find end of macro
			while(1)
			{
				prev_macro_line = current_macro_line;
				current_macro_line = current_macro_line->next;
				if(current_macro_line == NULL)
				{
					printf("Could not find end of macro at line %lu in file %s\n", current_macro->n_line, name_table[current_macro->name_index]);
					exit(1);
				}
				if(current_macro_line->s_label && !strcmp(current_macro_line->s_label, macro_string))
				{
					printf("`MACRO inside the definition of macro %s in line %lu in file %s\n", current_macro->macro_name, current_macro_line->n_line, name_table[current_macro_line->name_index]);
					exit(1);
				}
				if(current_macro_line->s_label && !strcmp(current_macro_line->s_label, endmacro_string))	//found end of macro
				{
					//terminate macro line list and detach from main list
					prev_node->next = current_macro_line->next;
					prev_macro_line->next = NULL;
					//free macro start and end
					//for the macro start we still need the line and next, since those now belong to the macro
					free(current_node->s_label);
					free(current_node);
					current_node = prev_node;
					//for the macro end we only need the next, since it still forms part of the main list
					free(current_macro_line->s_label);
					free(current_macro_line->s_line);
					free(current_macro_line);
					break;
				}
			}
			find_local_labels(current_macro);
		}
	}
	build_macro_map(macro_head, num_macros);

	//print macros
	if(debug_enable)
	{
		current_macro = macro_head;
		while(1)
		{
			current_macro = current_macro->next;
			if(current_macro == NULL)
				break;
			printf("%lu ", current_macro->n_line);
			printf("MACRO ");
			printf("    %s", current_macro->macro_name);
			for(unsigned int d = 0; d < current_macro->n_parameters; ++d)
			{
				printf("%s%s", d ? "," : " ", current_macro->formal_parameters[d]);
			}
			printf("\n");
			current_node = current_macro->line_head;
			while(1)
			{
				current_node = current_node->next;
				if(current_node == NULL)
					break;
				printf("%lu    ", current_node->n_line);
				if(current_node->s_label)
					printf("%s", current_node->s_label);
				printf("    %s\n", current_node->s_line);
			}
		}
	}

	//expand macros in a single pass, instances inside macro bodies are expanded recursively
	current_node = head;
	while(current_node->next)
	{
		linked_line* instance_node = current_node->next;
		current_macro = find_macro(instance_node->s_line);
		if(current_macro == NULL)
		{
			current_node = instance_node;
			continue;
		}
		current_node->next = NULL;
		linked_line* expansion_tail = expand_macro_instance(current_macro, instance_node, current_node, 1);
		expansion_tail->next = instance_node->next;
		free(instance_node->s_line);
		free(instance_node);
		current_node = expansion_tail;
	}

	//free macros
	current_macro = macro_head;
	free_macro(current_macro);
	free(macro_map);
	macro_map = NULL;
	macro_map_size = 0;

	//print lines
	if(debug_enable)
	{
		current_node = head;
		while(1)
		{
			current_node = current_node->next;
			if(current_node == NULL)
				break;
			printf("%lu ", current_node->n_line);
			if(current_node->s_label)
				printf("%s", current_node->s_label);
			printf("\t%s\n", current_node->s_line);
		}
	}

	//complete the node list
	current_node = head;
	while(1)
	{
		current_node = current_node->next;
		if(current_node == NULL)
			break;
		//get mnemonic index
		unsigned int d;
		for(d = 0; d < N_MNEMONICS; ++d)
		{
			size_t mnemonic_length = strlen(mnemonics[d]);
			if(strncmp(current_node->s_line, mnemonics[d], mnemonic_length))
				continue;
			char next = current_node->s_line[mnemonic_length];
			if((next == ' ') || (next == '\t') || (next == 0x00))
			{
				current_node->mnemonic_index = d;
				current_node->mnemonic_end = (unsigned int)mnemonic_length;
				break;
			}
		}
		if(d == N_MNEMONICS)
		{
			printf("Invalid mnemonic or key word: %s in line: %lu in file: %s\n", current_node->s_line, current_node->n_line, name_table[current_node->name_index]);
			exit(1);
		}
	}

	//create linked source segments
	current_node = head->next;
	current_source_segment = source_segment_head;
	unsigned int num_labels = 0;
	while(1)
	{
		if(current_node == NULL)
			break;
		//find the start of the segment
		if(current_node->mnemonic_index != MN_ORG)
		{
			printf("Code before ORG in line %lu in file %s\n", current_node->n_line, name_table[current_node->name_index]);
			exit(1);
		}
		if((current_node->next == NULL) || (current_node->next->mnemonic_index == MN_ORG))	//empty segment
		{
			current_node = current_node->next;
			continue;
		}
		//create new segment
		current_source_segment->next = (linked_source_segment*)malloc(sizeof(linked_source_segment));
		current_source_segment = current_source_segment->next;
		current_source_segment->next = NULL;
		//get offset
		for(unsigned int d = 0; 1; ++d)
		{
			if(current_node->s_line[current_node->mnemonic_end + d] == 0x00)
			{
				printf("invalid operand in line %lu in file %s\n", current_node->n_line, name_table[current_node->name_index]);
				exit(1);
			}
			if(current_node->s_line[current_node->mnemonic_end + d] == '@')	//octal
			{
				current_source_segment->offset = (unsigned long)strtol((current_node->s_line + current_node->mnemonic_end + d + 1), NULL, 8);
				break;
			}
			if(current_node->s_line[current_node->mnemonic_end + d] == '$')	//hexadecimal
			{
				current_source_segment->offset = (unsigned long)strtol((current_node->s_line + current_node->mnemonic_end + d + 1), NULL, 16);
				break;
			}
			if(current_node->s_line[current_node->mnemonic_end + d] == '%')	//binary
			{
				current_source_segment->offset = (unsigned long)strtol((current_node->s_line + current_node->mnemonic_end + d + 1), NULL, 2);
				break;
			}
			if((0x30 <= (current_node->s_line[current_node->mnemonic_end + d])) && (0x39 >= (current_node->s_line[current_node->mnemonic_end + d])))	//decimal
			{
				current_source_segment->offset = (unsigned long)strtol((current_node->s_line + current_node->mnemonic_end + d), NULL, 10);
				break;
			}
		}
		//create source head
		current_source_segment->source_head = (linked_source*)malloc(sizeof(linked_source));
		current_source = current_source_segment->source_head;
		current_source->mnemonic_index = 0xffff;
		current_source->n_line = 0xffffffff;
		current_source->next = NULL;
		current_source->s_label = NULL;
		current_source->s_operands = NULL;
		//create source nodes
		while(1)
		{
			current_node = current_node->next;
			if(current_node == NULL)
				break;
			if(current_node->mnemonic_index == MN_ORG)	//org marks start of next segment and end of current segment
				break;
			current_source->next = (linked_source*)malloc(sizeof(linked_source));
			current_source = current_source->next;
			current_source->mnemonic_index = current_node->mnemonic_index;
			current_source->n_line = current_node->n_line;
			current_source->name_index = current_node->name_index;
			current_source->next = NULL;
			if(current_node->s_label)
			{
				current_source->s_label = (char*)malloc(sizeof(char) * (str_size(current_node->s_label)));
				strcpy(current_source->s_label, current_node->s_label);
				++num_labels;
			}
			else
				current_source->s_label = NULL;
			current_source->s_operands = (char*)malloc(sizeof(char) * (str_size(current_node->s_line + current_node->mnemonic_end)));
			strcpy(current_source->s_operands, current_node->s_line + current_node->mnemonic_end);
		}
	}

	//free memory
	current_node = head;
	free_node(current_node);

	if(source_segment_head->next == NULL)
	{
		printf("No code found after ORG statements\n");
		exit(1);
	}

	//build label map
	build_label_map(source_segment_head, num_labels);

	//create linked binary segments
	current_source_segment = source_segment_head;
	current_binary_segment = binary_segment_head;
	while(1)
	{
		current_source_segment = current_source_segment->next;
		if(current_source_segment == NULL)
			break;
		//create binary segment
		current_binary_segment->next = (linked_binary_segment*)malloc(sizeof(linked_binary_segment));
		current_binary_segment = current_binary_segment->next;
		current_binary_segment->next = NULL;
		current_binary_segment->start_address = current_source_segment->offset;
		//create linked instruction head
		current_instruction = (linked_instruction*)malloc(sizeof(linked_instruction));
		current_binary_segment->instruction_head = current_instruction;
		//convert source into machine code
		current_source = current_source_segment->source_head;
		for(unsigned long d = (current_source_segment->offset) * 2; 1; d = d + 2)
		{
			current_source = current_source->next;
			if(current_source == NULL)
				break;
			//create instruction
			current_instruction->next = (linked_instruction*)malloc(sizeof(linked_instruction));
			current_instruction = current_instruction->next;
			current_instruction->next = NULL;
			current_instruction->address = d;	//this is the byte address, not the word address
			if(debug_enable && current_source->s_label)
				printf("%s\n", current_source->s_label);
			switch(current_source->mnemonic_index)
			{
				case MN_MOVE:
					m_alu(current_source, current_instruction, 0x00);
					break;
				case MN_ADD:
					m_alu(current_source, current_instruction, 0x20);
					break;
				case MN_AND:
					m_alu(current_source, current_instruction, 0x40);
					break;
				case MN_XOR:
					m_alu(current_source, current_instruction, 0x60);
					break;
				case MN_XEC:
					m_xec(current_source, current_instruction);
					break;
				case MN_NZT:
					m_nzt(current_source, current_instruction);
					break;
				case MN_XMIT:
					m_xmit(current_source, current_instruction);
					break;
				case MN_JMP:
					m_jmp(current_source, current_instruction);
					break;
				case MN_CALL:
					m_call(current_source, current_instruction);
					break;
				case MN_RET:
					m_ret(current_instruction);
					break;
				case MN_NOP:
					m_nop(current_instruction);
					break;
				default:
					printf("invalid mnemonic index in at line %lu in file %s\n", current_source->n_line, name_table[current_source->name_index]);
					exit(1);
			}//end case
		}//end for
	}//end while

	//free source segments
	current_source_segment = source_segment_head;
	free_source_segment(current_source_segment);

	//free label map
	free_label_map();

	//complete binary segments
	current_binary_segment = binary_segment_head;
	unsigned int num_segments = 0;
	while(1)
	{
		current_binary_segment = current_binary_segment->next;
		if(current_binary_segment == NULL)
			break;
		current_binary_segment->start_address = current_binary_segment->instruction_head->next->address;
		current_binary_segment->end_address = get_binary_segment_end(current_binary_segment);
		++num_segments;
	}

	//free name table
	for(unsigned int d = 0; d < N_NAMES; ++d)
	{
		if(name_table[d] == NULL)
			break;
		free(name_table[d]);
	}

	//check for segment overlap
	build_range_table(binary_segment_head, num_segments);
	print_range_table(num_segments);
	check_range_table(num_segments);
	free_range_table();

	//write binary file
	unsigned long prg_size = get_binary_size(binary_segment_head);
	printf("Prog size: %lu\n", prg_size);
	uint8_t* output_arr = (uint8_t*)malloc(prg_size);

	for(unsigned long d = 0; d < prg_size; ++d)
	{
		output_arr[d] = 0xFF;
	}

	fill_buf(binary_segment_head, output_arr);
	free_binary_segment(binary_segment_head);

	if(bin_index)
	{
		unsigned long written = 0;
		FILE *f = fopen(argv[bin_index], "wb");

		if(f == NULL)
		{
			fprintf(stderr, "Error opening output file: %s\n", argv[bin_index]);
			exit(1);
		}

		while(written < prg_size)
		{
			size_t n = fwrite(output_arr + written, sizeof(uint8_t), prg_size - written, f);

			if(n == 0)
			{
				fprintf(stderr, "Error writing output file!\n");
				fclose(f);
				exit(1);
			}

			written += (unsigned long)n;
		}

		if(fclose(f) != 0)
		{
			fprintf(stderr, "Error closing output file!\n");
			exit(1);
		}
	}
	if(mif_index)
		write_mif(argv[mif_index], output_arr, prg_size);
	if(coe_index)
		write_coe(argv[coe_index], output_arr, prg_size);
	free(output_arr);
	return 0;
}

static char* resolve_include_path(const char* including_file, const char* include_file)
{
    // Absolute Unix or Windows path: leave unchanged.
    if(include_file[0] == '/' || include_file[0] == '\\' || (isalpha((unsigned char)include_file[0]) && include_file[1] == ':'))
    {
        char* result = malloc(strlen(include_file) + 1);
        if(result)
            strcpy(result, include_file);
        return result;
    }

    // Find the last directory separator in the including file.
    const char* slash1 = strrchr(including_file, '/');
    const char* slash2 = strrchr(including_file, '\\');
    const char* slash = slash1;

    if(slash2 && (!slash || slash2 > slash))
        slash = slash2;

    // No directory component: use the include filename as-is.
    if(!slash)
    {
        char* result = malloc(strlen(include_file) + 1);
        if(result)
            strcpy(result, include_file);
        return result;
    }

    size_t dir_len = (size_t)(slash - including_file + 1);
    size_t include_len = strlen(include_file);

    char* result = malloc(dir_len + include_len + 1);
    if(!result)
        return NULL;

    memcpy(result, including_file, dir_len);
    memcpy(result + dir_len, include_file, include_len + 1);

    return result;
}

static void load_file(const char* file_name, linked_line* head)
{
	linked_line* current_node = head;
	unsigned int line_start = 0;
	unsigned int line_end = 0;
	unsigned int label_end;
	unsigned long current_source_line = 0;
	char* floating_label = (char*)malloc(sizeof(int) * 128);
	unsigned int floating_label_size = 0;
	char* current_line = (char*)malloc(sizeof(char) * 256);
	unsigned int table_index = 0;
	while((table_index < N_NAMES) && name_table[table_index])
	{
		++table_index;
	}
	if(table_index == N_NAMES)
	{
		printf("Too many source files, cannot load: %s\n", file_name);
		exit(1);
	}
	uint8_t name_index = (uint8_t)table_index;
	name_table[name_index] = (char*)malloc(str_size(file_name));
	strcpy(name_table[name_index], file_name);

	FILE* fp_in = fopen(file_name, "r");
	if(fp_in == NULL)
	{
		printf("Failed to open input file: %s\n", file_name);
		exit(1);
	}
	while (fgets(current_line, 256, fp_in))
	{
		++current_source_line;
		//convert to all caps
		/*for(int i = 0; i < 256; ++i)
		{
			if(current_line[i] == 0x00)
				break;
			if((current_line[i] >= 'a') && (current_line[i] <= 'z'))
				current_line[i] = (char)(current_line[i] - 0x20);
		}*/
		to_caps(current_line);
		if(current_line[0] != ';')
		{
			if(current_line[0] == '`')
			{
				//line is a macro directive
				//extract label
				label_end = 0;
				while((current_line[label_end] != ' ') && (current_line[label_end] != '\n') && (current_line[label_end] != '\t') && (current_line[label_end] != '\r') && (current_line[label_end] != 0x00))
				{
					++label_end;
					if(label_end == 128)
					{
						printf("syntax error in line %lu in file %s\n", current_source_line, name_table[name_index]);
						exit(1);
					}
				}
				//extract rest of the line
				line_start = label_end;
				line_end = 0;
				//find line start
				while(((current_line[line_start] < 'A') || (current_line[line_start] > 'Z')) && (current_line[line_start] != '\"'))
				{
					if((current_line[line_start] == ';') || (current_line[line_start] == '\n') || (current_line[line_start] == '\r') || (current_line[line_start] == 0x00))
					{
						//line is only a label
						line_start = 0;
						break;
					}
					++line_start;
					if(line_start == 256)
					{
						printf("syntax error in line %lu in file %s\n", current_source_line, name_table[name_index]);
						exit(1);
					}
				}
				//create new node, the directive name (including the '`') is stored as the label
				floating_label_size = 0;	//this line has its own label
				current_node->next = (linked_line*)malloc(sizeof(linked_line));
				current_node = current_node->next;
				current_node->next = NULL;
				current_node->n_line = current_source_line;
				current_node->name_index = name_index;
				current_node->s_label = (char*)malloc(sizeof(char) * (label_end + 1));
				for(unsigned int i = 0; i < label_end; ++i)
				{
					current_node->s_label[i] = current_line[i];
				}
				current_node->s_label[label_end] = 0x00;
				if(strcmp(current_node->s_label, macro_string) && strcmp(current_node->s_label, endmacro_string))
				{
					printf("Unknown directive: %s in line %lu in file %s\n", current_node->s_label, current_source_line, name_table[name_index]);
					exit(1);
				}
				if(line_start == 0)
				{
					//directive has no operands
					current_node->s_line = NULL;
				}
				else
				{
					//find line end
					line_end = line_start;
					while((current_line[line_end] != ';') && (current_line[line_end] != '\n') && (current_line[line_end] != '\r') && (current_line[line_end] != 0x00))
					{
						++line_end;
						if(line_end == 256)
						{
							printf("syntax error in line %lu in file %s\n", current_source_line, name_table[name_index]);
							exit(1);
						}
					}
					current_node->s_line = (char*)malloc(sizeof(char) * (line_end + 1 - line_start));
					for(unsigned int i = 0; i < (line_end - line_start); ++i)
					{
						current_node->s_line[i] = current_line[i + line_start];
					}
					current_node->s_line[line_end - line_start] = 0x00;
				}
			}
			else if((current_line[0] >= 'A') && (current_line[0] <= 'Z'))	//alpha char
			{
				//line contains a label
				//extract label
				label_end = 0;
				while((current_line[label_end] != ' ') && (current_line[label_end] != '\n') && (current_line[label_end] != '\t') && (current_line[label_end] != '\r') && (current_line[label_end] != 0x00))
				{
					++label_end;
					if(label_end == 128)
					{
						printf("syntax error in line %lu in file %s\n", current_source_line, name_table[name_index]);
						exit(1);
					}
				}
				//extract rest of the line
				line_start = label_end;
				line_end = 0;
				//find line start
				while(((current_line[line_start] < 'A') || (current_line[line_start] > 'Z')) && (current_line[line_start] != '\"'))
				{
					if((current_line[line_start] == ';') || (current_line[line_start] == '\n') || (current_line[line_start] == '\r') || (current_line[line_start] == 0x00))
					{
						//line is only a label
						line_start = 0;
						break;
					}
					++line_start;
					if(line_start == 256)
					{
						printf("syntax error in line %lu in file %s\n", current_source_line, name_table[name_index]);
						exit(1);
					}
				}
				if(line_start == 0)
				{
					//line is only a label
					for(unsigned int i = 0; i < label_end; ++i)
					{
						floating_label[i] = current_line[i];
					}
					floating_label[label_end] = 0x00;
					floating_label_size = label_end + 1;
				}
				else
				{
					//line has code
					//find line end
					line_end = line_start;
					while((current_line[line_end] != ';') && (current_line[line_end] != 0x0a) && (current_line[line_end] != 0x0D) && (current_line[line_end] != 0x00))
					{
						++line_end;
						if(line_end == 256)
						{
							printf("syntax error in line %lu in file %s\n", current_source_line, name_table[name_index]);
							exit(1);
						}
					}
					//create new node
					floating_label_size = 0;	//this line has its own label
					current_node->next = (linked_line*)malloc(sizeof(linked_line));
					current_node = current_node->next;
					current_node->next = NULL;
					current_node->n_line = current_source_line;
					current_node->name_index = name_index;
					current_node->s_label = (char*)malloc(sizeof(char) * (label_end + 1));
					current_node->s_line = (char*)malloc(sizeof(char) * (line_end + 1 - line_start));
					for(unsigned int i = 0; i < label_end; ++i)
					{
						current_node->s_label[i] = current_line[i];
					}
					current_node->s_label[label_end] = 0x00;
					for(unsigned int i = 0; i < (line_end - line_start); ++i)
					{
						current_node->s_line[i] = current_line[i + line_start];
					}
					current_node->s_line[line_end - line_start] = 0x00;
				}
			}
			else if((current_line[0] == 0x20) || (current_line[0] == 0x09))	//space or tab
			{
				//line has no label
				line_start = 0;
				line_end = 0;
				//find line start
				while((current_line[line_start] < 0x41) || (current_line[line_start] > 0x5A))
				{
					if((current_line[line_start] == ';') || (current_line[line_start] == 0x0a) || (current_line[line_start] == 0x0D) || (current_line[line_start] == 0x00))
					{
						//line is empty
						line_start = 0;
						break;
					}
					++line_start;
					if(line_start == 256)
					{
						printf("syntax error in line %lu in file %s\n", current_source_line, name_table[name_index]);
						exit(1);
					}
				}
				if(line_start != 0)
				{
					//line is not empty
					//find line end
					line_end = line_start;
					while((current_line[line_end] != ';') && (current_line[line_end] != 0x0a) && (current_line[line_end] != 0x0D) && (current_line[line_end] != 0x00))
					{
						++line_end;
						if(line_end == 256)
						{
							printf("syntax error in line %lu in file %s\n", current_source_line, name_table[name_index]);
							exit(1);
						}
					}
					//create new node
					current_node->next = (linked_line*)malloc(sizeof(linked_line));
					current_node = current_node->next;
					current_node->next = NULL;
					current_node->n_line = current_source_line;
					current_node->name_index = name_index;
					if(floating_label_size)
					{
						current_node->s_label = (char*)malloc(sizeof(char) * floating_label_size);
						for(unsigned int i = 0; i < floating_label_size; ++i)
						{
							current_node->s_label[i] = floating_label[i];
						}
					}
					else
						current_node->s_label = NULL;
					current_node->s_line = (char*)malloc(sizeof(char) * (line_end + 1 - line_start));
					for(unsigned int i = 0; i < (line_end - line_start); ++i)
					{
						current_node->s_line[i] = current_line[i + line_start];
					}
					current_node->s_line[line_end - line_start] = 0x00;
					floating_label_size = 0;	//floating label has been used
				}
			}
			else if((current_line[0] != ';') && (current_line[0] != 0x0A) && (current_line[0] != 0x0D) && (current_line[0] != 0x00))
			{
				printf("syntax error in line %lu in file %s\n", current_source_line, name_table[name_index]);
				exit(1);
			}
		}
	}
	free(floating_label);
	free(current_line);
	fclose(fp_in);
}

//Replaces include_node (which follows prev_node) with the lines loaded into new_head
static void include_merge(linked_line* prev_node, linked_line* include_node, linked_line* new_head)
{
	linked_line* tail = new_head;
	while(tail->next)
	{
		tail = tail->next;
	}
	tail->next = include_node->next;
	prev_node->next = new_head->next;
	new_head->next = NULL;
}

//Encodes MOVE, ADD, AND, and XOR, which only differ in the opcode (bits 15:13)
static void m_alu(linked_source* current_source, linked_instruction* current_instruction, uint8_t opcode)
{
	static const char* const alu_names[4] = {"MOVE", "ADD", "AND", "XOR"};
	const char* name = alu_names[(opcode >> 5) & 3];
	char* first = NULL;
	char* second = NULL;
	char* third = NULL;
	uint8_t source;
	uint8_t dest;
	unsigned long rotate;

	remove_spaces(current_source->s_operands);
	int n_operands = split_operands(current_source->s_operands, &first, &second, &third);

	if (n_operands < 2 || n_operands > 3)
	{
		fprintf(stderr, "Invalid number of operands in %s instruction at line: %lu in file %s\n", name, current_source->n_line, name_table[current_source->name_index]);
		exit(1);
	}
	if(n_operands == 2)	//register to register or register to IV bus address
	{
		size_t len_first = strlen(first);

		source = regliv_machine_val(first, current_source->n_line, current_source->name_index);
		dest = regliv_machine_val(second, current_source->n_line, current_source->name_index);
		rotate = 0;

		if ((len_first >= 2) && (first[len_first - 1] == ')')) 	// Rotate specified
		{
			rotate = (unsigned long)strtol(first + len_first - 2, NULL, 10) & 7;
		}
	}
	else	//register to IV bus, IV bus to register, or IV bus to IV bus
	{
		source = regliv_machine_val(first, current_source->n_line, current_source->name_index);
		dest = regliv_machine_val(third, current_source->n_line, current_source->name_index);
		rotate = (unsigned long)strtol(second, NULL, 10) & 7;
	}

	current_instruction->instruction_high = (uint8_t)(opcode | source);
	current_instruction->instruction_low = (uint8_t)((rotate << 5) | dest);
	//debug output
	if(debug_enable)
		printf("%lX\t%X %X\t%s\t%s %s %s\n", current_instruction->address >> 1, current_instruction->instruction_high, current_instruction->instruction_low, name, first, second, str_or_empty(third));
}

static void m_nop(linked_instruction* current_instruction)
{
	current_instruction->instruction_high = 0x00;
	current_instruction->instruction_low = 0x00;
	//debug output
	if(debug_enable)
		printf("%lX\t%X %X\tNOP\n", current_instruction->address >> 1, current_instruction->instruction_high, current_instruction->instruction_low);
}

static void m_xec(linked_source* current_source, linked_instruction* current_instruction)
{
	char* operands = current_source->s_operands;
	unsigned int operands_len = (unsigned int)strlen(operands);
	char* insides = NULL;
	char* size = NULL;
	unsigned long offset = 0;
	unsigned long literal_val;
	unsigned long l_field;
	uint8_t reg_value;

	remove_spaces(operands);
	for(unsigned int i = 0; i < operands_len; i++)
	{
		if (operands[i] == '(')
		{
			operands[i] = '\0';
			for(unsigned int j = i + 1; j < operands_len; j++)
			{
				if (operands[j] == ')')
				{ 
					operands[j] = '\0';
					insides = operands + i + 1;
					size = operands + j + 1;
					break;
				}
			}
			break;
		}
	}

	if (insides == NULL)
	{
		printf("Syntax error parsing operands of xec instruction at line: %lu in file %s\n", current_source->n_line, name_table[current_source->name_index]);
		exit(1);
	}

	if(size[0])
	{
		if(size[0] != '[')
		{
			printf("Syntax error parsing range of xec instruction at line %lu in file %s\n", current_source->n_line, name_table[current_source->name_index]);
			exit(1);
		}
		size = size + 1;
		offset = (unsigned long)atoi(size) - 1;
	}

	char* first = strtok(insides, ",");
	if (!first) 
	{
		printf("Error parsing operands of xec instruction at line: %lu in file %s\n", current_source->n_line, name_table[current_source->name_index]);
		exit(1);
	}
	char* second = strtok(NULL, ",");

	literal_val = label_or_immediate_value(operands, current_source->n_line, current_source->name_index);
	reg_value = regliv_machine_val(first, current_source->n_line, current_source->name_index);
	current_instruction->instruction_high = (uint8_t)(0x80 | reg_value);
	if(second)	//uses IV as source
	{
		l_field = (unsigned long)atoi(second);
		current_instruction->instruction_low = (uint8_t)((l_field << 5) | (literal_val & 0x1F));
		if(((current_instruction->address >> 6) != (literal_val >> 5)) || ((literal_val >> 5) != ((literal_val + offset) >> 5)))
			printf("Warning: XEC instruction at line %lu in file %s cannot jump over 32 word boundary!\n", current_source->n_line, name_table[current_source->name_index]);
	}
	else	//uses register as source
	{
		current_instruction->instruction_low = (uint8_t)(literal_val & 0xff);
		if(((current_instruction->address >> 9) != (literal_val >> 8)) || ((literal_val >> 8) != ((literal_val + offset) >> 8)))
			printf("Warning: XEC instruction at line %lu in file %s cannot jump over 256 word boundary!\n", current_source->n_line, name_table[current_source->name_index]);
	}
	//debug output
	if(debug_enable)
		printf("%lX\t%X %X\tXEC\t%s %s %s [%lu]\n", current_instruction->address >> 1, current_instruction->instruction_high, current_instruction->instruction_low, operands, first, str_or_empty(second), offset + 1);
}

static void m_nzt(linked_source* current_source, linked_instruction* current_instruction)
{
	char* operands = current_source->s_operands;
	char* first = NULL;
	char* second = NULL;
	char* third = NULL;
	uint8_t reg_value;
	unsigned long l_field;
	unsigned long label_address;

	remove_spaces(operands);
	int n_operands = split_operands(current_source->s_operands, &first, &second, &third);
	if(n_operands < 2)
	{
		fprintf(stderr, "Error parsing operands of NZT instruction at line: %lu in file %s\n", current_source->n_line, name_table[current_source->name_index]);
		exit(1);
	}
	reg_value = regliv_machine_val(first, current_source->n_line, current_source->name_index);
	current_instruction->instruction_high = (uint8_t)(0xA0 | reg_value);
	if(n_operands < 3)	//operand is a register
	{
		label_address = label_or_immediate_value(second, current_source->n_line, current_source->name_index);
		current_instruction->instruction_low = (uint8_t)(label_address & 0xFF);
		if((current_instruction->address >> 9) != (label_address >> 8))
			printf("Warning: NZT instruction at line %lu in file %s cannot jump over 256 word boundary!\n", current_source->n_line, name_table[current_source->name_index]);
	}
	else	//operand is the IV bus
	{
		label_address = label_or_immediate_value(third, current_source->n_line, current_source->name_index);
		l_field = (unsigned long)atoi(second);
		current_instruction->instruction_low = (uint8_t)((l_field << 5) | (label_address & 0x1F));
		if((current_instruction->address >> 6) != (label_address >> 5))
			printf("Warning: NZT instruction at line %lu in file %s cannot jump over 32 word boundary!\n", current_source->n_line, name_table[current_source->name_index]);
	}
	//debug output
	if(debug_enable)
		printf("%lX\t%X %X\tNZT\t%s %s %s\n", current_instruction->address >> 1, current_instruction->instruction_high, current_instruction->instruction_low, first, second, str_or_empty(third));
}

static void m_xmit(linked_source* current_source, linked_instruction* current_instruction)
{
	char* operands = current_source->s_operands;
	char* first = NULL;
	char* second = NULL;
	char* third = NULL;
	uint8_t reg_value;
	unsigned long immediate_value;
	unsigned long l_field;

	remove_spaces(operands);
	int n_operands = split_operands(current_source->s_operands, &first, &second, &third);
	if(n_operands < 2)
	{
		fprintf(stderr, "Error parsing operands of XMIT instruction at line: %lu in file %s\n", current_source->n_line, name_table[current_source->name_index]);
		exit(1);
	}
	reg_value = regliv_machine_val(second, current_source->n_line, current_source->name_index);
	current_instruction->instruction_high = (uint8_t)(0xC0 | reg_value);
	immediate_value = label_or_immediate_value(first, current_source->n_line, current_source->name_index);
	if(n_operands < 3)	//target is a register or IV bus address
	{
		current_instruction->instruction_low = (uint8_t)(immediate_value & 0xFF);
	}
	else	//target is the IV bus
	{
		l_field = (unsigned long)atoi(third);
		current_instruction->instruction_low = (uint8_t)((l_field << 5) | (immediate_value & 0x1F));
	}
	//debug output
	if(debug_enable)
		printf("%lX\t%X %X\tXMIT\t%s %s %s\n", current_instruction->address >> 1, current_instruction->instruction_high, current_instruction->instruction_low, first, second, str_or_empty(third));
}

static void m_jmp(linked_source* current_source, linked_instruction* current_instruction)
{
	char* operands = current_source->s_operands;
	unsigned long immediate_value;
	remove_spaces(operands);
	immediate_value = label_or_immediate_value(operands, current_source->n_line, current_source->name_index);
	current_instruction->instruction_high = (uint8_t)(0xE0 | ((immediate_value >> 8) & 0x1F));
	current_instruction->instruction_low = (uint8_t)(immediate_value & 0xFF);
	if((current_instruction->address >> 14) != (immediate_value >> 13))
			printf("Warning: JMP instruction at line %lu in file %s cannot jump over 8192 word boundary!\n", current_source->n_line, name_table[current_source->name_index]);
	//debug output
	if(debug_enable)
		printf("%lX\t%X %X\tJMP\t%s (%lX)\n", current_instruction->address >> 1, current_instruction->instruction_high, current_instruction->instruction_low, operands, immediate_value);
}

static void m_call(linked_source* current_source, linked_instruction* current_instruction)
{
	char* operands = current_source->s_operands;
	unsigned long immediate_value;
	remove_spaces(operands);
	immediate_value = label_or_immediate_value(operands, current_source->n_line, current_source->name_index);
	current_instruction->instruction_high = 0xA7;
	current_instruction->instruction_low = (uint8_t)(immediate_value & 0xFF);
	//debug output
	if(debug_enable)
		printf("%lX\t%X %X\tCALL\t%s (%lX)\n", current_instruction->address >> 1, current_instruction->instruction_high, current_instruction->instruction_low, operands, immediate_value);
}

static void m_ret(linked_instruction* current_instruction)
{
	current_instruction->instruction_high = 0xAF;
	current_instruction->instruction_low = 0x00;
	//debug output
	if(debug_enable)
		printf("%lX\t%X %X\tRET\n", current_instruction->address >> 1, current_instruction->instruction_high, current_instruction->instruction_low);
}

//Returns the 5 bit S/D field value for a register (R0-R17 octal), LIV0-LIV7, or RIV0-RIV7.
//The register number is octal and may be followed by a rotate specifier, e.g. R1(3).
//Only checks that the operand can be encoded, not that the target CPU implements it.
static uint8_t regliv_machine_val(const char* operand, unsigned long line_num, uint8_t name_index)
{
	uint8_t base;
	unsigned long max_number;
	const char* digits;
	if (!strncmp(operand, "LIV", 3))	//LIV
	{
		base = 0x10;
		max_number = 7;
		digits = operand + 3;
	}
	else if (!strncmp(operand, "RIV", 3))	//RIV
	{
		base = 0x18;
		max_number = 7;
		digits = operand + 3;
	}
	else if (operand[0] == 'R')	//Register
	{
		base = 0x00;
		max_number = 017;
		digits = operand + 1;
	}
	else
	{
		fprintf(stderr, "Invalid register [%s] at line: %lu in file %s\n", operand, line_num, name_table[name_index]);
		exit(1);
	}
	unsigned long number = 0;
	const char* d = digits;
	while((*d >= '0') && (*d <= '7') && (number <= max_number))
	{
		number = (number << 3) | (unsigned long)(*d - '0');
		++d;
	}
	if((d == digits) || ((*d != 0x00) && (*d != '(')) || (number > max_number))
	{
		fprintf(stderr, "Register [%s] at line: %lu in file %s cannot be encoded (valid: R0-R17 octal, LIV0-LIV7, RIV0-RIV7)\n", operand, line_num, name_table[name_index]);
		exit(1);
	}
	return (uint8_t)(base | number);
}

static void remove_spaces(char* s)
{
    char* d = s;
    do
    {
        while (*d == ' ' || *d == '\t')
        {
            ++d;
        }
		if(*d == ';')
		{
	    	*d = '\0';
		}
    } while ((*s++ = *d++));
}

static int split_operands(char* operands, char** first, char** second, char** third)
{
	char delim[2];
	delim[0] = ',';
	delim[1] = 0;

	*first = strtok(operands, delim);
	if(!(*first))
		return 0;
	*second = strtok(NULL, delim);
	if(!(*second))
		return 1;
	*third = strtok(NULL, delim);
	if(!(*third))
		return 2;
	if (!strtok(NULL,delim))
		return 3;
	else
		return 4;
}

//Returns the value of the label address or the parsed immediate
static unsigned long label_or_immediate_value(const char* candidate, unsigned long line_num, uint8_t name_index)
{
	//has keyword?
	if(!strncmp(candidate, high_string, sizeof(high_string) - 1))
		return label_or_immediate_value(candidate + sizeof(high_string) - 1, line_num, name_index) >> 8;
	if(!strncmp(candidate, low_string, sizeof(low_string) - 1))
		return label_or_immediate_value(candidate + sizeof(low_string) - 1, line_num, name_index) & 0xFF;
	//is label?
	if(candidate[0] >= 0x41 && candidate[0] <= 0x5a)
		return get_label_value(candidate, line_num, name_index);
	//is octal
	if(candidate[0] == '@')
	{
		return (unsigned long)strtol((candidate + 1), NULL, 8);
	}
	//is hex
	if(candidate[0] == '$')
	{
		return (unsigned long)strtol((candidate + 1), NULL, 16);
	}
	//is binary
	if(candidate[0] == '%')
	{
		return (unsigned long)strtol((candidate + 1), NULL, 2);
	}
	//is char
	if(candidate[0] == '\'')
	{
		if(candidate[1] == '\\')
		{
			if(candidate[2] == 'S')
				return ' ';
			else if(candidate[2] == 'T')
				return '\t';
			else if(candidate[2] == 'N')
				return '\n';
			else if(candidate[2] == '\\')
				return '\\';
			else if(candidate[2] == '0')
				return '\0';
			else
			{
				fprintf(stderr, "Candidate [%s] did not match immediate char syntax at line: %lu in file %s\n", candidate, line_num, name_table[name_index]);
				exit(1);
			}	
		}
		else
		{
			return (unsigned char)candidate[1];
		}
	}
	//is decimal
	if((0x30 <= candidate[0]) && (candidate[0] <= 0x39))
	{
		return (unsigned long)strtol(candidate, NULL, 10);
	}
	// throw error
	else
	{
		fprintf(stderr, "Candidate [%s] did not match label or immediate syntax at line: %lu in file %s\n", candidate, line_num, name_table[name_index]);
		exit(1);
	}
}

//Splits a comma separated list in place after removing spaces. Returns the number of items and an
//allocated array of pointers to them in *items. Empty items are an error.
static unsigned int split_list(char* list, char*** items, unsigned long line_num, uint8_t name_index)
{
	remove_spaces(list);
	unsigned int count = 1;
	for(const char* c = list; *c; ++c)
	{
		if(*c == ',')
			++count;
	}
	*items = (char**)malloc(count * sizeof(char*));
	char* item = list;
	for(unsigned int d = 0; d < count; ++d)
	{
		char* end = strchr(item, ',');
		if(end)
			*end = 0x00;
		if(*item == 0x00)
		{
			printf("Empty macro parameter in line %lu in file %s\n", line_num, name_table[name_index]);
			exit(1);
		}
		(*items)[d] = item;
		if(end)
			item = end + 1;
	}
	return count;
}

//Collects the labels defined in the macro body that are not formal parameters.
//These labels are renamed on every expansion so that each expansion gets its own copy.
static void find_local_labels(linked_macro* macro)
{
	unsigned int max_labels = 0;
	for(linked_line* line = macro->line_head->next; line; line = line->next)
	{
		if(line->s_label)
			++max_labels;
	}
	if(max_labels == 0)
		return;
	macro->local_labels = (char**)malloc(max_labels * sizeof(char*));
	for(linked_line* line = macro->line_head->next; line; line = line->next)
	{
		if(line->s_label == NULL)
			continue;
		size_t length = strlen(line->s_label);
		if(lookup_word(line->s_label, length, macro->formal_parameters, macro->formal_parameters, macro->n_parameters))
			continue;
		if(lookup_word(line->s_label, length, macro->local_labels, macro->local_labels, macro->n_local_labels))
			continue;
		macro->local_labels[macro->n_local_labels] = line->s_label;
		++macro->n_local_labels;
	}
}

static unsigned long word_hash(const char* s, size_t length)
{
	unsigned long hash = 5381;
	for(size_t d = 0; d < length; ++d)
	{
		hash = ((hash << 5) + hash) + (unsigned char)s[d];
	}
	return hash;
}

static void build_macro_map(linked_macro* macro_head, unsigned int num_macros)
{
	macro_map_size = num_macros * 2 + 1;
	macro_map = (linked_macro**)calloc(macro_map_size, sizeof(linked_macro*));
	for(linked_macro* macro = macro_head->next; macro; macro = macro->next)
	{
		linked_macro* existing = find_macro(macro->macro_name);
		if(existing)
		{
			printf("Macro %s in line %lu in file %s is already defined in line %lu in file %s\n", macro->macro_name, macro->n_line, name_table[macro->name_index], existing->n_line, name_table[existing->name_index]);
			exit(1);
		}
		unsigned long index = word_hash(macro->macro_name, strlen(macro->macro_name)) % macro_map_size;
		macro->hash_next = macro_map[index];
		macro_map[index] = macro;
	}
}

//Returns the macro whose name is the first word of s_line, or NULL if s_line is not a macro instance
static linked_macro* find_macro(const char* s_line)
{
	if((s_line == NULL) || (macro_map_size == 0))
		return NULL;
	size_t length = strcspn(s_line, " \t");
	for(linked_macro* macro = macro_map[word_hash(s_line, length) % macro_map_size]; macro; macro = macro->hash_next)
	{
		if(!strncmp(macro->macro_name, s_line, length) && (macro->macro_name[length] == 0x00))
			return macro;
	}
	return NULL;
}

//Appends the expansion of the macro instance in instance_node after tail and returns the new tail.
//Formal parameters and local labels are replaced in a single pass per line, macro instances in the
//body are expanded recursively. The label of the instance (if any) is moved to the first expanded
//line, the caller frees instance_node.
static linked_line* expand_macro_instance(const linked_macro* macro, linked_line* instance_node, linked_line* tail, unsigned int depth)
{
	if(depth > MAX_MACRO_DEPTH)
	{
		printf("Macro %s nested more than %d levels deep (recursive macro?) in line %lu in file %s\n", macro->macro_name, MAX_MACRO_DEPTH, instance_node->n_line, name_table[instance_node->name_index]);
		exit(1);
	}
	if(debug_enable)
		printf("Found instance of macro %s in line %lu of file %s\n", macro->macro_name, instance_node->n_line, name_table[instance_node->name_index]);
	//get actual parameters
	char* actual_list = instance_node->s_line + strlen(macro->macro_name);
	actual_list += strspn(actual_list, " \t");
	char** actual_parameters = NULL;
	unsigned int n_actual_parameters = 0;
	if(*actual_list)
		n_actual_parameters = split_list(actual_list, &actual_parameters, instance_node->n_line, instance_node->name_index);
	if(n_actual_parameters != macro->n_parameters)
	{
		printf("Macro %s expects %u parameter(s) but the instance in line %lu in file %s has %u\n", macro->macro_name, macro->n_parameters, instance_node->n_line, name_table[instance_node->name_index], n_actual_parameters);
		exit(1);
	}
	//build replacement table: formal parameters, then local labels
	++macro_expansion_count;
	unsigned int n_words = macro->n_parameters + macro->n_local_labels;
	char** from = NULL;
	char** to = NULL;
	if(n_words)
	{
		from = (char**)malloc(n_words * sizeof(char*));
		to = (char**)malloc(n_words * sizeof(char*));
	}
	for(unsigned int d = 0; d < macro->n_parameters; ++d)
	{
		from[d] = macro->formal_parameters[d];
		to[d] = actual_parameters[d];
	}
	for(unsigned int d = 0; d < macro->n_local_labels; ++d)
	{
		unsigned int w = macro->n_parameters + d;
		size_t size = strlen(macro->local_labels[d]) + 24;
		from[w] = macro->local_labels[d];
		to[w] = (char*)malloc(size);
		snprintf(to[w], size, "%s`%lu", macro->local_labels[d], macro_expansion_count);
	}
	//copy body
	linked_line* first_tail = tail;
	for(linked_line* macro_line = macro->line_head->next; macro_line; macro_line = macro_line->next)
	{
		linked_line* new_line = (linked_line*)malloc(sizeof(linked_line));
		new_line->s_line = substitute_words_copy(macro_line->s_line, from, to, n_words);
		new_line->s_label = NULL;
		if(macro_line->s_label)
		{
			const char* label = lookup_word(macro_line->s_label, strlen(macro_line->s_label), from, to, n_words);
			label = label ? label : macro_line->s_label;
			new_line->s_label = (char*)malloc(str_size(label));
			strcpy(new_line->s_label, label);
		}
		new_line->n_line = macro_line->n_line;
		new_line->name_index = macro_line->name_index;
		new_line->next = NULL;
		const linked_macro* inner_macro = find_macro(new_line->s_line);
		if(inner_macro)
		{
			tail = expand_macro_instance(inner_macro, new_line, tail, depth + 1);
			free(new_line->s_line);
			free(new_line);
		}
		else
		{
			tail->next = new_line;
			tail = new_line;
		}
	}
	//keep instance label
	if(instance_node->s_label)
	{
		if(tail == first_tail)
		{
			printf("Label %s in line %lu in file %s cannot be used because macro %s produces no code\n", instance_node->s_label, instance_node->n_line, name_table[instance_node->name_index], macro->macro_name);
			exit(1);
		}
		if(first_tail->next->s_label == NULL)
			first_tail->next->s_label = instance_node->s_label;
		else
			free(instance_node->s_label);
		instance_node->s_label = NULL;
	}
	for(unsigned int d = macro->n_parameters; d < n_words; ++d)
	{
		free(to[d]);
	}
	free(from);
	free(to);
	free(actual_parameters);
	return tail;
}

//Word delimiters for EQU and macro parameter replacement
static int is_word_delimiter(char c)
{
	return (c == ' ') || (c == '\t') || (c == ',') || (c == '(') || (c == ')');
}

//Returns the replacement for the word of the given length, or NULL if it is not in from[]
static const char* lookup_word(const char* word, size_t length, char* const* from, char* const* to, unsigned int n_words)
{
	for(unsigned int d = 0; d < n_words; ++d)
	{
		if(!strncmp(from[d], word, length) && (from[d][length] == 0x00))
			return to[d];
	}
	return NULL;
}

//Replaces every word of s found in from[] by the matching to[] in a single pass, so replacements are
//never replaced again. Writes the result to out (if not NULL) and returns its length.
static size_t substitute_words(const char* s, char* const* from, char* const* to, unsigned int n_words, char* out)
{
	size_t length = 0;
	while(*s)
	{
		size_t word_length = 0;
		while(s[word_length] && !is_word_delimiter(s[word_length]))
		{
			++word_length;
		}
		if(word_length == 0)	//delimiter
		{
			if(out)
				out[length] = *s;
			++length;
			++s;
			continue;
		}
		const char* replacement = lookup_word(s, word_length, from, to, n_words);
		const char* copy = replacement ? replacement : s;
		size_t copy_length = replacement ? strlen(replacement) : word_length;
		if(out)
			memcpy(out + length, copy, copy_length);
		length += copy_length;
		s += word_length;
	}
	if(out)
		out[length] = 0x00;
	return length;
}

static char* substitute_words_copy(const char* s, char* const* from, char* const* to, unsigned int n_words)
{
	char* result = (char*)malloc(substitute_words(s, from, to, n_words, NULL) + 1);
	substitute_words(s, from, to, n_words, result);
	return result;
}

static void free_node(linked_line* current_node)
{
	linked_line* next_node = NULL;
	while(1)
	{
		if(current_node == NULL)
			break;
		next_node = current_node->next;
		if(current_node->s_label)
			free(current_node->s_label);
		if(current_node->s_line)
			free(current_node->s_line);
		free(current_node);
		current_node = next_node;
	}
}

static void free_macro(linked_macro* current_macro)
{
	linked_macro* next_macro = NULL;
	while(1)
	{
		if(current_macro == NULL)
			break;
		next_macro = current_macro->next;
		free_node(current_macro->line_head);
		free(current_macro->macro_name);	//this also frees the formal parameter names
		free(current_macro->formal_parameters);
		free(current_macro->local_labels);
		free(current_macro);
		current_macro = next_macro;
	}
}

static void free_source_segment(linked_source_segment* current_source_segment)
{
	linked_source_segment* next_source_segment = NULL;
	while(1)
	{
		if(current_source_segment == NULL)
			break;
		next_source_segment = current_source_segment->next;
		if(current_source_segment->source_head)
			free_source(current_source_segment->source_head);
		free(current_source_segment);
		current_source_segment = next_source_segment;
	}
}

static void free_source(linked_source* current_source)
{
	linked_source* next_source = NULL;
	while(1)
	{
		if(current_source == NULL)
			break;
		next_source = current_source->next;
		if(current_source->s_label)
			free(current_source->s_label);
		if(current_source->s_operands)
			free(current_source->s_operands);
		free(current_source);
		current_source = next_source;
	}
}

static void free_binary_segment(linked_binary_segment* current_binary_segment)
{
	linked_binary_segment* next_binary_segment = NULL;
	while(1)
	{
		if(current_binary_segment == NULL)
			break;
		next_binary_segment = current_binary_segment->next;
		if(current_binary_segment->instruction_head)
			free_instruction(current_binary_segment->instruction_head);
		free(current_binary_segment);
		current_binary_segment = next_binary_segment;
	}
}

static void free_instruction(linked_instruction* current_instruction)
{
	linked_instruction* next_instruction = NULL;
	while(1)
	{
		if(current_instruction == NULL)
			break;
		next_instruction = current_instruction->next;
		free(current_instruction);
		current_instruction = next_instruction;
	}
}

static unsigned long get_binary_segment_end(linked_binary_segment* current_binary_segment)
{
	unsigned long end_address;
	linked_instruction* current_instruction = current_binary_segment->instruction_head;
	end_address = current_instruction->next->address;	//start address
	while(1)
	{
		current_instruction = current_instruction->next;
		if(current_instruction == NULL)
			break;
		end_address = current_instruction->address;
	}
	return end_address;
}

//Returns the size in bytes of the output image. The image always starts at address 0,
//so that the buffer offset of each instruction equals its byte address.
static unsigned long get_binary_size(linked_binary_segment* binary_segment_head)
{
	unsigned long end = 0;
	linked_binary_segment* current_segment = binary_segment_head;

	while(1)
	{
		current_segment = current_segment->next;
		if(current_segment == NULL)
			break;
		if(current_segment->end_address > end)
			end = current_segment->end_address;
	}
	return end + 2;
}

static void fill_buf(linked_binary_segment* binary_segment_head, uint8_t* buffer)
{
	linked_binary_segment* current_segment = binary_segment_head;

	while(1)
	{
		current_segment = current_segment->next;
		if(current_segment == NULL)
			break;

		linked_instruction* current_instruction = current_segment->instruction_head;
		while(1)
		{
			current_instruction = current_instruction->next;
			if(current_instruction == NULL)
				break;
			buffer[current_instruction->address] = current_instruction->instruction_low;
			buffer[current_instruction->address + 1] = current_instruction->instruction_high;
		}
	}
}

//Returns 1 if str1 starts with the word str2 (followed by a space, tab, or end of string)
static int str_comp_word(const char* str1, const char* str2)
{
	unsigned int i;
	for(i = 0; str1[i] && str2[i]; ++i)
	{
		if(str1[i] != str2[i])
			return 0;
	}

	char next = (char)(str1[i] | str2[i]);
	if(next == 0x00 || next == '\t' || next == ' ')
		return 1;
	return 0;
}

static void find_and_replace(linked_line* current_node, const char* s_replace, char* s_new)
{
	unsigned int word_start;
	unsigned int word_end;
	remove_spaces(s_new);
	while(1)
	{
		if(current_node == NULL)
			break;
		if(current_node->s_label)	//replace labels
			if(str_find_word(current_node->s_label, s_replace, &word_start, &word_end))
				str_replace(&(current_node->s_label), s_new, word_start, word_end);
		while(str_find_word(current_node->s_line, s_replace, &word_start, &word_end))	//replace operands and mnemonics
		{
			str_replace(&(current_node->s_line), s_new, word_start, word_end);
		}
		current_node = current_node->next;
	}
}

static int str_find_word(const char* where, const char* what, unsigned int* start, unsigned int* end)
{
	unsigned int what_size = str_size(what);
	unsigned int where_size = str_size(where);
	if(what_size > where_size)
		return 0;
	for(unsigned int offset = 0; offset <= (where_size - what_size); ++offset)
	{
		for(unsigned int d = 0; d < what_size; ++d)
		{
			if(!what[d])
			{
				if(where[offset + d] && !is_word_delimiter(where[offset + d]))
					break;
				if(offset && !is_word_delimiter(where[offset - 1]))
					break;
				*start = offset;
				*end = offset + d;
				return 1;
			}
			if(where[offset + d] != what[d])
				break;
		}
	}
	return 0;
}

static void str_replace(char** where, const char* s_new, unsigned int word_start, unsigned int word_end)
{
	char* old_string = *where;
	unsigned int old_size = str_size(*where);
	unsigned int pre_length = word_start;
	unsigned int word_length = (unsigned int)strlen(s_new);
	unsigned int post_size = old_size - word_end;
	unsigned int new_size = pre_length + word_length + post_size;
	char* new_string = (char*)malloc(new_size);
	unsigned int offset = 0;
	for(unsigned int d = 0; d < pre_length; ++d)
	{
		new_string[offset] = old_string[d];
		++offset;
	}
	for(unsigned int d = 0; d < word_length; ++d)
	{
		new_string[offset] = s_new[d];
		++offset;
	}
	for(unsigned int d = word_end; d < old_size; ++d)
	{
		new_string[offset] = old_string[d];
		++offset;
	}
	free(*where);
	*where = new_string;
}

static unsigned int str_size(const char* s_input)
{
	unsigned int size = 0;
	for(unsigned int d = 0; 1; ++d)
	{
		++size;
		if(s_input[d] == 0x00)
			break;
	}
	return size;
}

static const char* str_or_empty(const char* s)
{
	return s ? s : "";
}

//Returns a newly allocated copy of out_name with its extension replaced by (or appended with) new_ext.
//Only a '.' in the file name part counts as an extension, leading dots and directories are ignored.
static char* replace_file_extension(const char* new_ext, const char* out_name)
{
	size_t name_length = strlen(out_name);
	const char* base_name = strrchr(out_name, '/');
	base_name = base_name ? base_name + 1 : out_name;
	const char* dot = strrchr(base_name, '.');
	if((dot == NULL) || (dot == base_name))
		dot = out_name + name_length;
	size_t stem_length = (size_t)(dot - out_name);
	char* new_name = (char*)malloc(stem_length + strlen(new_ext) + 1);
	memcpy(new_name, out_name, stem_length);
	strcpy(new_name + stem_length, new_ext);
	return new_name;
}

static unsigned int word_at(const uint8_t* out_data, unsigned long address)
{
	return ((unsigned int)out_data[address * 2 + 1] << 8) | out_data[address * 2];
}

static void write_mif(const char* out_name, const uint8_t* out_data, unsigned long prg_size)
{
	char* new_name = replace_file_extension(".mif", out_name);
	FILE* mif_file = fopen(new_name, "w");
	if(mif_file == NULL)
	{
		printf("Error creating mif file: %s\n", new_name);
		exit(1);
	}
	fprintf(mif_file, "DEPTH = %lu;\n", prg_size / 2);	//prg_size is in bytes, we want words
	fprintf(mif_file, "WIDTH = 16;\n");
	fprintf(mif_file, "ADDRESS_RADIX = HEX;\n");
	fprintf(mif_file, "DATA_RADIX = HEX;\n");
	fprintf(mif_file, "CONTENT\nBEGIN\n");
	for(unsigned long address = 0; address < (prg_size / 2); ++address)
	{
		fprintf(mif_file, "%lX : %04X;\n", address, word_at(out_data, address));
	}
	fprintf(mif_file, "END;\n");
	fclose(mif_file);
	free(new_name);
}

static void write_coe(const char* out_name, const uint8_t* out_data, unsigned long prg_size)
{
	char* new_name = replace_file_extension(".coe", out_name);
	FILE* coe_file = fopen(new_name, "w");
	if(coe_file == NULL)
	{
		printf("Error creating coe file: %s\n", new_name);
		exit(1);
	}
	fprintf(coe_file, "memory_initialization_radix=16;\n");
	fprintf(coe_file, "memory_initialization_vector=\n");
	for(unsigned long address = 0; address < (prg_size / 2); ++address)
	{
		fprintf(coe_file, "%04X%c\n", word_at(out_data, address), ((address + 1) < (prg_size / 2)) ? ',' : ';');
	}
	fclose(coe_file);
	free(new_name);
}
