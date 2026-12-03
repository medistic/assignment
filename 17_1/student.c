#include "student.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int compare_students_by_total(const void *a, const void *b)
{
    const Student *sa = (const Student *)a;
    const Student *sb = (const Student *)b;

    if (sa->total < sb->total) return -1;
    if (sa->total > sb->total) return 1;

    /* 총점이 같을 때는 재현 가능한 정렬 순서를 위해 학번으로만 보조 정렬한다. */
    if (sa->id < sb->id) return -1;
    if (sa->id > sb->id) return 1;
    return 0;
}

int load_students_csv(const char *filename, Student **out_students, size_t *out_count)
{
    FILE *fp;
    Student *students;
    size_t capacity = 4096;
    size_t count = 0;
    char line[512];

    if (filename == NULL || out_students == NULL || out_count == NULL) {
        return 0;
    }

    fp = fopen(filename, "r");
    if (fp == NULL) {
        return 0;
    }

    students = (Student *)malloc(capacity * sizeof(Student));
    if (students == NULL) {
        fclose(fp);
        return 0;
    }

    /* header */
    if (fgets(line, sizeof(line), fp) == NULL) {
        free(students);
        fclose(fp);
        return 0;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
        Student s;
        int parsed;

        parsed = sscanf(
            line,
            "%d,%63[^,],%c,%d,%d,%d",
            &s.id,
            s.name,
            &s.gender,
            &s.korean,
            &s.english,
            &s.math
        );

        if (parsed != 6) {
            continue;
        }

        s.total = s.korean + s.english + s.math;

        if (count == capacity) {
            Student *new_students;
            capacity *= 2;
            new_students = (Student *)realloc(students, capacity * sizeof(Student));
            if (new_students == NULL) {
                free(students);
                fclose(fp);
                return 0;
            }
            students = new_students;
        }

        students[count++] = s;
    }

    fclose(fp);

    if (count == 0) {
        free(students);
        return 0;
    }

    *out_students = students;
    *out_count = count;
    return 1;
}

void sort_students_by_total(Student *students, size_t count)
{
    qsort(students, count, sizeof(Student), compare_students_by_total);
}

int is_sorted_by_total(const Student *students, size_t count)
{
    size_t i;

    for (i = 1; i < count; ++i) {
        if (students[i - 1].total > students[i].total) {
            return 0;
        }
    }
    return 1;
}

int count_distinct_totals(const Student *students, size_t count)
{
    size_t i;
    int distinct;

    if (count == 0) return 0;

    distinct = 1;
    for (i = 1; i < count; ++i) {
        if (students[i - 1].total != students[i].total) {
            ++distinct;
        }
    }
    return distinct;
}

int count_total_occurrences(const Student *students, size_t count, int key)
{
    size_t i;
    int matches = 0;

    for (i = 0; i < count; ++i) {
        if (students[i].total == key) {
            ++matches;
        }
    }
    return matches;
}
