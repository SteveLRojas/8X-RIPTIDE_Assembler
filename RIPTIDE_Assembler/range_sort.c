#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "RIPTIDE_Assembler.h"
#include "range_sort.h"

typedef struct S_RANGE
{
	unsigned long start_address;
	unsigned long end_address;
} s_range;

static s_range* range_table = NULL;

static int range_compare(const void* a, const void* b)
{
	const s_range* range_a = (const s_range*)a;
	const s_range* range_b = (const s_range*)b;
	if(range_a->start_address < range_b->start_address)
		return -1;
	if(range_a->start_address > range_b->start_address)
		return 1;
	return 0;
}

void build_range_table(linked_binary_segment* segments, unsigned int num_segments)
{
	range_table = (s_range*)malloc(num_segments * sizeof(s_range));
	unsigned int index = 0;
	while(1)
	{
		segments = segments->next;
		if(segments == NULL)
			break;
		range_table[index].start_address = segments->start_address;
		range_table[index].end_address = segments->end_address;
		++index;
	}
	qsort(range_table, num_segments, sizeof(s_range), range_compare);
	return;
}

void print_range_table(unsigned int num_segments)
{
	for(unsigned int d = 0; d < num_segments; ++d)
	{
		printf("Segment: %u\n", d);
		printf("\t Start address: %lu\n", range_table[d].start_address / 2);
		printf("\t End address: %lu\n", range_table[d].end_address / 2);
	}
	return;
}

void check_range_table(unsigned int num_segments)
{
	for(unsigned int d = 1; d < num_segments; ++d)
	{
		if(range_table[d - 1].end_address >= range_table[d].start_address)
			printf("Warning: Segment at offset %lu overlaps with previous segment.\n", range_table[d].start_address / 2);
	}
	return;
}

void free_range_table(void)
{
	free(range_table);
	range_table = NULL;
	return;
}
