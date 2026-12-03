#include "hash.h"
#include <string.h>

size_t hash_bucket(uint32_t id, size_t m, Method method) {
    uint64_t value = id;
    if (method == MID_SQUARE) {
        /* Six-digit IDs: square padded to 12 digits, take middle 4.
           For other widths use 2*d digits and the same centered rule. */
        unsigned digits = 1;
        uint32_t tmp = id;
        while (tmp >= 10) { tmp /= 10; ++digits; }
        value = (uint64_t)id * id;
        for (unsigned i = 2; i < digits; ++i) value /= 10;
        value %= 10000;
    } else if (method == FOLDING) {
        value = 0;
        do { value += id % 1000; id /= 1000; } while (id);
    }
    return (size_t)(value % m);
}
int build_table(HashTable *t, const Student a[N], size_t m, size_t s, Method method) {
    if (!m || !s || m > MAX_BUCKETS || s > MAX_CAPACITY/m || m*s < N) return 0;
    memset(t, 0, sizeof *t);
    t->m=m; t->s=s; t->capacity=m*s; t->method=method;
    for (size_t i=0;i<N;++i) {
        size_t b=hash_bucket(a[i].id,m,method), pos=b*s, probes=0;
        ++t->density[b];
        while (probes < t->capacity) {
            ++probes;
            if (!t->slots[pos]) { t->slots[pos]=&a[i]; break; }
            if (t->slots[pos]->id == a[i].id) return 0;
            ++t->collisions;
            pos=(pos+1)%t->capacity;
        }
        if (t->slots[pos] != &a[i]) return 0;
        if (probes > t->max_probe) t->max_probe=probes;
    }
    return 1;
}
const Student *hash_search(const HashTable *t, uint32_t id, size_t *probes) {
    size_t pos=hash_bucket(id,t->m,t->method)*t->s;
    *probes=0;
    while (*probes < t->capacity) {
        ++*probes;
        const Student *p=t->slots[pos];
        if (!p || p->id==id) return p;
        pos=(pos+1)%t->capacity;
    }
    return NULL;
}
const Student *binary_search(const Student *a, size_t n, uint32_t id, size_t *probes) {
    size_t lo=0, hi=n;
    *probes=0;
    while (lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        ++*probes;
        if (a[mid].id==id) return &a[mid];
        if (a[mid].id<id) lo=mid+1; else hi=mid;
    }
    return NULL;
}
