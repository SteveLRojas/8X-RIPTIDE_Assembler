#ifndef LABEL_HASH_H
#define LABEL_HASH_H

#include "RIPTIDE_Assembler.h"

void build_label_map(linked_source_segment* source_segment_head, unsigned int num_labels);
unsigned long get_label_value(const char* label, unsigned long n_line, uint8_t name_index);
void free_label_map(void);

#endif
