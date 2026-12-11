#ifndef _ARGPARSE_H_
#define _ARGPARSE_H_

extern unsigned int asm_index;
extern unsigned int bin_index;
extern unsigned int coe_index;
extern unsigned int mif_index;
extern uint8_t debug_enable;

int str_equal_nocase(const char* str1, const char* str2);
int str_comp_partial(const char* str1, const char* str2);
void to_caps(char* str);
void parse_args(int argc, char** argv);

#endif
