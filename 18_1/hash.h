#ifndef HASH_H
#define HASH_H
#include <stddef.h>
#include <stdint.h>
#define N 100
#define MAX_BUCKETS 200
#define MAX_CAPACITY 212

typedef struct {
    uint32_t id;
    char name[100], gender[16];
    int korean, english, math, total;
} Student;
typedef enum { DIVISION, MID_SQUARE, FOLDING } Method;
typedef struct {
    size_t m, s, capacity;
    Method method;
    const Student *slots[MAX_CAPACITY];
    size_t density[MAX_BUCKETS];
    size_t collisions, max_probe;
} HashTable;
int load_students(const char *path, Student a[N]);
void print_student(const Student *p);
int compare_id(const void *a, const void *b);
size_t hash_bucket(uint32_t id, size_t m, Method method);
int build_table(HashTable *t, const Student a[N], size_t m, size_t s, Method method);
const Student *hash_search(const HashTable *t, uint32_t id, size_t *probes);
const Student *binary_search(const Student *a, size_t n, uint32_t id, size_t *probes);
#endif
