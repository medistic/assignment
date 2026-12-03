#include "search.h"

#include <stdlib.h>

/*
 * 측정 기준:
 * 학생 총점(또는 색인 최대 총점)과 검색 키를 한 번의 3-way 비교로
 * 비교할 때마다 comparisons를 1 증가시킨다.
 */
static int compare_number(int value, int key, uint64_t *comparisons)
{
    ++(*comparisons);
    if (value < key) return -1;
    if (value > key) return 1;
    return 0;
}

static SearchResult make_not_found(uint64_t comparisons)
{
    SearchResult r;
    r.found = 0;
    r.first_index = -1;
    r.last_index = -1;
    r.match_count = 0;
    r.comparisons = comparisons;
    return r;
}

/*
 * Binary/Interpolation search가 동일 총점 중 임의의 한 학생을 찾은 뒤,
 * 좌우로 확장하여 해당 총점의 모든 학생 범위를 반환한다.
 * 확장 과정의 총점-키 비교도 비교 횟수에 포함한다.
 */
static SearchResult expand_from_found(
    const Student *students,
    size_t count,
    int key,
    size_t found,
    uint64_t comparisons
)
{
    size_t first = found;
    size_t last = found;

    while (first > 0) {
        int cmp = compare_number(students[first - 1].total, key, &comparisons);
        if (cmp != 0) break;
        --first;
    }

    while (last + 1 < count) {
        int cmp = compare_number(students[last + 1].total, key, &comparisons);
        if (cmp != 0) break;
        ++last;
    }

    {
        SearchResult r;
        r.found = 1;
        r.first_index = (int)first;
        r.last_index = (int)last;
        r.match_count = (int)(last - first + 1);
        r.comparisons = comparisons;
        return r;
    }
}

SearchResult binary_search_all(const Student *students, size_t count, int key)
{
    long long low = 0;
    long long high = (long long)count - 1;
    uint64_t comparisons = 0;

    while (low <= high) {
        long long mid = low + (high - low) / 2;
        int cmp = compare_number(students[mid].total, key, &comparisons);

        if (cmp == 0) {
            return expand_from_found(students, count, key, (size_t)mid, comparisons);
        }
        if (cmp < 0) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    }

    return make_not_found(comparisons);
}

SearchResult interpolation_search_all(const Student *students, size_t count, int key)
{
    long long low = 0;
    long long high = (long long)count - 1;
    uint64_t comparisons = 0;

    while (low <= high) {
        int low_value = students[low].total;
        int high_value = students[high].total;
        int cmp_low = compare_number(low_value, key, &comparisons);

        if (cmp_low == 0) {
            return expand_from_found(students, count, key, (size_t)low, comparisons);
        }
        if (cmp_low > 0) {
            return make_not_found(comparisons);
        }

        if (low == high) {
            return make_not_found(comparisons);
        }

        {
            int cmp_high = compare_number(high_value, key, &comparisons);
            if (cmp_high == 0) {
                return expand_from_found(students, count, key, (size_t)high, comparisons);
            }
            if (cmp_high < 0) {
                return make_not_found(comparisons);
            }
        }

        if (high_value == low_value) {
            return make_not_found(comparisons);
        }

        {
            long long numerator = (long long)(key - low_value) * (high - low);
            long long pos = low + numerator / (high_value - low_value);
            int cmp;

            if (pos < low) pos = low;
            if (pos > high) pos = high;

            cmp = compare_number(students[pos].total, key, &comparisons);

            if (cmp == 0) {
                return expand_from_found(students, count, key, (size_t)pos, comparisons);
            }
            if (cmp < 0) {
                low = pos + 1;
            } else {
                high = pos - 1;
            }
        }
    }

    return make_not_found(comparisons);
}

int build_index_table(const Student *students, size_t count, int m, IndexTable *table)
{
    int i;

    if (students == NULL || table == NULL || count == 0 || m <= 0 || (size_t)m > count) {
        return 0;
    }

    table->entries = (IndexEntry *)malloc((size_t)m * sizeof(IndexEntry));
    if (table->entries == NULL) {
        return 0;
    }

    table->size = m;
    table->data_count = count;

    for (i = 0; i < m; ++i) {
        size_t start = ((size_t)i * count) / (size_t)m;
        size_t end = (((size_t)(i + 1) * count) / (size_t)m) - 1;

        table->entries[i].start = start;
        table->entries[i].end = end;
        table->entries[i].max_total = students[end].total;
    }

    return 1;
}

void free_index_table(IndexTable *table)
{
    if (table == NULL) return;
    free(table->entries);
    table->entries = NULL;
    table->size = 0;
    table->data_count = 0;
}

SearchResult indexed_search_all(
    const Student *students,
    size_t count,
    const IndexTable *table,
    int key
)
{
    int index_pos = -1;
    int i;
    uint64_t comparisons = 0;
    size_t j;

    if (students == NULL || table == NULL || table->entries == NULL || count == 0) {
        return make_not_found(0);
    }

    /* 1) 색인표를 순차 탐색하여 key가 들어갈 첫 구간을 찾는다. */
    for (i = 0; i < table->size; ++i) {
        int cmp = compare_number(table->entries[i].max_total, key, &comparisons);
        if (cmp >= 0) {
            index_pos = i;
            break;
        }
    }

    if (index_pos < 0) {
        return make_not_found(comparisons);
    }

    /* 2) 해당 구간 내부를 순차 탐색한다. */
    for (j = table->entries[index_pos].start;
         j <= table->entries[index_pos].end;
         ++j) {
        int cmp = compare_number(students[j].total, key, &comparisons);

        if (cmp == 0) {
            size_t first = j;
            size_t last = j;

            /*
             * 첫 번째 max_total >= key인 구간을 선택했으므로
             * 이 구간에서 처음 만난 key는 전체 배열에서도 첫 key이다.
             * 뒤쪽으로만 확장하면 구간 경계를 넘는 중복도 모두 수집된다.
             */
            while (last + 1 < count) {
                int next_cmp = compare_number(students[last + 1].total, key, &comparisons);
                if (next_cmp != 0) break;
                ++last;
            }

            {
                SearchResult r;
                r.found = 1;
                r.first_index = (int)first;
                r.last_index = (int)last;
                r.match_count = (int)(last - first + 1);
                r.comparisons = comparisons;
                return r;
            }
        }

        if (cmp > 0) {
            return make_not_found(comparisons);
        }
    }

    return make_not_found(comparisons);
}
