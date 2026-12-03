#ifndef STUDENT_H
#define STUDENT_H

#include <stddef.h>

typedef struct {
    int id;
    char name[64];
    char gender;
    int korean;
    int english;
    int math;
    int total;
} Student;

int load_students_csv(const char *filename, Student **out_students, size_t *out_count);
void sort_students_by_total(Student *students, size_t count);
int is_sorted_by_total(const Student *students, size_t count);
int count_distinct_totals(const Student *students, size_t count);
int count_total_occurrences(const Student *students, size_t count, int key);

#endif
