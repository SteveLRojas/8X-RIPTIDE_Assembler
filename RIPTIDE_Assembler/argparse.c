#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "argparse.h"

static const char debug_string[] = "-DEBUG";
static const char asm_string[] = "-ASM";
static const char bin_string[] = "-BIN";
static const char coe_string[] = "-COE";
static const char mif_string[] = "-MIF";

unsigned int asm_index = 0;
unsigned int bin_index = 0;
unsigned int coe_index = 0;
unsigned int mif_index = 0;
uint8_t debug_enable = 0;

int str_equal_nocase(const char* str1, const char* str2)
{
	while(*str1 && (toupper((unsigned char)*str1) == toupper((unsigned char)*str2)))
	{
		++str1;
		++str2;
	}
	return toupper((unsigned char)*str1) == toupper((unsigned char)*str2);
}

int str_comp_partial(const char* str1, const char* str2)
{
	for(int i = 0; str1[i] && str2[i]; ++i)
	{
		if(str1[i] != str2[i])
			return 0;
	}
	return 1;
}

void to_caps(char* str)
{
	unsigned int d = 0;
	char prev_char = 0x00;
	while(str[d])
	{
		//do not modifiy substrings that appear in quotes
		if(str[d] == 0x22)	//double quotes
		{
			while(1)
			{
				++d;
				if(!str[d])
					return;
				if(str[d] == 0x22 && prev_char != 0x5C)
					break;
				prev_char = str[d];
			}
		}
		if(str[d] == 0x27)	//single quotes
		{
			while(1)
			{
				++d;
				if(!str[d])
					return;
				if(str[d] == 0x27 && prev_char != 0x5C)
					break;
				prev_char = str[d];
			}
		}
		if(str[d] == ';')	//skip comments
			return;
		if((str[d] > 0x60) & (str[d] < 0x7B))
			str[d] = (char)(str[d] - 0x20);
		prev_char = str[d];
		++d;
	}
	return;
}

void parse_args(int argc, char** argv)
{
    //Parse program arguments
	unsigned int arg = 1;
	if(argc == 1)
	{
		printf("Usage: -ASM <source file> -BIN <output binary> -COE <output coe file> -MIF <output mif file> -DEBUG\n");
		printf("-BIN, -COE, -MIF are optional, but at least one must be specified\n");
		printf("-DEBUG is optional\n");
		exit(1);
	}
	while(arg < (unsigned int)argc)
	{
		if(argv[arg][0] == '-')
		{
			char* flag = argv[arg];
            to_caps(flag);
			if(str_comp_partial(flag, asm_string))
			{
				asm_index = ++arg;
			}
			else if(str_comp_partial(flag, bin_string))
			{
				bin_index = ++arg;
			}
			else if(str_comp_partial(flag, coe_string))
			{
				coe_index = ++arg;
			}
			else if(str_comp_partial(flag, mif_string))
			{
				mif_index = ++arg;
			}
			else if(str_comp_partial(flag, debug_string))
			{
				debug_enable = 0xFF;
			}
			else
			{
				printf("Unknown option: %s\n", flag);
				exit(1);
			}
			++arg;
		}
		else
		{
			asm_index = arg++;
		}
	}
	if(arg > (unsigned int)argc)
	{
		printf("Invalid arguments!\n");
		exit(1);
	}
	if(asm_index == 0)
	{
		printf("No source file specified!\n");
		exit(1);
	}
	if(bin_index == 0 && coe_index == 0 && mif_index == 0)
	{
		printf("No output file specified!\n");
		exit(1);
	}
}