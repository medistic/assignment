#ifndef SEARCH_H
#define SEARCH_H

#include "student.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int found;
    int first_index;
    int last_index;
    int match_count;
    uint64_t comparisons;
} SearchResult;

typedef struct {
    int max_total;
    size_t start;
    size_t end;
} IndexEntry;

typedef struct {
    IndexEntry *entries;
    int size;
    size_t data_count;
} IndexTable;

SearchResult binary_search_all(const Student *students, size_t count, int key);
SearchResult interpolation_search_all(const Student *students, size_t count, int key);

int build_index_table(const Student *students, size_t count, int m, IndexTable *table);
void free_index_table(IndexTable *table);
SearchResult indexed_search_all(const Student *students, size_t count, const IndexTable *table, int key);

#endif
