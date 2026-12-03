#include "hash.h"
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

int load_students(const char *path, Student a[N]) {
    FILE *f = fopen(path, "r");
    char line[512];
    size_t n = 0;
    if (!f) { perror(path); return 0; }
    if (!fgets(line, sizeof line, f)) goto invalid;
    line[strcspn(line, "\r\n")] = '\0';
    const char *header = line;
    if (strncmp(header, "\xef\xbb\xbf", 3) == 0) header += 3;
    if (strcmp(header, "ID,NAME,GENDER,KOREAN_GRADE,ENGLISH_GRADE,MATH_GRADE") != 0) goto invalid;
    while (fgets(line, sizeof line, f)) {
        char extra;
        if (n == N) goto invalid;
        Student *p = &a[n];
        if (sscanf(line, "%" SCNu32 ",%99[^,],%15[^,],%d,%d,%d %c", &p->id, p->name, p->gender,
                   &p->korean, &p->english, &p->math, &extra) != 6) goto invalid;
        if (p->korean < 0 || p->korean > 100 || p->english < 0 || p->english > 100 || p->math < 0 || p->math > 100) goto invalid;
        for (size_t i = 0; i < n; ++i) if (a[i].id == p->id) goto invalid;
        p->total = p->korean + p->english + p->math;
        ++n;
    }
    if (ferror(f) || n != N) goto invalid;
    fclose(f); return 1;
invalid:
    fprintf(stderr, "Invalid CSV (expected header, 100 unique IDs, scores 0-100; row %zu).\n", n+2);
    fclose(f); return 0;
}
void print_student(const Student *p) {
    if (!p) { puts("Not found"); return; }
    printf("ID: %" PRIu32 " | Name: %s | Korean: %d | English: %d | Math: %d | Total: %d\n",
           p->id,p->name,p->korean,p->english,p->math,p->total);
}
int compare_id(const void *a, const void *b) {
    uint32_t x=((const Student *)a)->id, y=((const Student *)b)->id;
    return (x > y) - (x < y);
}
