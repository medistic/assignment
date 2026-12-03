#include "student.h"
#include "search.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>

#define SUCCESS_KEY_COUNT 16
#define FAILURE_KEY_COUNT 4
#define SEARCH_REPEATS 5000
#define BUILD_REPEATS 2000

static const int INDEX_SIZES[] = {
    5, 10, 20, 50, 100, 150, 180, 200, 250, 300, 400, 500
};
#define INDEX_SIZE_COUNT ((int)(sizeof(INDEX_SIZES) / sizeof(INDEX_SIZES[0])))

typedef SearchResult (*SearchFunction)(const Student *, size_t, int);

typedef struct {
    double avg_comparisons;
    double avg_time_us;
    uint64_t total_comparisons;
    long long search_count;
    volatile uint64_t checksum;
} ExperimentStats;

typedef struct {
    int m;
    double avg_comparisons;
    double avg_time_us;
    double avg_build_time_us;
} IndexExperimentRow;

static int key_exists(const Student *students, size_t count, int key)
{
    size_t i;
    for (i = 0; i < count; ++i) {
        if (students[i].total == key) return 1;
    }
    return 0;
}

static void choose_search_keys(
    const Student *students,
    size_t count,
    int success_keys[SUCCESS_KEY_COUNT],
    int failure_keys[FAILURE_KEY_COUNT]
)
{
    int i;
    int failure_count = 0;
    int min_total = students[0].total;
    int max_total = students[count - 1].total;

    /* 학생 위치의 0%, 1/15, ..., 100% 분위점에서 성공 키를 선택한다. */
    for (i = 0; i < SUCCESS_KEY_COUNT; ++i) {
        size_t idx = ((size_t)i * (count - 1)) / (SUCCESS_KEY_COUNT - 1);
        success_keys[i] = students[idx].total;
    }

    /* 범위 내부에 실제로 존재하지 않는 총점을 우선 실패 키로 사용한다. */
    for (i = min_total; i <= max_total && failure_count < FAILURE_KEY_COUNT; ++i) {
        if (!key_exists(students, count, i)) {
            failure_keys[failure_count++] = i;
        }
    }

    while (failure_count < FAILURE_KEY_COUNT) {
        if ((failure_count % 2) == 0) {
            failure_keys[failure_count] = min_total - 1 - failure_count;
        } else {
            failure_keys[failure_count] = max_total + 1 + failure_count;
        }
        ++failure_count;
    }
}

static int validate_search_function(
    const Student *students,
    size_t count,
    SearchFunction fn,
    const int *keys,
    int key_count
)
{
    int i;

    for (i = 0; i < key_count; ++i) {
        SearchResult r = fn(students, count, keys[i]);
        int expected = count_total_occurrences(students, count, keys[i]);

        if (r.match_count != expected) {
            return 0;
        }
        if ((expected > 0) != r.found) {
            return 0;
        }
    }

    return 1;
}

static ExperimentStats run_search_experiment(
    const Student *students,
    size_t count,
    SearchFunction fn,
    const int *keys,
    int key_count,
    int repeats
)
{
    ExperimentStats stats;
    uint64_t total_comparisons = 0;
    volatile uint64_t checksum = 0;
    long long searches = (long long)key_count * repeats;
    int r;
    int k;
    clock_t start;
    clock_t end;

    start = clock();

    for (r = 0; r < repeats; ++r) {
        for (k = 0; k < key_count; ++k) {
            SearchResult result = fn(students, count, keys[k]);
            total_comparisons += result.comparisons;
            checksum += (uint64_t)(result.match_count + 1);
            checksum += (uint64_t)(result.first_index + 1);
        }
    }

    end = clock();

    stats.total_comparisons = total_comparisons;
    stats.search_count = searches;
    stats.avg_comparisons = (double)total_comparisons / (double)searches;
    stats.avg_time_us =
        ((double)(end - start) / (double)CLOCKS_PER_SEC) * 1000000.0 / (double)searches;
    stats.checksum = checksum;

    return stats;
}

static int validate_index_search(
    const Student *students,
    size_t count,
    const IndexTable *table,
    const int *keys,
    int key_count
)
{
    int i;
    for (i = 0; i < key_count; ++i) {
        SearchResult r = indexed_search_all(students, count, table, keys[i]);
        int expected = count_total_occurrences(students, count, keys[i]);
        if (r.match_count != expected) return 0;
        if ((expected > 0) != r.found) return 0;
    }
    return 1;
}

static ExperimentStats run_index_search_experiment(
    const Student *students,
    size_t count,
    const IndexTable *table,
    const int *keys,
    int key_count,
    int repeats
)
{
    ExperimentStats stats;
    uint64_t total_comparisons = 0;
    volatile uint64_t checksum = 0;
    long long searches = (long long)key_count * repeats;
    int r;
    int k;
    clock_t start = clock();
    clock_t end;

    for (r = 0; r < repeats; ++r) {
        for (k = 0; k < key_count; ++k) {
            SearchResult result = indexed_search_all(students, count, table, keys[k]);
            total_comparisons += result.comparisons;
            checksum += (uint64_t)(result.match_count + 1);
            checksum += (uint64_t)(result.last_index + 1);
        }
    }

    end = clock();

    stats.total_comparisons = total_comparisons;
    stats.search_count = searches;
    stats.avg_comparisons = (double)total_comparisons / (double)searches;
    stats.avg_time_us =
        ((double)(end - start) / (double)CLOCKS_PER_SEC) * 1000000.0 / (double)searches;
    stats.checksum = checksum;

    return stats;
}

static double measure_index_build_time(
    const Student *students,
    size_t count,
    int m,
    int repeats
)
{
    int r;
    clock_t start = clock();
    clock_t end;

    for (r = 0; r < repeats; ++r) {
        IndexTable table;
        if (!build_index_table(students, count, m, &table)) {
            return -1.0;
        }
        free_index_table(&table);
    }

    end = clock();
    return ((double)(end - start) / (double)CLOCKS_PER_SEC) * 1000000.0 / repeats;
}

static void print_key_set(
    const Student *students,
    size_t count,
    const int *success_keys,
    const int *failure_keys
)
{
    int i;

    printf("Search Keys\n");
    printf("Successful keys (score : number of students)\n");
    for (i = 0; i < SUCCESS_KEY_COUNT; ++i) {
        printf("%3d : %d%s",
               success_keys[i],
               count_total_occurrences(students, count, success_keys[i]),
               ((i + 1) % 4 == 0) ? "\n" : "    ");
    }

    printf("Failed keys\n");
    for (i = 0; i < FAILURE_KEY_COUNT; ++i) {
        printf("%3d%s", failure_keys[i], (i + 1 == FAILURE_KEY_COUNT) ? "\n\n" : "  ");
    }
}

int main(int argc, char *argv[])
{
    const char *filename = (argc >= 2) ? argv[1] : "dataset_id_ascending.csv";
    Student *students = NULL;
    size_t count = 0;
    int success_keys[SUCCESS_KEY_COUNT];
    int failure_keys[FAILURE_KEY_COUNT];
    int all_keys[SUCCESS_KEY_COUNT + FAILURE_KEY_COUNT];
    ExperimentStats binary_all;
    ExperimentStats interpolation_all;
    ExperimentStats binary_success;
    ExperimentStats interpolation_success;
    ExperimentStats binary_failure;
    ExperimentStats interpolation_failure;
    IndexExperimentRow index_rows[INDEX_SIZE_COUNT];
    int best_comp_row = -1;
    int best_time_row = -1;
    int i;

    if (!load_students_csv(filename, &students, &count)) {
        fprintf(stderr, "Failed to read CSV: %s\n", filename);
        return 1;
    }

    sort_students_by_total(students, count);

    if (!is_sorted_by_total(students, count)) {
        fprintf(stderr, "Sorting validation failed.\n");
        free(students);
        return 1;
    }

    choose_search_keys(students, count, success_keys, failure_keys);

    for (i = 0; i < SUCCESS_KEY_COUNT; ++i) all_keys[i] = success_keys[i];
    for (i = 0; i < FAILURE_KEY_COUNT; ++i) all_keys[SUCCESS_KEY_COUNT + i] = failure_keys[i];

    if (!validate_search_function(students, count, binary_search_all,
                                  all_keys, SUCCESS_KEY_COUNT + FAILURE_KEY_COUNT) ||
        !validate_search_function(students, count, interpolation_search_all,
                                  all_keys, SUCCESS_KEY_COUNT + FAILURE_KEY_COUNT)) {
        fprintf(stderr, "Search correctness validation failed.\n");
        free(students);
        return 1;
    }

    printf("Assignment 17: Interpolation Search and Indexed Search\n");
    printf("======================================================\n\n");
    printf("CSV file            : %s\n", filename);
    printf("Student count       : %zu\n", count);
    printf("Minimum total score : %d\n", students[0].total);
    printf("Maximum total score : %d\n", students[count - 1].total);
    printf("Distinct totals     : %d\n", count_distinct_totals(students, count));
    printf("Sorted by total     : Yes\n");
    printf("Search repeats/key  : %d\n", SEARCH_REPEATS);
    printf("Successful keys     : %d\n", SUCCESS_KEY_COUNT);
    printf("Failed keys         : %d\n\n", FAILURE_KEY_COUNT);

    print_key_set(students, count, success_keys, failure_keys);

    binary_all = run_search_experiment(
        students, count, binary_search_all,
        all_keys, SUCCESS_KEY_COUNT + FAILURE_KEY_COUNT, SEARCH_REPEATS);
    interpolation_all = run_search_experiment(
        students, count, interpolation_search_all,
        all_keys, SUCCESS_KEY_COUNT + FAILURE_KEY_COUNT, SEARCH_REPEATS);

    binary_success = run_search_experiment(
        students, count, binary_search_all,
        success_keys, SUCCESS_KEY_COUNT, SEARCH_REPEATS);
    interpolation_success = run_search_experiment(
        students, count, interpolation_search_all,
        success_keys, SUCCESS_KEY_COUNT, SEARCH_REPEATS);

    binary_failure = run_search_experiment(
        students, count, binary_search_all,
        failure_keys, FAILURE_KEY_COUNT, SEARCH_REPEATS);
    interpolation_failure = run_search_experiment(
        students, count, interpolation_search_all,
        failure_keys, FAILURE_KEY_COUNT, SEARCH_REPEATS);

    printf("[Experiment 1]\n");
    printf("Method                     Avg.Comparisons    Avg.Time(us)\n");
    printf("-----------------------------------------------------------\n");
    printf("Binary Search              %15.3f    %12.6f\n",
           binary_all.avg_comparisons, binary_all.avg_time_us);
    printf("Interpolation Search       %15.3f    %12.6f\n\n",
           interpolation_all.avg_comparisons, interpolation_all.avg_time_us);

    printf("Success-only\n");
    printf("Binary Search              %15.3f    %12.6f\n",
           binary_success.avg_comparisons, binary_success.avg_time_us);
    printf("Interpolation Search       %15.3f    %12.6f\n\n",
           interpolation_success.avg_comparisons, interpolation_success.avg_time_us);

    printf("Failure-only\n");
    printf("Binary Search              %15.3f    %12.6f\n",
           binary_failure.avg_comparisons, binary_failure.avg_time_us);
    printf("Interpolation Search       %15.3f    %12.6f\n\n",
           interpolation_failure.avg_comparisons, interpolation_failure.avg_time_us);

    printf("Correctness                : Yes (all duplicate totals returned)\n\n");

    printf("[Experiment 2]\n");
    printf("Index Size(m)   Avg.Comparisons   Avg.Time(us)   Build Time(us)\n");
    printf("----------------------------------------------------------------\n");

    for (i = 0; i < INDEX_SIZE_COUNT; ++i) {
        int m = INDEX_SIZES[i];
        IndexTable table;
        ExperimentStats stats;
        double build_time;

        build_time = measure_index_build_time(students, count, m, BUILD_REPEATS);
        if (build_time < 0.0 || !build_index_table(students, count, m, &table)) {
            fprintf(stderr, "Failed to build index table (m=%d).\n", m);
            free(students);
            return 1;
        }

        if (!validate_index_search(students, count, &table,
                                   all_keys, SUCCESS_KEY_COUNT + FAILURE_KEY_COUNT)) {
            fprintf(stderr, "Indexed search validation failed (m=%d).\n", m);
            free_index_table(&table);
            free(students);
            return 1;
        }

        stats = run_index_search_experiment(
            students, count, &table,
            all_keys, SUCCESS_KEY_COUNT + FAILURE_KEY_COUNT, SEARCH_REPEATS);

        index_rows[i].m = m;
        index_rows[i].avg_comparisons = stats.avg_comparisons;
        index_rows[i].avg_time_us = stats.avg_time_us;
        index_rows[i].avg_build_time_us = build_time;

        if (best_comp_row < 0 ||
            index_rows[i].avg_comparisons < index_rows[best_comp_row].avg_comparisons) {
            best_comp_row = i;
        }

        if (best_time_row < 0 ||
            index_rows[i].avg_time_us < index_rows[best_time_row].avg_time_us) {
            best_time_row = i;
        }

        printf("%12d   %15.3f   %12.6f   %14.6f\n",
               m,
               stats.avg_comparisons,
               stats.avg_time_us,
               build_time);

        free_index_table(&table);
    }

    printf("\nBest Index Size : %d (minimum average comparisons)\n",
           index_rows[best_comp_row].m);
    printf("Fastest measured m : %d (minimum average search time)\n",
           index_rows[best_time_row].m);
    printf("Index build cost is measured separately from search cost.\n");

    /* checksum들이 실제로 사용되도록 하여 최적화에 의한 탐색 제거를 방지한다. */
    if (binary_all.checksum == 0 || interpolation_all.checksum == 0) {
        fprintf(stderr, "Unexpected checksum.\n");
    }

    free(students);
    return 0;
}
