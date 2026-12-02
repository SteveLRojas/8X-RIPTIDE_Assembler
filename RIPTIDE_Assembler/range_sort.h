#ifndef RANGE_SORT_H
#define RANGE_SORT_H

#include "RIPTIDE_Assembler.h"

void build_range_table(linked_binary_segment* segments, unsigned int num_segments);
void print_range_table(unsigned int num_segments);
void check_range_table(unsigned int num_segments);
void free_range_table(void);

#endif
